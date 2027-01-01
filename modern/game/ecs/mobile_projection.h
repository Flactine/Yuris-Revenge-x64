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
// Keep unit measurements comparable with earlier builds. Effects can have
// different lifetimes and hit rates, even when both use the same time budget.
inline thread_local MobileProjectionTotals mobileProjectionTotals, effectProjectionTotals;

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
    // Short-lived effects never displace the original unit hint budget or
    // its hash entries. Prepare units first; effects use only remaining time.
    static constexpr unsigned EffectLimit = 64;
    static constexpr unsigned Batch = 16;

private:
    struct Hint {
        Slot slot;
        Origin position, center;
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
    Hint hints[Limit + EffectLimit]{};
    Entry points[Limit + EffectLimit]{};
    Key target{};
    std::uint64_t pass{};
    struct Usage {
        unsigned prepared{}, reused{}, reusedCached{};
        void Complete(MobileProjectionTotals& totals) const noexcept
        {
            totals.reused += reused;
            totals.reusedCached += reusedCached;
        }
    } units{}, transient{};
    unsigned count{}, effects{};
    bool armed{}, drawing{};

    static unsigned Index(Slot slot, bool effect) noexcept
    { return effect ? Limit + unsigned(slot.id) % EffectLimit : unsigned(slot.id) % Limit; }

public:
    // One bounded batch at a time, only if the old raster is still busy.
    // Neither the entire native layer nor its inactive slots are scanned.
    template<class More, class Read, class Project>
    void Prepare(Key key, More&& more, Read&& read, Project&& project) noexcept
    {
        if (drawing) return;
        const auto prior = count;
        const auto priorEffects = effects;
        count = effects = 0;
        units = transient = {};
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
        // Consume the two disjoint hint ranges in priority order. Each
        // range can stop on a budget boundary without touching the other.
        const auto prepare = [&](bool effect, unsigned size, Usage& use, MobileProjectionTotals& totals) {
            const auto* first = hints + (effect ? Limit : 0);
            unsigned i = 0, cached = 0;
            for (; i < size; ++i) {
                if (i && !(i % Batch) && !more()) break;
                const auto& hint = first[i];
                Origin position{};
                if (!read(hint.slot, position)) continue;
                // A stationary actor can have a displaced virtual center.
                // A changed camera projects that center again. A moving
                // actor uses its anchor until the live center is checked.
                const bool stationary = hint.position == position;
                const Origin center = stationary ? hint.center : position;
                const bool unchanged = sameCamera && stationary;
                const Point value = unchanged ? Point{hint.x, hint.y, true} : project(center);
                cached += unchanged;
                // Collisions can only turn a hit into a normal live projection.
                points[Index(hint.slot, effect)] = {pass, hint.slot, center, value, unchanged};
                ++use.prepared;
            }
            totals.sampled += i;
            totals.prepared += use.prepared;
            totals.cached += cached;
            return i == size;
        };
        if (prior && !prepare(false, prior, units, mobileProjectionTotals)) return;
        if (priorEffects && (!prior || more())) prepare(true, priorEffects, transient, effectProjectionTotals);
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
            owner->units.Complete(mobileProjectionTotals);
            owner->transient.Complete(effectProjectionTotals);
            owner->drawing = false;
        }
        Draw(const Draw&) = delete;
        MobileProjection* Active() const noexcept { return owner; }
    };

    // Called only for a foot or supported effect after its native view tests.
    // Center_Coord may be virtual and may differ from the sampled position.
    template<class Coord, class Pixel, class Live>
    bool Center(Key key, Slot slot, const Coord& position, const Coord& center, Pixel& pixel,
        Live&& live, bool effect = false) noexcept
    {
        if (!drawing || target != key || slot.id <= 0) return live();
        const auto& candidate = points[Index(slot, effect)];
        const Origin origin{center.X, center.Y, center.Z};
        bool accepted;
        if (candidate.pass == pass && candidate.slot == slot && candidate.center == origin) {
            pixel.X = candidate.point.x;
            pixel.Y = candidate.point.y;
            accepted = candidate.point.accepted;
            auto& use = effect ? transient : units;
            ++use.reused;
            use.reusedCached += candidate.cached;
        } else {
            accepted = live();
        }
        auto& written = effect ? effects : count;
        if (accepted && written < (effect ? EffectLimit : Limit)) hints[(effect ? Limit : 0) + written++] = {
            slot, {position.X, position.Y, position.Z}, origin, pixel.X, pixel.Y};
        return accepted;
    }
    void Retire() noexcept { armed = false; count = effects = 0; target = {}; }
    unsigned Candidates() const noexcept { return count; }
    unsigned EffectCandidates() const noexcept { return effects; }
    unsigned Prepared() const noexcept { return units.prepared + transient.prepared; }
    unsigned Reused() const noexcept { return units.reused + transient.reused; }
};

// Allocate only after a real cross-tick opportunity, never in the
// synchronous mode or on the raster thread. OOM retains the native path.
inline thread_local std::unique_ptr<MobileProjection> mobileProjection;
} // namespace YR::ECS
