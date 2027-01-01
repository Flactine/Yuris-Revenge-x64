// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

#include "spawn.h"
#include "client_options.h"
#include "../unicode_text.h"
#include <bit>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string_view>
#include "always.h"
#include <windows.h>
#include "ini.h"
#include "xstraw.h"

namespace YR::Spawn {
namespace {
constexpr size_t MaxSize = 1024 * 1024;

// The client writes a flat, local file. Never follow rules #includes or
// take a spawn.ini from the MIX search path.
struct Reader {
    const INIClass& ini;
    std::wstring& error;

    const char* Get(const char* key, const char* section = "Settings") const
    {
        // INIClass::Find_Entry caches the section by pointer identity. The
        // stack buffer for MultiN_Alliances has a different value each time.
        auto* group = ini.Find_Section(section);
        auto* entry = group ? group->Find_Entry(key) : nullptr;
        return entry ? entry->Value : nullptr;
    }

    void Invalid(const char* section, const char* key) const
    {
        if (!error.empty()) return;
        wchar_t msg[160];
        swprintf_s(msg, L"Invalid spawn.ini setting [%hs] %hs.", section, key);
        error = msg;
    }

    template<typename T>
    void Number(const char* key, T& value, long long low, long long high, const char* section = "Settings") const
    {
        const char* text = Get(key, section);
        if (!text) return;
        long long parsed = 0;
        const char* end = text + strlen(text);
        auto result = std::from_chars(text, end, parsed);
        if (result.ec != std::errc{} || result.ptr != end || parsed < low || parsed > high)
            Invalid(section, key);
        else
            value = static_cast<T>(parsed);
    }

    void PlayerSide(int& country, bool observer, bool network, const char* section = "Settings") const
    {
        // CnCNet's SpectatorInternalSideIndex is a lobby marker, never a
        // country index. Resolve both observer flags before accepting it.
        constexpr int ObserverSide = -3;
        Number("Side", country, ObserverSide, INT_MAX, section);
        if (observer && country == ObserverSide)
            country = 0; // Same placeholder as the spectator node in PrepareSkirmish.
        else if (country < (network ? 0 : -1))
            Invalid(section, "Side");
    }

    bool Flag(const char* key, bool& value, const char* section = "Settings") const
    {
        const char* text = Get(key, section);
        if (!text) return false;
        if (!_stricmp(text, "true") || !_stricmp(text, "yes") || !_stricmp(text, "on") || !strcmp(text, "1"))
            value = true;
        else if (!_stricmp(text, "false") || !_stricmp(text, "no") || !_stricmp(text, "off") || !strcmp(text, "0"))
            value = false;
        else
            Invalid(section, key);
        return true;
    }

