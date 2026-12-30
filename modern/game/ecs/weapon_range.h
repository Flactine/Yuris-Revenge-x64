// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "spatial.h"
#include "techno.h"
#include "techtype.h"
#include <climits>
#include <cstdint>

namespace YR::ECS {
// Resolve on demand through the native virtual. A borrowed shot, an elite
// promotion, a passenger or a firing occupant can change the same slot.
inline WeaponTypeClass* WeaponAt(const TechnoClass& actor, int index)
{
    if (unsigned(index) >= TechnoTypeClass::MAX_WEAPONS) return nullptr;
    const auto* slot = actor.Get_Class_Weapon_Data(index);
    return slot ? slot->Weapon : nullptr;
}

// All lengths are leptons. Only a nonzero movement allowance bounds the
// intermediate range to half INT_MAX. A provider can return a signed range.
struct WeaponReach {
    int value;

    static int Narrow(std::int64_t n) noexcept {
        return n > INT_MAX ? INT_MAX : n < INT_MIN ? INT_MIN : int(n);
    }
    void Movement(int extra) noexcept {
        if (!extra) return;
        const auto n = std::int64_t(value) + extra;
        value = n < 0 ? 0 : n > INT_MAX/2 ? INT_MAX/2 : int(n);
    }
    void Add(int leptons) noexcept { value = Narrow(std::int64_t(value) + leptons); }
    void Cells(int cells) noexcept { value = Narrow(value + std::int64_t(cells) * 256); }
    void Occupy(int bonus, int base, bool independent) noexcept {
        if (independent) Cells(bonus);
        else value = Narrow((std::int64_t(base) + bonus) * 256);
    }
    void Foundation(int height, int width) noexcept {
        value = Narrow(value + (std::int64_t(height) + width) * 64);
    }
};

// A ballistic shot uses the horizontal bonus. Only a direct shot includes
// vertical distance. Keep the original whole-cell rounding before scaling.
struct RangeElevation {
    int levels, horizontal;

    static RangeElevation Read(int from, int to, int step, double perStep, double cap) noexcept {
        if (step <= 0) return {};
        const int diff = from > to ? from - to : 0;
        const double scaled = (diff / step) * perStep;
        const double cells = scaled < cap ? scaled : cap;
        constexpr double limit = -(double(INT_MIN) / 256);
        const int bonus = cells >= limit ? INT_MAX : cells <= -limit ? INT_MIN : int(cells) * 256;
        return {diff, bonus};
    }
    int Direct() const noexcept {
        const double z = double(LEVEL_LEPTON_H) * levels;
        const double distance = fastmath::sqrt(double(horizontal)*horizontal + z*z);
        return distance >= INT_MAX ? INT_MAX : int(distance);
    }
};

// Short-lived shot geometry. A minimum range is always tested in 3D,
// including for a planar maximum. Retain native integer length rounding.
struct ShotGeometry {
    Coord delta;
    int spatial = -1;

    template<class Tile>
    static Coord Ground(Coord center, const Tile& tile) {
        center.Z = SpatialLayer{bool(tile.IsUnderBridge)}.AboveTerrain(tile.Get_Height(center));
        return center;
    }
    template<class Tile>
    static bool BlockedByDeck(const Coord& from, const Coord& to, const Tile& tile) {
        if (!tile.IsUnderBridge) return false;
        const int deck = tile.Get_Height(from) + BRIDGE_LEPTON_HEIGHT;
        return from.Z < deck && to.Z >= deck;
    }
    int Planar() const noexcept { return delta.TPoint2D<int>::Length(); }
    int Spatial() noexcept {
        if (spatial < 0) spatial = delta.Length();
        return spatial;
    }
    bool TooClose(int minimum) noexcept { return minimum > 0 && Spatial() < minimum; }
    bool Within(int maximum, bool flat) noexcept {
        return (flat ? Planar() : Spatial()) <= maximum;
    }
};
}
