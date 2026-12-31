// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include <cstdint>
#include <memory>
#include <new>
#include <utility>

namespace YR::Display {

// The same merge policy applies both before the draw and to its deferred
// requests. Compact in the original order once, rather than shifting the tail
// after every covered area. Return false when the caller still needs to append.
template<class List, class Box>
bool MergeTerrainArea(List& list, int& count, const Box& area, bool refresh) noexcept
{
    const auto pixels = [](const auto& r) { return std::int64_t(r.Width) * r.Height; };
    int keep = 0, best = -1;
    std::int64_t least = INT64_MAX;
    for (int i = 0; i < count; ++i) {
        const auto& entry = list[i];
        const auto& rect = entry.Area;
        const auto overlap = Intersect(rect, area);
        if (overlap.Width > 0 && overlap.Height > 0) {
            if (overlap == area) {
                if (!refresh || entry.IsToRefreshShroud) {
                    if (keep != i) {
                        // Earlier removals still apply on the early return.
                        for (; i < count; ++i) list[keep++] = list[i];
                        count = keep;
                    }
                    return true;
                }
            } else if (overlap == rect) {
                if (refresh || !entry.IsToRefreshShroud) continue;
            } else {
                // Native Union is asymmetric: score old/new, commit new/old.
                const auto size = pixels(Union(rect, area));
                if (size < pixels(rect) + pixels(area) && size < least) {
                    least = size;
                    best = keep;
                }
            }
        }
        if (keep != i) list[keep] = entry;
        ++keep;
    }
    count = keep;
    if (best < 0) return false;
    auto& target = list[best];
    target.Area = Union(area, target.Area);
    target.IsToRefreshShroud = refresh || target.IsToRefreshShroud;
    return true;
}

// After depth clearing starts, changes to the live list could reach only a
// suffix of the passes and would then be erased with the consumed requests.
// Collect only such late writes. The normal list is neither copied nor moved.
template<class Box, class Stamp>
class TerrainRequests {
public:
    static constexpr int Limit = 128;
    struct Region { Box Area; bool IsToRefreshShroud; };
    struct Tile { std::int16_t x, y; };
    struct Batch {
        Stamp stamp;
        Region areas[Limit];
        Tile tiles[Limit];
        int rectangles{}, cells{};
    };

    explicit TerrainRequests(bool enabled, std::uint64_t world) noexcept : epoch(world)
    {
        if (!enabled) return;
        if (active) {
            // A nested draw can also clear or shift the shared native queues.
            // Do not let its requests follow a different camera back out.
            active->Cancel();
            return;
        }
        active = this;
    }
    TerrainRequests(const TerrainRequests&) = delete;
    TerrainRequests& operator=(const TerrainRequests&) = delete;
    ~TerrainRequests() { if (active == this) active = nullptr; }

    static TerrainRequests* Current() noexcept { return active; }
    void Cancel() noexcept { lost = true; }

    void Register(const Stamp& stamp, const Box& box, bool shroud) noexcept
    {
        if (!Open(stamp)) return;
        if (MergeTerrainArea(writing->areas, writing->rectangles, box, shroud)) return;
        if (writing->rectangles == Limit) return Cancel();
        writing->areas[writing->rectangles++] = {box, shroud};
    }
    void Flag(const Stamp& stamp, std::int16_t x, std::int16_t y) noexcept
    {
        if (!Open(stamp)) return;
        if (writing->cells == Limit) return Cancel();
        writing->tiles[writing->cells++] = {x, y};
    }

    // Finish after the last consumer and reset, before the camera advances.
    // A caller must invalidate the base if any request cannot be recovered.
    template<class CurrentStamp, class Publish>
    bool Finish(CurrentStamp now, Publish publish)
    {
        if (active != this) return true;
        active = nullptr;
        if (lost) return false;
        if (!writing) return true;
        if (now() != writing->stamp) return false;
        // Keep this batch private in case an allocation or callback starts
        // another paint. The receiver will own separate scratch storage.
        auto batch = std::move(spare);
        writing = nullptr;
        const bool ok = publish(static_cast<const Batch&>(*batch));
        if (!spare) spare = std::move(batch);
        return ok;
    }

private:
    bool Open(const Stamp& stamp) noexcept
    {
        if (active != this || lost) return false;
        if (!writing) {
            if (!spare) spare.reset(new(std::nothrow) Batch);
            if (!spare || epoch != stamp.audience.world) {
                lost = true;
                return false;
            }
            writing = spare.get();
            writing->stamp = stamp;
            writing->rectangles = writing->cells = 0;
        } else if (writing->stamp != stamp) {
            lost = true;
            return false;
        }
        return true;
    }

    inline static thread_local TerrainRequests* active{};
    inline static thread_local std::unique_ptr<Batch> spare;
    std::uint64_t epoch;
    Batch* writing{};
    bool lost{};
};

} // namespace YR::Display
