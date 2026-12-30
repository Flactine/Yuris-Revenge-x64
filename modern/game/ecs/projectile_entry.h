// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "projectile_launch.h"
#include "game/extensions/yrpp_b_api.h"
#include <cstdint>

namespace YR::ECS {
// A velocity override still uses native scatter, interception and homing.
// A rejected managed origin must not apply even the proposed velocity.
struct EntryMotion {
    bool managed;
    bool useVelocity;

    template<class Place>
    static EntryMotion Resolve(int kind, Place place) {
        if (kind == YR_B_MANAGED_ORIGIN) {
            const bool placed = place();
            return {placed,placed};
        }
        return {kind == YR_B_MANAGED, kind == YR_B_MANAGED || kind == YR_B_VELOCITY};
    }
};

struct EntryGeometry {
    static float Distance(const Coord& source, const Coord& aim) noexcept {
        // Keep the native float components and lookup-table length.
        return TPoint3D<float>(float(double(source.X) - aim.X),
            float(double(aim.Y) - source.Y), float(double(source.Z) - aim.Z)).Length();
    }

    template<class Draw>
    static int Scatter(int radius, float distance, int range, Draw draw) {
        const int limit = radius <= 0 ? 0 : radius > INT_MAX/2 ? INT_MAX/2 : radius;
        // A missing weapon or zero range still consumes the fallback draw.
        return LaunchGeometry::Flak(draw(0,limit*2), distance >= float(INT_MAX) ? INT_MAX : int(distance), range);
    }

    template<class Valid>
    static bool Clip(const Coord& start, Coord& end, int fraction, Valid valid) {
        if (unsigned(fraction) > 1000000u) return false;
        const auto at = [fraction](int a, int b) {
            return int(a + (std::int64_t(b) - a) * fraction / 1000000);
        };
        const Coord point(at(start.X,end.X),at(start.Y,end.Y),at(start.Z,end.Z));
        if (unsigned(point.X) >= MAP_CELL_W*CELL_LEPTON || unsigned(point.Y) >= MAP_CELL_H*CELL_LEPTON ||
            !valid(point.As_Cell())) return false;
        end = point;
        return true;
    }
};
}
