// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

#include "game/spawn.h"
#include "game/client_assets.h"
#include <string_view>

static void SpawnConfigChecks()
{
    using namespace YR::Spawn;
    char suffix[3]{};
    char theater[16];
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
    Check(parse("\xef\xbb\xbf[Settings]\r\nScenario=spawnmap.ini\r\nName=\xe7\x8e\xa9\xe5\xae\xb6\r\n"
                "PlayerCount=1\nSide=1\nColor=2\nAIPlayers=2\nSeed=-1\nGameSpeed=1\nShortGame=True\n"
                "Credits=15000\nTechLevel=8\nUnitCount=5\nMCVRedeploy=no\nCrates=Yes\n"
                "[HouseHandicaps]\nMulti2=2\nMulti3=0\n[HouseCountries]\nMulti2=0\nMulti3=2\n"
                "[HouseColors]\nMulti2=0\nMulti3=5\nMulti4=9\n[Multi1_Alliances]\nHouseAllyTwo=1\n"
                "[Multi2_Alliances]\nHouseAllyOne=0\n[SpawnLocations]\nMulti1=0\nMulti2=1") &&
        cfg.mode == Mode::Skirmish && cfg.seed == UINT32_MAX && cfg.aiPlayers == 2 &&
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
    Check(parse("[Settings]\nScenario=spawnmap.ini\nPlayerCount=1\nProtocol=0\nFrameSendRate=2\n"
                "AIPlayers=7\nAIDifficulty=2\nSeed=4294967295\n[IsSpectator]\nMulti1=1\n"
                "[HandicapDifficulty]\nMulti8=0\n[SpawnLocations]\nMulti2=7\nMulti8=7\n") &&
        cfg.slots[0].spectator && cfg.slots[0].allies == 0 && cfg.slots[1].difficulty == 2 &&
        cfg.slots[7].difficulty == 0 && cfg.slots[1].start == 7 && cfg.slots[7].start == 7,
        "spawn accepts an offline observer, full roster, handicap override, stacked starts and protocol defaults");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nIsSinglePlayer=Yes\nCampaignID=-1\nGameSpeed=3\n"
                "ReadMissionSection=yes\nDifficultyModeHuman=2\nDifficultyModeComputer=0\n"
                "EnableReplayRecording=True\n[ALL01.MAP]\nLS800BkgdName=loading.shp\n") &&
        cfg.mode == Mode::Mission && cfg.humanDifficulty == 2 && cfg.computerDifficulty == 0 &&
        cfg.aiPlayers == 0 && cfg.campaignID == -1 && cfg.gameSpeed == 3 &&
        !strcmp(cfg.missionSection, "ALL01.MAP"), "spawn mission finds original section after the client copies the map");
    Check(parse("[Settings]\nScenario=Maps\\ALL02.MAP\nIsSinglePlayer=1\nReadMissionSection=1\n"
                "[OTHER.MAP]\nBriefing=wrong\n[Maps\\ALL02.MAP]\nBriefing=right\n") &&
        !strcmp(cfg.missionSection, "Maps\\ALL02.MAP"), "spawn mission prefers the exact scenario section");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nSaveGameName=SAVE0001.SAV\nLoadSaveGame=Yes\n"
                "CustomMissionID=777\nReadMissionSection=Yes\n[MY.MAP]\nLS800BkgdPal=custom.pal\n") &&
        cfg.mode == Mode::Load && !strcmp(cfg.saveGame, "SAVE0001.SAV") && cfg.customMissionID == 777 &&
        !strcmp(cfg.missionSection, "MY.MAP"), "spawn loads save metadata without relying on IsSinglePlayer or the stub map");
    auto rejected = [&](const char* extra) {
        return !parse(std::string("[Settings]\nScenario=spawnmap.ini\n") + extra) && !error.empty();
    };
    Check(rejected("PlayerCount=2") && rejected("[Other1]\nName=second") && rejected("ForceMultiplayer=True") &&
        rejected("[Tunnel]\nPort=5000") && rejected("ReplayFile=x.yrpl"),
        "spawn refuses network and playback requests before launching an offline scenario");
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
}