    template<size_t N>
    void Text(const char* key, wchar_t (&value)[N], const char* section = "Settings") const
    {
        const auto* text = Get(key, section);
        if (text && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, value, int(N)))
            Invalid(section, key);
    }
};

enum class LocalPath { Map, Save, NetworkSave, Directory, Replay };

bool SafePath(std::string_view path, LocalPath kind)
{
    if (path.empty() || path.find_first_of(":*?\"<>|\r\n\t") != path.npos) return false;
    // SaveGameName must be a leaf. Validate every component of a map or
    // SavedGameDir before making any file-system calls.
    for (;;) {
        const auto end = path.find_first_of("/\\");
        const auto part = path.substr(0, end);
        if (part.empty() || part.back() == '.' || part.back() == ' ') return false;
        const auto stem = part.substr(0, part.find('.'));
        if (stem.empty() || stem.back() == ' ') return false;
        if (stem.size() == 3 && (!_strnicmp(stem.data(), "NUL", 3) || !_strnicmp(stem.data(), "CON", 3) ||
            !_strnicmp(stem.data(), "PRN", 3) || !_strnicmp(stem.data(), "AUX", 3))) return false;
        if (stem.size() == 4 && stem[3] >= '0' && stem[3] <= '9' &&
            (!_strnicmp(stem.data(), "COM", 3) || !_strnicmp(stem.data(), "LPT", 3))) return false;
        if (end == path.npos) break;
        if (kind == LocalPath::Save || kind == LocalPath::NetworkSave) return false;
        path.remove_prefix(end + 1);
    }
    if (kind == LocalPath::Directory) return true;
    const auto dot = path.rfind('.');
    if (dot == path.npos) return false;
    const char* ext = path.data() + dot;
    if (kind == LocalPath::NetworkSave) return !_stricmp(ext, ".net");
    if (kind == LocalPath::Replay) return !_stricmp(ext, ".yrrp") || !_stricmp(ext, ".yrpl");
    return kind == LocalPath::Save ? !_stricmp(ext, ".sav") :
        !_stricmp(ext, ".ini") || !_stricmp(ext, ".map") || !_stricmp(ext, ".yrm") || !_stricmp(ext, ".mpr");
}

// Parse only dotted-decimal IPv4 literals. The client supplies the endpoint,
// so reading spawn.ini requires neither Winsock initialization nor DNS.
bool ReadAddress(const char* text, char (&ip)[16], bool allowZero)
{
    if (!text) return false;
    const char* end = text + strlen(text);
    if (end - text >= sizeof ip) return false;
    const char* p = text;
    for (int i = 0; i < 4; ++i) {
        unsigned octet;
        const auto part = std::from_chars(p, end, octet);
        if (part.ec != std::errc{} || octet > 255 || (*p == '0' && part.ptr - p != 1)) return false;
        if (!i && (octet >= 224 || (!octet && !(allowZero && !strcmp(text, "0.0.0.0"))))) return false;
        if (i == 3 ? part.ptr != end : part.ptr == end || *part.ptr != '.') return false;
        p = part.ptr + (i != 3);
    }
    strcpy_s(ip, text);
    return true;
}

bool ReadTiming(const Reader& read, Config& cfg)
{
    auto reject = [&](const wchar_t* message) { read.error = message; return false; };
    read.Number("Protocol", cfg.protocol, 0, INT_MAX);
    // Timing events enforce at least three send intervals. FrameInfo.Delay
    // carries that many frames in a single byte.
    read.Number("FrameSendRate", cfg.frameSendRate, 1, UINT8_MAX / 3);
    cfg.maxAhead = -1;
    read.Number("MaxAhead", cfg.maxAhead, -1, UINT8_MAX);
    if (cfg.protocol == 0) {
        cfg.frameSendRate = 2;
        int preCalc = 0;
        read.Number("PreCalcMaxAhead", preCalc, 0, 254);
        read.Number("MaxLatencyLevel", cfg.maxLatencyLevel, 1, 255);
        if (cfg.maxLatencyLevel > 9) cfg.maxLatencyLevel = 9;
        if (preCalc) cfg.maxAhead = preCalc;
        // CRC lookup uses packet frame minus delay. Align the initial lead
        // just like subsequent latency tiers, even for odd launcher values.
        if (cfg.maxAhead > 0) cfg.maxAhead += cfg.maxAhead & 1;
    }
    if (cfg.maxAhead == -1) cfg.maxAhead = cfg.frameSendRate * 6;
    if (!cfg.maxAhead || cfg.maxAhead > UINT8_MAX) read.Invalid("Settings", "MaxAhead");
    if (!read.error.empty()) return false;
    if (cfg.protocol != 0 && cfg.protocol != 2)
        return reject(L"Network matches require the same Protocol=0 or Protocol=2 on all x64 players.");
    return true;
}

bool ReadNetwork(const Reader& read, Config& cfg)
{
    auto reject = [&](const wchar_t* message) { read.error = message; return false; };
    if (!read.Get("Host") || !read.Get("GameID") || !read.Get("Seed"))
        return reject(L"Network matches require Host, GameID and Seed in [Settings].");
    read.Flag("Host", cfg.host);
    read.Number("GameID", cfg.gameID, 0, UINT32_MAX);
    read.Number("ConnTimeout", cfg.connTimeout, 1, INT_MAX);
    read.Number("ReconnectTimeout", cfg.reconnectTimeout, 1, INT_MAX);
    read.Flag("DisableChat", cfg.disableChat);
    read.Flag("QuickMatch", cfg.quickMatch);
    read.Flag("FrameAwareGate", cfg.frameAwareGate);
    read.Flag("FastRetransmit", cfg.delivery.fast);
    read.Flag("RetransmitBackoff", cfg.delivery.backoff);
    read.Flag("PacketRedundancy", cfg.delivery.redundant);
    read.Flag("AdaptiveRedundancy", cfg.delivery.adaptive);
    read.Number("RedundancyCopies", cfg.delivery.copies, 1, 2);
    if (!ReadTiming(read, cfg)) return false;
    if (read.ini.Is_Present("Tunnel")) {
        read.Number("Port", cfg.tunnelPort, 1, UINT16_MAX, "Tunnel");
        if (!cfg.tunnelPort || !ReadAddress(read.Get("Ip", "Tunnel"), cfg.tunnelIp, false))
            return reject(L"Expected an IPv4 address and port in [Tunnel].");
    }

    // The game always puts the local peer first. MultiN uses the rank of
    // the color instead. Compute ranks without sorting or moving peers.
    int ranks[8]{};
    int colorIDs[8], observers[8];
    for (int i = 0; i < cfg.playerCount; ++i) {
        auto& peer = cfg.players[i];
        char section[16] = "Settings";
        if (i) sprintf_s(section, "Other%d", i);
        read.Text("Name", peer.name, section);
        read.Number("Port", peer.port, 1, UINT16_MAX, section);
        colorIDs[i] = -1;
        read.Number("Color", colorIDs[i], 0, INT_MAX - 1, section);
        bool observer = false;
        observers[i] = read.Flag("IsSpectator", observer, section) ? int(observer) : -1;
        if (!peer.name[0]) read.Invalid(section, "Name");
        if (!peer.port) read.Invalid(section, "Port");
        if (colorIDs[i] < 0) read.Invalid(section, "Color");
        if (i && !ReadAddress(read.Get("Ip", section), peer.ip, cfg.tunnelPort != 0))
            read.Invalid(section, "Ip");
        if (!read.error.empty()) return false;
        // At startup only, at most 28 comparisons. A hash index for this
        // fixed roster would allocate more than the names and addresses.
        for (int j = 0; j < i; ++j) {
            if (colorIDs[i] == colorIDs[j]) return reject(L"Each network player must have a different color.");
            ++ranks[colorIDs[i] > colorIDs[j] ? i : j];
            const auto& other = cfg.players[j];
            if (!_wcsicmp(peer.name, other.name)) return reject(L"Duplicate network player name.");
            if (peer.port == other.port && (cfg.tunnelPort || !strcmp(peer.ip, other.ip)))
                return reject(L"Duplicate network endpoint or tunnel player ID.");
        }
    }
    for (int i = 0; i < cfg.playerCount; ++i) {
        const int house = ranks[i];
        cfg.players[i].house = house;
        auto& slot = cfg.slots[house];
        slot.color = colorIDs[i];
        // Peer sections are local-first. MultiN is color-ranked on every client.
        char key[16];
        sprintf_s(key, "Multi%d", house + 1);
        slot.spectator = observers[i] == 1;
        if (read.Flag(key, slot.spectator, "IsSpectator") && observers[i] >= 0 &&
            slot.spectator != bool(observers[i]))
            read.Invalid("IsSpectator", key);
        char section[16] = "Settings";
        if (i) sprintf_s(section, "Other%d", i);
        read.PlayerSide(slot.country, slot.spectator, true, section);
    }
    wcscpy_s(cfg.name, cfg.players[0].name);
    return read.error.empty();
}

void ReadSlots(const Reader& read, Config& cfg)
{
    static constexpr const char* keys[] = {"HouseAllyOne", "HouseAllyTwo", "HouseAllyThree", "HouseAllyFour",
        "HouseAllyFive", "HouseAllySix", "HouseAllySeven", "HouseAllyEight"};
    // Only slots actually present in this request. Extra HouseColors
    // entries can be Neutral and Special, not additional computer players.
    const int count = cfg.playerCount + cfg.aiPlayers;
    const bool network = cfg.mode == Mode::Network;
    int participants = count;
    for (int i = 0; i < count; ++i) {
        char key[16], group[32];
        sprintf_s(key, "Multi%d", i + 1);
        auto& slot = cfg.slots[i];
        if (i >= cfg.playerCount) {
            read.Number(key, slot.country, -1, INT_MAX, "HouseCountries");
            read.Number(key, slot.color, -1, INT_MAX, "HouseColors");
            read.Number(key, slot.difficulty, -1, 2, "HouseHandicaps");
            if (slot.difficulty < 0) slot.difficulty = cfg.aiDifficulty;
        }
        read.Number(key, slot.handicapDifficulty, -1, 2, "HandicapDifficulty");
        if (network) {
            if (slot.country < 0) read.Invalid("HouseCountries", key);
            // The actual palette is available only in PrepareSkirmish.
            if (slot.color < 0 || slot.color == INT_MAX) read.Invalid("HouseColors", key);
            for (int j=0; j<i; ++j)
                if (slot.color == cfg.slots[j].color) read.Invalid("HouseColors", key);
            if (!read.error.empty()) return;
        }
        if (!network && i == 0) {
            const bool specified = read.Flag("IsSpectator", slot.spectator);
            const bool local = slot.spectator;
            if (read.Flag(key, slot.spectator, "IsSpectator") && specified && slot.spectator != local)
                read.Invalid("IsSpectator", key);
            read.PlayerSide(slot.country, slot.spectator, false);
        } else if (i >= cfg.playerCount) {
            read.Flag(key, slot.spectator, "IsSpectator");
        }
        slot.startingCredits = cfg.credits;
        if (const char* text = read.Get(key, "CreditsFactor")) {
            double factor = 0;
            const auto end = text + strlen(text);
            const auto parsed = std::from_chars(text, end, factor);
            const double balance = cfg.credits * factor;
            if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(factor) ||
                factor < 0 || !(balance < double(INT_MAX) + 1.0)) {
                read.Invalid("CreditsFactor", key);
                return;
            }
            slot.startingCredits = static_cast<int>(balance);
        }
        if (slot.spectator) {
            cfg.hasSpectators = true;
            if (i >= cfg.playerCount) read.Invalid("IsSpectator", key);
            --participants;
        }
        // CnCNet's RandomizeStart writes 90 for observers, not a map waypoint.
        constexpr int ObserverWaypoint = 90;
        read.Number(key, slot.start, -2, slot.spectator ? ObserverWaypoint : 7, "SpawnLocations");
        if (slot.start > 7 && slot.start != ObserverWaypoint) read.Invalid("SpawnLocations", key);
        if (slot.spectator || slot.start < 0) slot.start = -1;
        sprintf_s(group, "%s_Alliances", key);
        if (!read.ini.Is_Present(group)) continue;
        // HouseAllyOne may be absent even when HouseAllyTwo is present.
        for (const char* ally : keys) {
            int index = -1;
            read.Number(ally, index, -1, count - 1, group);
            if (index >= 0 && index != i && !slot.spectator && !cfg.Observer(index))
                slot.allies |= 1u << index;
        }
    }
    cfg.aiOnly = participants > 0 && participants == cfg.aiPlayers;
    if (!participants && read.error.empty())
        read.error = L"Observers need at least one active player or computer opponent.";
}
}

