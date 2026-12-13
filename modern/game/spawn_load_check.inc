// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/spawn_save.h"

static void SpawnLoadChecks()
{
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
