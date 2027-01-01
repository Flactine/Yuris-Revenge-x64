// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "world_lifetime.h"
#include <bit>
#include <cstdint>
#include <algorithm>
#include <cstddef>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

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
    static constexpr int Limit = 65536;
    static constexpr int Slots = 64;
    static constexpr int Travel = 256;
    static constexpr std::uint64_t Rows(int start, int end) noexcept
    {
        // Nonempty interval within one page. Neither shift is ever 64.
        return (~std::uint64_t{} << start) & (~std::uint64_t{} >> (Slots - end));
    }

    // The absolute position and shadow projection belong to a native slot.
    // A camera jump replaces only the selection mask and the nonempty chain.
    // Keep hot pixel pairs separate from less frequently used shadow origins.
    struct Page {
        struct Point { int x, y; };
        std::uint64_t placed, selected, dirty, customOrigin;
        int left, top, right, bottom, next, previous;
        // Distributed direct-mapped hints. Each value is a native ordinal,
        // never an ID or object address. A hit requires a live pointer check.
        std::uint16_t hints[Slots]{};
        Point positions[Slots];
        BuildingRenderOrigin origins[Slots];

        void Store(int row, int x, int y) noexcept
        {
            if (!placed) {
                left = right = x;
                top = bottom = y;
            } else {
                if (x < left) left = x;
                if (x > right) right = x;
                if (y < top) top = y;
                if (y > bottom) bottom = y;
            }
            placed |= std::uint64_t{1} << row;
            positions[row] = {x, y};
        }

        // No ordering by position is implied by the native collection.
        // Only resolve individual pixels where the viewport cuts a page.
        std::uint64_t Candidates(const BuildingArea& area, bool& clip) const noexcept
        {
            if (!placed || left > area.right || top > area.bottom ||
                right < area.left || bottom < area.top) return 0;
            clip = !area.Covers({left, top, right, bottom});
            return placed;
        }
    };
    static_assert(sizeof(Page) <= 36 * Slots); // Old reservation per 64 native slots.
    std::unique_ptr<Page[]> pages;
    unsigned capacity{};
    BuildingArea area{};
    std::uint64_t lifetime{};
    int size{}, projected{}, examined{}, head{-1}, tail{-1};
    bool busy{}, valid{};

    struct Scope {
        BuildingView& owner;
        explicit Scope(BuildingView& view) noexcept : owner(view) { owner.busy = true; }
        ~Scope() { owner.busy = false; }
    };

    bool Fits(BuildingArea requested, int count) const noexcept
    {
        // The host combines three signed 32-bit pixel values and padding.
        // Reject out-of-domain rectangles before expansion and subtraction.
        constexpr auto bound = std::int64_t{1} << 34;
        return !busy && count > 0 && count <= Limit &&
            requested.left <= requested.right && requested.top <= requested.bottom &&
            requested.left >= -bound && requested.top >= -bound &&
            requested.right <= bound && requested.bottom <= bound;
    }

    bool Current() const noexcept { return valid && lifetime == WorldLifetime(); }
    bool Covers(BuildingArea requested, int count) const noexcept
    {
        // Avoid carrying a whole-map candidate list into a close-up.
        return Current() && count == size && area.Covers(requested) &&
            area.right - area.left <= requested.right - requested.left + 3 * Travel &&
            area.bottom - area.top <= requested.bottom - requested.top + 3 * Travel;
    }

    bool Begin(BuildingArea requested, int count) noexcept
    {
        if (!Current() || count != size) {
            const auto needed = static_cast<unsigned>((count + Slots - 1) / Slots);
            if (capacity < needed) {
                const auto n = std::bit_ceil(needed);
                std::unique_ptr<Page[]> replacement(new(std::nothrow) Page[n]);
                if (!replacement) return false;
                pages = std::move(replacement);
                capacity = n;
            }
            projected = 0;
            size = count;
            lifetime = WorldLifetime();
            valid = true;
        }
        head = tail = -1;
        examined = 0;
        area = {requested.left - Travel, requested.top - Travel,
            requested.right + Travel, requested.bottom + Travel};
        return true;
    }

    std::uint16_t& Hint(int id) noexcept
    {
        const auto bucket = static_cast<unsigned>(id) & (capacity * Slots - 1);
        return pages[bucket / Slots].hints[bucket % Slots];
    }

    // Truncate only the candidate chain. The page remembers the last
    // nonempty page before it even if the page itself had no candidates.
    void Rewind(int first) noexcept
    {
        if (first >= examined) return;
        examined = first;
        tail = pages[first / Slots].previous;
        if (tail < 0) head = -1;
        else pages[tail].next = -1;
    }

    // When filtering an already projected page, fuse the exact clip with
    // submission. Warm visits follow just the set bits, in native slot order.
    template<class Submit>
    int VisitRows(int page, std::uint64_t rows, bool clip, Submit& submit)
    {
        auto& block = pages[page];
        while (rows) {
            const int row = std::countr_zero(rows);
            rows &= rows - 1;
            const auto p = block.positions[row];
            if (clip) {
                if (!area.Contains(p.x, p.y)) continue;
                block.selected |= std::uint64_t{1} << row;
            }
            if constexpr (!std::is_same_v<Submit, std::nullptr_t>) {
                const int i = page * Slots + row;
                submit(i, p.x, p.y, block.origins[row]);
                if (!Current()) return i + 1;
            }
        }
        return -1;
    }

    // Both frontiers are native slot counts. A projection can serve several
    // cameras, including when the preceding request ran out of time halfway.
    template<class Project, class Submit, class More>
    int Collect(Project& project, Submit&& submit, More&& more)
    {
        struct Rollback {
            bool& valid;
            bool done{};
            ~Rollback() { if (!done) valid = false; }
        } guard{valid};
        const int start = examined;
        while (examined < size) {
            if (examined != start && !more()) break;
            const int page = examined / Slots;
            auto& block = pages[page];
            const int end = (std::min)(examined + Slots, size);
            // Only the producer can populate a cold origin in the slot it
            // just sampled. Serial collection still projects on actual use.
            const auto sample = [&](int i, int& x, int& y) {
                auto& origin = block.origins[i - examined];
                origin.ready = false;
                if constexpr (std::is_same_v<Submit, std::nullptr_t> &&
                    requires { project(i, x, y, &origin); })
                    return project(i, x, y, &origin);
                else return project(i, x, y);
            };
            block.previous = tail;
            block.selected = 0;
            if (examined < projected) {
                if (projected < end) {
                    // An append or erasure split a page. Keep its prefix.
                    block.dirty |= Rows(projected - examined, end - examined);
                    projected = end;
                }
                // Multiple writes before the next query collapse to one
                // projection per changed row. Old extents may be conservative.
                while (block.dirty) {
                    const int row = std::countr_zero(block.dirty);
                    block.dirty &= block.dirty - 1;
                    int x{}, y{};
                    block.customOrigin &= ~(std::uint64_t{1} << row);
                    const bool placed = sample(examined + row, x, y);
                    if (!Current()) return examined; // No row of this page submitted yet.
                    block.placed &= ~(std::uint64_t{1} << row);
                    if (placed) block.Store(row, x, y);
                }
                bool clip = false;
                const auto rows = block.Candidates(area, clip);
                if (!clip) block.selected = rows;
                if (clip || !std::is_same_v<Submit, std::nullptr_t>) {
                    const int resume = VisitRows(page, rows, clip, submit);
                    if (resume >= 0) return resume;
                }
            } else {
                block.placed = block.dirty = block.customOrigin = 0;
                for (int i = examined; i < end; ++i) {
                    int x{}, y{};
                    const bool placed = sample(i, x, y);
                    if (!Current()) return i;
                    if (!placed) continue;
                    const int row = i - examined;
                    block.Store(row, x, y);
                    if (!area.Contains(x, y)) continue;
                    block.selected |= std::uint64_t{1} << row;
                    if constexpr (!std::is_same_v<Submit, std::nullptr_t>) {
                        submit(i, x, y, block.origins[row]);
                        if (!Current()) return i + 1;
                    }
                }
                projected = end;
            }
            if (block.selected || (block.customOrigin & block.placed)) {
                if (tail < 0) head = page;
                else pages[tail].next = page;
                tail = page;
                block.next = -1;
            }
            examined = end;
        }
        guard.done = true;
        return examined;
    }

