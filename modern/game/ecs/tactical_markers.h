// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include "battle_view.h"
#include "layer_mask.h"
#include "../render_walk.h"
#include <memory>
#include <new>

class Tactical;
class ShapeSet;

namespace YR::ECS {

// The action-line pass is in Technos order, independent of display layers.
// A controller, passenger or attack origin can be offscreen. Only exclude
// idle slots, never infer visibility or a link from this index.
struct MarkerDemand {
    BattleView viewer;
    bool psychic, controlsSelf;
    bool operator==(const MarkerDemand&) const noexcept = default;
};

// Owner-thread diagnostics. Count native candidates and masked slots,
// never feed the totals back into scheduling or simulation.
struct TacticalMarkerTotals {
    std::uint64_t passes{}, visited{}, skipped{}, wakeMisses{};
};
inline thread_local TacticalMarkerTotals tacticalMarkerTotals;
class TacticalMarkers;
inline thread_local std::unique_ptr<TacticalMarkers> tacticalMarkers;

class TacticalMarkers {
    LayerMask quiet;
    // Routing is narrower than tactical markers (no detectors, meters,
    // control links or preview-only actors). Share the ID hints and vector
    // edit hooks. Allocate a second 8 KiB mask only on entering planning.
    std::unique_ptr<LayerMask> unrouted;
    bool routing{};
    // Last known ordinal only. Deletes shift bits with the native vector.
    // Never shift a second array of IDs or retain a simulation pointer.
    static constexpr unsigned Buckets = 2048;
    std::uint16_t hints[Buckets]{};
    MarkerDemand demand{};
    int size{};

public:
    using Walk = Display::RenderWalk<1>;
    static constexpr int Minimum = LayerMask::Bits;
    bool Active() const noexcept { return size != 0; }
    void Reset() noexcept { size = 0; routing = false; }
    bool Matches(int count, MarkerDemand next) const noexcept
    {
        return Active() && size == count && demand == next;
    }
    bool Begin(int count, MarkerDemand next) noexcept
    {
        if (count < Minimum || count > LayerMask::Capacity || next.viewer.world != WorldLifetime()) {
            Reset();
            return false;
        }
        if (!Matches(count, next)) {
            quiet.Clear(count);
            routing = false;
            demand = next;
            size = count;
        }
        return true;
    }

    static TacticalMarkers* Open(int count, MarkerDemand next) noexcept
    {
        if (!tacticalMarkers && count >= Minimum && count <= LayerMask::Capacity)
            tacticalMarkers.reset(new (std::nothrow) TacticalMarkers);
        return tacticalMarkers && tacticalMarkers->Begin(count, next) ? tacticalMarkers.get() : nullptr;
    }

    bool BeginRoutes() noexcept
    {
        if (!Active()) return false;
        if (routing) return true;
        if (!unrouted) unrouted.reset(new (std::nothrow) LayerMask);
        if (!unrouted) return false;
        unrouted->Clear(size);
        routing = true;
        return true;
    }
    void EndRoutes() noexcept { routing = false; }
    bool Routing() const noexcept { return routing; }
    int NextRoute(int first) const noexcept { return routing ? unrouted->Next(first, size) : first; }
    void NoRoute(int slot, int id) noexcept
    {
        if (id <= 0 || !routing) return;
        unrouted->Exclude(slot);
        hints[unsigned(id) % Buckets] = static_cast<std::uint16_t>(slot);
    }
    int Next(int first) const noexcept { return quiet.Next(first, size); }
    void Idle(int slot, int id) noexcept
    {
        if (id <= 0) return;
        quiet.Exclude(slot);
        hints[unsigned(id) % Buckets] = static_cast<std::uint16_t>(slot);
    }

    template<class Same>
    void Wake(int id, int count, Same&& same) noexcept
    {
        if (!Active()) return;
        if (size != count || demand.viewer.world != WorldLifetime()) return Reset();
        const int slot = hints[unsigned(id) % Buckets];
        const auto include = [this](int i) {
            quiet.Include(i);
            if (routing) unrouted->Include(i);
        };
        if (id > 0 && slot < count && same(slot)) return include(slot);
        // A just-constructed actor has no ID hint and is already live.
        if (same(count - 1)) return include(count - 1);
        // A shifted or colliding hint cannot certify an idle occurrence.
        // Resume the original traversal. Never search for a missing hint.
        ++tacticalMarkerTotals.wakeMisses;
        Reset();
    }

    void Append(int before) noexcept
    {
        if (!Active()) return;
        if (size != before || size == LayerMask::Capacity) return Reset();
        quiet.Insert(size, size);
        if (routing) unrouted->Insert(size, size);
        ++size;
    }
    void Erase(int slot, int before) noexcept
    {
        if (!Active()) return;
        if (size != before || unsigned(slot) >= unsigned(size)) return Reset();
        quiet.Erase(slot, size);
        if (routing) unrouted->Erase(slot, size);
        --size;
    }

    static void Appended(int before, const void* actor) noexcept
    {
        if (tacticalMarkers) tacticalMarkers->Append(before);
        Walk::Insert(0, before, before, actor);
    }
    static void Removed(int slot, int before, const void* actor) noexcept
    {
        if (tacticalMarkers) tacticalMarkers->Erase(slot, before);
        Walk::Erase(0, slot, before, actor);
    }
};
} // namespace YR::ECS

namespace YR::Display {
ECS::MarkerDemand CurrentMarkerDemand(ECS::BattleView viewer);
// The production entry is also used by the game-linked HUD fixture.
void Draw_Tactical_Markers(Tactical& camera, bool planning, bool preview, const ShapeSet* tiles);
} // namespace YR::Display
