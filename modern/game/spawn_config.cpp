// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

#include "spawn.h"
#include <charconv>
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

    void Flag(const char* key, bool& value, const char* section = "Settings") const
    {
        const char* text = Get(key, section);
        if (!text) return;
        if (!_stricmp(text, "true") || !_stricmp(text, "yes") || !_stricmp(text, "on") || !strcmp(text, "1"))
            value = true;
        else if (!_stricmp(text, "false") || !_stricmp(text, "no") || !_stricmp(text, "off") || !strcmp(text, "0"))
            value = false;
        else
            Invalid(section, key);
    }

    template<size_t N>
    void Text(const char* key, wchar_t (&value)[N]) const
    {
        const auto* text = Get(key);
        if (text && !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, value, int(N)))
            Invalid("Settings", key);
    }
};

bool SafePath(std::string_view path, bool save)
{
    if (path.empty() || path.find_first_of(":*?\"<>|\r\n\t") != path.npos) return false;
    // Scenarios may be relative to the game directory. Saved games are
    // names only, since the engine supplies the Saved Games directory.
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
        if (save) return false;
        path.remove_prefix(end + 1);
    }
    const auto dot = path.rfind('.');
    if (dot == path.npos) return false;
    const char* ext = path.data() + dot;
    return save ? !_stricmp(ext, ".sav") :
        !_stricmp(ext, ".ini") || !_stricmp(ext, ".map") || !_stricmp(ext, ".yrm") || !_stricmp(ext, ".mpr");
}

void ReadSlots(const Reader& read, Config& cfg)
{
    static constexpr const char* keys[] = {"HouseAllyOne", "HouseAllyTwo", "HouseAllyThree", "HouseAllyFour",
        "HouseAllyFive", "HouseAllySix", "HouseAllySeven", "HouseAllyEight"};
    // Only slots actually present in this offline request. Extra HouseColors
    // entries can be Neutral and Special, not additional computer players.
    for (int i = 0; i <= cfg.aiPlayers; ++i) {
        char key[16], group[32];
        sprintf_s(key, "Multi%d", i + 1);
        auto& slot = cfg.slots[i];
        if (i) {
            read.Number(key, slot.country, -1, INT_MAX, "HouseCountries");
            read.Number(key, slot.color, -1, INT_MAX, "HouseColors");
            read.Number(key, slot.difficulty, -1, 2, "HouseHandicaps");
            read.Number(key, slot.difficulty, -1, 2, "HandicapDifficulty");
            if (slot.difficulty < 0) slot.difficulty = cfg.aiDifficulty;
        }
        read.Number(key, slot.start, -2, 7, "SpawnLocations");
        if (slot.start < 0) slot.start = -1;
        read.Flag(key, slot.spectator, "IsSpectator");
        if (i && slot.spectator) read.Invalid("IsSpectator", key);
        sprintf_s(group, "%s_Alliances", key);
        if (!read.ini.Is_Present(group)) continue;
        // HouseAllyOne may be absent even when HouseAllyTwo is present.
        for (const char* ally : keys) {
            int index = -1;
            read.Number(ally, index, -1, cfg.aiPlayers, group);
            if (index >= 0 && index != i) slot.allies |= 1u << index;
        }
    }
}
}

bool ParseConfig(std::string_view bytes, Config& output, std::wstring& error)
{
    error.clear();
    auto reject = [&](const wchar_t* message) { error = message; return false; };
    if (bytes.starts_with("\xef\xbb\xbf")) bytes.remove_prefix(3);
    if (bytes.empty() || bytes.size() > MaxSize || bytes.find('\0') != bytes.npos)
        return reject(L"Invalid spawn.ini size or encoding. Expected UTF-8.");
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
    if (read.Get("ReplayFile")) return reject(L"Replay playback is not supported by the offline x64 launcher.");
    if (force || humans != 1 || ini.Is_Present("Tunnel") || read.Get("Host") || read.Get("GameID"))
        return reject(L"Network matches are not supported by the offline x64 launcher.");
    for (int i = 1; i <= 7; ++i) {
        char other[16];
        sprintf_s(other, "Other%d", i);
        if (ini.Is_Present(other)) return reject(L"spawn.ini contains a remote player. Offline games only.");
    }

    Config cfg;
    cfg.mode = load ? Mode::Load : mission ? Mode::Mission : Mode::Skirmish;
    // On load the client may emit a dummy spawnmap.ini. Never start it.
    if (load) {
        const auto* file = read.Get("SaveGameName");
        if (!file || strlen(file) >= sizeof cfg.saveGame || !SafePath(file, true))
            return reject(L"Expected a local .SAV filename in [Settings] SaveGameName.");
        strcpy_s(cfg.saveGame, file);
    } else {
        const auto* file = read.Get("Scenario");
        if (!file || strlen(file) >= sizeof cfg.scenario || !SafePath(file, false))
            return reject(L"Expected a relative map filename in [Settings] Scenario.");
        strcpy_s(cfg.scenario, file);
    }
    read.Text("Name", cfg.name);
    read.Text("UIMapName", cfg.mapName);
    read.Number("GameSpeed", cfg.gameSpeed, 0, 6);
    read.Number("Seed", cfg.seed, INT32_MIN, UINT32_MAX);
    read.Number("Side", cfg.slots[0].country, -1, INT_MAX);
    read.Number("Color", cfg.slots[0].color, -1, INT_MAX);
    read.Number("CampaignID", cfg.campaignID, -1, INT_MAX);
    read.Number("CustomMissionID", cfg.customMissionID, INT_MIN, INT_MAX);
    read.Number("DifficultyModeHuman", cfg.humanDifficulty, 0, 2);
    read.Number("DifficultyModeComputer", cfg.computerDifficulty, 0, 2);
    read.Flag("ReadMissionSection", cfg.readMissionSection);
    read.Flag("BuildOffAlly", cfg.buildOffAlly);
    read.Flag("SpecialHouseIsAlly", cfg.specialHouseIsAlly);
    if (cfg.mode == Mode::Skirmish) {
        read.Number("GameMode", cfg.gameMode, 0, INT_MAX);
        read.Number("AIPlayers", cfg.aiPlayers, 0, 7);
        read.Number("AIDifficulty", cfg.aiDifficulty, 0, 2);
        read.Number("Credits", cfg.credits, 0, INT_MAX);
        read.Number("UnitCount", cfg.unitCount, 0, 255);
        read.Number("TechLevel", cfg.techLevel, 0, INT_MAX);
        read.Flag("IsSpectator", cfg.slots[0].spectator);
        read.Flag("Bases", cfg.bases);
        read.Flag("BridgeDestroy", cfg.bridgeDestroy);
        read.Flag("Crates", cfg.crates);
        read.Flag("ShortGame", cfg.shortGame);
        read.Flag("Superweapons", cfg.superweapons);
        read.Flag("MultiEngineer", cfg.multiEngineer);
        read.Flag("AlliesAllowed", cfg.alliesAllowed);
        read.Flag("HarvesterTruce", cfg.harvesterTruce);
        read.Flag("FogOfWar", cfg.fogOfWar);
        read.Flag("MCVRedeploy", cfg.mcvRedeploy);
        if (!error.empty()) return false;
        ReadSlots(read, cfg);
        if (cfg.slots[0].spectator && !cfg.aiPlayers)
            return reject(L"An offline observer needs at least one computer player.");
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
    return ParseConfig(data, cfg, error);
}
}
