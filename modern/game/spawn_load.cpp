// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/spawn.h"
#include "geometry.h"
#include "loaddlg.h"
#include "globals.h"
#include "goptions.h"

namespace YR::Spawn {
bool LoadSaved(const Config& config)
{
    // Saved missions and skirmishes both arrive with a dummy spawnmap.ini.
    // The native loader obtains the actual game type from the same storage
    // handle as the version, layout and compressed scenario.
    if (!LoadOptionsClass().Load_File(config.saveGame))
        return Fail(L"Unable to load Saved Games\\*.SAV. Select a local campaign or skirmish save from this x64 build.");

    Options.GameSpeed = config.gameSpeed;
    Session.Options.GameSpeed = config.gameSpeed;
    return true;
}
}
