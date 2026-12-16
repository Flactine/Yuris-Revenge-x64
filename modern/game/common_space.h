// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_scenario.h"
#include "geometry.h"
#include "map.h"
#include "cell.h"

namespace YR::Common::Space {
// Storage bounds and the playable diamond are distinct. Never alias the
// next row or update Map.InvalidCell during a failed lookup.
inline const CellClass* Lookup(const MapClass& map, Cell cell) {
    if (!YR::Common::Detail::OnThread()) return nullptr;
    if (unsigned(cell.X) >= MAP_CELL_W || unsigned(cell.Y) >= MAP_CELL_H) return nullptr;
    const int index = cell.X + cell.Y * MAP_CELL_H;
    return index < map.Array.Length() ? map.Array[index] : nullptr;
}
inline const CellClass* Lookup(const MapClass& map, Coord point) {
    if (unsigned(point.X) >= MAP_CELL_W * CELL_LEPTON_W ||
        unsigned(point.Y) >= MAP_CELL_H * CELL_LEPTON_H) return nullptr;
    return Lookup(map, point.As_Cell());
}
inline bool Passable(const CellClass& tile, SpeedType speed, int zone = -1,
    MZoneType mode = MZONE_NORMAL, int height = -1, bool checkBridge = true) {
    if (!YR::Common::Detail::OnThread()) return false;
    return unsigned(speed) < SPEED_COUNT && tile.Is_Clear_To_Move(speed, false, false, zone, mode, height, checkBridge);
}
// The native landing-zone test uses the top surface when a deck exists.
// Callers with an explicit level may request the ground beneath it.
inline bool LandingClear(const CellClass& tile, SpeedType speed, bool deck) {
    if (!YR::Common::Detail::OnThread()) return false;
    if (deck && !tile.IsUnderBridge) return false;
    return Passable(tile, speed, -1, MZONE_NORMAL,
        tile.Height + (deck ? BRIDGE_CELL_HEIGHT : 0), true);
}
inline const CellClass* Landing(const MapClass& map, Coord point, SpeedType speed, bool deck) {
    const auto* tile = Lookup(map, point);
    return tile && map.In_Radar(point) && LandingClear(*tile, speed, deck) ? tile : nullptr;
}
} // namespace YR::Common::Space
