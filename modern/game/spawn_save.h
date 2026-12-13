// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/spawn.h"
#include <cstring>

namespace YR::Spawn {
inline constexpr char SaveDirectory[] = "Saved Games";

// CnCNet lists only top-level .SAV files and sends the basename in spawn.ini.
// A campaign's automatic save can derive from a scenario in a subdirectory.
inline std::string SavePath(const char* name, bool spawned = Enabled())
{
    if (!name) return {};
    const auto dot = strrchr(name, '.');
    if (!spawned || !dot || _stricmp(dot, ".sav") != 0) return name;
    std::string path(name);
    const auto slash = path.find_last_of("\\/");
    if (slash != std::string::npos) path.erase(0, slash + 1);
    return std::string(SaveDirectory) + "\\" + path;
}
}
