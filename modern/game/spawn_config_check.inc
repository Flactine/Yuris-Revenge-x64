// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

#include "game/spawn.h"
#include "game/player_name.h"
#include "game/client_assets.h"
#include "game/expansion_series.h"
#include "game/client_icons.h"
#include "mixfile.h"
#include "bitfont.h"
#include "crc.h"
#include "cd.h"
#include <filesystem>
#include <memory>
#include "game/client_options.h"
#include "mapgen.h"
#include "queue.h"
#include "warhead.h"
#include "_weapon.h"
#include "_warhead.h"
#include <fstream>
#include <sstream>
#include <string_view>

// Called only in the isolated client options directory.
static void SpawnDumpChecks()
{
    constexpr char path[] = "DumpRulesTypes.ini";
    const auto read = [&] {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), {});
    };
    const int first = UnitTypes.Count() + 1;
    const int country = HouseTypes.Count() + 1;
    const int weapon = Weapons.Count() + 1;
    const int warhead = Warheads.Count() + 1;
    HouseTypeClass side("DUMPCT");
    UnitTypeClass vehicle("DUMPZ"), second("DUMPA");
    WeaponTypeClass gun("DUMPWP");
    WarheadTypeClass shell("DUMPWH");
    vehicle.GivenName = "Test 100% Tank\r\n[FakeSection]";
    Check(YR::Spawn::DumpRulesTypes(), "write spawner rule registries");
    const auto output = read();
    std::string headers;
    std::istringstream lines(output);
    for (std::string line; std::getline(lines, line); ) {
        if (line.starts_with("[")) headers += line;
    }
    Check(headers == "[Countries][InfantryTypes][VehicleTypes][AircraftTypes][BuildingTypes]"
        "[TerrainTypes][SmudgeTypes][OverlayTypes][Animations][VoxelAnims][Particles]"
        "[ParticleSystems][WeaponTypes][SuperWeaponTypes][Warheads][Projectiles]",
        "spawner dump preserves all 16 section names and order");
    const auto has = [&](const std::string& text) { return output.find(text) != std::string::npos; };
    Check(has("\n" + std::to_string(first) + "=DUMPZ ;Test 100% Tank\n" +
        std::to_string(first + 1) + "=DUMPA\n") &&
        has("\n" + std::to_string(country) + "=DUMPCT\n") &&
        has("\n" + std::to_string(weapon) + "=DUMPWP\n") &&
        has("\n" + std::to_string(warhead) + "=DUMPWH\n"),
        "spawner dump uses one-based registry order and optional single-line names");
    vehicle.GivenName = "Changed name";
    HANDLE lock = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    Check(lock != INVALID_HANDLE_VALUE && !YR::Spawn::DumpRulesTypes() && read() == output,
        "locked spawner dump retains the previous complete file");
    if (lock != INVALID_HANDLE_VALUE) CloseHandle(lock);
    Check(YR::Spawn::DumpRulesTypes() && read().find("=DUMPZ ;Changed name\n") != std::string::npos,
        "spawner dump replaces stale output after a failed attempt");
    DeleteFileA(path);
}

// Run in the private directory with a competing RA2MO.INI client profile.
static void StartupNameChecks()
{
    using namespace YR::Spawn;
    auto& policy = YR::Files::startup;
    const auto install = [&](const char* path, const std::string& bytes) {
        std::ofstream stream(path, std::ios::binary);
        stream.write(bytes.data(), bytes.size());
        Check(bool(stream), "prepare startup resource");
    };
    const auto archive = [&](const char* path, int value) {
        const std::string data = "[Test]\nValue=" + std::to_string(value) + "\n";
        CRCEngine digest;
        const int size = int(data.size());
        constexpr char key[] = "MY RULES.INI";
        const MixFileClass::SubBlock item{digest(key, sizeof(key)-1), 0, size};
        std::string bytes("\x01\0",2);
        bytes.append(reinterpret_cast<const char*>(&size),sizeof(size));
        bytes.append(reinterpret_cast<const char*>(&item),sizeof(item));
        install(path, bytes + data);
    };
    archive("Patch2026-02.mix", 2);
    archive("Patch2026-91.mix", 91);
    archive("Patch2026-xx.mix", 42);
    archive("Expandmd99.mix", 99);
    archive("Expandwod80.mix", 80);
    install("ARTwod.INI","[Art]\n");
    install("TEMPERATwod.INI","[Tiles]\n");
    install("MULTIwod.MIX","fixture");
    install("MAPSwod03.MIX","fixture");
    install("UIwod.INI","[UI]\n");
    install("Controls.ini","[Hotkey]\n");
    install("MPModeswod.ini","[Battle]\n");
    install("CoopCustom.ini","[Campaign]\n");
    install("Player.ini","[Options]\nRunInBackground=no\nQuickExit=no\n");
    const auto probe = [](const char* name){return RawFileClass(name).Is_Available();};
    YR_BootstrapNamesV1 n{};
    n.struct_size = sizeof(n);
    n.flags = YR_NAMES_FALLBACK_MD;
    strcpy_s(n.suffix, "wod");
    strcpy_s(n.files[YR_NAME_RULES], "My Rules.ini");
    strcpy_s(n.files[YR_NAME_EXPAND], "Patch2026-%02d.mix");
    strcpy_s(n.files[YR_NAME_KEYBOARD], "Controls.ini");
    strcpy_s(n.files[YR_NAME_SETTINGS], "Player.ini");
    strcpy_s(n.files[YR_NAME_COOP_CAMP], "CoopCustom.ini");
    Check(policy.Configure(n), "accept explicit overrides and three-letter suffix");
    {
        std::vector<std::unique_ptr<MixFileClass>> mounted;
        std::string order;
        ResolveStartupAssets(true);
        Check(!strcmp(Assets().rules,"RULESMD.INI"), "missing candidate retains MD before mounting");
        YR::Files::MountExpansions(policy, "EXPANDMO%02d.MIX", [&](const char* file) {
            mounted.emplace_back(std::make_unique<MixFileClass>(file,nullptr));
            order += std::string(file) + ";";
        }, probe, [&] { Check(mounted.size() == 2, "client sees custom patches before MD"); });
        Check(!_stricmp(order.c_str(), "Patch2026-91.mix;Patch2026-02.mix;Expandmd99.mix;"),
            "sparse numeric overrides precede MD, ignore non-digits and client pattern");
        ResolveStartupAssets(false);
        CCINIClass ini;
        CCFileClass rules(Assets().rules);
        Check(!_stricmp(Assets().rules, "My Rules.ini") && ini.Load(rules,false,false) &&
            ini.Get_Int("Test","Value",0) == 91, "real MIX lookup selects the highest custom numbered patch");
        Check(!_stricmp(Assets().art,"ARTWOD.INI") && !_stricmp(Assets().ui,"UIWOD.INI") &&
            !_stricmp(Assets().multi,"MULTIWOD.MIX") && !_stricmp(Assets().mapsPattern,"MAPSWOD*.MIX") &&
            !_stricmp(KeyboardSource(),"Controls.ini") && !_stricmp(Assets().ai, "AIMD.INI") &&
            !_stricmp(ReadName(YR_NAME_STRING_TABLE),"RA2MD.CSF"), "per-file fallback and custom media");
        char theater[64];
        ResolveTheaterIni(theater,"TEMPERAT");
        Check(!_stricmp(theater,"TEMPERATWOD.INI"), "custom active theater control file");
        char swapped[64];
        YR::Files::DiscName(swapped, Assets().maps, 1);
        Check(!_stricmp(swapped,"MAPSWOD01.MIX") && !_stricmp(ReadName(YR_NAME_MP_MODES),"MPModeswod.ini")
            && !_stricmp(ReadName(YR_NAME_COOP_CAMP),"CoopCustom.ini")
            && !_stricmp(ReadName(YR_NAME_RMG),"RMGMD.INI"), "disc number, multiplayer and campaign overrides");
        int width=800, height=600;
        const auto direct = ClientOptions::Read(false,width,height);
        const auto spawned = ClientOptions::Read(true,width,height);
        Check(!direct.runInBackground && !spawned.runInBackground && !spawned.quickExit && width == 800 &&
            !strcmp(YR::Files::Settings(),"Player.ini") && !strcmp(policy.profile,".\\Player.ini"),
            "the same explicit profile wins over client settings for standalone and spawned options");
    }
    n.flags = 0;
    n.files[YR_NAME_EXPAND][0] = 0;
    Check(policy.Configure(n), "strict rename policy");
    std::string strict;
    YR::Files::MountExpansions(policy,nullptr,[&](const char* path){ strict += path; },probe,
        [] { Check(false,"no implicit client suffix during ordinary startup"); });
    ResolveStartupAssets(true);
    Check(!_stricmp(strict.c_str(),"EXPANDWOD80.MIX") && !_stricmp(Assets().ai,"AIWOD.INI") &&
        !_stricmp(ReadName(YR_NAME_STRING_TABLE),"RA2WOD.CSF") &&
        !_stricmp(MissionFile("MISSIONMD.INI"),"MISSIONWOD.INI") &&
        !_stricmp(ReadName(YR_NAME_GAME_MIX),"RA2MD.MIX") &&
        !_stricmp(ReadName(YR_NAME_MAP_SEL),"MapSelwod.ini") && !_stricmp(ReadName(YR_NAME_MOVIE),"Moviewod.ini")
        && !policy.AllowDefault(YR_NAME_MAPS), "strict mode retains base installation names");
    strcpy_s(n.suffix, "LongModId_123456");
    Check(policy.Configure(n) && !_stricmp(policy.Get(YR_NAME_STRING_TABLE),"RA2LongModId_123456.CSF"),
        "sixteen-character markers are not truncated");
    strcpy_s(n.files[YR_NAME_SETTINGS], "My Rules.ini");
    Check(!policy.Configure(n) && !strcmp(YR::Files::Settings(),"RA2MD.INI"),
        "a writable profile cannot alias the selected rules");
    policy = {};
    ResolveStartupAssets(true);
    for (auto name : {"Patch2026-02.mix","Patch2026-91.mix","Patch2026-xx.mix","Expandmd99.mix",
                      "Expandwod80.mix","ARTwod.INI","TEMPERATwod.INI","MULTIwod.MIX","MAPSwod03.MIX",
                      "UIwod.INI","Controls.ini","Player.ini","MPModeswod.ini","CoopCustom.ini"})
        Check(DeleteFileA(name) != 0, "clean startup fixture");
}

