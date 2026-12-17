// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/spawn_playback.h"
#include "game/spawn_replay_bar.h"
#include "geometry.h"
#include "globals.h"
#include "goptions.h"
#include "scenario.h"
#include "session.h"
#include "game/spawn_replay_reader.h"
#include <windows.h>
#include <algorithm>

namespace YR::Spawn::Replay {
namespace {
Metadata initial;
DecodedFrame current;

// The client restores this file before launch. Never extract replay contents
// into the game directory or silently simulate against a stale lobby map.
bool SameMap(const std::string& expected)
{
    if (expected.empty()) return false;
    HANDLE file = CreateFileW(L"spawnmap.ini", GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    bool same = GetFileSizeEx(file, &size) && size.QuadPart == static_cast<LONGLONG>(expected.size());
    char buffer[32768];
    for (size_t pos = 0; same && pos < expected.size(); pos += sizeof buffer) {
        const DWORD count = static_cast<DWORD>((std::min)(sizeof buffer, expected.size() - pos));
        DWORD read = 0;
        same = ReadFile(file, buffer, count, &read, nullptr) && read == count &&
            !memcmp(buffer, expected.data() + pos, count);
    }
    CloseHandle(file);
    return same;
}
}

void ClosePlayback()
{
    playback = Playback::Inactive;
    Close();
    current = {};
    initial = {};
    navigation = {};
    bar = {};
    ClearBarLayout();
}

bool PreparePlayback(Config& request, std::wstring& error)
{
    const bool rewind = Playing() && navigation.restarting;
    if (!rewind) ClosePlayback();
    if (Session.Record || Session.Play) {
        ClosePlayback();
        error = L"Do not combine legacy recording or playback with ReplayFile.";
        return false;
    }
    Config recorded;
    const bool opened = rewind ? Rewind(initial, error) : Open(request.replayFile, initial, error);
    if (!opened || !ParseConfig(initial.ini, recorded, error)) {
        ClosePlayback();
        return false;
    }
    if (recorded.replayFile[0] ||
        !((recorded.mode == Mode::Mission && initial.mode == GAME_NORMAL) ||
          (recorded.mode == Mode::Skirmish && initial.mode == GAME_SKIRMISH) ||
          (recorded.mode == Mode::Network && initial.mode == GAME_IPX))) {
        error = L"The replay header does not match the recorded x64 lobby.";
        ClosePlayback();
        return false;
    }
    if (!_stricmp(recorded.scenario, "spawnmap.ini") ? !SameMap(initial.map) : !initial.map.empty()) {
        error = L"Map mismatch. Restore the replay's original spawnmap.ini through the client.";
        ClosePlayback();
        return false;
    }
    std::string{}.swap(initial.ini);
    std::string{}.swap(initial.map);
    recorded.seed = static_cast<unsigned>(initial.seed);
    recorded.gameSpeed = initial.speed;
    if (recorded.mode == Mode::Network) {
        // Retain local-first names, MultiN ranks and game settings only.
        // The original connection targets must not survive into the session.
        recorded.disableChat = true;
        recorded.host = false;
        recorded.tunnelPort = 0;
        memset(recorded.tunnelIp, 0, sizeof recorded.tunnelIp);
        for (int i = 0; i < recorded.playerCount; ++i) {
            auto& peer = recorded.players[i];
            peer.port = 0;
            memset(peer.ip, 0, sizeof peer.ip);
        }
    }
    recorded.recordReplay = recorded.writeStatistics = false;
    recorded.disableGameSpeed = recorded.disableSaveLoad = recorded.skipScoreScreen = true;
    recorded.autoSaveInterval = 0;
    strcpy_s(recorded.replayFile, request.replayFile);
    recorded.replayShowChatAndBeacons = request.replayShowChatAndBeacons;
    if (!rewind) {
        navigation.last = initial.lastFrame;
        navigation.follow = !request.replayFreeCamera;
        navigation.selections = request.replayShowSelections;
        navigation.visible = request.replayControlBar;
    } else {
        current = {};
        request.replaySpectator = navigation.seat == -1;
        request.replayViewPlayer = navigation.seat;
        request.replayFreeCamera = !navigation.follow;
        request.replayShowSelections = navigation.selections;
        request.replayPlaybackSpeed = navigation.overrideFPS;
    }
    recorded.replayPlaybackSpeed = request.replayPlaybackSpeed;
    recorded.replayControlBar = navigation.visible;
    recorded.replaySpectator = request.replaySpectator;
    recorded.replayShroudEnabled = request.replayShroudEnabled;
    recorded.replayViewPlayer = request.replayViewPlayer;
    recorded.replayViewPlayer = recorded.ViewIndex();
    if (!recorded.replaySpectator && !recorded.replayViewPlayer && request.replayViewPlayer != -1 && request.replayViewPlayer != 0)
        OutputDebugStringW(L"ReplayViewPlayer does not identify a recorded human. Using the recorder.\n");
    const bool detached = recorded.replaySpectator || recorded.replayViewPlayer != 0;
    recorded.replayFreeCamera = detached || request.replayFreeCamera;
    recorded.replayShowSelections = !detached && request.replayShowSelections;
    const int house = recorded.mode == Mode::Network ? recorded.players[recorded.replayViewPlayer].house : 0;
    spectator = recorded.replaySpectator;
    navigation.seat = spectator ? -1 : recorded.replayViewPlayer;
    revealMap = spectator || !recorded.replayShroudEnabled || (recorded.HasRoster() && recorded.Observer(house));
    request = recorded;
    playback = recorded.mode == Mode::Network ? Playback::Multiplayer : Playback::Offline;
    return true;
}

void RestoreInitialState()
{
    // Header and both random cursors have already been checked by Open.
    Seed = initial.seed;
    Scen->UniqueID = initial.uniqueID;
    Scen->RandomNumber.Restore_Replay_State(initial.first, initial.second, initial.table);
}

const DecodedFrame& FrameData() { return current; }
std::span<const EventClass> Events() { return current.events; }

void Abort(const wchar_t* reason)
{
    if (!Playing()) return;
    playback = Playback::Inactive;
    GameActive = PlayerWins = PlayerLoses = PlayerAborts = PlayerRestarts = false;
    // Queue_AI can still hold a view of current.events until it returns.
    if (reason) Fail(reason);
}

bool PrepareFrame(int frame)
{
    if (!Playing()) return false;
    std::wstring error;
    if (ReadFrame(frame, current, error)) return true;
    Abort(error.c_str());
    return false;
}

void CompleteFrame()
{
    if (!Playing()) return;
    if (current.frame == initial.lastFrame) Abort(nullptr);
    else if (!GameActive || PlayerWins || PlayerLoses || PlayerAborts || PlayerRestarts)
        Abort(L"Replay ended early. Check the game version, map and mod files.");
}
}