public:
    void Invalidate() noexcept { valid = false; }

    // Called by the host projector, including for off-map construction.
    void RememberSlot(int id, int slot, bool customOrigin = false) noexcept
    {
        if (!busy || static_cast<unsigned>(slot) >= static_cast<unsigned>(size)) return;
        Hint(id) = static_cast<std::uint16_t>(slot);
        if (customOrigin)
            pages[slot / Slots].customOrigin |= std::uint64_t{1} << (slot % Slots);
    }

    template<class List, class Site>
    void PositionChanged(const List& sites, const Site* site) noexcept
    {
        if (!valid) return;
        if (busy || !Current() || sites.Count() != size) return Invalidate();
        int i = Hint(site->ID);
        if (i >= size || sites[i] != site) {
            // A freshly appended, not-yet-projected site need not evict
            // any preceding pages. Never search the list on a hint miss.
            i = size - 1;
            if (sites[i] != site) return Invalidate();
        }
        if (i >= projected) return;
        pages[i / Slots].dirty |= std::uint64_t{1} << (i % Slots);
        Rewind(i - i % Slots);
    }

    // The native list appends or closes a gap in its original order.
    // A partial last page keeps its unchanged pixels and shadow origins.
    void SlotsChanged(int first, int before, int after) noexcept
    {
        if (!valid) return;
        if (busy || !Current() || size != before || after <= 0 ||
            static_cast<unsigned>(after) > capacity * Slots ||
            first < 0 || first > (std::min)(before, after)) return Invalidate();
        const int row = first % Slots;
        Rewind(first - row);
        if (projected > first) {
            projected = first;
            if (row) {
                auto& split = pages[first / Slots];
                split.placed &= Rows(0, row);
                split.dirty &= Rows(0, row);
                split.customOrigin &= Rows(0, row);
            }
        }
        size = after;
    }

    // Only the owner reads the building list. The old raster gives us time
    // to resolve positions, never permission to submit a shadow or a pick.
    template<class Project, class More>
    int Prepare(BuildingArea requested, int count, Project&& project, More&& more)
    {
        if (!Fits(requested, count)) return 0;
        const bool reuse = Covers(requested, count);
        if ((reuse && examined == count) || !more()) return 0;
        Scope guard(*this);
        if (!reuse && !Begin(requested, count)) return 0;
        const int start = examined;
        Collect(project, nullptr, more);
        return Current() ? examined - start : 0;
    }

    // A background redraw query may borrow the finished prefix. Never
    // project extra sites just to answer it. Negative means a hit, otherwise
    // resume the original live query at the returned native slot.
    template<class Match>
    int Probe(BuildingArea required, int count, Match&& match)
    {
        if (!Fits(required, count) || !Current() || size != count || !area.Covers(required)) return 0;
        Scope guard(*this);
        for (int page = head; page >= 0; page = pages[page].next) {
            auto& block = pages[page];
            // A subtype may move its virtual render origin arbitrarily.
            // Its selection position cannot rule out a redraw.
            auto rows = block.selected | (block.customOrigin & block.placed);
            while (rows) {
                const int row = std::countr_zero(rows);
                rows &= rows - 1;
                const int i = page * Slots + row;
                if (match(i, block.origins[row])) return -1;
                if (!Current()) return i + 1;
            }
        }
        return examined;
    }

    // A callback can invalidate either the prepared prefix or the live
    // suffix. Resume the caller's native walk directly after the last submit.
    template<class Project, class Submit>
    int Visit(BuildingArea requested, int count, Project&& project, Submit&& submit)
    {
        if (!Fits(requested, count)) return 0;
        Scope guard(*this);
        if (Covers(requested, count)) {
            for (int page = head; page >= 0; page = pages[page].next) {
                const int resume = VisitRows(page, pages[page].selected, false, submit);
                if (resume >= 0) return resume;
            }
            if (examined == count) return count;
        } else if (!Begin(requested, count)) return 0;
        return Collect(project, submit, [] { return true; });
    }
};

// Only the world owner uses this index. Invalidation never creates a
// container, even in load failure paths or during static teardown.
inline thread_local BuildingView* registeredBuildingView{};
inline void InvalidateBuildingView() noexcept
{
    if (registeredBuildingView) registeredBuildingView->Invalidate();
}
template<class List, class Site>
inline void BuildingPositionChanged(const List& sites, const Site* site) noexcept
{
    if (registeredBuildingView) registeredBuildingView->PositionChanged(sites, site);
}
inline void BuildingSlotsChanged(int first, int before, int after) noexcept
{
    if (registeredBuildingView) registeredBuildingView->SlotsChanged(first, before, after);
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