// The caller has created a private working directory and Resources subdirectory.
static void SpawnAssetChecks()
{
    using namespace YR::Spawn;
    const auto disk = CD::Get_Required_Disk();
    CD::Set_Required_Disk(DISK_LOCAL);
    StartupNameChecks();
    const auto write = [](const char* name, const std::string& data) {
        std::ofstream out(name, std::ios::binary);
        out.write(data.data(), data.size());
        out.close();
        return out.good();
    };
    const auto font = [](char width) {
        const int header[] = {0x546E6F66, 8, 1, 8, 10, 2, 9};
        std::string bytes(reinterpret_cast<const char*>(header), sizeof(header));
        constexpr auto pixels = sizeof(header) + 0x20000;
        bytes.resize(pixels + 18);
        bytes[sizeof(header) + 2 * ' '] = 1;
        bytes[sizeof(header) + 2 * 'X'] = 2;
        bytes[pixels] = 4;
        bytes[pixels + 9] = width;
        return bytes;
    };
    const auto width = [](bool spawned) {
        std::unique_ptr<BitFont> face(OpenBitmapFont(spawned));
        auto* glyph = face->GetCharacterBitmap(L'X');
        return glyph ? int(*glyph) : -1;
    };
    using Archive = std::unique_ptr<MixFileClass>;
    Check(write("GAME.FNT", font(5)) && !Archive(OpenClientMix(true)) && width(true) == 5,
        "missing client archive and font retain the game font");

    const auto payload = font(7);
    CRCEngine crc;
    const int length = int(payload.size());
    constexpr char name[] = "CNCNET.FNT";
    const MixFileClass::SubBlock entry{crc(name, sizeof(name) - 1), 0, length};
    std::string mix("\x01\0", 2);
    mix.append(reinterpret_cast<const char*>(&length), sizeof(length));
    mix.append(reinterpret_cast<const char*>(&entry), sizeof(entry));
    Check(write("CNCNET.MIX", mix) && !Archive(OpenClientMix(true)),
        "truncated client archive cannot shadow game files");
    Check(write("CNCNET.MIX", mix + payload) && !Archive(OpenClientMix(false)),
        "standalone launch ignores the client archive");
    {
        Archive client(OpenClientMix(true));
        Check(client && width(true) == 7 && width(false) == 5, "client font loads directly from CNCNET.MIX");
        Check(write("EXPANDMD99.MIX", mix + font(6)), "prepare competing expansion");
        MixFileClass patch("EXPANDMD99.MIX", nullptr);
        Check(width(true) == 7, "client archive precedes later expansions");
        Check(write(name, font(8)) && width(true) == 8 && width(false) == 5,
            "loose client font overrides archive only in spawn mode");
        const int ranged[] = {0x744E6F46, 8, 1, 8, 10, 2, 9, 36, 60,
            0, ' ', ' ', 1, 'X', 'X'};
        std::string ranges(reinterpret_cast<const char*>(ranged), sizeof(ranged));
        ranges += payload.substr(payload.size() - 18);
        Check(write(name, ranges) && width(true) == 7, "range-based client font loads both required glyphs");
        ranges[43] = char(0xff); // negative first character
        Check(write(name, ranges) && width(true) == 5, "invalid client font range falls back to GAME.FNT");
        auto corrupt = font(4);
        corrupt[28 + 2 * 'X'] = 0;
        Check(write(name, corrupt) && width(true) == 5, "client font without a fallback glyph uses GAME.FNT");
        corrupt[28 + 2 * 'X'] = 3;
        Check(write(name, corrupt) && width(true) == 5, "invalid client font index falls back to GAME.FNT");
        Check(write(name, payload.substr(0, payload.size() - 1)) && width(true) == 5,
            "truncated client font falls back to GAME.FNT");
        DeleteFileA(name);
    }
    Check(width(true) == 5, "unmounting client archive restores base lookup");
    {
        // Same single-entry index, this time behind a YR flags header.
        const std::string flagged = std::string(4, '\0') + mix + payload;
        {
            Check(write("CNCNET.MIX", flagged), "prepare YR flags header");
            Archive client(OpenClientMix(true));
            Check(client && width(true) == 7, "client archive accepts the YR flags header");
        }
        {
            auto understated = flagged;
            understated[8] = 0; // high byte of the 131118-byte payload length
            Check(write("CNCNET.MIX", understated), "prepare understated MIX length");
            Archive client(OpenClientMix(true));
            Check(client && width(true) == 7, "client archive accepts in-file entries beyond declared length");
        }
        auto badIndex = flagged;
        badIndex[14] = 1; // offset 1 plus full file size is beyond the data section
        Check(write("CNCNET.MIX", badIndex), "prepare invalid client archive offset");
        Archive client(OpenClientMix(true));
        MixFileClass patch("EXPANDMD99.MIX", nullptr);
        Check(client && width(true) == 6, "invalid client archive offset falls through to expansion");
    }
    DeleteFileA("EXPANDMD99.MIX");
    DeleteFileA("CNCNET.MIX");
    DeleteFileA("GAME.FNT");
    CD::Set_Required_Disk(disk);

    HWND window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, 32, 32, nullptr, nullptr,
        GetModuleHandleW(nullptr), nullptr);
    if (!window) {
        Check(false, "create hidden client icon window");
        return;
    }
    const auto icon = [&](WPARAM slot) { return SendMessageW(window, WM_GETICON, slot, 0); };
    const auto originalBig = icon(ICON_BIG), originalSmall = icon(ICON_SMALL);
    ClientIcons icons;
    icons.Apply(window, true);
    Check(icon(ICON_BIG) == originalBig && icon(ICON_SMALL) == originalSmall,
        "missing client icon preserves defaults");
    const auto source = std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() / "yuri.ico";
    constexpr wchar_t path[] = L"Resources\\clienticon.ico";
    Check(CopyFileW(source.c_str(), path, TRUE) != FALSE, "prepare client icon from project resource");
    icons.Apply(window, false);
    Check(icon(ICON_BIG) == originalBig && icon(ICON_SMALL) == originalSmall,
        "standalone launch ignores client icon");
    icons.Apply(window, true);
    Check(icon(ICON_BIG) && icon(ICON_SMALL) && icon(ICON_BIG) != originalBig && icon(ICON_SMALL) != originalSmall,
        "client icon installed for both window sizes");
    icons.Reset(window);
    icons.Reset(window);
    Check(icon(ICON_BIG) == originalBig && icon(ICON_SMALL) == originalSmall,
        "client icon teardown restores borrowed handles");
    std::wstring custom;
    char* args[8]{};
    std::string storage[8];
    Check(WindowArguments(L"game -IcOn \"Resources\\Test \u4e2d.ico\" -spawn",args,storage,custom)==2 &&
        custom==L"Resources\\Test \u4e2d.ico" && !strcmp(args[1],"-spawn"), "quoted Unicode icon preserves spawn switch");
    Check(CopyFileW(source.c_str(),custom.c_str(),TRUE)!=FALSE,"prepare custom icon");
    icons.Apply(window,false,custom.c_str());
    Check(icon(ICON_BIG)!=originalBig && icon(ICON_SMALL)!=originalSmall,"standalone custom icons");
    icons.Reset(window);
    DeleteFileW(custom.c_str());
    icons.Apply(window,true,custom.c_str());
    Check(icon(ICON_BIG)!=originalBig && icon(ICON_SMALL)!=originalSmall,"missing custom icon falls back to client");
    icons.Reset(window);
    Check(WindowArguments(L"game -Icon -spawn",args,storage,custom)==2 && custom.empty() &&
        !strcmp(args[1],"-spawn"),"missing icon argument does not eat next option");
    DestroyWindow(window);
    DeleteFileW(path);
}

// Run only inside the isolated client directory, without a score screen,
// a renderer or any installed campaign files.
static void SpawnCampaignChecks()
{
    using namespace YR::Spawn;
    const auto originalType = Session.Type;
    const bool saved = ScenarioClass::WasGameSaved;
    const auto disk = CD::Get_Required_Disk();
    CD::Set_Required_Disk(DISK_LOCAL);
    Session.Type = GAME_NORMAL;
    SideClass side("CHECKSIDE");
    HouseTypeClass player("CHECKPLAYER");
    player.Side = static_cast<SideType>(Sides.ID(&side));
    ScenarioClass mission;
    mission.PlayerHouse = player.House;
    Config cfg;
    std::wstring error;
    Check(ParseConfig("[Settings]\nScenario=FIRST.MAP\nIsSinglePlayer=yes\n", cfg, error) &&
        cfg.CanAdvanceMission(mission), "client campaign may progress after victory");
    cfg.mode = Mode::Load;
    Check(cfg.CanAdvanceMission(mission), "restored campaign may progress");
    Session.Type = GAME_SKIRMISH;
    Check(!cfg.CanAdvanceMission(mission), "restored skirmish cannot advance a campaign");
    Session.Type = GAME_NORMAL;
    cfg.customMissionID = 1;
    Check(!cfg.CanAdvanceMission(mission), "standalone client mission ends at score screen");
    cfg.customMissionID = 0;
    mission.IsOneTimeOnly = true;
    Check(!cfg.CanAdvanceMission(mission), "one-time mission ends at score screen");
    mission.IsOneTimeOnly = false;
    mission.IsEndOfGame = true;
    Check(!cfg.CanAdvanceMission(mission), "final mission ignores outgoing campaign links");
    mission.IsEndOfGame = false;
    std::ofstream("MAPSELMD.INI") <<
        "[CHECKSIDE]\n1=Intro\n2=Begin\n3=Finish\n4=Bad\n5=Loop\n"
        "[Intro]\nScenario=INTRO.MAP\n2=Begin\n"
        "[Begin]\nScenario=FIRST.MAP\n3=Finish\n"
        "[Finish]\nScenario=SECOND.MAP\n"
        "[Bad]\nScenario=BAD.MAP\n5=NotRegistered\n"
        "[Loop]\nScenario=LOOP.MAP\n5=Loop\n";
    mission.Set_Scenario_Name("first.map");
    strcpy_s(mission.NextScenarioName, "OBSOLETE.MAP");
    mission.Stage = 0;
    ScenarioClass::WasGameSaved = true;
    Check(!SelectNextMission(mission, 0) && !strcmp(mission.ScenarioName, "first.map") &&
        mission.Stage == 0 && ScenarioClass::WasGameSaved, "missing destination leaves the mission intact");
    std::ofstream("SECOND.MAP") << "[Basic]\nName=Next\n";
    Check(SelectNextMission(mission, 0) && !strcmp(mission.ScenarioName, "SECOND.MAP") &&
        mission.Stage == 2 && !ScenarioClass::WasGameSaved, "resolve by current map without MapVQ or a valid starting stage");
    for (const char* map : {"SECOND.MAP", "BAD.MAP", "LOOP.MAP", "UNKNOWN.MAP"}) {
        mission.Set_Scenario_Name(map);
        Check(!SelectNextMission(mission, 0) && !strcmp(mission.ScenarioName, map),
            "terminal, dangling, cyclic or unregistered map does not restart");
    }
    mission.IsNoMapSel = true;
    mission.Set_Scenario_Name("CUSTOM.MAP");
    mission.NextScenarioName[0] = 0;
    Check(!SelectNextMission(mission, 0), "empty direct route ends the campaign");
    strcpy_s(mission.NextScenarioName, "SECOND.MAP");
    Check(SelectNextMission(mission, 1) && !strcmp(mission.ScenarioName, "SECOND.MAP") &&
        !mission.Stage, "direct route works outside the mission table");
    mission.Set_Scenario_Name("CUSTOM.MAP");
    strcpy_s(mission.NextScenarioName, "OBSOLETE.MAP");
    strcpy_s(mission.AltNextScenarioName, "SECOND.MAP");
    mission.GlobalFlags[1].Value = 1;
    Check(SelectNextMission(mission, 2) && !strcmp(mission.ScenarioName, "SECOND.MAP"),
        "alternate campaign flag selects the direct branch");
    mission.Reset();
    Check(!mission.NextScenarioName[0] && !mission.AltNextScenarioName[0],
        "missing route keys cannot inherit the preceding mission");
    DeleteFileA("SECOND.MAP");
    DeleteFileA("MAPSELMD.INI");
    ScenarioClass::WasGameSaved = saved;
    Session.Type = originalType;
    CD::Set_Required_Disk(disk);
}

