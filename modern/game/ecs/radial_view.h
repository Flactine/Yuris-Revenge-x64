// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "tactical_links.h"
#include <climits>
#include <cstdint>

namespace YR::ECS {
struct RadialRing {
    LinkPixel center;
    int radius, tick;
    LinkColor color;
    bool sweep, shade;
};
static_assert(std::is_trivially_copyable_v<RadialRing> && sizeof(RadialRing) <= 32);

struct RadialPulse {
    int level{}, step{10};
    int Next() noexcept
    {
        level += step;
        if (level >= 100) step = -10;
        else if (level <= 0) step = 10;
        return level;
    }
};

// Ties use the native truncated cell metric, not squared distance. If more
// than eight sites tie, resubmit from the same ordered type projection.
// Retain the first pass only numerically, without native references.
struct NearestRings {
    static constexpr int Inline = 8;
    int slots[Inline];
    int nearest{INT_MAX}, count{};

    void Consider(int slot, int distance, int range) noexcept
    {
        if (distance > 2LL * range || distance > nearest) return;
        if (distance < nearest) {
            nearest = distance;
            count = 0;
        }
        if (count < Inline) slots[count] = slot;
        ++count;
    }
    bool Overflow() const noexcept { return count > Inline; }
};
} // namespace YR::ECS
