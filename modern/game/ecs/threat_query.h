// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "map.h"
#include "cell.h"

namespace YR::ECS {
inline bool WaterOrBeach(const CellClass& tile) {
    const auto land = tile.Land_Type();
    return land == LAND_WATER || land == LAND_BEACH;
}

// One synchronous Greatest_Threat call. No cell or object pointer survives
// a visit. The native ring walk still owns ties, walls and early exits.
class ThreatWindow {
    const bool interior;
public:
    static bool Interior(const MapClass& map, Cell center, int range) {
        // The last ring has radius range-1. Bound it before multiplying
        // or narrowing coordinates, even for extremely large mod ranges.
        if (range <= 0 || range > MAP_CELL_W / 2 || map.Array.Length() < MAP_CELL_TOTAL) return false;
        const int radius = range - 1;
        const int x = center.X, y = center.Y;
        if (x < radius || y < radius || x + radius >= MAP_CELL_W || y + radius >= MAP_CELL_H) return false;
        // MapClass::In_Radar uses x+y and x-y. Each varies by at most
        // twice the radius, with only the upper sum boundary inclusive.
        const int span = 2 * radius;
        const int width = map.PlayRect.Width;
        return x + y - span > width && x + y + span <= width + 2 * map.PlayRect.Height &&
               x - y + span < width && y - x + span < width;
    }

    ThreatWindow(const MapClass& map, Cell center, int range)
        : interior(Interior(map, center, range)) {}

    const CellClass* Lookup(const MapClass& map, Cell cell) const {
        if (interior) {
            if (const auto* tile = map.Array[cell.X + cell.Y * MAP_CELL_H]) return tile;
            // A sparse map must still publish InvalidCell.CellID.
        } else if (!map.In_Radar(cell)) return nullptr;
        return &map[cell];
    }
};
} // namespace YR::ECS
