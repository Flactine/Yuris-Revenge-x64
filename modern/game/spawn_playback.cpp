// SPDX-License-Identifier: GPL-3.0-or-later
#define INCLUDE_COM
#include "always.h"
#include "../windows_file.h"
#include "debug_log.h"
#include "_rand.h"
#include "saveload.h"
#include "persistence/load_scenario.h"
#include "game/spawn_playback.h"
#include "game/yrpp_module_protocol.h"
#include "game/spawn_replay_bar.h"
#include "game/spawn_keyframe_cache.h"
#include "game/spawn_archive.h"
#include "geometry.h"
#include "globals.h"
#include "goptions.h"
#include "scenario.h"
#include "session.h"
#include "game/spawn_replay_reader.h"
#include <windows.h>
#include <algorithm>
#include <optional>


void Trace_Startup(const char* stage, HRESULT result);

namespace YR::Spawn::Replay {
namespace {
Metadata initial;
DecodedFrame current;

struct Checkpoint {
    ILockBytesPtr bytes;
    NativeSave::NetworkRecord network{};
    KeyframeFile file;
    StreamCursor cursor;
    CheckpointView view;
    int seat = navigation.seat;
    int gameSpeed = Options.GameSpeed;
    int uniqueID = 0;
    bool wasSaved = ScenarioClass::WasGameSaved;
    unsigned maxAhead = Session.MaxAhead;
    unsigned sendRate = Session.FrameSendRate;
    int desiredFPS = Session.DesiredFrameRate;
    int maxMaxAhead = Session.MaxMaxAhead;
    int aheadStart = NewMaxAheadFrame1, aheadEnd = NewMaxAheadFrame2;
    Random2Class cosmetic = NonCriticalRandomNumber;
    int seed = Seed;
    std::uint64_t randomHash{};
};
std::optional<Checkpoint> checkpoint, imported;
int ArchiveFrame(int target)
{
    // Published saves belong to the recorder, never a peer or the virtual observer.
    return navigation.seat == 0 ? EmbeddedFrame(target) : -1;
}

bool Import(int frame) try
{
    Archive::Image image;
    Checkpoint next;
    if (!ReadEmbedded(frame, image, next.cursor)) return false;
    const auto& info = image.info;
    const auto* cfg = Current();
    if (info.Network() != (cfg && cfg->mode == Mode::Network)) return false;
    if (info.Network()) {
        if (!PlayingNetwork() || image.network.house != unsigned(cfg->players[0].house)) return false;
        next.network = image.network;
    }
    if (!next.cosmetic.Restore_Replay_State(info.cosmeticFirst, info.cosmeticSecond, info.cosmetic))
        return false;
    next.bytes = image.bytes;
    next.seed = info.seed;
    next.randomHash = info.randomHash;
    next.gameSpeed = info.speed;
    next.uniqueID = info.uniqueID;
    next.wasSaved = (info.flags & 4) != 0;
    next.maxAhead = info.maxAhead;
    next.sendRate = info.sendRate;
    next.desiredFPS = info.desiredFPS;
    next.maxMaxAhead = info.maxMaxAhead;
    next.aheadStart = info.aheadStart;
    next.aheadEnd = info.aheadEnd;
    next.view = {info.x, info.y, info.fps, bool(info.flags & 1), bool(info.flags & 2), {}};
    next.view.ids.assign(info.selected, info.selected + info.count);
    imported.emplace(std::move(next));
    return true;
} catch (const std::bad_alloc&) { return false; }

KeyframeCache<Checkpoint> keyframes;
const Checkpoint* restored = nullptr;

const Checkpoint* BestCheckpoint(int target)
{
    return keyframes.Best(navigation.seat, target, CheckpointFrame(), checkpoint ? &*checkpoint : nullptr);
}

// The client restores this file before launch. Never extract replay contents
// into the game directory or silently simulate against a stale lobby map.
bool SameMap(const std::string& expected)
{
    if (expected.empty()) return false;
    HANDLE file = YR::Win::OpenFileW(L"spawnmap.ini", GENERIC_READ, FILE_SHARE_READ, nullptr,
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

int CheckpointFrame() noexcept
{
    return checkpoint && checkpoint->seat == navigation.seat ? checkpoint->cursor.NextFrame() : -1;
}

void SeekTo(int frame, std::int64_t target)
{
    navigation.Seek(frame, target);
    // Only look up the index on a jump. A later cached world also lets a
    // forward seek skip simulation that was visited before a rewind.
    if (navigation.target > frame) {
        const auto* best = BestCheckpoint(navigation.target);
        if ((best && best->cursor.NextFrame() > frame) || ArchiveFrame(navigation.target) > frame)
            navigation.restarting = true;
    }
}

static bool SaveCheckpoint(int x, int y, int fps, bool camera, bool selection,
                           std::span<const int> ids, bool automatic)
{
    if (!Playing() || restored || navigation.Seeking() || navigation.restarting || !GameActive || !Scen ||
        !PlayerPtr || !NativeSave::IsOffline(Session.Type) || Frame <= 0 || Frame > navigation.last ||
        current.frame != Frame - 1 || ids.size() > 4096) return false;

    Checkpoint next;
    std::wstring error;
    if (!CaptureCursor(next.cursor, error) || next.cursor.NextFrame() != Frame ||
        FAILED(CreateILockBytesOnHGlobal(nullptr, TRUE, &next.bytes))) return false;
    next.view = {x, y, fps, camera, selection, {}};
    if (selection) {
        try { next.view.ids.assign(ids.begin(), ids.end()); }
        catch (const std::bad_alloc&) { return false; }
    }
    // No game tick can run between the stream bookmark and the world image.
    // Leave the previous checkpoint usable even if the new save is rejected.
    const auto random = NativeSave::CaptureRandom();
    next.uniqueID = Scen->UniqueID;
    next.randomHash = random.generator.Diagnostic_State_Hash();
    const bool ok = Save_Replay_Checkpoint(next.bytes);
    NativeSave::RestoreRandom(random);
    NonCriticalRandomNumber = next.cosmetic;
    if (!ok) return false;
    if (automatic) {
        const auto size = next.file.Store(next.bytes, keyframes.Limit());
        if (!size) return false;
        next.bytes.Release();
        return keyframes.Insert(navigation.seat, Frame, size, std::move(next));
    }
    checkpoint.emplace(std::move(next));
    return true;
}

bool CaptureCheckpoint(int x, int y, int fps, bool camera, bool selection, std::span<const int> ids)
{
    return SaveCheckpoint(x, y, fps, camera, selection, ids, false);
}

bool CaptureAutoKeyframe(int x, int y, int fps, bool camera, bool selection, std::span<const int> ids)
{
    if (navigation.Seeking() || navigation.restarting || Frame == CheckpointFrame() ||
        keyframes.Contains(navigation.seat, Frame)) return false;
    if (!SaveCheckpoint(x, y, fps, camera, selection, ids, true))
        YR::DebugLog::Message(L"Replay keyframe skipped (save failed or exceeds cache budget).\n");
    return true; // Rebase the playback deadline after a serialization attempt.
}

bool TryRestoreCheckpoint(bool& loaded)
{
    restored = nullptr;
    if (loaded || !Playing() || !navigation.restarting) return true;
    imported.reset();
    const auto* best = BestCheckpoint(navigation.target);
    const int embedded = ArchiveFrame(navigation.target);
    if (embedded > 0 && (!best || embedded > best->cursor.NextFrame())) {
        if (Import(embedded)) best = &*imported;
        else YR::DebugLog::Message(L"Embedded checkpoint unavailable. Using local replay history.\n");
    }
    if (!best || !navigation.CanResume(best->cursor.NextFrame(), best->seat)) return true;
    const auto& saved = *best;
    // PreparePlayback already rewound and validated the file and the map.
    // Keep frame zero staged until the world has passed native load checks.
    // Only the manual bookmark keeps its backing memory between seeks.
    ILockBytesPtr image = saved.bytes ? saved.bytes : saved.file.Read();
    NativeSave::NetworkLoad network{saved.network, CheckRestoredPlayers};
    const bool valid = image && (saved.network.frame ?
        NativeSave::LoadNetworkCheckpoint(image, network) : Load_Replay_Checkpoint(image));
    if (!valid) {
        if (imported && best == &*imported) imported.reset();
        else if (checkpoint && best == &*checkpoint) checkpoint.reset();
        else keyframes.Erase(saved.seat, saved.cursor.NextFrame());
        YR::DebugLog::Message(L"Replay checkpoint rejected. Replaying from frame zero.\n");
        // A native load can fail after clearing the session. Reapply the
        // embedded lobby before starting the map, still on the locked file.
        return Prepare();
    }
    std::wstring error;
    if (Frame != saved.cursor.NextFrame() || Scen->UniqueID != saved.uniqueID ||
        Scen->RandomNumber.Diagnostic_State_Hash() != saved.randomHash ||
        !ResumeCursor(saved.cursor, error)) {
        ClosePlayback();
        return Fail(L"Replay checkpoint does not match the restored simulation or stream.");
    }
    if (saved.network.frame) BindRestoredObserver(*Current());
    // Inject discards the local input queues. The next recorded order is
    // fetched only by PrepareFrame(Frame), after pause and seek handling.
    current = {};
    current.frame = Frame - 1;
    Options.GameSpeed = Session.Options.GameSpeed = saved.gameSpeed;
    Session.MaxAhead = saved.maxAhead;
    Session.FrameSendRate = saved.sendRate;
    Session.DesiredFrameRate = saved.desiredFPS;
    Session.MaxMaxAhead = saved.maxMaxAhead;
    NewMaxAheadFrame1 = saved.aheadStart;
    NewMaxAheadFrame2 = saved.aheadEnd;
    Seed = saved.seed;
    ScenarioClass::WasGameSaved = saved.wasSaved;
    NonCriticalRandomNumber = saved.cosmetic;
    if (imported) imported->bytes.Release();
    restored = best;
    loaded = true;
    return true;
}

const CheckpointView* TakeRestoredView() noexcept
{
    const auto* saved = std::exchange(restored, nullptr);
    return saved ? &saved->view : nullptr;
}

void ClosePlayback()
{
    GameExtensions::ModuleProtocol::playback=0;
    restored = nullptr;
    imported.reset();
    keyframes.Reset(0);
    checkpoint.reset();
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
          (recorded.mode == Mode::Skirmish && (initial.mode == GAME_SKIRMISH ||
              (initial.mode == GAME_IPX && recorded.playerCount == 1))) ||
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
        const auto limit = std::uint64_t(request.replayKeyframeStorageLimitMB);
        keyframes.Reset(limit ? limit * 1024 * 1024 : UINT64_MAX);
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
    recorded.replayKeyframeInterval = request.replayKeyframeInterval;
    recorded.replayKeyframeStorageLimitMB = request.replayKeyframeStorageLimitMB;
    recorded.replaySpectator = request.replaySpectator;
    recorded.replayShroudEnabled = request.replayShroudEnabled;
    recorded.replayViewPlayer = request.replayViewPlayer;
    recorded.replayViewPlayer = recorded.ViewIndex();
    if (!recorded.replaySpectator && !recorded.replayViewPlayer && request.replayViewPlayer != -1 && request.replayViewPlayer != 0)
        YR::DebugLog::Message(L"ReplayViewPlayer does not identify a recorded human. Using the recorder.\n");
    const bool detached = recorded.replaySpectator || recorded.replayViewPlayer != 0;
    recorded.replayFreeCamera = detached || request.replayFreeCamera;
    recorded.replayShowSelections = !detached && request.replayShowSelections;
    const int house = recorded.mode == Mode::Network ? recorded.players[recorded.replayViewPlayer].house : 0;
    spectator = recorded.replaySpectator;
    navigation.seat = spectator ? -1 : recorded.replayViewPlayer;
    revealMap = spectator || !recorded.replayShroudEnabled || (recorded.HasRoster() && recorded.Observer(house));
    request = recorded;
    playback = initial.mode == GAME_IPX ? Playback::Multiplayer :
        initial.localRules ? Playback::Offline : Playback::LegacyOffline;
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

void Abort(const wchar_t* reason, const char* cause)
{
    if (!Playing()) return;
    char stage[128];
    sprintf_s(stage, "Replay stopped at frame %d of %d (%s)", Frame, initial.lastFrame, cause);
    Trace_Startup(stage, reason ? E_FAIL : S_OK);
    GameExtensions::ModuleProtocol::playback = 0;
    playback = Playback::Inactive;
    GameActive = PlayerWins = PlayerLoses = PlayerAborts = PlayerRestarts = false;
    // Queue_AI can still hold a view of current.events until it returns.
    if (reason) Fail(reason);
}

bool PrepareFrame(int frame)
{
    if (!Playing()) return false;
    std::wstring error;
    if (ReadFrame(frame, current, error, true)) return true;
    Abort(error.c_str(), "frame read failed");
    return false;
}

void CompleteFrame()
{
    if (!Playing()) return;
    if (current.frame == initial.lastFrame) Abort(nullptr, "last frame");
    else if (!GameActive || PlayerWins || PlayerLoses || PlayerAborts || PlayerRestarts)
        Abort(L"Replay ended early. Check the game version, map and mod files.", "scenario ended early");
}
}
