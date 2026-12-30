// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/ecs/area_hits.h"
#include <cstdint>

namespace YR::ECS::DebrisTurn {
// The impact cell is a mutable intrusive list. Gather before the first hit,
// then validate each registration in encounter order. The contact point is
// the victim's position for VXL and its center for SHP.
template<class Point, class Deliver>
inline bool Contacts(ObjectClass* first, const Coord& origin, int radius, Point&& point, Deliver&& deliver) {
    if (!first || radius < 0) return true;
    AreaHits hits;
    for (auto* victim = first; victim; victim = victim->Next) {
        const auto at = point(*victim);
        const auto dx = int64_t(origin.X) - at.X, dy = int64_t(origin.Y) - at.Y;
        const auto distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        if (distance <= radius) hits.Add(victim, int(distance), -1);
    }
    for (int i = 0; i < hits.Count(); ++i) {
        auto* victim = hits[i].LiveTarget();
        if (victim && !deliver(*victim, hits[i].Distance)) return false;
    }
    return true;
}
}
