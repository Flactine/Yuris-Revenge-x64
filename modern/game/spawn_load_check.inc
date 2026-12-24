// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/spawn_save.h"

static void SpawnLoadChecks()
{
    GameOptionsType options{};
    options.BuildOffAlly = true;
    options.MCVRedeploy = true;
    options.GameSpeed = 4;
    options.ScenarioIndex = 75;
    options.MPModeIndex = 9;
    IStreamPtr stream;
    GameOptionsType restored{};
    Check(SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) && options.Save(stream) &&
        SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) && restored.Load(stream) &&
        restored.BuildOffAlly && restored.MCVRedeploy && restored.GameSpeed == 4 &&
        restored.ScenarioIndex == -1 && restored.MPModeIndex == 9,
        "D9 game options restore ally building, redeploy and mode independently of scenario index");
    if (stream) {
        ULARGE_INTEGER truncated{};
        truncated.QuadPart = sizeof(unsigned) + sizeof(options) - 1;
        restored.GameSpeed = 6;
        Check(SUCCEEDED(stream->SetSize(truncated)) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
            !restored.Load(stream) && restored.GameSpeed == 6,
            "D9 truncated game options fail without publishing partial data");
    }
    using namespace YR::Spawn;
    Config cfg;
    std::wstring error;
    const std::string mission = "[Settings]\nScenario=spawnmap.ini\nIsSinglePlayer=yes\n";
    auto parse = [&](std::string_view text) { return ParseConfig(text, cfg, error); };
    Check(parse(mission) && cfg.autoSaveCount == 5 && cfg.autoSaveInterval == 7200 &&
        cfg.nextAutoSaveNumber == 0 && !cfg.disableSaveLoad, "client autosave defaults");
    AutoSaveRotation rotation;
    Check(parse(mission + "AutoSaveCount=3\nNextAutoSaveNumber=5\nAutoSaveInterval=30\n") &&
        !rotation.Due(cfg, 1, 0) && !rotation.Due(cfg, 1, 29) && rotation.Due(cfg, 1, 30) == 3,
        "autosave starts from normalized zero-based slot");
    Check(!rotation.Due(cfg, 1, 30) && !rotation.Due(cfg, 1, 31) && rotation.Due(cfg, 1, 60) == 3,
        "failed autosave retries the same slot only after a full interval");
    rotation.Saved(cfg);
    Check(rotation.Due(cfg, 1, 90) == 1, "successful autosave wraps the ring");
    rotation.Saved(cfg);
    Check(!rotation.Due(cfg, 2, 4500) && !rotation.Due(cfg, 2, 4529) && rotation.Due(cfg, 2, 4530) == 2,
        "loading a later frame resets the timer but retains the next slot");
    Check(!rotation.Due(cfg, 3, 50) && !rotation.Due(cfg, 3, 79) && rotation.Due(cfg, 3, 80) == 2,
        "rewinding via load cannot cause immediate autosave");
    Check(parse("[Settings]\nScenario=spawnmap.ini\nAutoSaveCount=0\n") && !rotation.Due(cfg, 3, 99999) &&
        parse(mission + "AutoSaveInterval=0\n") && !rotation.Due(cfg, 3, 99999) &&
        parse(mission + "DisableSaveLoad=yes\n") && !rotation.Due(cfg, 3, 99999),
        "disable autosave by slot count, interval or no-save mode");
    Check(!parse(mission + "AutoSaveCount=-1\n") && !parse(mission + "AutoSaveInterval=2147483648\n") &&
        !parse(mission + "NextAutoSaveNumber=-2\n"), "invalid autosave settings are not published");
    AutoSaveRotation loaded;
    Check(parse("[Settings]\nLoadSaveGame=yes\nSaveGameName=GAME.SAV\nDisableSaveLoad=yes\n") &&
        !loaded.Due(cfg, 4, 700) && loaded.Due(cfg, 4, 7900) == 1, "explicit client load bypasses no-save mode");
    cfg.mode = Mode::Network;
    Check(!loaded.Due(cfg, 4, 15100), "network sessions never emit offline autosaves");

    NetworkSaveSchedule schedule;
    cfg.disableSaveLoad = false;
    cfg.autoSaveInterval = 10;
    cfg.autoSaveCount = 0;
    schedule.Begin(17, 900);
    Check(SavePath("SAVEGAME.NET", &cfg) == "Saved Games\\SAVEGAME.NET" &&
        SavePath("SVGM_012.net", &cfg) == "Saved Games\\SVGM_012.net" &&
        !schedule.Due(cfg, 17, 909) && schedule.Due(cfg, 17, 910),
        "restored network interval uses the saved frame and ignores offline rotation");
    schedule.pending = true;
    Check(schedule.Due(cfg, 17, 913) && !schedule.Due(cfg, 17, 920) && schedule.Due(cfg, 17, 923),
        "manual network save restarts the automatic interval");
    schedule.pending = true;
    Check(schedule.Due(cfg, 17, 933) && !schedule.Due(cfg, 17, 933), "one write for simultaneous requests");
    cfg.autoSaveInterval = 0;
    schedule.pending = true;
    Check(schedule.Due(cfg, 17, 934) && !schedule.Due(cfg, 17, 999), "manual-only network saves");
    schedule.pending = true;
    schedule.nextNumber = 41;
    schedule.Begin(18, 0);
    Check(schedule.nextNumber == -1 && !schedule.Due(cfg, 18, 1), "no stale save across games");
    cfg.disableSaveLoad = true;
    schedule.pending = true;
    Check(!schedule.Due(cfg, 18, 2) && !schedule.pending, "disabled network save discarded");
    cfg.disableSaveLoad = false;
    strcpy_s(cfg.replayFile, "replay.yrrp");
    schedule.pending = true;
    Check(!schedule.Due(cfg, 18, 3), "replays never write network saves");

    Check(parse(mission) && !strcmp(cfg.savedGameDir, "Saved Games"), "default saved-game directory");
    Check(SavePath("SAVE0001.SAV", &cfg) == "Saved Games\\SAVE0001.SAV" &&
        SavePath("*.SAV", &cfg) == "Saved Games\\*.SAV",
        "client launches enumerate and load from the same Saved Games directory");
    Check(SavePath("Maps\\Pack/ALL01md.sav", &cfg) == "Saved Games\\ALL01md.sav",
        "campaign autosaves use the scenario basename in the client directory");
    Check(SavePath("SAVE0001.SAV", nullptr) == "SAVE0001.SAV" &&
        SavePath("SAVEGAME.NET", &cfg) == "SAVEGAME.NET" && SavePath("*.YRM", &cfg) == "*.YRM",
        "standalone saves and non-save dialogs retain their original paths");

    const std::string load = "[Settings]\nLoadSaveGame=1\nSaveGameName=GAME.SAV\nSavedGameDir=";
    const auto folder = YR::Unicode::Utf8(L"Mods\\\u66d9\u5149 \u4e4b\u6218");
    Check(parse(load + folder + "/") && SavePath(cfg.saveGame, &cfg) == folder + "\\GAME.SAV" &&
        SavePath("*.SAV", &cfg) == folder + "\\*.SAV" &&
        SavePath("Maps/Pack/Auto.SAV", &cfg) == folder + "\\Auto.SAV",
        "nested UTF-8 save folder for explicit load, enumeration and autosave");
    Check(parse(mission + "SavedGameDir=Profiles/Player 1/\n") &&
        SavePath("Game.sav", &cfg) == "Profiles\\Player 1\\Game.sav", "normalize client separators");
    for (const char* path : {"..", ".", "Profiles/../outside", "\\\\host\\dir", "D:\\Save",
             "/absolute", "a//b", "a/CON", "a/LPT2.ext", "a/space /b", "a/*.sav", "NUL/"})
        Check(!parse(load + path) && error.find(L"SavedGameDir") != error.npos, "invalid save directory");
    Check(!parse(load + std::string(260, 's')), "oversized save directory rejected without truncation");

    // Use an exclusively created fixture under the test working directory.
    const auto root = L"spawn-save-check-" + std::to_wstring(GetCurrentProcessId());
    const auto child = root + L"\\\u5b58\u6863";
    const auto nested = child + L"\\Slot 1";
    const bool owned = CreateDirectoryW(root.c_str(), nullptr) != FALSE;
    Check(owned, "create private save path fixture");
    if (owned) {
        Check(parse(load + YR::Unicode::Utf8(nested)) && CheckSaveDirectory(cfg, false) &&
            GetFileAttributesW(child.c_str()) == INVALID_FILE_ATTRIBUTES &&
            CheckSaveDirectory(cfg, true) && CheckSaveDirectory(cfg, true) &&
            GetFileAttributesW(nested.c_str()) != INVALID_FILE_ATTRIBUTES,
            "only saving creates missing folders, repeat saves reuse them");
        RemoveDirectoryW(nested.c_str());
        RemoveDirectoryW(child.c_str());
        RemoveDirectoryW(root.c_str());
    }
}