static void SpawnPreferenceChecks()
{
    using namespace YR::Spawn;
    wchar_t cwd[32768];
    const auto size = GetCurrentDirectoryW(_countof(cwd), cwd);
    const auto dir = L"yr-client-options-" + std::to_wstring(GetCurrentProcessId());
    if (!size || size >= _countof(cwd) || !CreateDirectoryW(dir.c_str(), nullptr) ||
        !SetCurrentDirectoryW(dir.c_str())) {
        Check(false, "prepare isolated client preferences");
        return;
    }
    SpawnCampaignChecks();
    int w = 800, h = 600;
    const auto md = ".\\RA2MD.INI";
    const auto mo = ".\\RA2MO.INI";
    const auto defs = ".\\Resources\\ClientDefinitions.ini";
    Check(WritePrivateProfileStringA("Options", "MPDEBUG", "1", md) &&
        WritePrivateProfileStringA("Options", "AllowChat", "off", md) &&
        WritePrivateProfileStringA("Options", "AllowTaunts", "maybe", md) &&
        WritePrivateProfileStringA("Video", "NoWindowFrame", "yes", md),
        "prepare MD preferences");
    auto prefs = ClientOptions::Read(true, w, h);
    Check(prefs.runInBackground && !prefs.quickExit && !prefs.dumpTypes && prefs.skipCreateAppMutex && !prefs.singleProcAffinity && !prefs.skipScoreScreen,
        "missing client preferences allow multiple instances and retain CPU mask and results");
    bool muted[8] = {true, true, true, true, true, true, true, true};
    bool taunts = true;
    prefs.ApplyCommunication(muted, taunts);
    Check(!muted[0] && !muted[7] && taunts && !prefs.allowTaunts && prefs.mpDebug &&
        prefs.showDebug && !prefs.windowed && !prefs.frameless && !prefs.disableEdgeScrolling,
        "MD initializes chat masks and preserves unspecified taunts and window style");
    const auto forcedWindow = ClientOptions::Read(true, w, h, true);
    Check(forcedWindow.windowed && forcedWindow.frameless && !ClientOptions::Read(false, w, h).windowed,
        "-WIN respects the local border option, unconfigured launch defaults to fullscreen");
    Check(CreateDirectoryW(L"Resources", nullptr) &&
        WritePrivateProfileStringA("Settings", "SettingsFile", "ra2mo.ini", defs) &&
        WritePrivateProfileStringA("Options", "QuickExit", "yes", mo) &&
        WritePrivateProfileStringA("Debug", "DumpTypes", "yes ; export", mo) &&
        WritePrivateProfileStringA("Debug", "SkipCreateAppMutex", "yes", mo) &&
        WritePrivateProfileStringA("Options", "SingleProcAffinity", "On", mo) &&
        WritePrivateProfileStringA("Options", "SkipScoreScreen", "1", mo) &&
        WritePrivateProfileStringA("Options", "AllowTaunts", "False", mo) &&
        WritePrivateProfileStringA("Options", "DisableEdgeScrolling", "On ; local", mo) &&
        WritePrivateProfileStringA("Options", "MPDEBUG", "true", mo) &&
        WritePrivateProfileStringA("Debug", "MPDebug", "no", mo) &&
        WritePrivateProfileStringA("Debug", "MPDebug.Show", "0", mo) &&
        WritePrivateProfileStringA("Debug", "ForceMultiplayer", "yes", mo) &&
        WritePrivateProfileStringA("Debug", "WriteStatistics", "1", mo) &&
        WritePrivateProfileStringA("Video", "ScreenWidth", "1920", mo) &&
        WritePrivateProfileStringA("Video", "ScreenHeight", "1080", mo) &&
        WritePrivateProfileStringA("Video", "Video.Windowed", "yes", mo) &&
        WritePrivateProfileStringA("Video", "NoWindowFrame", "yes", mo),
        "prepare custom client preferences");
    SpawnAssetChecks();
    prefs = ClientOptions::Read(false, w, h);
    Check(prefs.runInBackground && !prefs.quickExit && !prefs.dumpTypes && !prefs.frameless && !prefs.disableEdgeScrolling && !prefs.allowTaunts &&
        prefs.skipCreateAppMutex && !prefs.singleProcAffinity && !prefs.skipScoreScreen &&
        !prefs.forceMultiplayer && !prefs.writeStatistics && w == 800 && h == 600,
        "standalone launch ignores the client profile");
    Check(WritePrivateProfileStringA("Debug","SkipCreateAppMutex","no",md) &&
        !ClientOptions::Read(false,w,h).skipCreateAppMutex &&
        WritePrivateProfileStringA("Options","RunInBackground","no",md) &&
        !ClientOptions::Read(false,w,h).runInBackground &&
        WritePrivateProfileStringA("Options","RunInBackground",nullptr,md) &&
        WritePrivateProfileStringA("Debug","SkipCreateAppMutex",nullptr,md),
        "standalone launch can opt back into single instance and pause on focus loss");
    prefs = ClientOptions::Read(true, w, h);
    muted[0] = true;
    prefs.ApplyCommunication(muted, taunts);
    Check(muted[0] && !taunts && prefs.allowChat && prefs.disableEdgeScrolling &&
        prefs.forceMultiplayer && prefs.writeStatistics && !prefs.mpDebug &&
        prefs.windowed && prefs.frameless && w == 1920 && h == 1080, "custom client uses its own flags and Debug takes precedence");
    const auto forcedFull = ClientOptions::Read(true, w, h, false);
    Check(!forcedFull.windowed && !forcedFull.frameless,
        "-FULLSCREEN overrides the customized window setting");
    Check(WritePrivateProfileStringA("Video", "NoWindowFrame", "no", mo), "set framed window");
    const auto framed = ClientOptions::Read(true, w, h);
    Check(framed.windowed && !framed.frameless, "framed window remains independently selectable");
    Check(prefs.quickExit, "spawner enables QuickExit from the selected client profile");
    Check(prefs.dumpTypes, "spawner enables rule dump from client debug preferences");
    SpawnDumpChecks();
    Check(prefs.skipCreateAppMutex && prefs.singleProcAffinity && prefs.skipScoreScreen,
        "custom client uses local instance, CPU and results preferences");
    {
        Config config;
        std::wstring error;
        const auto saved = clientOptions;
        clientOptions = prefs;
        const auto spawn = ".\\spawn.ini";
        Check(WritePrivateProfileStringA("Settings", "Scenario", "spawnmap.ini", spawn) &&
            ReadConfig(config, error) && config.skipScoreScreen,
            "omitted room setting inherits client score screen preference");
        Check(WritePrivateProfileStringA("Settings", "SkipScoreScreen", "no", spawn) &&
            ReadConfig(config, error) && !config.skipScoreScreen,
            "explicit room setting can restore score screen");
        Check(WritePrivateProfileStringA("Settings", "SkipScoreScreen", "bad", spawn) &&
            !ReadConfig(config, error), "malformed room override still rejected");
        Check(WritePrivateProfileStringA("Settings", "SkipScoreScreen", nullptr, spawn) &&
            WritePrivateProfileStringA("Settings", "IsSinglePlayer", "yes", spawn) &&
            ReadConfig(config, error) && !config.skipScoreScreen,
            "mission ignores local multiplayer score screen preference");
        clientOptions = saved;
        DeleteFileA(spawn);
    }
    Check(WritePrivateProfileStringA("Debug", "MPDebug", "yes", mo) &&
        WritePrivateProfileStringA("Debug", "SkipCreateAppMutex", "yesplease", mo) &&
        WritePrivateProfileStringA("Options", "QuickExit", "yesplease", mo) &&
        WritePrivateProfileStringA("Options", "SingleProcAffinity", "invalid", mo) &&
        WritePrivateProfileStringA("Video", "Video.Windowed", "0", mo) &&
        WritePrivateProfileStringA("Options", "DisableEdgeScrolling", "on ward", mo),
        "update client preferences");
    prefs = ClientOptions::Read(true, w, h);
    Check(!prefs.quickExit && !prefs.skipCreateAppMutex && !prefs.singleProcAffinity, "invalid process preferences fail closed");
    bool debug = false, show = true;
    unsigned char sync = 0;
    prefs.ApplyDebug(false, debug, show, sync);
    Check(debug && !show && sync && !prefs.frameless && !prefs.disableEdgeScrolling,
        "hidden multiplayer diagnostics and invalid edge flag fallback");
    prefs.ApplyDebug(true, debug, show, sync);
    Check(!debug && !show && !sync, "quick match disables client diagnostics");
    DeleteFileA(defs);
    DeleteFileA(md);
    DeleteFileA(mo);
    RemoveDirectoryW(L"Resources");
    Check(SetCurrentDirectoryW(cwd) && RemoveDirectoryW(dir.c_str()), "clean isolated client preferences");
}

