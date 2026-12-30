// SPDX-License-Identifier: GPL-3.0-or-later
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

namespace YR::ECS::TerrainTurn {
// Resource emitters are active by definition. Ask the extension only for
// animated scenery that would otherwise stay out of the logic layer.
template<class Query>
inline bool OnPlacement(bool resource, bool animated, Query&& requested) {
    return resource || (animated && requested());
}

// An idle animated tree is still a synchronized random consumer, including
// probability zero. Take the remainder first so INT_MIN is well defined.
template<class Clock, class Type, class Random>
inline bool Advance(Clock& clock, const Type& type, Random& random) {
    if (type.IsAnimated && clock.Fetch_Rate() == 0) {
        const int tail = random() % 1000000;
        const double roll = (tail < 0 ? -tail : tail) / 1000000.0;
        if (roll < type.AnimationProbability) {
            clock.Set_Stage(0);
            clock.Set_Rate(type.AnimationRate);
        }
    }
    return clock.Graphic_Logic();
}

// Keep the old two-way selection for complete rules. An empty list cannot
// ignite a tree, and a single definition is used for both draws.
inline int FireSlot(int count, int draw) {
    return count < 1 ? -1 : count == 1 ? 0 : draw & 1;
}
}
