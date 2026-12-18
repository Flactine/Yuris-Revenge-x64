// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "_map.h"
#include "cell.h"

namespace YR::Terrain {
enum class Change { Pickup, Damage, Removal };

// Called after the final overlay/tile writes, before later movement queries.
// Fresh_Map builds the zone tables from scratch during map initialization.
inline void Refresh(CellClass& cell, Change change)
{
    if (&cell == &InvalidCell || !Map.CellZones || !Map.CellSubzones || Map.CellZoneCount <= 0) return;
    const auto& zone = Map.CellZones[Map.Get_Cell_Zone_Index(cell.CellID)];
    const auto passability = zone.Passability;
    const auto height = zone.Height;
    cell.Recalc_Attributes(-1);

    // Crates and flags only need the original tile properties restored.
    // Deck links are maintained by the existing span code. Avoid rebuilding
    // pathfinding regions for a purely visual damage frame.
    if (change == Change::Pickup || (passability == zone.Passability && height == zone.Height) ||
        !Map.Zones[MZONE_NORMAL] || !Map.In_Radar(cell.CellID)) return;

    if (change == Change::Damage)
        Map.Update_Cell_Zone_Constructively(cell.CellID);
    else
        Map.Update_Cell_Zone(cell.CellID);
    Map.Update_Cell_Subzones(cell.CellID);
}

// Recursive bridge routines may leave a neighbor intact, advance its damage
// frame, or remove the deck. Finish once before the tile transition code.
struct BridgeNeighbor {
    CellClass& cell;
    const OverlayType overlay = cell.Overlay;
    const unsigned char frame = cell.OverlayData;
    ~BridgeNeighbor() {
        if (cell.Overlay != overlay || cell.OverlayData != frame)
            Refresh(cell, cell.Overlay == OVERLAY_NONE ? Change::Removal : Change::Damage);
    }
};
}