static void SpawnQuickExitChecks()
{
    using YR::Spawn::QuickExit;
    const auto mode = Session.Type;
    const auto observer = Session.MultiplayerObserver;
    const auto replay = Session.Play;
    const auto init = ScenarioInit;
    const bool active = GameActive, aborting = PlayerAborts;
    auto* saved = PlayerPtr;
    HouseTypeClass side("QUITCHECK");
    HouseClass player(&side);
    Session.Type = GAME_IPX;
    Session.MultiplayerObserver = 0;
    Session.Play = false;
    PlayerPtr = nullptr;
    GameActive = true;
    PlayerAborts = false;
    ScenarioInit = 1;
    QuickExit request;
    request.Advance();
    Check(!PlayerAborts && !OutList.Count, "quick exit waits for scenario setup");
    ScenarioInit = 0;
    QuickExit{}.Advance();
    Check(PlayerAborts && !OutList.Count, "quick exit without a local house avoids invalid network events");
    PlayerAborts = false;
    PlayerPtr = &player;
    // Reproduce a nearly full outgoing queue without submitting filler to the network.
    for (int i = 0; i < MAX_EVENTS - 1; ++i)
        OutList.Add(EventClass(player.HeapID, (unsigned char)EventClass::ALL_CHEER));
    request.Advance();
    Check(!request.queued && !PlayerAborts && OutList.Count == MAX_EVENTS - 1,
        "quick exit defers both events when only one slot remains");
    OutList.Init();
    request.Advance();
    request.Advance();
    Check(request.queued && !PlayerAborts && !player.IsToDie && OutList.Count == 2 &&
        OutList[0].ID == player.HeapID && OutList[0].Type == EventClass::DESTRUCT &&
        OutList[1].ID == player.HeapID && OutList[1].Type == EventClass::EXIT,
        "network quick exit queues exactly one surrender and exit without local mutation");
    if (OutList.Count == 2) {
        OutList[0].Execute();
        Check(player.IsToDie && !PlayerAborts, "surrender alone leaves the network loop running");
        OutList[1].Execute();
        player.IsToDie = false;
    }
    Check(PlayerAborts, "network quick exit waits for the engine EXIT event");
    PlayerAborts = false;
    OutList.Init();
    Session.MultiplayerObserver = 1;
    QuickExit{}.Advance();
    Check(OutList.Count == 1 && OutList.First().Type == EventClass::EXIT,
        "spectator quick exit sends no surrender");
    OutList.Init();
    Session.MultiplayerObserver = 0;
    player.IsDefeated = true;
    QuickExit{}.Advance();
    Check(OutList.Count == 1 && OutList.First().Type == EventClass::EXIT,
        "defeated player quick exit sends no surrender");
    OutList.Init();
    player.IsDefeated = false;
    Session.Play = true;
    QuickExit{}.Advance();
    Check(PlayerAborts && !OutList.Count, "recording quick exit sends no events");
    Session.Play = false;
    PlayerAborts = false;
    Session.Type = GAME_SKIRMISH;
    QuickExit{}.Advance();
    Check(PlayerAborts && !OutList.Count, "skirmish quick exit uses local abort");
    PlayerAborts = false;
    Session.Type = GAME_NORMAL;
    QuickExit{}.Advance();
    Check(PlayerAborts && !OutList.Count, "campaign quick exit uses local abort");
    PlayerPtr = saved;
    PlayerAborts = aborting;
    GameActive = active;
    ScenarioInit = init;
    Session.Type = mode;
    Session.MultiplayerObserver = observer;
    Session.Play = replay;
}

