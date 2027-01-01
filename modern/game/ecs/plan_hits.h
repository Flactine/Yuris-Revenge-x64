// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <new>
#include <vector>

namespace YR::ECS {
// Per-image, in planning graph order. No event, target, node or actor
// address survives the drawing scope. Slot numbers expire on compaction.
struct PlanHits {
    struct Head {
        int x, y, slot, id, leader, house;
        bool listed;
        bool Contains(int px, int py) const noexcept
        {
            // Lead_Rect is 8x8 and Lead_Box_Rect inflates every edge by 4.
            return unsigned(px) - unsigned(x) + 8u < 16u && unsigned(py) - unsigned(y) + 8u < 16u;
        }
    };
    std::vector<Head> heads;
    std::uint64_t graph{};
    bool failed{};

    void Reset() noexcept
    {
        heads.clear();
        graph = 0;
        failed = false;
    }
    void Discard() noexcept
    {
        heads.clear();
        failed = true;
    }
    void Add(std::uint64_t generation, Head head) noexcept
    {
        if (failed) return;
        if (!heads.empty() && graph != generation) { Discard(); return; }
        graph = generation;
        try {
            heads.push_back(head);
        } catch (const std::bad_alloc&) {
            // Ignore a partial graph. Actor selection remains available.
            Discard();
        }
    }
};
} // namespace YR::ECS
