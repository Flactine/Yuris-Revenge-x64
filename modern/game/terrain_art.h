// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "_convert.h"
#include "cell.h"
#include "globals.h"
#include "lightcon.h"
#include "terrtype.h"
#include "vector.h"

namespace YR::Display {

inline constexpr int OreDrillLift = 16;

// Preserve an unowned tile as such. The sprite provider chooses the viewer's
// color scheme only when a palette actually requests a remap.
inline HouseClass* Terrain_Owner(const CellClass& cell)
{
    return unsigned(cell.Owner) < unsigned(Houses.Count()) ? Houses[cell.Owner] : nullptr;
}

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
