// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "ecs/buildable_slots.h"
#include <cstdint>
#include <span>
#include <vector>
class HouseClass;
namespace GameExtensions::RuleViews {
std::uint64_t EnhancerPreviewRevision();
}
namespace BuildingIndex {
// Only the current local placement type has a projection. The slot, not
// the object, is cached. A change of type inside a callback retires the cursor.
int NextPlacementSlot(const HouseClass&, int type, YR::ECS::BuildableSlots::Cursor&);
bool PlacementCurrent(const HouseClass&, const YR::ECS::BuildableSlots::Cursor&);
struct Ring { Coord origin; int radius; };
// Synchronous owner-scoped cache. A service may re-enter, remove the
// source, or rebuild this owner at the same address before returning.
struct RingPreview {
    std::vector<Ring> rings;
    Cell center{0,0};
    int plant = -1;
    std::uint64_t revision{}, collecting{};

    bool Ready(int kind, Cell at, std::uint64_t rules) const noexcept {
        return !collecting && rules && revision == rules && center == at && plant == kind;
    }

    template<class Resolve, class Adjust>
    static std::span<const Ring> Collect(RingPreview& before, int kind, Cell at, std::uint64_t rules,
        Resolve&& resolve, Adjust&& adjust)
    {
        if (before.collecting || !rules) return {};
        if (before.Ready(kind, at, rules)) return before.rings;
        const auto key = NextKey();
        before.collecting = key;
        before.plant = kind;
        before.center = at;
        before.revision = rules;
        before.rings.clear();
        // Do not touch before again. Only an unchanged owner can publish.
        bool success = false;
        try { success = adjust(key); }
        catch (...) { /* An incomplete extension result never becomes visible. */ }
        auto* live = resolve();
        if (!live || live->collecting != key) return {};
        live->collecting = 0;
        if (success && live->Ready(kind, at, rules)) return live->rings;
        live->rings.clear();
        live->revision = 0;
        return {};
    }
private:
    static std::uint64_t NextKey() noexcept {
        static thread_local std::uint64_t sequence{};
        if (!++sequence) ++sequence;
        return sequence;
    }
};
// Borrow until the next placement query or building index mutation.
std::span<const Ring> EnhancerPreview(const HouseClass*,int plant,Cell center);
}
