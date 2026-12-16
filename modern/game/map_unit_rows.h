// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "unit.h"
#include <vector>

namespace YR {
// [Units] follower numbers address source rows, including failed placements.
// Cargo and other units created during Unlimbo never acquire a row.
struct MapUnitRow {
    UnitClass *unit = nullptr;
    int follower = -1;
    int chain = -1;

    static void Link(std::vector<MapUnitRow> &rows)
    {
        const int count = static_cast<int>(rows.size());
        for (int start = 0; start < count; ++start) {
            int i = start;
            while (i >= 0 && i < count && rows[i].unit && rows[i].chain < 0) {
                auto &row = rows[i];
                row.chain = start;
                const int next = row.follower;
                // A circular train never terminates in the movement code.
                auto *car = next >= 0 && next < count && rows[next].chain != start
                    ? rows[next].unit : nullptr;
                row.unit->FollowingMe = car;
                if (!car) break;
                car->IsFollowing = true;
                i = next;
            }
        }
    }
};
}
