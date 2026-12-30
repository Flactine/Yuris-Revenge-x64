// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"
#include "face.h"
#include <climits>

namespace YR::ECS {
// The live burst counter belongs to the actor. The group size is fixed
// for this shot, including borrowed single shots and malformed zero counts.
struct LaunchPattern {
    static constexpr int Count(int burst) noexcept { return burst > 0 ? burst : 1; }
    static constexpr int SyncPhase(int index, int burst) noexcept {
        return index < 0 ? 2 : index % Count(burst);
    }

    template<class Draw>
    static int SprayIndex(int index, int burst, int previous, Draw draw) {
        // The native eight-position pattern has zero step above eight.
        if (!index) return draw(0,7);
        return int((unsigned(previous) + 8u / Count(burst)) & 7u);
    }
    static Coord SprayPoint(const Coord& center, int index) noexcept {
        static constexpr int offsets[8][2] = {
            {256,0}, {180,180}, {0,256}, {-180,180},
            {-256,0}, {-180,-180}, {0,-256}, {180,-180}
        };
        const auto& offset = offsets[unsigned(index) & 7u];
        return center + Coord(offset[0],offset[1],0);
    }

    // Called only for a positive segment count. Advance before the pitch
    // check, even if the arc later fails to launch.
    static DirType Radial(DirType facing, int segments, int& ordinal) {
        const double angle = M_PI / segments * ordinal - M_PI / 2;
        ordinal = ordinal >= segments - 1 ? 0 : ordinal + 1;
        return DirType(facing.As_Radian() + angle);
    }
};

// The initial speed uses the chosen aim point. Speed limiting and pitch
// use the predicted displacement *after* spread, which may be different.
struct LaunchGeometry {
    static int Planar(const Coord& from, const Coord& to) noexcept {
        const double x = double(to.X) - from.X;
        const double y = double(to.Y) - from.Y;
        const double length = fastmath::sqrt(x*x + y*y);
        return length >= INT_MAX ? INT_MAX : int(length);
    }
    static bool HighArc(const Coord& from, const Coord& to) noexcept {
        const double z = double(to.Z) - from.Z;
        return z > 0 && Planar(from,to) < z;
    }
    static int Flak(int draw, int distance, int range) noexcept {
        if (range <= 0) return 0;
        const auto n = static_cast<long long>(draw) * distance / range;
        return n > INT_MAX ? INT_MAX : n < INT_MIN ? INT_MIN : int(n);
    }
    static int Speed(int initial, const Coord& delta, bool powered, int segments) noexcept {
        if (powered && !segments) return 1;
        const int limit = delta.Length() / 2;
        return initial > limit ? limit : initial;
    }
    static DirType DirectPitch(const Coord& delta) {
        // A building can replace a large initial height difference with
        // a tiny one. Drop the 20-lepton aim allowance below that threshold.
        const double height = delta.Z < 0 ? -double(delta.Z) : double(delta.Z);
        const int planar = delta.TPoint2D<int>::Length();
        const double angle = fastmath::atan2f(height < 20 ? height : height - 20, planar ? double(planar) : 0.05);
        return DirType(delta.Z < 0 ? -angle : angle);
    }
};
}
