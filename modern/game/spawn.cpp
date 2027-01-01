// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "debug_log.h"
#include "game/spawn_save.h"
#include "simulation_fp.h"
#include "game/spawn_playback.h"
#include "game/client_assets.h"
#include "game/file_names.h"
#include "game/client_options.h"
#include "ccfile.h"
#include "geometry.h"
#include "globals.h"
#include "scenario.h"
#include "../unicode_text.h"
#include "session.h"
#include "goptions.h"
#include <windows.h>

namespace YR::Spawn {
bool StartNetwork(Config& config);
namespace {
bool requested = false;
bool failed = false;
Config request;
ClientAssets assets;
char clientSuffix[3]{};

// Only loose, nonempty archives qualify for the local installation check.
void ResolveMedia(char (&name)[64], const char* root, const char (&suffix)[3], char* pattern = nullptr)
{
    char candidate[64];
    sprintf_s(candidate, "%s%s%s.MIX", root, suffix, pattern ? "03" : "");
    RawFileClass file(candidate);
    if (!file.Open() || file.Size() <= 0) return;
    strcpy_s(name, candidate);
    if (pattern) sprintf_s(pattern, 64, "%s%s*.MIX", root, suffix);
}

void ResolveIni(char (&name)[64], const char (&suffix)[3])
{
    char candidate[64];
    strcpy_s(candidate, name);
    memcpy(candidate + strlen(candidate) - strlen("MD.INI"), suffix, 2);
    if (CCFileClass(candidate).Is_Available()) strcpy_s(name, candidate);
}
}

const ClientAssets& Assets() { return assets; }

bool ParseAssetSuffix(const char* settings, char (&suffix)[3])
{
    if (!settings || strlen(settings) != 9 || _strnicmp(settings, "RA2", 3)
        || _stricmp(settings + 5, ".ini") || !_strnicmp(settings + 3, "MD", 2))
        return false;
    const auto letter = [](char c) { return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : int(c); };
    const int a = letter(settings[3]), b = letter(settings[4]);
    if (a < 'A' || a > 'Z' || b < 'A' || b > 'Z') return false;
    suffix[0] = static_cast<char>(a);
    suffix[1] = static_cast<char>(b);
    suffix[2] = 0;
    return true;
}

static bool ClientSuffix(char (&suffix)[3])
{
    char settings[64]{};
    GetPrivateProfileStringA("Settings", "SettingsFile", "", settings, sizeof settings,
        ".\\Resources\\ClientDefinitions.ini");
    return ParseAssetSuffix(settings, suffix);
}

bool ReadAssetSuffix(char (&suffix)[3])
{
    return !Files::startup.suffix[0] && Enabled() && ClientSuffix(suffix);
}

ClientOptions ClientOptions::Read(bool spawned, int& width, int& height, std::optional<bool> windowOverride)
{
    ClientOptions options;
    char suffix[3] = "MD", path[66];
    const bool custom = !Files::startup.Has(YR_NAME_SETTINGS) && spawned && ClientSuffix(suffix);
    if (custom) sprintf_s(path, ".\\RA2%s.INI", suffix);
    else strcpy_s(path, Files::startup.profile);
    if (custom) {
        // The MD resolution already went through Read_Setup_Options.
        const UINT w = GetPrivateProfileIntA("Video", "ScreenWidth", 0, path);
        const UINT h = GetPrivateProfileIntA("Video", "ScreenHeight", 0, path);
        if (w >= 640 && h >= 480 && w <= 8192 && h <= 8192) {
            width = static_cast<int>(w);
            height = static_cast<int>(h);
        }
    }
    const auto flag = [&](const char* section, const char* key) -> std::optional<bool> {
        char value[512]{};
        const auto n = GetPrivateProfileStringA(section, key, "", value, sizeof value, path);
        if (!n || n >= sizeof value - 1) return {};
        // Windows profile functions retain inline INI comments.
        value[strcspn(value, ";")] = 0;
        const auto length = strcspn(value, " \t");
        if (value[length + strspn(value + length, " \t")]) return {};
        value[length] = 0;
        if (!_stricmp(value, "yes") || !_stricmp(value, "true") ||
            !_stricmp(value, "on") || !strcmp(value, "1")) return true;
        if (!_stricmp(value, "no") || !_stricmp(value, "false") ||
            !_stricmp(value, "off") || !strcmp(value, "0")) return false;
        return {};
    };
    // Default to concurrent x64 games. Preserve an explicit no and fail
    // closed on malformed values, including in the standalone profile.
    char setting[8]{};
    options.skipCreateAppMutex = !GetPrivateProfileStringA("Debug","SkipCreateAppMutex","",
        setting,sizeof setting,path) || flag("Debug","SkipCreateAppMutex").value_or(false);
    options.runInBackground = flag("Options","RunInBackground").value_or(true);
    options.windowed = windowOverride.value_or(flag("Video", "Video.Windowed").value_or(false));
    options.frameless = options.windowed && flag("Video", "NoWindowFrame").value_or(false);
    if (!spawned) return options;
    options.quickExit = flag("Options", "QuickExit").value_or(false);
    options.dumpTypes = flag("Debug", "DumpTypes").value_or(false);
    options.singleProcAffinity = flag("Options", "SingleProcAffinity").value_or(false);
    options.skipScoreScreen = flag("Options", "SkipScoreScreen").value_or(false);
    options.allowChat = flag("Options", "AllowChat").value_or(true);
    options.allowTaunts = flag("Options", "AllowTaunts");
    options.disableEdgeScrolling = flag("Options", "DisableEdgeScrolling").value_or(false);
    const auto debug = flag("Debug", "MPDebug");
    options.mpDebug = debug ? *debug : flag("Options", "MPDEBUG").value_or(false);
    options.showDebug = flag("Debug", "MPDebug.Show").value_or(true);
    options.forceMultiplayer = flag("Debug", "ForceMultiplayer").value_or(false);
    options.writeStatistics = flag("Debug", "WriteStatistics").value_or(false);
    return options;
}

void ResolveClientAssets(const char (&suffix)[3])
{
    assets = {};
    strcpy_s(clientSuffix, suffix);
    ResolveIni(assets.rules, suffix);
    ResolveIni(assets.art, suffix);
    ResolveIni(assets.ai, suffix);
    ResolveIni(assets.battle, suffix);
    ResolveIni(assets.mission, suffix);
    ResolveIni(assets.sound, suffix);
    ResolveIni(assets.eva, suffix);
    ResolveIni(assets.theme, suffix);
    ResolveMedia(assets.maps, "MAPS", suffix, assets.mapsPattern);
    ResolveMedia(assets.movies, "MOV", suffix, assets.moviesPattern);
    ResolveMedia(assets.multi, "MULTI", suffix);
    ResolveMedia(assets.music, "THEME", suffix);
}

const char* ReadName(YR_NameSlot slot)
{
    return Files::startup.Resolve(slot, [](const char* path) { return CCFileClass(path).Is_Available(); });
}

const char* KeyboardSource()
{
    return ReadName(YR_NAME_KEYBOARD);
}

void ResolveStartupAssets(bool media)
{
    const auto& policy = Files::startup;
    if (media && !clientSuffix[0]) assets = {};
    const auto apply = [&](YR_NameSlot slot, char (&name)[64]) {
        // Later mounts may supply a missing candidate. A selected name is
        // already final because these archives are mounted at lower priority.
        if (policy.Has(slot) && (media || _stricmp(name, policy.Get(slot))))
            strcpy_s(name, ReadName(slot));
    };
    apply(YR_NAME_RULES, assets.rules);
    apply(YR_NAME_ART, assets.art);
    apply(YR_NAME_AI, assets.ai);
    apply(YR_NAME_SOUND, assets.sound);
    apply(YR_NAME_EVA, assets.eva);
    apply(YR_NAME_THEME, assets.theme);
    apply(YR_NAME_BATTLE, assets.battle);
    apply(YR_NAME_MISSION, assets.mission);
    apply(YR_NAME_UI, assets.ui);
    if (!media) return;
    const auto local = [&](int slot, char (&name)[64], char* pattern = nullptr) {
        if (!policy.Has(slot)) return;
        char candidate[64];
        if (pattern) Files::Numbered(candidate, policy.Get(slot), 3);
        else strcpy_s(candidate, policy.Get(slot));
        RawFileClass file(candidate);
        const bool use = !policy.fallback || (file.Open() && file.Size() > 0);
        const char* series = use ? policy.Get(slot) : Bootstrap::Specs[slot].original;
        if (!pattern) strcpy_s(name, series);
        else {
            Files::Numbered(name, series, 3);
            char wildcard[64];
            Files::Series(wildcard, series, "*");
            if (!use && slot == YR_NAME_MOVIES) pattern[0] = 0;
            else strcpy_s(pattern, 64, wildcard);
        }
    };
    local(YR_NAME_MAPS, assets.maps, assets.mapsPattern);
    local(YR_NAME_MOVIES, assets.movies, assets.moviesPattern);
    local(YR_NAME_MULTI_MIX, assets.multi);
    local(YR_NAME_THEME_MIX, assets.music);
}

void ResolveTheaterIni(char (&name)[64], const char* root)
{
    // Resolve only the active theater, after its archives have been mounted.
    if (Files::startup.suffix[0]) {
        sprintf_s(name, "%s%s.INI", root, Files::startup.suffix);
        if (!Files::startup.fallback || CCFileClass(name).Is_Available()) return;
    }
    sprintf_s(name, "%sMD.INI", root);
    if (clientSuffix[0]) ResolveIni(name, clientSuffix);
}

void Enable() { requested = true; }
bool Enabled() { return requested; }
bool StatisticsEnabled()
{
    return requested && (request.writeStatistics || request.recordReplay) && !Session.Play &&
        (Session.Type == GAME_SKIRMISH || Session.Type == GAME_IPX);
}
bool Failed() { return failed; }
const Config* Current() { return requested ? &request : nullptr; }

bool Fail(const wchar_t* reason)
{
    if (!failed) {
        failed = true;
        YR::DebugLog::Message(reason);
        MessageBoxW(nullptr, reason, L"Yuri's Revenge x64 - CnCNet", MB_OK | MB_ICONERROR | MB_SETFOREGROUND);
    }
    return false;
}

const char* MissionFile(const char* fallback)
{
    if (requested && request.readMissionSection) return "spawn.ini";
    return requested || Files::startup.Has(YR_NAME_MISSION) ? assets.mission : fallback;
}

const char* MissionSection(const char* scenario)
{
    return requested && request.readMissionSection && request.missionSection[0] ? request.missionSection : scenario;
}

bool Config::CanAdvanceMission(const ScenarioClass& scenario) const
{
    // A client save can be either a skirmish or a campaign. Only the
    // restored session knows which one is running.
    return Session.Type == GAME_NORMAL && (mode == Mode::Mission || mode == Mode::Load) &&
        !customMissionID && !scenario.IsOneTimeOnly && !scenario.IsEndOfGame && !Replay::Playing();
}

void BeginNextMission(const ScenarioClass& scenario)
{
    // spawn.ini can contain a copy of the launch map's briefing only. The
    // next mission uses its own section in the active MISSIONxx.INI.
    request.readMissionSection = false;
    request.missionSection[0] = 0;
    strcpy_s(request.scenario, scenario.ScenarioName);
    request.mode = Mode::Mission;
    request.saveGame[0] = 0;
    request.recordReplay = false;
    request.humanDifficulty = scenario.Difficulty;
    Options.Difficulty = scenario.Difficulty;
    request.computerDifficulty = scenario.CDifficulty;
}

void RestoreClientSettings(int mission, int speed)
{
    request.customMissionID = Session.Type == GAME_NORMAL ? mission : 0;
    if (request.customMissionID) Scen->IsEndOfGame = true;
    if (unsigned(speed) > 6) speed = Session.Options.GameSpeed;
    if (unsigned(speed) > 6) speed = request.gameSpeed;
    Options.GameSpeed = Session.Options.GameSpeed = request.gameSpeed = speed;
}

bool Prepare()
{
    YR::RestoreSimulationFP();
    std::wstring error;
    // A replay restart must not pick up a different launch file or connect
    // to a new lobby if the client has rewritten spawn.ini in the meantime.
    if (!(Replay::Playing() && Replay::navigation.restarting) && !ReadConfig(request, error))
        return Fail(error.c_str());
    if (request.replayFile[0] && !Replay::PreparePlayback(request, error)) return Fail(error.c_str());
    if (!Replay::Playing() && (request.mode == Mode::Load || !request.disableSaveLoad)
        && !CheckSaveDirectory(request, false))
        return Fail(L"Cannot access [Settings] SavedGameDir. Use a local folder without links or junctions.");
    if (request.mode != Mode::Mission && !Replay::Playing()) {
        request.writeStatistics |= clientOptions.writeStatistics;
        request.forceMultiplayer |= !request.LiveNetwork() && clientOptions.forceMultiplayer;
    }
    Session.LoadGame = false;
    Session.Type = request.mode == Mode::Skirmish ? GAME_SKIRMISH : GAME_NORMAL;
    if (request.mode == Mode::Load) {
        if (!LoadSaved(request)) return false;
        // The save, not the launcher's dummy map or current name, owns this seat.
        if (Session.Type != GAME_SKIRMISH) request.forceMultiplayer = false;
        return !request.LocalMultiplayer() || (RestoreLocalPlayer(request) && StartLocalMultiplayer(request));
    }
    // A resumed match uses the stored map. Rebuild the local-first transport
    // nodes from the new endpoints without starting the client's dummy map.
    if (request.LiveNetwork() && request.saveGame[0])
        return PrepareSkirmish(request) && StartNetwork(request);
    if (strlen(request.scenario) < 5 || !CCFileClass(request.scenario).Is_Available()) {
        wchar_t message[384]{};
        swprintf_s(message, L"Cannot find the spawn.ini scenario '%ls' in the game directory or loaded MIX files.",
            Unicode::Wide(request.scenario).c_str());
        return Fail(message);
    }
    Scen->Set_Scenario_Name(request.scenario);
    Options.GameSpeed = Session.Options.GameSpeed = request.gameSpeed;
    if (request.HasRoster()) {
        if (!PrepareSkirmish(request)) return false;
        if (request.LocalMultiplayer()) return StartLocalMultiplayer(request);
        return !request.LiveNetwork() || StartNetwork(request);
    }

    BuildLevel = request.techLevel;
    Session.Options.Goodies = true;
    Session.Options.BuildOffAlly = request.buildOffAlly;
    Options.Difficulty = request.humanDifficulty;
    return true;
}
}
