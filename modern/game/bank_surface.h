// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bank_tiles.h"
#include "tube.hh"
#include "ground.hh"

namespace YR::BankPath::Tiles {
// Diagnostic terrain feed. Pack a neutral (height, land) sample.
// Zero is blocked. Per-batch costs are copied by value, never read
// from Ground by a worker.
static_assert(LAND_COUNT<256 && MAP_CELL_W==Side && MAP_CELL_H==Side);
inline int Sample(const CellClass& tile) {
    const auto land=tile.Land_Type();
    if (land<0 || land>=LAND_COUNT || tile.IsUnderBridge || tile.Ramp ||
        tile.Tube!=TUBE_NONE || tile.Overlay!=OVERLAY_NONE ||
        (tile.Passability!=PASSABLE_LAND && tile.Passability!=PASSABLE_WATER &&
        tile.Passability!=PASSABLE_BEACH) || !Map.In_Local_Radar(&tile)) return 0;
    return (int(static_cast<unsigned char>(tile.Height))<<8) | (int(land)+1);
}
inline int Read(int x,int y) {
    if (unsigned(x)>=Side || unsigned(y)>=Side) return 0;
    const int id=x+y*Side;
    const auto* tile=id<Map.Array.Length() ? Map.Array[id] : nullptr;
    return tile ? Sample(*tile) : 0;
}
inline void StartWorld() {
    world.BeginWorld();
    prepared=refreshes=0;
    observed=[](int x,int y) {
        ++refreshes;
        world.Update(x,y,Read(x,y));
    };
}
inline void EndWorld() {
    observed=nullptr;
    world.Reset();
    prepared=refreshes=0;
}
}
