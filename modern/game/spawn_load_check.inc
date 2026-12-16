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
    using YR::Spawn::SavePath;
    Check(SavePath("SAVE0001.SAV", true) == "Saved Games\\SAVE0001.SAV" &&
        SavePath("*.SAV", true) == "Saved Games\\*.SAV",
        "client launches enumerate and load from the same Saved Games directory");
    Check(SavePath("Maps\\Pack/ALL01md.sav", true) == "Saved Games\\ALL01md.sav",
        "campaign autosaves use the scenario basename in the client directory");
    Check(SavePath("SAVE0001.SAV", false) == "SAVE0001.SAV" &&
        SavePath("SAVEGAME.NET", true) == "SAVEGAME.NET" && SavePath("*.YRM", true) == "*.YRM",
        "standalone saves and non-save dialogs retain their original paths");
}
