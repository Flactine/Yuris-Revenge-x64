// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/spawn_statistics.h"
#include "packet.h"

static void SpawnStatisticsChecks()
{
    using namespace YR::Spawn;
    HouseTypeClass side("STATS");
    HouseClass spectator(&side), human(&side), watcher(&side), ai(&side);
    auto* saved = PlayerPtr;
    PlayerPtr = &human;
    Config cfg;
    cfg.mode = Mode::Network;
    cfg.playerCount = 3;
    cfg.aiPlayers = 1;
    cfg.players[0].house = 1;
    cfg.players[1].house = 0;
    cfg.players[2].house = 2;
    cfg.slots[0].spectator = cfg.slots[2].spectator = true;
    cfg.slots[1].start = 6;
    wcscpy_s(cfg.players[0].name, L"\u963F");
    wcscpy_s(cfg.mapName, L"\u5730\u56FE");
    strcpy_s(cfg.mapHash, "abc123");
    cfg.gameID = 0x87654321;
    human.IsDefeated = true;
    human.IsHuman = ai.IsHuman = false; // Converted observer and original AI.
    human.UnitsLost = 4;
    human.BuildingsKilled[1] = 7;
    human.CapturedBuildings.Populate_Unit_Count(700);
    human.CapturedBuildings.Increment_Unit_Total(-1);
    human.CapturedBuildings.Increment_Unit_Total(512);
    human.CapturedBuildings.Increment_Unit_Total(511);
    human.CapturedBuildings.Increment_Unit_Total(699);
    human.CapturedBuildings.Increment_Unit_Total(700);
    human.CapturedBuildings.Decrement_Unit_Total(700);
    Check(human.CapturedBuildings.Get_Unit_Count() == 700 && human.CapturedBuildings.Get_Unit_Total() == 3 &&
        human.CapturedBuildings.Get_All_Totals()[512] == 1 && human.CapturedBuildings.Get_All_Totals()[699] == 1,
        "statistics include 511, 512 and the last registered type only");
    auto bytes = StatisticsPacket(cfg, true, 123, 54, 200);
    if (bytes.size() >= 4) {
        PacketClass packet(bytes.data());
        unsigned value = 0;
        int local = -1;
        wchar_t title[45]{};
        char hash[255]{};
        int len = sizeof title;
        Check(packet.Get_Field("PLRS", value) && value == 2 && packet.Get_Field("MYID", local) && local == 0 &&
            packet.Get_Field("IDNO", value) && value == cfg.gameID && packet.Get_Field("BSP0", value) && value == 6 &&
            packet.Get_Field("CMP0", value) && value == 512 && packet.Get_Field("CMP1", value) && value == 256 &&
            packet.Get_Field("DURA", value) && value == 123 && packet.Get_Field("AFPS", value) && value == 54 &&
            packet.Get_Field("SCEN", title, len) && len == 90 && !wcscmp(title, cfg.mapName) &&
            packet.Get_Field("HASH", hash) && !strcmp(hash, cfg.mapHash),
            "statistics packet retains AI and converted players, skips both initial spectators and maps local ID");
        unsigned char counters[2800]{};
        len = sizeof counters;
        Check(packet.Get_Field("BLC0", counters, len) && len == 2800 && counters[2047] == 1 &&
            counters[2051] == 1 && counters[2799] == 1 &&
            human.CapturedBuildings.Get_All_Totals()[511] == 1,
            "statistics serializes counts in network order without mutating live trackers");
    } else Check(false, "statistics packet data");
    human.CapturedBuildings.Populate_Unit_Count(16385);
    human.CapturedBuildings.Increment_Unit_Total(16384);
    auto oversized = StatisticsPacket(cfg, true, 123, 54, 200);
    bool summary = false;
    if (oversized.size() >= 4 && oversized.size() <= UINT16_MAX) {
        PacketClass packet(oversized.data());
        int len = 4;
        unsigned value = 0;
        summary = packet.Get_Field("PLRS", value) && value == 2 && !packet.Get_Field("BLC0", &value, len);
    }
    Check(summary && human.CapturedBuildings.Get_Unit_Total() == 1,
        "oversized statistics keep match results without a wrapped field or loss in simulation");
    human.CapturedBuildings.Populate_Unit_Count(0);
    Check(!human.CapturedBuildings.Get_Unit_Total() && !human.CapturedBuildings.Get_Unit_Count(),
        "empty registry clears previous statistics");
    PlayerPtr = &watcher;
    bytes = StatisticsPacket(cfg, false, 0, 0, 200);
    if (bytes.size() >= 4) {
        PacketClass packet(bytes.data());
        unsigned value = 0;
        unsigned char finished = 1;
        Check(!packet.Get_Field("MYID", value) && packet.Get_Field("FINI", finished) && !finished &&
            packet.Get_Field("CMP1", value) && value == 8, "observer abort has no local combatant or winner");
    } else Check(false, "statistics abort data");
    const auto log = ClientResults(cfg, 54);
    Check(log.find("\xE9\x98\xBF: Loser\r\n") == 0 && log.find("Computer: Winner\r\n") != log.npos &&
        log.find(" Lost = 4\r\n Kills = 7\r\n") != log.npos &&
        log.find("Game loop finished. Average FPS = 54\r\n") != log.npos,
        "XNA result lines use UTF-8 lobby names, AI aliases and integer FPS");
    PlayerPtr = saved;

    // Use a private working directory so tests cannot retire real client logs.
    wchar_t cwd[32768];
    const auto n = GetCurrentDirectoryW(_countof(cwd), cwd);
    const auto dir = L"yr-stats-" + std::to_wstring(GetCurrentProcessId());
    if (!n || n >= _countof(cwd) || !CreateDirectoryW(dir.c_str(), nullptr) || !SetCurrentDirectoryW(dir.c_str())) {
        Check(false, "create isolated client results fixture");
        return;
    }
    auto read = [](const char* path) {
        std::string data(65536, '\0');
        FILE* f = nullptr;
        if (fopen_s(&f, path, "rb")) return std::string{};
        data.resize(fread(data.data(), 1, data.size(), f));
        fclose(f);
        return data;
    };
    Check(SaveStatisticsPacket(bytes) && read("stats.dmp") == bytes &&
        !SaveStatisticsPacket(std::string(65536, 'x')) && read("stats.dmp") == bytes,
        "statistics publishes a complete packet and rejects wrapped lengths");
    YR::Spawn::secondaryInstance=true;
    const auto secondFile="stats."+std::to_string(GetCurrentProcessId())+".dmp";
    Check(SaveStatisticsPacket("second") && read(secondFile.c_str())=="second" && read("stats.dmp")==bytes,
        "same-folder peer publishes its own packet only");
    DeleteFileA(secondFile.c_str());
    YR::Spawn::secondaryInstance=false;
    const auto configure = [](const wchar_t* path) {
        return WritePrivateProfileStringW(L"Settings", L"StatisticsLogFileName", path,
            L".\\Resources\\ClientDefinitions.ini") && ClientResultsRequested();
    };
    Check(CreateDirectoryW(L"Resources", nullptr) && !configure(L"..\\debug.log") &&
        configure(L"Debug\\debug.log"), "client result log uses only supported local names");
    WriteClientResults(cfg, 54);
    WriteClientResults(cfg, 55);
    auto contents = read("Debug\\debug.log");
    Check(contents.find(log) != contents.npos && contents.find("FPS = 55") == contents.npos,
        "client emits one result per match");
    FILE* file = nullptr;
    if (!fopen_s(&file, "Debug\\debug.log", "ab")) {
        fputs("preserve me\r\n", file);
        fclose(file);
    }
    Check(ClientResultsRequested(), "prepare consecutive client games");
    WriteClientResults(cfg, 60);
    contents = read("Debug\\debug.log");
    Check(contents.find("preserve me") != contents.npos && contents.find("FPS = 54") == contents.npos &&
        contents.find("FPS = 60") != contents.npos, "consecutive results preserve independent debug output");
    DeleteFileW(L"stats.dmp");
    DeleteFileW(L"Debug\\debug.log");
    DeleteFileW(L"Resources\\ClientDefinitions.ini");
    RemoveDirectoryW(L"Debug");
    RemoveDirectoryW(L"Resources");
    Check(SetCurrentDirectoryW(cwd) && RemoveDirectoryW(dir.c_str()), "remove isolated client results fixture");
}
