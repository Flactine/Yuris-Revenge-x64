// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_coord.hpp"
#include "techno_ref_api.h"

namespace YRpp::Space {
// One pass, x first, then y. Stop at the first failed visit. Returned cell
// positions double as bit indices in YR_AreaSnapshotV1, even for sparse maps.
template<class Visit>
bool VisitSquare(CellStruct center, int32_t radius, Visit&& visit) {
    if (uint32_t(radius) > YR_AREA_RADIUS || center.X < INT16_MIN + radius ||
        center.X > INT16_MAX - radius || center.Y < INT16_MIN + radius ||
        center.Y > INT16_MAX - radius) return false;
    unsigned pos = 0;
    for (int x = -radius; x <= radius; ++x)
        for (int y = -radius; y <= radius; ++y)
            if (!visit(CellStruct{center.X + x, center.Y + y}, pos++)) return false;
    return true;
}

// Raid staging: exclude the site, preserve first equal-distance candidate.
// Acquire only after a previous destination is absent or invalid. Resolution
// owns the native movement, bridge, zone and obstruction checks.
template<class Resolve>
auto NearestStagingCell(CellStruct from, CellStruct center, Resolve&& resolve) {
    decltype(resolve(center)) best{};
    if (from.X < INT16_MIN || from.X > INT16_MAX || from.Y < INT16_MIN || from.Y > INT16_MAX)
        return best;
    int64_t shortest = INT64_MAX;
    VisitSquare(center, 3, [&](CellStruct at, unsigned) {
        if (at == center) return true;
        const int64_t dx = from.X - at.X, dy = from.Y - at.Y;
        const auto d = dx*dx + dy*dy;
        if (d < shortest) {
            if (const auto candidate = resolve(at)) {
                best = candidate;
                shortest = d;
            }
        }
        return shortest != 0;
    });
    return best;
}
} // namespace YRpp::Space
