// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "battle_view.h"
#include <memory>
#include <new>

namespace YR::ECS {
// Camera work performed by the owner while the old scene occupies the
// device. A slot is a numeric hint, never a reference or permission to draw.
struct MobileProjectionTotals {
    std::uint64_t sampled{}, prepared{}, cached{}, reused{}, reusedCached{};
};
inline thread_local MobileProjectionTotals mobileProjectionTotals;

class MobileProjection final {
public:
    struct Slot {
        int layer, index, id, kind;
        bool operator==(const Slot&) const noexcept = default;
    };
    struct Key {
        BattleView viewer;
        std::uint64_t viewport, cover;
        unsigned tick, order;
        int x, y, width, height;
        bool operator==(const Key&) const noexcept = default;
    };
    struct Origin {
        int x, y, z;
        bool operator==(const Origin&) const noexcept = default;
    };
    struct Point {
        int x, y;
        bool accepted;
    };
    static constexpr unsigned Limit = 256;
    static constexpr unsigned Batch = 16;

private:
    struct Hint {
        Slot slot;
        Origin center;
        int x, y;
    };
    struct Entry {
        std::uint64_t pass;
        Slot slot;
        Origin center;
        Point point;
        bool cached;
    };
    // The two arrays have distinct owners within a draw. A new visible
    // hint cannot overwrite a later object's prepared center.
    Hint hints[Limit]{};
    Entry points[Limit]{};
    Key target{};
    std::uint64_t pass{};
    unsigned count{}, prepared{}, reused{}, reusedCached{};
    bool armed{}, drawing{};

    static unsigned Index(Slot slot) noexcept { return unsigned(slot.id) % Limit; }

public:
    // One bounded batch at a time, only if the old raster is still busy.
    // Neither the entire native layer nor its inactive slots are scanned.
    template<class More, class Read, class Project>
    void Prepare(Key key, More&& more, Read&& read, Project&& project) noexcept
    {
        if (drawing) return;
        const auto prior = count;
        count = prepared = reused = reusedCached = 0;
        armed = false;
        if (!more() || pass == UINT64_MAX || key.viewer.world != WorldLifetime()) return;
        const bool follows = key.viewer == target.viewer && key.viewport == target.viewport &&
            key.cover == target.cover && key.tick - target.tick <= 1;
        const bool sameCamera = key.x == target.x && key.y == target.y &&
            key.width == target.width && key.height == target.height;
        ++pass;
        target = key;
        armed = true;
        if (!follows) return;
        unsigned i = 0, cached = 0;
        for (; i < prior; ++i) {
            if (i && !(i % Batch) && !more()) break;
            const auto& hint = hints[i];
            Origin center{};
            if (!read(hint.slot, center)) continue;
            // Previous hints came only from accepted live centers. A
            // change of altitude alone still requires a fresh projection.
            const bool unchanged = sameCamera && hint.center == center;
            const Point value = unchanged ? Point{hint.x, hint.y, true} : project(center);
            cached += unchanged;
            // Collisions can only turn a hit into a normal live projection.
            points[Index(hint.slot)] = {pass, hint.slot, center, value, unchanged};
            ++prepared;
        }
        mobileProjectionTotals.sampled += i;
        mobileProjectionTotals.prepared += prepared;
        mobileProjectionTotals.cached += cached;
    }

    // A nested or unrelated repaint may neither take nor populate the
    // preceding root's table. A failed handoff expires at this draw.
    class Draw {
        MobileProjection* owner{};
    public:
        Draw(MobileProjection* plan, Key key) noexcept
        {
            if (!plan || plan->drawing || !plan->armed) return;
            plan->armed = false;
            if (plan->target != key || key.viewer.world != WorldLifetime()) return;
            plan->drawing = true;
            owner = plan;
        }
        ~Draw()
        {
            if (!owner) return;
            mobileProjectionTotals.reused += owner->reused;
            mobileProjectionTotals.reusedCached += owner->reusedCached;
            owner->drawing = false;
        }
        Draw(const Draw&) = delete;
        MobileProjection* Active() const noexcept { return owner; }
    };

    // Called only for a foot that passed the native view and fog tests.
    // Center_Coord may be virtual and may differ from the sampled position.
    template<class Coord, class Pixel, class Live>
    bool Center(Key key, Slot slot, const Coord& center, Pixel& pixel, Live&& live) noexcept
    {
        if (!drawing || target != key || slot.id <= 0) return live();
        const auto& candidate = points[Index(slot)];
        const Origin position{center.X, center.Y, center.Z};
        bool accepted;
        if (candidate.pass == pass && candidate.slot == slot && candidate.center == position) {
            pixel.X = candidate.point.x;
            pixel.Y = candidate.point.y;
            accepted = candidate.point.accepted;
            ++reused;
            reusedCached += candidate.cached;
        } else {
            accepted = live();
        }
        if (accepted && count < Limit) hints[count++] = {slot, position, pixel.X, pixel.Y};
        return accepted;
    }
    void Retire() noexcept { armed = false; count = 0; target = {}; }
    unsigned Candidates() const noexcept { return count; }
    unsigned Prepared() const noexcept { return prepared; }
    unsigned Reused() const noexcept { return reused; }
};

// Allocate only after a real cross-tick opportunity, never in the
// synchronous mode or on the raster thread. OOM retains the native path.
inline thread_local std::unique_ptr<MobileProjection> mobileProjection;
} // namespace YR::ECS