static void SpawnConfigChecks()
{
    SpawnPreferenceChecks();
    SpawnQuickExitChecks();
    using namespace YR::Spawn;
    {
        CCINIClass map;
        MapSeedClass data;
        Check(!data.Read_Client_Seed(map, 1), "random map requires player count");
        map.Put_Int("RandomMap", "NumPlayers", 8);
        map.Put_Int("RandomMap", "Seed", 2);
        map.Put_Int("RandomMap", "Time", 40);
        map.Put_Int("RandomMap", "MapType", 20);
        data.Width = 3;
        Check(data.Read_Client_Seed(map, 0xfedc0123u) && unsigned(data.Seed) == 0xfedc0123u &&
            data.Width == 0 && data.Time == 3 && data.MapType == 4 && data.NumPlayers == 8,
            "client seed and safe generator indices independent of preview state");
        map.Put_Int("RandomMap", "Theater", 99);
        Check(!data.Read_Client_Seed(map, 1), "reject invalid generator theater");
    }
    char suffix[3]{};
    int width = 1280, height = 720;
    ClientOptions::Read(false, width, height);
    const auto& media = Assets();
    Check(width == 1280 && height == 720 && !strcmp(media.maps, "MAPSMD03.MIX") &&
        !strcmp(media.mapsPattern, "MAPSMD*.MIX") && !strcmp(media.multi, "MULTIMD.MIX") &&
        !strcmp(media.movies, "MOVMD03.MIX") && !media.moviesPattern[0] &&
        !strcmp(media.music, "THEMEMD.MIX"), "standalone retains the selected resolution and MD archives");
    char theater[64];
    ResolveTheaterIni(theater, "TEMPERAT");
    Check(!strcmp(theater, "TEMPERATMD.INI"), "standalone uses the original theater control file");
    Check(!ReadAssetSuffix(suffix) && !strcmp(Assets().rules, "RULESMD.INI") &&
        !strcmp(MissionFile("alternate.ini"), "alternate.ini"),
        "standalone startup ignores client assets and preserves the caller's mission file");
    Check(ParseAssetSuffix("ra2Mo.ini", suffix) && !strcmp(suffix, "MO") &&
        !ParseAssetSuffix("RA2MD.ini", suffix) && !ParseAssetSuffix("RA2.ini", suffix) &&
        !ParseAssetSuffix("RA2*.ini", suffix) && !ParseAssetSuffix("RA2??.ini", suffix) &&
        !ParseAssetSuffix("RA2MO.bak", suffix) && !ParseAssetSuffix("..\\RA2MO.ini", suffix),
        "spawn accepts only two-letter custom client asset suffixes");
    Config cfg;
    std::wstring error;
    auto parse = [&](std::string_view bytes) { return ParseConfig(bytes, cfg, error); };
    const std::string game = "[Settings]\nScenario=spawnmap.ini\nAIPlayers=1\n";
    Check(parse(game + "MapHash=abc123\nWriteStatistics=true\n") && cfg.writeStatistics &&
        !strcmp(cfg.mapHash, "abc123") && !parse(game + "MapHash=" + std::string(255, 'a') + "\n") &&
        !parse(game + "WriteStatistics=oops\n"), "client statistics settings validate hash length and flag");
    Check(parse(game) && !cfg.disableGameSpeed && !cfg.skipScoreScreen && !cfg.aiNamesByDifficulty && !cfg.writeStatistics &&
        cfg.slots[0].handicapDifficulty == -1 && cfg.slots[1].handicapDifficulty == -1,
        "default client controls and unmodified player handicaps");
    Check(parse(game + "DisableGameSpeed=yes\nSkipScoreScreen=1\nAINamesByDifficulty=true\nWriteStatistics=yes\n"
        "[HouseHandicaps]\nMulti2=0\n[HandicapDifficulty]\nMulti1=2\nMulti2=-1\n") &&
        cfg.disableGameSpeed && cfg.skipScoreScreen && cfg.aiNamesByDifficulty && cfg.writeStatistics &&
        cfg.slots[0].handicapDifficulty == 2 && cfg.slots[1].handicapDifficulty == -1 &&
        cfg.slots[1].difficulty == 0, "human override and AI -1 leave the lobby AI difficulty intact");
    Check(!parse(game + "[HandicapDifficulty]\nMulti1=3\n") && error.find(L"Multi1") != error.npos &&
        !parse(game + "[HandicapDifficulty]\nMulti2=-2\n") &&
        !parse(game + "AINamesByDifficulty=maybe\n") && !parse(game + "DisableGameSpeed=2\n") &&
        !parse(game + "SkipScoreScreen=onward\n"), "reject invalid handicaps and client control flags");
    const std::wstring nickname = L"\u51cc\u98ce\u4e4b\u4e91\u6d4b\u8bd5\u73a9\u5bb6";
    const auto scenario = YR::Unicode::Utf8(L"Maps\\\u906d\u9047\u6218 \u5730\u56fe.map");
    const auto input = "[Settings]\nAIPlayers=1\nScenario=" + scenario + "\nName=" + YR::Unicode::Utf8(nickname);
    Check(parse(input + "\nMapID=Maps/Coop\\Task.01.MAP\n") && cfg.scenario == scenario &&
        Config::MapStem(cfg.mapID) == "Task.01" && Config::MapStem("Maps.v2/COOP1") == "COOP1" &&
        Config::MapStem(".map").empty() && Config::MapStem("Maps/").empty() &&
        Config::MapStem("..").empty(), "co-op artwork keeps original map stem separate from scenario");
    {
        CCINIClass mission;
        mission.Put_String("TASK.01.MAP", "Briefing", "Brief:Original");
        mission.Put_String(cfg.scenario, "Briefing", "Brief:Generated");
        cfg.ReadCoopBriefing(mission);
        Check(!strcmp(cfg.coopBriefing, "Brief:Original") && !Cooperative(&cfg) && !Cooperative(nullptr),
            "map stem wins over generated filename without enabling co-op by itself");
        cfg.coopLoading = true;
        Check(Cooperative(&cfg), "co-op skirmish retains requested mode after lobby substitution");
        cfg.mode = Mode::Network;
        Check(Cooperative(&cfg), "co-op network diplomacy is read-only");
        cfg.mode = Mode::Mission;
        Check(!Cooperative(&cfg), "campaign keeps original briefing and diplomacy rules");
        cfg.mapID[0] = 0;
        cfg.ReadCoopBriefing(mission);
        Check(!strcmp(cfg.coopBriefing, "Brief:Generated"), "missing map ID falls back to scenario");
        CCINIClass empty;
        cfg.ReadCoopBriefing(empty);
        Check(!cfg.coopBriefing[0], "no briefing survives a missing mission entry");
    }
    Check(parse(game + "ReadMissionSection=yes\nMapID=Original\n[spawnmap.ini]\nBriefing=Brief:Client\n"
                "[Original.MAP]\nBriefing=Brief:Other\n") && !strcmp(cfg.coopBriefing, "Brief:Client"),
        "co-op client-provided briefing comes from the selected spawn section");
    Check(parse(input) && !cfg.mapID[0] && !cfg.coopBriefing[0] && cfg.scenario == scenario && cfg.name == nickname,
        "UTF-8 map path and nickname");
    const auto wide = L"\ufeff" + YR::Unicode::Wide(input);
    Check(parse({reinterpret_cast<const char*>(wide.data()),wide.size()*sizeof(wchar_t)}) &&
        cfg.scenario == scenario && cfg.name == nickname, "UTF-16 LE client configuration");
    YR::PlayerName::Handle displayName;
    char handle[20]{};
    displayName.Set(handle,nickname.c_str());
    Check(displayName.Matches(handle) && displayName.display == nickname && YR::Unicode::Wide(handle) == nickname.substr(0,6),
        "legacy handle truncates only at character boundaries");
    handle[0] = 0;
    Check(!displayName.Matches(handle), "changed legacy handle invalidates cached name");
    Check(parse("\xef\xbb\xbf[Settings]\r\nScenario=spawnmap.ini\r\nName=\xe7\x8e\xa9\xe5\xae\xb6\r\n"
                "PlayerCount=1\nSide=1\nColor=2\nAIPlayers=2\nSeed=-1\nGameSpeed=1\nShortGame=True\n"
                "Credits=15000\nTechLevel=8\nUnitCount=5\nMCVRedeploy=no\nCrates=Yes\n"
                "StartInMultiplayer.WithConst=yes\n"
                "[HouseHandicaps]\nMulti2=2\nMulti3=0\n[HouseCountries]\nMulti2=0\nMulti3=2\n"
                "[HouseColors]\nMulti2=0\nMulti3=5\nMulti4=9\n[Multi1_Alliances]\nHouseAllyTwo=1\n"
                "[Multi2_Alliances]\nHouseAllyOne=0\n[SpawnLocations]\nMulti1=0\nMulti2=1") &&
        cfg.mode == Mode::Skirmish && cfg.seed == UINT32_MAX && cfg.aiPlayers == 2 &&
        cfg.startWithConstructionYard == true &&
        cfg.gameSpeed == 1 && cfg.shortGame && cfg.crates && !cfg.mcvRedeploy && cfg.credits == 15000 &&
        cfg.unitCount == 5 && cfg.techLevel == 8 && !wcscmp(cfg.name, L"\u73a9\u5bb6") &&
        cfg.slots[0].country == 1 && cfg.slots[0].color == 2 && cfg.slots[0].start == 0 &&
        cfg.slots[1].difficulty == 2 && cfg.slots[1].country == 0 && cfg.slots[1].color == 0 &&
        cfg.slots[1].start == 1 && cfg.slots[2].start == -1 && cfg.slots[2].difficulty == 0 &&
        cfg.slots[0].allies == 2 && cfg.slots[1].allies == 1 && cfg.slots[3].color == -1,
        "spawn reads UTF-8, offline skirmish options, MultiN slots and zero-based alliance/waypoint IDs");
    Check(StartError(cfg, 3) == nullptr && StartError(cfg, 2) && StartError(cfg, 1),
        "spawn reserves one free start per random player and rejects missing explicit starts");
    cfg.slots[1].start = 0;
    Check(StartError(cfg, 2) == nullptr && StartError(cfg, 1),
        "spawn counts stacked starts once");
    cfg.slots[0].spectator = true;
    cfg.slots[0].start = 7;
    Check(StartError(cfg, 2) == nullptr, "spawn observer does not reserve a start");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nPlayerCount=1\nIsSpectator=True\nAIPlayers=2\n"
                "[IsSpectator]\nMulti1=True\n[SpawnLocations]\nMulti1=90\nMulti2=1\n") &&
        cfg.slots[0].spectator && cfg.slots[0].start == -1 && cfg.slots[1].start == 1 &&
        cfg.slots[2].start == -1 && !StartError(cfg, 2) && StartError(cfg, 1),
        "CnCNet observer waypoint 90 leaves both map starts for the fixed and random AI");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nAIPlayers=1\n[IsSpectator]\nMulti1=1\n"
                "[SpawnLocations]\nMulti1=90\n") && cfg.slots[0].spectator && cfg.slots[0].start == -1,
        "per-slot observer flag alone enables the CnCNet marker");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nPlayerCount=1\nSide=-3\nIsSpectator=True\nColor=8\nAIPlayers=2\n"
                "[HouseCountries]\nMulti2=7\nMulti3=4\n[IsSpectator]\nMulti1=True\n"
                "[SpawnLocations]\nMulti1=90\nMulti2=0\nMulti3=1\n") &&
        cfg.aiOnly && cfg.Observer(0) && cfg.slots[0].country == 0 && cfg.slots[0].start == -1 &&
        cfg.slots[1].country == 7 && cfg.slots[2].country == 4 && !StartError(cfg, 2),
        "War of Dawn observer Side=-3 leaves both AI countries and starts intact");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nAIPlayers=1\nSide=-3\n[IsSpectator]\nMulti1=yes\n") &&
        cfg.Observer(0) && cfg.slots[0].country == 0, "per-slot spectator can use the observer side");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nPlayerCount=1\nProtocol=0\nFrameSendRate=2\n"
                "AIPlayers=7\nAIDifficulty=2\nSeed=4294967295\n[IsSpectator]\nMulti1=1\n"
                "[HandicapDifficulty]\nMulti8=0\n[SpawnLocations]\nMulti2=7\nMulti8=7\n") &&
        cfg.slots[0].spectator && cfg.slots[0].allies == 0 && cfg.slots[1].difficulty == 2 &&
        cfg.slots[7].difficulty == 2 && cfg.slots[7].handicapDifficulty == 0 && cfg.slots[1].start == 7 && cfg.slots[7].start == 7,
        "spawn accepts an offline observer, full roster, handicap override, stacked starts and protocol defaults");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nIsSinglePlayer=Yes\nCampaignID=-1\nGameSpeed=3\nTechLevel=6\n"
                "ReadMissionSection=yes\nDifficultyModeHuman=2\nDifficultyModeComputer=0\n"
                "EnableReplayRecording=True\n[ALL01.MAP]\nLS800BkgdName=loading.shp\n") &&
        cfg.mode == Mode::Mission && cfg.humanDifficulty == 2 && cfg.computerDifficulty == 0 &&
        cfg.aiPlayers == 0 && cfg.campaignID == -1 && cfg.gameSpeed == 3 && cfg.techLevel == 6 &&
        !strcmp(cfg.missionSection, "ALL01.MAP"), "spawn mission finds original section after the client copies the map");
    Check(parse("[Settings]\nScenario=Maps\\ALL02.MAP\nIsSinglePlayer=1\nReadMissionSection=1\n"
                "[OTHER.MAP]\nBriefing=wrong\n[Maps\\ALL02.MAP]\nBriefing=right\n") &&
        !strcmp(cfg.missionSection, "Maps\\ALL02.MAP"), "spawn mission prefers the exact scenario section");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nSaveGameName=SAVE0001.SAV\nLoadSaveGame=Yes\n"
                "CustomMissionID=777\nReadMissionSection=Yes\n[MY.MAP]\nLS800BkgdPal=custom.pal\n") &&
        cfg.mode == Mode::Load && !strcmp(cfg.saveGame, "SAVE0001.SAV") && cfg.customMissionID == 777 &&
        !strcmp(cfg.missionSection, "MY.MAP"), "spawn loads save metadata without relying on IsSinglePlayer or the stub map");
    Check(::DAT_00A8EDDC, "campaign slider and speed control are enabled without extra launch switches");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nIsSinglePlayer=Yes\nGameSpeed=1\n") &&
        cfg.gameSpeed == 1, "client campaign keeps speed 1 instead of forcing 30 FPS");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nIsSinglePlayer=Yes\nGameSpeed=0\n") &&
        cfg.gameSpeed == 0, "explicit campaign speed zero remains unlimited");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nIsSinglePlayer=Yes\n") && cfg.gameSpeed == 2,
        "a client mission without a speed starts at the stock default");
    Check(parse("[Settings]\nLoadSaveGame=yes\nSaveGameName=SAVE0001.SAV\nGameSpeed=3\n") &&
        cfg.mode == Mode::Load && cfg.gameSpeed == 3,
        "a client-launched campaign save honors the requested speed");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nForceMultiplayer=yes\nAIPlayers=7\nFrameSendRate=3\n") &&
        cfg.LocalMultiplayer() && !cfg.LiveNetwork() && cfg.HasRoster() && cfg.aiPlayers == 7 &&
        cfg.playerCount == 1 && cfg.frameSendRate == 3 && cfg.maxAhead == 18 &&
        parse("[Settings]\nScenario=spawnmap.ini\nForceMultiplayer=yes\nIsSinglePlayer=yes") &&
        cfg.mode == Mode::Mission && !cfg.LocalMultiplayer() &&
        parse("[Settings]\nForceMultiplayer=yes\nReplayFile=test.yrpl") && !cfg.LocalMultiplayer() &&
        parse("[Settings]\nForceMultiplayer=1\nLoadSaveGame=1\nSaveGameName=SAVE0001.SAV") &&
        cfg.mode == Mode::Load && cfg.LocalMultiplayer() && !cfg.LiveNetwork(),
        "forced multiplayer keeps one local seat, defers saves and excludes missions and playback");
    auto rejected = [&](const char* extra) {
        return !parse(std::string("[Settings]\nScenario=spawnmap.ini\n") + extra) && !error.empty();
    };
    Check(rejected("Side=-3\nAIPlayers=1") && rejected("Side=-3\nIsSinglePlayer=yes") &&
        rejected("Side=-2\nIsSpectator=yes\nAIPlayers=1") && rejected("Side=-3x\nIsSpectator=yes\nAIPlayers=1") &&
        rejected("Side=-3\nIsSpectator=no\nAIPlayers=1\n[IsSpectator]\nMulti1=yes") &&
        rejected("AIPlayers=1\n[HouseCountries]\nMulti2=-3"),
        "only a confirmed human observer can supply the exact negative side marker");
    Check(rejected("[SpawnLocations]\nMulti1=90") && rejected("AIPlayers=1\n[SpawnLocations]\nMulti2=90") &&
        rejected("AIPlayers=1\nIsSpectator=True\n[SpawnLocations]\nMulti1=89") &&
        rejected("AIPlayers=1\nIsSpectator=True\n[SpawnLocations]\nMulti1=90x"),
        "observer marker cannot replace a player or AI start or admit invalid waypoints");
    Check(rejected("PlayerCount=2") && rejected("[Other1]\nName=second") && rejected("ForceMultiplayer=maybe") &&
        rejected("ForceMultiplayer=yes\n[Other1]\nName=second") &&
        rejected("ForceMultiplayer=yes\nFrameSendRate=0") && rejected("ForceMultiplayer=yes\n[Tunnel]\nPort=5000") &&
        rejected("[Tunnel]\nPort=5000") && rejected("ReplayFile=../x.yrpl"),
        "spawn refuses incomplete network and playback requests before launching an offline scenario");
    Check(rejected("AIPlayers=8") && rejected("Seed=4294967296") && rejected("GameSpeed=1x") &&
        rejected("IsSpectator=yes") && rejected("AIPlayers=1\n[IsSpectator]\nMulti2=yes") &&
        rejected("AIPlayers=1\n[SpawnLocations]\nMulti2=8") && rejected("[Multi1_Alliances]\nHouseAllyOne=7") &&
        rejected("IsSinglePlayer=maybe"), "spawn rejects malformed settings and slot indices");
    Check(!parse("[Settings]\nScenario=..\\bad.map") && !parse("[Settings]\nScenario=C:\\bad.map") &&
        !parse("[Settings]\nScenario=CON.ini") && rejected("LoadSaveGame=1\nSaveGameName=..\\bad.sav") &&
        rejected("LoadSaveGame=1\nSaveGameName=SVGM_001.NET") && rejected("LoadSaveGame=yes") &&
        cfg.mode == Mode::Load && !strcmp(cfg.saveGame, "SAVE0001.SAV"), "spawn rejects unsafe paths without publishing a partial request");
    Check(parse("[Settings]\nScenario=spawnmap.ini\n") && error.empty() && cfg.mode == Mode::Skirmish &&
        !cfg.saveGame[0] && !cfg.missionSection[0] && !cfg.aiPlayers && cfg.gameMode == 1,
        "spawn defaults missing AI count to zero and starts fresh on a subsequent valid request");

    // Each human gets a different local-first file for the same three houses.
    const std::string room = "[Settings]\nScenario=spawnmap.ini\nPlayerCount=2\nGameID=42\nSeed=0\n"
        "Protocol=2\nFrameSendRate=7\nAIPlayers=1\nCredits=16000\n";
    const std::string first = "Name=Pear\nColor=9\nSide=3\nPort=41100\n";
    const std::string second = "Name=Plum\nColor=2\nSide=5\nPort=41101\n";
    const std::string peer = "[Other1]\nIp=127.0.0.1\n";
    const std::string houses = "[HouseCountries]\nMulti3=1\n[HouseHandicaps]\nMulti3=2\n"
        "[HouseColors]\nMulti3=0\nMulti4=7\n[SpawnLocations]\nMulti1=2\nMulti2=0\nMulti3=0\n"
        "[Multi1_Alliances]\nHouseAllyOne=2\n[Multi3_Alliances]\nHouseAllyTwo=0\n";
    const auto withNetworkSettings = [&](const std::string& settings) {
        return parse(room + settings + "Host=True\n" + first + peer + second + houses);
    };
    const std::string resume = "LoadSaveGame=yes\nSaveGameName=SVGM_001.NET\n";
    Check(withNetworkSettings(resume + "SavedGameDir=Profiles/Games\nAutoSaveInterval=9\n"
        "ShowMPSaveGameButton=no\nEnableReplayRecording=yes\nNumberNetworkSaves=yes\n") && cfg.LiveNetwork() &&
        !cfg.recordReplay && cfg.autoSaveInterval == 9 && !cfg.showMPSaveGameButton && cfg.numberNetworkSaves &&
        !strcmp(cfg.saveGame, "SVGM_001.NET") && !strcmp(cfg.savedGameDir, "Profiles\\Games"),
        "client network resume keeps the roster and disables fresh recording");
    Check(!withNetworkSettings(resume + "DisableSaveLoad=yes\n") &&
        !withNetworkSettings(resume + "SavedGameDir=..\\outside\n") &&
        !withNetworkSettings("LoadSaveGame=yes\nSaveGameName=sub/SVGM_001.NET\n") &&
        !withNetworkSettings("LoadSaveGame=yes\nSaveGameName=CON.net\n") &&
        !parse("[Settings]\n" + resume), "network saves cannot cross modes or escape the client directory");
    bool allowed[8] = {true, true};
    Check(withNetworkSettings("QuickMatch=yes\nDisableChat=1\nConnTimeout=1200\nReconnectTimeout=600\n") &&
        cfg.quickMatch && cfg.disableChat && cfg.connTimeout == 1200 && cfg.reconnectTimeout == 600 &&
        std::wstring_view(cfg.DisplayName(cfg.players[1].name)) == L"Player" &&
        std::wstring_view(cfg.players[1].name) == L"Plum" && cfg.ChatSender(1, allowed) == -1,
        "quick match masks display only, disabled chat rejects remote messages");
    Check(!withNetworkSettings("ConnTimeout=0\n") && !withNetworkSettings("ReconnectTimeout=-1\n") &&
        !withNetworkSettings("ConnTimeout=2147483648\n") && !withNetworkSettings("QuickMatch=maybe\n") &&
        !withNetworkSettings("DisableChat=invalid\n"), "reject invalid network waits and chat flags");
    Check(parse(game + "QuickMatch=yes\nDisableChat=yes\nConnTimeout=0\nReconnectTimeout=-5\n") &&
        !cfg.quickMatch && !cfg.disableChat, "network preferences do not affect skirmish");
    Check(withNetworkSettings("") && !cfg.quickMatch && !cfg.disableChat && cfg.connTimeout == 3600 &&
        cfg.reconnectTimeout == 2400 && cfg.DisplayName(cfg.players[0].name) == cfg.players[0].name &&
        cfg.ChatSender(1, allowed) == 0 && cfg.ChatSender(2, allowed) == -1 &&
        cfg.ChatSender(0, allowed) == -1 && cfg.ChatSender(3, allowed) == -1 &&
        cfg.ChatSender(255, allowed) == -1, "virtual chat nodes use MultiN order and exclude local and AI slots");
    using Delivery = Config::Delivery;
    Check(cfg.ChatDelivery(1, 0, 0, false, allowed) == Delivery::Send &&
        cfg.ChatDelivery(2, 0, 0, false, allowed) == Delivery::Skip &&
        cfg.ChatDelivery(2, 0, 1, false, allowed) == Delivery::Send &&
        cfg.ChatDelivery(2, 0, 0, true, allowed) == Delivery::Reject &&
        cfg.ChatDelivery(3, 1, 0, false, allowed) == Delivery::Skip,
        "allied chat respects live alliances and blocks partial observer delivery");
    allowed[0] = false;
    Check(cfg.ChatDelivery(1, 0, 0, false, allowed) == Delivery::Skip &&
        cfg.ChatDelivery(1, 0, 0, true, allowed) == Delivery::Reject &&
        cfg.ChatDelivery(3, 0, 0, true, allowed) == Delivery::Send,
        "selected chat respects mutes while explicit broadcast reaches everyone");
    cfg.disableChat = true;
    Check(cfg.ChatDelivery(3, 0, 0, false, allowed) == Delivery::Reject &&
        cfg.ChatDelivery(2, 0, 1, false, allowed) == Delivery::Reject,
        "disabled chat also blocks broadcast and allied chat");
    cfg.disableChat = false;
    Check(cfg.ChatSender(1, allowed) == -1, "respect individual chat mutes");
    Check(!cfg.TauntRecipient(0, allowed) && !cfg.TauntRecipient(1, allowed) &&
        !cfg.TauntRecipient(-1, allowed) && !cfg.TauntRecipient(2, allowed) &&
        !cfg.TauntRecipient(8, allowed), "taunts skip muted, local and non-human slots");
    allowed[0] = true;
    Check(cfg.TauntRecipient(0, allowed), "taunts resume for an unmuted connection by its MultiN slot");
    {
        const auto mode = Session.Type;
        const bool lan = Session.LANTaunts, wol = Session.WOLTaunts;
        Session.Type = GAME_IPX;
        Session.LANTaunts = false;
        Session.WOLTaunts = true;
        Check(!Session.Cheer_Sound_Enabled(), "muted LAN taunts silence the house cheer");
        Session.LANTaunts = true;
        Session.WOLTaunts = false;
        Check(Session.Cheer_Sound_Enabled(), "unmuting LAN taunts restores the cheer immediately");
        Session.Type = GAME_INTERNET;
        Check(!Session.Cheer_Sound_Enabled(), "Internet cheers follow the separate WOL taunt switch");
        Session.LANTaunts = false;
        Session.Type = GAME_NORMAL;
        Check(Session.Cheer_Sound_Enabled(), "campaign cheers ignore multiplayer mute flags");
        Session.Type = GAME_SKIRMISH;
        Check(Session.Cheer_Sound_Enabled(), "skirmish cheers ignore multiplayer mute flags");
        Session.Type = mode;
        Session.LANTaunts = lan;
        Session.WOLTaunts = wol;
    }
    const auto direct = room + "Host=True\n" + first + peer + second + houses;
    Check(parse(direct + "[HandicapDifficulty]\nMulti1=2\nMulti2=1\nMulti3=0\n") &&
        cfg.slots[cfg.players[0].house].handicapDifficulty == 1 &&
        cfg.slots[cfg.players[1].house].handicapDifficulty == 2 &&
        cfg.slots[2].handicapDifficulty == 0 && cfg.slots[2].difficulty == 2,
        "network handicaps use MultiN order independently of local peer order");
    Check(parse(direct) && cfg.mode == Mode::Network && cfg.host && cfg.seed == 0 && cfg.gameID == 42 &&
        cfg.playerCount == 2 && cfg.aiPlayers == 1 && cfg.protocol == 2 && cfg.frameSendRate == 7 &&
        cfg.maxAhead == 42 && cfg.credits == 16000 && !cfg.tunnelPort && !cfg.tunnelIp[0] &&
        cfg.players[0].port == 41100 && cfg.players[1].port == 41101 && cfg.players[0].house == 1 &&
        cfg.players[1].house == 0 && !strcmp(cfg.players[1].ip, "127.0.0.1") &&
        !wcscmp(cfg.name, L"Pear") && !wcscmp(cfg.players[1].name, L"Plum") &&
        cfg.slots[0].country == 5 && cfg.slots[0].color == 2 && cfg.slots[0].start == 2 &&
        cfg.slots[1].country == 3 && cfg.slots[1].color == 9 && !cfg.slots[1].start &&
        cfg.slots[2].difficulty == 2 && cfg.slots[2].country == 1 && !cfg.slots[2].color &&
        cfg.slots[0].allies == 4 && cfg.slots[2].allies == 1 && cfg.slots[3].color == -1,
        "spawn network keeps local-first peers separate from color-ordered houses, AI and alliances");
    Check(parse(room + "Host=False\n" + second + peer + first + houses) && !cfg.host &&
        cfg.players[0].house == 0 && cfg.players[1].house == 1 && cfg.players[0].port == 41101 &&
        cfg.slots[0].country == 5 && cfg.slots[0].start == 2 && cfg.slots[1].country == 3 &&
        cfg.slots[0].allies == 4 && cfg.slots[2].allies == 1,
        "spawn network guest resolves the same houses even with the local and remote players reversed");
    const std::string factors = "[CreditsFactor]\nMulti1=0.50\nMulti2=1.25\nMulti3=0\nMulti4=bad\n";
    const auto balances = [&] {
        return cfg.slots[0].startingCredits == 8000 && cfg.slots[1].startingCredits == 20000 &&
            cfg.slots[2].startingCredits == 0;
    };
    Check(parse(direct + factors) && balances() && cfg.players[0].house == 1 &&
        parse(room + "Host=False\n" + second + peer + first + houses + factors) &&
        balances() && cfg.players[0].house == 0, "whole credits use color-ranked MultiN on both peers");
    const std::string cash = "[Settings]\nScenario=spawnmap.ini\nCredits=501\nAIPlayers=2\n";
    Check(parse(cash + "[CreditsFactor]\nMulti2=0.5\n") && cfg.slots[0].startingCredits == 501 &&
        cfg.slots[1].startingCredits == 250 && cfg.slots[2].startingCredits == 501,
        "fraction truncation and reset missing multipliers");
    for (const char* bad : {"nan", "-1", "inf", "1.25x", "1e999", "4294968"}) {
        Check(!parse(cash + "[CreditsFactor]\nMulti2=" + bad + "\n") &&
            error.find(L"[CreditsFactor] Multi2") != std::wstring::npos &&
            cfg.slots[1].startingCredits == 250, "reject invalid balance without mutating the last roster");
    }
    Check(parse(cash + "[CreditsFactor]\nMulti2=\n") && cfg.slots[1].startingCredits == 501,
        "empty INI entry follows the engine default");
    Check(parse(cash) && !cfg.hasSpectators &&
        cfg.AfterDefeat(2, 0, true) == DefeatAction::Finish &&
        cfg.AfterDefeat(2, 1, true) == DefeatAction::Continue, "default defeat behavior");
    Check(parse(cash + "DefeatedBecomesObserver=yes\n") &&
        cfg.AfterDefeat(2, 0, true) == DefeatAction::Finish &&
        cfg.AfterDefeat(2, 1, true) == DefeatAction::Observe &&
        cfg.AfterDefeat(2, 1, false) == DefeatAction::Continue, "only promote a local loser in a live match");
    Check(parse(cash + "ContinueWithoutHumans=1\n") &&
        cfg.AfterDefeat(2, 0, true) == DefeatAction::Continue &&
        cfg.AfterDefeat(1, 0, true) == DefeatAction::Finish, "AI continuation independent of promotion");
    Check(parse(cash + "ContinueWithoutHumans=yes\nDefeatedBecomesObserver=true\n") &&
        cfg.AfterDefeat(2, 0, true) == DefeatAction::Observe && !cfg.Observer(0) &&
        cfg.AfterDefeat(2, 0, false) == DefeatAction::Continue &&
        cfg.AfterDefeat(1, 0, true) == DefeatAction::Finish &&
        cfg.AfterDefeat(0, 0, true) == DefeatAction::Finish, "promotion does not change participation or settlement");
    Check(!parse(cash + "DefeatedBecomesObserver=maybe\n") && !parse(cash + "ContinueWithoutHumans=2\n"),
        "reject malformed defeat policy");
    const std::string watching = "IsSpectator=True\n";
    const std::string starts = "[HouseCountries]\nMulti3=1\n[HouseColors]\nMulti3=0\n"
        "[IsSpectator]\nMulti2=True\n[SpawnLocations]\nMulti1=0\nMulti2=90\n"
        "[Multi1_Alliances]\nHouseAllyOne=1\n[Multi2_Alliances]\nHouseAllyOne=0\n";
    const std::string observerSide = "Name=Pear\nColor=9\nSide=-3\nPort=41100\n";
    Check(parse(room + "Host=True\n" + observerSide + watching + peer + second + starts) &&
        cfg.Observer(1) && cfg.slots[1].country == 0 && cfg.slots[0].country == 5 &&
        parse(room + "Host=False\n" + second + peer + observerSide + starts) &&
        cfg.Observer(1) && cfg.slots[1].country == 0 && cfg.slots[0].country == 5 &&
        !parse(room + "Host=False\n" + second + peer + observerSide + houses),
        "negative network side follows the color-ranked observer on either peer and rejects active players");
    Check(parse(room + "Host=True\n" + first + watching + peer + second + starts) &&
        cfg.Observer(1) && !cfg.Observer(0) && !cfg.Observer(2) && cfg.slots[1].start == -1 &&
        !cfg.slots[0].allies && !cfg.slots[1].allies && !StartError(cfg, 2) && StartError(cfg, 1),
        "observer host keeps its color rank without reserving starts or joining teams");
    {
        auto two = cfg;
        two.slots[0].spectator = true;
        Check(two.ViewingObserverSeat(1) && !two.ViewingObserverSeat(0) && !two.ViewingObserverSeat(-1),
            "two spectators match only the local node, even at a different color rank");
        two.replayFile[0] = 'x';
        two.replayViewPlayer = 1;
        Check(!two.ViewingObserverSeat(1) && two.ViewingObserverSeat(0),
            "recorded observer view follows the selected node");
        two.slots[0].spectator = false;
        Check(!two.ViewingObserverSeat(0) && !two.ViewingObserverSeat(1),
            "a player viewing a recorded seat cannot inherit another spectator's panel");
    }
    NodeNameType local{}, remote{};
    ConfigureNetworkNode(local, cfg, 0);
    ConfigureNetworkNode(remote, cfg, 1);
    {
        namespace P = YR::Spawn::LoadProgress;
        DynamicVectorClass<NodeNameType*> peers;
        peers.Add(&local);
        peers.Add(&remote);
        ProgressScreenClass screen;
        Check(!screen.Callback && !screen.GraphicDrawer && !screen.Field71, "local progress starts without a callback or art");
        screen.MainProgress = 200.0;
        screen.PlayerCount = 2;
        screen.IsActive = true;
        GlobalPacketType packet{};
        packet.Command = NET_PROGRESS_REPORT;
        packet.Serial[0] = 'S';
        P::EncodeName(packet.Name, L"long-player-name-19");
        Check(packet.Serial[0] == 'S' && !packet.Name[sizeof(packet.Name)-1],
            "load report bounds the name without overwriting the serial");
        auto report = [&](int percent, bool spawn = true, int bytes = P::ReportSize) {
            packet.Progress.Percent = percent;
            return P::Receive(screen, packet, bytes, remote.Address, peers, spawn);
        };
        Check(!report(20, false) && !report(20, true, P::RequiredSize - 1) &&
            !report(-1) && !report(101) && screen.PlayerProgress[1] == 0,
            "load report rejects wrong LAN names, short packets and invalid percentages");
        Check(report(52) && !report(52) && !report(41) && screen.PlayerProgress[1] == 104.0 &&
            !P::Receive(screen, packet, P::ReportSize, local.Address, peers, true) &&
            screen.PlayerProgress[0] == 0, "load report matches the remote node in local roster order");
        Check(report(100) && !report(99) && screen.Get_Current_Progress(1) == 1.0,
            "load report cannot undo reliable completion");
        screen.PlayerProgress[1] = 0;
        P::EncodeName(packet.Name, remote.Name);
        Check(report(5, false) && screen.PlayerProgress[1] == 10.0,
            "load report accepts a new map and a matching LAN participant");
        screen.IsActive = false;
        Check(!report(100) && screen.PlayerProgress[1] == 10.0,
            "load report ignores late packets after the loading screen closes");
    }
    Check(local.Slot.HouseIndex == 1 && local.Slot.SpectatorFlag == -1 && local.Get_Start() == -2 &&
        local.Get_Color() == 9 && remote.Slot.HouseIndex == 0 && remote.Slot.SpectatorFlag == 0 &&
        remote.Get_Start() == 0, "local observer retains its network identity and the player keeps its start");
    Check(parse(room + "Host=False\n" + second + peer + first + watching + starts) &&
        !cfg.Observer(0) && cfg.Observer(1), "reversed guest resolves the same remote observer");
    ConfigureNetworkNode(local, cfg, 0);
    ConfigureNetworkNode(remote, cfg, 1);
    Check(local.Slot.SpectatorFlag == 0 && remote.Slot.SpectatorFlag == -1 && remote.Slot.HouseIndex == 1,
        "remote observer does not put the local participant in observer mode");
    const std::string observers = "[IsSpectator]\nMulti1=True\nMulti2=True\n"
        "[SpawnLocations]\nMulti1=90\nMulti2=90\nMulti3=1\n";
    auto aiRoom = room;
    aiRoom.replace(aiRoom.find("AIPlayers=1"), strlen("AIPlayers=1"), "AIPlayers=2");
    Check(parse(aiRoom + "Host=True\n" + first + peer + second +
        "[HouseCountries]\nMulti3=2\nMulti4=3\n[HouseColors]\nMulti3=1\nMulti4=4\n" + observers) &&
        cfg.Observer(0) && cfg.Observer(1) && !cfg.Observer(2) && !cfg.Observer(3) &&
        !StartError(cfg, 2) && StartError(cfg, 1), "two observers watch two AIs on a two-start map");
    Check(!cfg.observerShowAI && !cfg.ShowOnObserverSidebar(0, true) &&
        !cfg.ShowOnObserverSidebar(2, false), "observer sidebar hides observers and AI by default");
    const std::wstring modeName = L"\u56e2\u961f\u5bf9\u6218";
    Check(parse(aiRoom + "Observer.ShowAIOnSidebar=yes\nUIGameMode=" + YR::Unicode::Utf8(modeName) +
        "\nHost=True\n" + first + peer + second +
        "[HouseCountries]\nMulti3=2\nMulti4=3\n[HouseColors]\nMulti3=1\nMulti4=4\n" + observers) &&
        cfg.uiGameMode == modeName && !cfg.ShowOnObserverSidebar(0, true) &&
        !cfg.ShowOnObserverSidebar(1, true) && cfg.ShowOnObserverSidebar(2, false) &&
        cfg.ShowOnObserverSidebar(3, false) && !cfg.ShowOnObserverSidebar(4, false),
        "localized mode and two AI rows without spectators or map extras");
    ObservedTeams networkTeams;
    for (unsigned id : {0u, 1u, 2u, 3u}) networkTeams.Include(cfg, id);
    Check(cfg.aiOnly && cfg.hasSpectators && cfg.AfterDefeat(2, 0, false) == DefeatAction::Continue &&
        networkTeams.alive == 12 && !networkTeams.Finished(),
        "two observers cannot settle an ongoing AI battle");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nIsSpectator=True\nAIPlayers=7\nAlliesAllowed=True\n"
                "[SpawnLocations]\nMulti1=90\n") && cfg.aiOnly, "seven AI free-for-all");
    Check(!cfg.uiGameMode[0] && !cfg.ShowOnObserverSidebar(7, false), "other lobbies retain their own defaults");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nIsSpectator=True\nAIPlayers=7\n"
        "Observer.ShowAIOnSidebar=1\n") && cfg.ShowOnObserverSidebar(7, false) &&
        !cfg.ShowOnObserverSidebar(8, true), "offline observer can see the last AI but no ninth row");
    for (unsigned remaining = 7; remaining > 0; --remaining) {
        ObservedTeams teams;
        for (unsigned id = 0; id <= remaining; ++id) teams.Include(cfg, id);
        teams.Include(cfg, 8); // Neutral
        teams.Include(cfg, 9); // Special
        Check(teams.Finished() == (remaining == 1), "only the last free-for-all AI ends the game");
    }
    Check(parse("[Settings]\nScenario=spawnmap.ini\nIsSpectator=True\nAIPlayers=3\n"
                "[Multi2_Alliances]\nHouseAllyOne=2\nHouseAllyTwo=3\n"
                "[Multi3_Alliances]\nHouseAllyOne=1\n[Multi4_Alliances]\nHouseAllyOne=1\n"),
        "read observer teams");
    ObservedTeams paired;
    paired.Include(cfg, 1);
    paired.Include(cfg, 2);
    Check(paired.Finished(), "two surviving team members win together");
    paired.Include(cfg, 3);
    Check(!paired.Finished(), "a shared ally does not make all survivors teammates");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nAIPlayers=7\n") && !cfg.aiOnly,
        "a human participant retains normal victory handling");
    const std::string relay = "[Settings]\nScenario=spawnmap.ini\nPlayerCount=2\nGameID=9\nSeed=-1\n"
        "Host=No\nName=Oak\nPort=65535\nSide=1\nColor=0\nMaxAhead=5\n"
        "[Tunnel]\nIp=127.0.0.1\nPort=41105\n[Other1]\nIp=0.0.0.0\nName=Elm\nPort=7\nSide=0\nColor=1\n";
    Check(parse(relay) && cfg.protocol == 2 && cfg.frameSendRate == 4 && cfg.maxAhead == 5 &&
        cfg.seed == UINT32_MAX && cfg.players[0].port == 65535 && cfg.players[1].port == 7 &&
        !strcmp(cfg.tunnelIp, "127.0.0.1") && cfg.tunnelPort == 41105 &&
        !strcmp(cfg.players[1].ip, "0.0.0.0") && cfg.slots[1].start == -1 && !cfg.slots[0].allies,
        "spawn network distinguishes the local tunnel bridge from the two player IDs");
    const std::string full = "[Settings]\nScenario=spawnmap.ini\nPlayerCount=8\nGameID=16\nHost=true\n"
        "Seed=7\nName=P0\nSide=0\nColor=7\nPort=41102\nMaxAhead=-1\n"
        "[Other1]\nName=P1\nSide=1\nColor=6\nIp=127.0.0.1\nPort=41103\n"
        "[Other2]\nName=P2\nSide=2\nColor=5\nIp=127.0.0.1\nPort=41104\n"
        "[Other3]\nName=P3\nSide=3\nColor=4\nIp=127.0.0.2\nPort=41104\n"
        "[Other4]\nName=P4\nSide=4\nColor=3\nIp=127.0.0.3\nPort=41104\n"
        "[Other5]\nName=P5\nSide=5\nColor=2\nIp=127.0.0.4\nPort=41104\n"
        "[Other6]\nName=P6\nSide=6\nColor=1\nIp=127.0.0.5\nPort=41104\n"
        "[Other7]\nName=P7\nSide=7\nColor=0\nIp=127.0.0.6\nPort=41104\n";
    Check(parse(full) && cfg.playerCount == 8 && cfg.players[0].house == 7 && cfg.players[7].house == 0 &&
        cfg.slots[0].country == 7 && cfg.maxAhead == 24 && !cfg.tunnelPort && !cfg.tunnelIp[0],
        "spawn network accepts eight players, distinct ports at one IP and the same port at distinct IPs");

    auto invalid = [&](std::string sample, const char* from, const char* to) {
        const auto pos = sample.find(from);
        if (pos == std::string::npos) return false;
        sample.replace(pos, strlen(from), to);
        return !parse(sample) && !error.empty();
    };
    auto dynamic = direct;
    dynamic.replace(dynamic.find("Protocol=2"), 10, "Protocol=0");
    Check(parse(dynamic) && !cfg.protocol && cfg.frameSendRate == 2 && cfg.maxAhead == 12 &&
        cfg.maxLatencyLevel == 9, "protocol zero bootstrap");
    Check(cfg.frameAwareGate && cfg.delivery.fast && cfg.delivery.backoff && cfg.delivery.redundant &&
        cfg.delivery.adaptive && cfg.delivery.copies == 2, "default network delivery policy");
    auto strict = dynamic;
    strict.insert(strict.find("Seed=0"), "FrameAwareGate=no\nFastRetransmit=0\nRetransmitBackoff=no\n"
        "PacketRedundancy=no\nAdaptiveRedundancy=0\nRedundancyCopies=1\n");
    Check(parse(strict) && !cfg.frameAwareGate && !cfg.delivery.fast && !cfg.delivery.backoff &&
        !cfg.delivery.redundant && !cfg.delivery.adaptive && cfg.delivery.copies == 1 &&
        invalid(strict, "Copies=1", "Copies=3"), "network delivery overrides");
    auto capped = dynamic;
    capped.insert(capped.find("Seed=0"), "MaxLatencyLevel=5\nPreCalcMaxAhead=15\n");
    Check(parse(capped) && cfg.maxAhead == 16 && cfg.maxLatencyLevel == 5 &&
        invalid(capped, "LatencyLevel=5", "LatencyLevel=0") &&
        invalid(capped, "MaxAhead=15", "MaxAhead=255"), "dynamic timing limits and alignment");
    Check(invalid(direct, "Protocol=2", "Protocol=1") &&
        invalid(direct, "FrameSendRate=7", "FrameSendRate=0") && invalid(direct, "Seed=0", "Seed=0\nMaxAhead=256") &&
        invalid(direct, "Seed=0", "") && invalid(direct, "Host=True", "") && invalid(direct, "GameID=42", "") &&
        invalid(direct, "Host=True", "Host=Yes\nIsSinglePlayer=1") &&
        invalid(direct, "Host=True", "Host=Yes\nLoadSaveGame=Yes\nSaveGameName=game.SAV"),
        "spawn network rejects unsupported timing, incomplete game metadata, missions and offline saves");
    Check(invalid(direct, "Other1", "Other2") && invalid(direct, "PlayerCount=2", "PlayerCount=3") &&
        invalid(direct, "AIPlayers=1", "AIPlayers=7") && invalid(full, "127.0.0.2", "127.0.0.1") &&
        invalid(direct, "Name=Plum", "Name=PEAR") && invalid(direct, "Name=Plum", "Name=12345678901234567890") &&
        invalid(direct, "Color=9", "Color=2") && invalid(direct, "Color=9", "Color=0") &&
        invalid(direct, "Color=2", "Color=-1") && invalid(direct, "Side=5", "") &&
        invalid(direct + "[IsSpectator]\nMulti1=no\n", "Side=5", "Side=5\nIsSpectator=True") &&
        invalid(room + "Host=True\n" + first + peer + second + observers, "AIPlayers=1", "AIPlayers=0") &&
        invalid(direct, "Multi1=2", "Multi1=90") &&
        invalid(direct, "HouseAllyTwo=0", "HouseAllyTwo=3") && invalid(direct, "Multi1=2", "Multi1=8"),
        "spawn network rejects missing, conflicting, out-of-range and unsupported player data");
    Check(invalid(direct, "127.0.0.1", "0.0.0.0") && invalid(direct, "127.0.0.1", "127.0.0.256") &&
        invalid(direct, "127.0.0.1", "127.1") && invalid(direct, "127.0.0.1", "127.0.0.1:123") &&
        invalid(direct, "Port=41101", "Port=0") && invalid(direct, "Port=41100", "Port=65536") &&
        invalid(relay, "Port=41105", "") && invalid(relay, "Ip=127.0.0.1", "Ip=0.0.0.0") &&
        invalid(relay, "Port=7", "Port=65535") && cfg.playerCount == 2 && cfg.maxLatencyLevel == 5 && cfg.maxAhead == 16,
        "spawn network rejects invalid endpoints and duplicate tunnel IDs without replacing a valid request");
    Check(parse("[Settings]\nScenario=spawnmap.ini\n") && cfg.mode == Mode::Skirmish &&
        cfg.playerCount == 1 && !cfg.players[1].name[0] && cfg.players[0].house == -1 && !cfg.host,
        "spawn network settings and peers do not leak into the next offline request");
}
