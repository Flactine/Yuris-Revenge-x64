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

    Check(SavePath("SAVE0001.SAV", true) == "Saved Games\\SAVE0001.SAV" &&
        SavePath("*.SAV", true) == "Saved Games\\*.SAV",
        "client launches enumerate and load from the same Saved Games directory");
    Check(SavePath("Maps\\Pack/ALL01md.sav", true) == "Saved Games\\ALL01md.sav",
        "campaign autosaves use the scenario basename in the client directory");
    Check(SavePath("SAVE0001.SAV", false) == "SAVE0001.SAV" &&
        SavePath("SAVEGAME.NET", true) == "SAVEGAME.NET" && SavePath("*.YRM", true) == "*.YRM",
        "standalone saves and non-save dialogs retain their original paths");
}