bool ValidScenarioPath(const char* path)
{
    return path && strlen(path) < sizeof(Config::scenario) && SafePath(path, LocalPath::Map);
}

void Config::ReadCoopBriefing(const INIClass& ini)
{
    coopBriefing[0] = 0;
    auto read = [&](const char* section) {
        return *section && ini.Get_String(section, "Briefing", "", coopBriefing, sizeof coopBriefing) > 0;
    };
    // A copied mission section in spawn.ini has priority. For MISSIONxx.INI
    // prefer the original filename over the client's generated spawnmap.ini.
    if (readMissionSection && read(missionSection)) return;
    const auto stem = MapStem(mapID);
    char original[sizeof mapID];
    if (!stem.empty() && stem.size() + sizeof(".MAP") <= sizeof original) {
        memcpy(original, stem.data(), stem.size());
        memcpy(original + stem.size(), ".MAP", sizeof(".MAP"));
        // The engine hashes INI section names case-sensitively. Stock co-op
        // sections are uppercase, while custom missions may keep the map case.
        if (read(original)) return;
        char upper[sizeof original];
        memcpy(upper, original, stem.size() + sizeof(".MAP"));
        for (size_t i = 0; i < stem.size(); ++i) {
            if (upper[i] >= 'a' && upper[i] <= 'z') upper[i] -= 'a' - 'A';
        }
        if (strcmp(upper, original) != 0 && read(upper)) return;
    }
    read(scenario);
}

