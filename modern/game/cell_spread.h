// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include "map.h"
#include "game/ecs/area_hits.h"
#include <algorithm>

namespace Unsorted { extern Cell CellSpreadTable[]; }

namespace AreaDamage {
// No two cells in the map array are farther apart in the cell metric.
constexpr int MaxRadius = MAP_CELL_W + MAP_CELL_H / 2;
inline int Radius(float spread) {
    if (!(spread > 0)) return 0;
    return spread >= MaxRadius ? MaxRadius : static_cast<int>(spread + 0.99);
}

// max(|x|,|y|) + floor(min(|x|,|y|)/2) <= r. Subtract the previous
// row span to emit only the two short runs that belong to this ring.
constexpr int Width(int r, int y) {
    return (std::min)(r - y / 2, 2 * (r - y) + 1);
}

class Cells {
    Cell center;
    int radius;
    int index, end;
    int ring, y, x, outer, inner;
public:
    explicit Cells(Cell origin, int last, int first = 0)
        : center(origin), radius((std::min)(last, MaxRadius)),
          index(first <= 0 || first > 10 ? 0 : MapClass::RadiusCount[first - 1]),
          end(last < 0 || first > 10 ? 0 : MapClass::RadiusCount[(std::min)(10, last)]),
          ring((std::max)(11, first)), y(-ring), x(1), outer(0), inner(-1) {}

    bool Next(Cell& cell) {
        // Rings 0..10 preserve the native order. Ring 11 contains duplicate offsets.
        while (index < end) {
            cell = center + Unsorted::CellSpreadTable[index++];
            if (unsigned(cell.X) < MAP_CELL_W && unsigned(cell.Y) < MAP_CELL_H) return true;
        }
        while (ring <= radius) {
            if (x > outer) {
                if (y > ring) {
                    if (++ring > radius) return false;
                    y = -ring;
                }
                int ay = y < 0 ? -y : y;
                outer = Width(ring, ay);
                inner = ay == ring ? -1 : Width(ring - 1, ay);
                x = -outer;
                ++y;
            }
            if (x == -inner && inner >= 0) x = inner + 1;
            cell = Cell(center.X + x++, center.Y + y - 1);
            if (unsigned(cell.X) < MAP_CELL_W && unsigned(cell.Y) < MAP_CELL_H) return true;
        }
        return false;
    }
};

// Keep the spatial API available to existing particle and test callers.
using Hit = YR::ECS::AreaHit;
using Hits = YR::ECS::AreaHits;
}
