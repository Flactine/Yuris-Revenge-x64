// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "_convert.h"
#include "cell.h"
#include "lightcon.h"
#include "terrtype.h"

namespace YR::Display {

inline constexpr int OreDrillLift = 16;

struct TerrainArt {
    ConvertClass* drawer;
    int brightness;
    int lift;
};

// The ore drill is a TerrainType, but its SHP uses the object palette.
inline TerrainArt Terrain_Art(const TerrainTypeClass& type, const CellClass& cell)
{
    if (type.IsTiberiumSpawn)
        return {TiberiumDrawer ? TiberiumDrawer : cell.Drawer, cell.Brightness, OreDrillLift};
    return {cell.Drawer, cell.TileBrightness, 0};
}

} // namespace YR::Display