bool ParseConfig(std::string_view bytes, Config& output, std::wstring& error, bool skipScoreDefault)
{
    error.clear();
    auto reject = [&](const wchar_t* message) { error = message; return false; };
    if (bytes.empty() || bytes.size() > MaxSize) return reject(L"Invalid spawn.ini size.");
    // Normalize once, before splitting paths or validating names and endpoints.
    const auto normalized = Unicode::Utf8(Unicode::DecodeIni(bytes));
    bytes = normalized;
    if (bytes.empty() || bytes.size() > MaxSize || bytes.find('\0') != bytes.npos ||
        bytes.find('\x1d') != bytes.npos)
        return reject(L"Invalid spawn.ini size or encoding.");
    BufferStraw stream(bytes.data(), int(bytes.size()));
    INIClass ini;
    if (!ini.Load(stream) || !ini.Is_Present("Settings"))
        return reject(L"spawn.ini is missing [Settings].");
    const Reader read{ini, error};
    bool force = false, load = false, mission = false;
    int humans = 1;
    read.Number("PlayerCount", humans, 1, 8);
    read.Flag("ForceMultiplayer", force);
    read.Flag("LoadSaveGame", load);
    read.Flag("IsSinglePlayer", mission);
    if (!error.empty()) return false;
    if (const auto* path = read.Get("ReplayFile"); path && *path) {
        // Playback launch files are overlays. The recorded lobby is read
        // separately and must never enter the transport or save loaders.
        Config playback;
        // XNA copies the recorded lobby before adding ReplayFile. Ignore
        // all copied addresses, host flags and roster entries in this overlay.
        if (load || strlen(path) >= sizeof playback.replayFile || !SafePath(path, LocalPath::Replay))
            return reject(L"Expected an offline .yrrp or .yrpl replay in the game directory.");
        strcpy_s(playback.replayFile, path);
        for (char* c = playback.replayFile; *c; ++c) if (*c == '/') *c = '\\';
        read.Number("ReplayViewPlayer", playback.replayViewPlayer, INT_MIN, INT_MAX);
        read.Flag("ReplaySpectator", playback.replaySpectator);
        read.Flag("ReplayControlBar", playback.replayControlBar);
        read.Number("ReplayKeyframeInterval", playback.replayKeyframeInterval, 0, INT_MAX);
        read.Number("ReplayKeyframeStorageLimitMB", playback.replayKeyframeStorageLimitMB, 0, INT_MAX);
        read.Flag("ReplayShroudEnabled", playback.replayShroudEnabled);
        read.Flag("ReplayFreeCamera", playback.replayFreeCamera);
        read.Flag("ReplayShowSelections", playback.replayShowSelections);
        read.Flag("ReplayShowChatAndBeacons", playback.replayShowChatAndBeacons);
        read.Number("ReplayPlaybackSpeed", playback.replayPlaybackSpeed, 0, 2000);
        if (!error.empty()) return false;
        playback.disableSaveLoad = true;
        output = playback;
        return true;
    }
    const bool network = humans > 1;
    if (network && mission)
        return reject(L"Campaign missions cannot be launched as multiplayer matches.");
    if (!network && (ini.Is_Present("Tunnel") || (!force && (read.Get("Host") || read.Get("GameID")))))
        return reject(L"Network matches require at least two human players.");
    for (int i = 1; i <= 8; ++i) {
        char other[16];
        sprintf_s(other, "Other%d", i);
        if (ini.Is_Present(other) != (i < humans))
            return reject(L"Expected consecutive [OtherN] sections matching PlayerCount.");
    }

    Config cfg;
    cfg.playerCount = humans;
    cfg.mode = network ? Mode::Network : load ? Mode::Load : mission ? Mode::Mission : Mode::Skirmish;
    cfg.forceMultiplayer = force && !network && !mission;
    if (cfg.LocalMultiplayer()) {
        if (!ReadTiming(read, cfg)) return false;
        read.Number("GameID", cfg.gameID, 0, UINT32_MAX);
    }
    // On load the client may emit a dummy spawnmap.ini. Never start it.
    if (load) {
        const auto* file = read.Get("SaveGameName");
        const auto kind = network ? LocalPath::NetworkSave : LocalPath::Save;
        if (!file || strlen(file) >= sizeof cfg.saveGame || !SafePath(file, kind))
            return reject(network ? L"Expected a local .NET filename in [Settings] SaveGameName."
                                  : L"Expected a local .SAV filename in [Settings] SaveGameName.");
        strcpy_s(cfg.saveGame, file);
    }
    if (!load || (network && read.Get("Scenario"))) {
        const auto* file = read.Get("Scenario");
        if (!ValidScenarioPath(file))
            return reject(L"Expected a relative map filename in [Settings] Scenario.");
        strcpy_s(cfg.scenario, file);
    }
    if (!network) {
        read.Text("Name", cfg.name);
        if (cfg.mode != Mode::Skirmish) read.Number("Side", cfg.slots[0].country, -1, INT_MAX);
        read.Number("Color", cfg.slots[0].color, -1, INT_MAX);
    }
    // A resumed save has no reproducible initial scenario in a YRRP v1 file.
    if (!load) {
        read.Flag("EnableReplayRecording", cfg.recordReplay);
        if (const auto* path = read.Get("ReplayFileOut"); cfg.recordReplay && path && *path) {
            if (strlen(path) >= sizeof cfg.replayFileOut || !SafePath(path, LocalPath::Replay))
                return reject(L"Expected a relative .yrrp or .yrpl filename in [Settings] ReplayFileOut.");
            strcpy_s(cfg.replayFileOut, path);
            for (char* c = cfg.replayFileOut; *c; ++c) if (*c == '/') *c = '\\';
        }
    }
    read.Text("UIMapName", cfg.mapName);
    if (!read.Flag("SkipScoreScreen", cfg.skipScoreScreen) && cfg.mode != Mode::Mission)
        cfg.skipScoreScreen = skipScoreDefault;
    if (cfg.mode != Mode::Mission) {
        read.Flag("WriteStatistics", cfg.writeStatistics);
        if (const auto* hash = read.Get("MapHash")) {
            if (strlen(hash) >= sizeof cfg.mapHash)
                return reject(L"Invalid spawn.ini setting [Settings] MapHash.");
            strcpy_s(cfg.mapHash, hash);
        }
    }
    read.Flag("DisableGameSpeed", cfg.disableGameSpeed);
    if (cfg.HasRoster()) {
        read.Flag("AINamesByDifficulty", cfg.aiNamesByDifficulty);
        read.Flag("Observer.ShowAIOnSidebar", cfg.observerShowAI);
        read.Text("UIGameMode", cfg.uiGameMode);
    }
    {
        if (const auto* dir = read.Get("SavedGameDir")) {
            std::string path(dir);
            if (path.size() >= sizeof cfg.savedGameDir)
                return reject(L"Invalid spawn.ini setting [Settings] SavedGameDir.");
            for (char& c : path) if (c == '/') c = '\\';
            if (!path.empty() && path.back() == '\\') path.pop_back();
            if (!SafePath(path, LocalPath::Directory))
                return reject(L"Expected a relative directory in [Settings] SavedGameDir.");
            strcpy_s(cfg.savedGameDir, path.c_str());
        }
        read.Flag("DisableSaveLoad", cfg.disableSaveLoad);
        read.Number("AutoSaveInterval", cfg.autoSaveInterval, 0, INT_MAX);
    }
    if (network) {
        read.Flag("ShowMPSaveGameButton", cfg.showMPSaveGameButton);
        read.Flag("NumberNetworkSaves", cfg.numberNetworkSaves);
        if (load && cfg.disableSaveLoad) return reject(L"DisableSaveLoad blocks network saves.");
    } else {
        read.Number("AutoSaveCount", cfg.autoSaveCount, 0, INT_MAX);
        read.Number("NextAutoSaveNumber", cfg.nextAutoSaveNumber, 0, INT_MAX);
        if (cfg.autoSaveCount) cfg.nextAutoSaveNumber %= cfg.autoSaveCount;
    }
    if (cfg.mode == Mode::Mission) cfg.gameSpeed = 2; // Stock default when the client omits the speed.
    read.Number("GameSpeed", cfg.gameSpeed, 0, 6);
    read.Number("Seed", cfg.seed, INT32_MIN, UINT32_MAX);
    if (!load || network) read.Number("TechLevel", cfg.techLevel, 0, INT_MAX);
    read.Number("CampaignID", cfg.campaignID, -1, INT_MAX);
    read.Number("CustomMissionID", cfg.customMissionID, INT_MIN, INT_MAX);
    read.Number("DifficultyModeHuman", cfg.humanDifficulty, 0, 2);
    read.Number("DifficultyModeComputer", cfg.computerDifficulty, 0, 2);
    read.Flag("ReadMissionSection", cfg.readMissionSection);
    read.Flag("BuildOffAlly", cfg.buildOffAlly);
    read.Flag("SpecialHouseIsAlly", cfg.specialHouseIsAlly);
    if (cfg.mode == Mode::Skirmish || network) {
        read.Number("GameMode", cfg.gameMode, 0, INT_MAX);
        if (const char* id = read.Get("MapID"); id && strlen(id) < sizeof cfg.mapID)
            strcpy_s(cfg.mapID, id);
        read.Number("AIPlayers", cfg.aiPlayers, 0, 8 - humans);
        read.Number("AIDifficulty", cfg.aiDifficulty, 0, 2);
        read.Number("Credits", cfg.credits, 0, INT_MAX);
        read.Number("UnitCount", cfg.unitCount, 0, 255);
        read.Flag("Bases", cfg.bases);
        bool withYard = false;
        if (read.Flag("StartInMultiplayer.WithConst", withYard))
            cfg.startWithConstructionYard = withYard;
        read.Flag("BridgeDestroy", cfg.bridgeDestroy);
        read.Flag("Crates", cfg.crates);
        read.Flag("ShortGame", cfg.shortGame);
        read.Flag("Superweapons", cfg.superweapons);
        read.Flag("MultiEngineer", cfg.multiEngineer);
        read.Flag("AlliesAllowed", cfg.alliesAllowed);
        read.Flag("HarvesterTruce", cfg.harvesterTruce);
        read.Flag("FogOfWar", cfg.fogOfWar);
        read.Flag("MCVRedeploy", cfg.mcvRedeploy);
        read.Flag("ContinueWithoutHumans", cfg.continueWithoutHumans);
        read.Flag("DefeatedBecomesObserver", cfg.defeatedBecomesObserver);
        if (!error.empty()) return false;
        if (network && !ReadNetwork(read, cfg)) return false;
        ReadSlots(read, cfg);
    }
    if (!error.empty()) return false;
    if (cfg.readMissionSection) {
        // When the client copied a mission to spawnmap.ini it still names
        // this section after the original map. Only that case needs a scan.
        auto* section = ini.Find_Section(cfg.scenario);
        if (!section) {
            for (auto* item = ini.SectionList.First(); item && item->Is_Valid(); item = item->Next()) {
                if (!_stricmp(item->Section, "Settings")) continue;
                if (item->Find_Entry("LS800BkgdName") || item->Find_Entry("LS640BkgdName") ||
                    item->Find_Entry("LS800BkgdPal") || item->Find_Entry("Briefing") ||
                    item->Find_Entry("UIName") || item->Find_Entry("LSLoadMessage")) {
                    section = item;
                    break;
                }
            }
        }
        if (section) {
            if (strlen(section->Section) >= sizeof cfg.missionSection)
                return reject(L"Mission section name in spawn.ini is too long.");
            strcpy_s(cfg.missionSection, section->Section);
        }
        if (cfg.HasRoster()) cfg.ReadCoopBriefing(ini);
    }
    output = cfg;
    return true;
}

bool ReadConfig(Config& cfg, std::wstring& error)
{
    std::ifstream file("spawn.ini", std::ios::binary | std::ios::ate);
    const auto size = file.tellg();
    if (size <= 0 || size > std::streamoff(MaxSize)) {
        error = L"Cannot open spawn.ini in the game directory, or the file is empty or exceeds 1 MiB.";
        return false;
    }
    std::string data(static_cast<size_t>(size), '\0');
    if (!file.seekg(0).read(data.data(), static_cast<std::streamsize>(data.size()))) {
        error = L"Could not read spawn.ini.";
        return false;
    }
    return ParseConfig(data, cfg, error, clientOptions.skipScoreScreen);
}
}
