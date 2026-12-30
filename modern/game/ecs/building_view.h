// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world_lifetime.h"
#include <bit>
#include <cstdint>
#include <vector>

namespace YR::ECS {
// The selectable uses PositionCoord. The shadow uses virtual Render_Coord,
// usually half a cell away. Cache only its absolute projection, never a
// camera offset, sprite, viewer decision or entity pointer.
struct BuildingRenderOrigin {
    int x{}, y{}, z{}, px{}, py{};
    bool ready{};

    template<class World, class Project>
    auto Absolute(const World& anchor, Project&& project) {
        using Pixel = decltype(project(anchor));
        if (ready && x == anchor.X && y == anchor.Y && z == anchor.Z)
            return Pixel{px, py};
        const auto pixel = project(anchor);
        *this = {anchor.X, anchor.Y, anchor.Z, pixel.X, pixel.Y, true};
        return pixel;
    }
};

// Host-only. Slots are in the native Buildings order, never pointer order.
// No identity, visibility, ownership or surface survives in this projection.
// The candidate rectangle is conservative. The consumer still applies all
// current eligibility, fog and pixel tests on every use.
struct BuildingArea {
    std::int64_t left, top, right, bottom;
    bool Contains(int x, int y) const noexcept
    {
        return x >= left && x <= right && y >= top && y <= bottom;
    }
    bool Covers(const BuildingArea& r) const noexcept
    {
        return left <= r.left && top <= r.top && right >= r.right && bottom >= r.bottom;
    }
};

class BuildingView {
    struct Entry { int slot, x, y; BuildingRenderOrigin origin; };
    static constexpr int Limit = 65536;
    static constexpr int Travel = 256;
    std::vector<Entry> entries;
    BuildingArea area{};
    std::uint64_t lifetime{};
    int size{};
    bool busy{}, valid{}, collecting{};
public:
    void Invalidate() noexcept { valid = collecting = false; }

    // The first (or invalidated) pass publishes while performing the normal
    // native walk. No separate fill pass, per-frame allocation or world copy.
    // Returning the next native slot allows an invalidation during submit to
    // resume at exactly the same position as the original for-loop.
    template<class Project, class Submit>
    int Visit(BuildingArea requested, int count, Project&& project, Submit&& submit)
    {
        if (busy || count < 1 || count > Limit ||
            requested.left > requested.right || requested.top > requested.bottom) return 0;
        busy = true;
        struct Scope {
            BuildingView& view;
            ~Scope() { view.busy = view.collecting = false; }
        } reset{*this};
        const auto current = WorldLifetime();
        if (valid && current == lifetime && count == size && area.Covers(requested)) {
            for (auto& entry : entries) {
                submit(entry.slot, entry.x, entry.y, entry.origin);
                if (!valid || current != WorldLifetime()) return entry.slot + 1;
            }
            return count;
        }

        valid = false;
        entries.clear();
        // At most one entry per native slot. A large mod or low-memory
        // machine can use the untouched native walk without dropping picks.
        if (entries.capacity() < static_cast<unsigned>(count)) {
            try { entries.reserve(std::bit_ceil(static_cast<unsigned>(count))); }
            catch (...) { return 0; }
        }
        size = count;
        lifetime = current;
        area = {requested.left - Travel, requested.top - Travel,
            requested.right + Travel, requested.bottom + Travel};
        collecting = true;
        for (int i = 0; i < count; ++i) {
            int x{}, y{};
            if (project(i, x, y) && area.Contains(x, y)) {
                entries.push_back({i, x, y, {}});
                submit(i, x, y, entries.back().origin);
            }
            if (!collecting || current != WorldLifetime()) return i + 1;
        }
        valid = true;
        return count;
    }
};

// Only the world owner uses this index. Invalidation never creates a
// container, even in load failure paths or during static teardown.
inline thread_local BuildingView* registeredBuildingView{};
inline void InvalidateBuildingView() noexcept
{
    if (registeredBuildingView) registeredBuildingView->Invalidate();
}
inline BuildingView& CurrentBuildingView()
{
    struct Owner {
        BuildingView view;
        Owner() noexcept { registeredBuildingView = &view; }
        ~Owner() { registeredBuildingView = nullptr; }
    };
    static thread_local Owner owner;
    return owner.view;
}
} // namespace YR::ECS
