// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"
#include "fly.h"
#include "game/extensions/yrpp_b_api.h"
#include <cstdint>
#include <cstdlib>

class TechnoClass;

namespace YR::ECS {
// Two different sampling rules are observable. A barrier tests each entered
// cell. Solid buildings sample at equal intervals including the final point.
struct ProjectileSweep {
    enum class Visit { Next, Hit, Invalid };

    template<class Test>
    static Visit Boundaries(const Coord& start, const Coord& end, Test test) {
        Cell cell = start.As_Cell();
        const Cell dest = end.As_Cell();
        if (const auto result = test(cell,start); result != Visit::Next) return result;
        if (cell == dest) return Visit::Next;
        const Coord delta = end - start;
        const int dx = std::abs(delta.X), dy = std::abs(delta.Y);
        const int sx = delta.X < 0 ? -1 : 1, sy = delta.Y < 0 ? -1 : 1;
        // Moving backwards enters the previous cell one lepton past the edge.
        int nx = sx < 0 ? start.X%CELL_LEPTON+1 : CELL_LEPTON-start.X%CELL_LEPTON;
        int ny = sy < 0 ? start.Y%CELL_LEPTON+1 : CELL_LEPTON-start.Y%CELL_LEPTON;
        while (cell != dest) {
            const auto a = std::int64_t(nx)*dy, b = std::int64_t(ny)*dx;
            const bool x = cell.X != dest.X && (cell.Y == dest.Y || a <= b);
            const bool y = cell.Y != dest.Y && (cell.X == dest.X || b <= a);
            const int num = x ? nx : ny, den = x ? dx : dy;
            if (!den) return Visit::Invalid;
            if (x) { cell.X += sx; nx += CELL_LEPTON; }
            if (y) { cell.Y += sy; ny += CELL_LEPTON; }
            const auto offset = [num,den](int d) { return int(std::int64_t(d)*num/den); };
            const Coord point = start + Coord(offset(delta.X),offset(delta.Y),offset(delta.Z));
            if (const auto result = test(cell,point); result != Visit::Next) return result;
        }
        return Visit::Next;
    }
};

// Borrow this tick's native movement result. No per-shot allocation or
// persisted state. A shorter subsequent clip never refunds spent range.
struct ProjectileContact {
    Coord& end;
    ImpactType& impact;
    bool& forced;
    bool& collided;
    bool exhausted = false;
    bool clipped = false;
    bool pierced = false;
    TechnoClass* obstacle = nullptr;

    // Copy the optional scalar before the next extension callback. Old
    // flight and Bombard providers stop at their respective prefix sizes.
    static int SnapRadius(const YR_BFlightRulesV1& profile) {
        if (profile.struct_size<sizeof(YR_BContactRulesV1)) return 0;
        const int radius=reinterpret_cast<const YR_BContactRulesV1*>(&profile)->target_snap_distance;
        return radius>0 && radius<=32767*CELL_LEPTON ? radius : 0;
    }

    // Mix measures an inclusive sphere at the actual contact, without
    // truncating the distance or altering the projectile's bearing.
    void SnapToObstacle(const Coord& target,int radius) {
        if (!clipped || pierced || radius<=0) return;
        const double x=double(target.X)-end.X,y=double(target.Y)-end.Y,z=double(target.Z)-end.Z;
        if (x*x+y*y+z*z<=double(radius)*radius) end=target;
    }

    // A nearer solid building supersedes the direct hit from the sweep.
    // Radius-based contacts still use the shortened segment.
    void InterceptedBy(TechnoClass* building) {
        if (obstacle != building) obstacle = nullptr;
    }

    void Clip() {
        forced = clipped = true;
        collided = false;
    }

    void SpendRange(const Coord& start, int& remaining) {
        const int step = end.Distance_To(start);
        if (remaining > step) {
            remaining -= step;
            return;
        }
        if (step > 0 && remaining < step) {
            const auto advance = [amount = remaining > 0 ? remaining : 0,step](int a, int b) {
                return a + int((std::int64_t(b) - a)*amount/step);
            };
            end = Coord(advance(start.X,end.X),advance(start.Y,end.Y),advance(start.Z,end.Z));
            collided = false;
        }
        // Exact exhaustion retains a collision at the destination.
        remaining = 0;
        exhausted = clipped = forced = true;
    }

    template<class Blocks>
    bool Buildings(const Coord& start, Blocks blocks) {
        const Coord delta = end - start;
        const int dx = std::abs(delta.X), dy = std::abs(delta.Y);
        const int count = ((dx > dy ? dx : dy) + CELL_LEPTON - 1) / CELL_LEPTON;
        // Always visit the endpoint, even for a stationary or vertical shot.
        for (int i = 1; i < count; ++i) {
            const auto offset = [i,count](int d) { return int(std::int64_t(d)*i/count); };
            const Coord point = start + Coord(offset(delta.X),offset(delta.Y),offset(delta.Z));
            if (!blocks(point)) continue;
            end = point;
            Clip();
            return true;
        }
        if (!blocks(end)) return false;
        Clip();
        return true;
    }

    void LastContact(const Coord& start, const Coord& target) {
        // Cut along the trajectory. Proximity radius must not drag it sideways.
        const double step = start.Distance_To(end);
        const double distance = start.Distance_To(target);
        if (step > 0. && distance < step) {
            const double scale = distance / step;
            const Coord delta = end - start;
            end = start + Coord(int(delta.X*scale),int(delta.Y*scale),int(delta.Z*scale));
        }
        Clip();
    }

    enum class Outcome { Proceed, Retired, Remove };

    // Damage and travel notifications may retire the projectile. Never
    // dispatch a later event or schedule a second removal in that case.
    template<class Travel, class Notify, class Collision>
    Outcome Dispatch(Travel travel, Notify notify, Collision collision) {
        if (impact == IMPACT_EDGE) return Outcome::Proceed;
        if (!travel() || !notify()) return Outcome::Retired;
        if (!collided && impact != IMPACT_NORMAL && !forced) return Outcome::Proceed;
        const auto action = collision();
        if (action == YR_B_REMOVE) return Outcome::Remove;
        if (action == YR_B_EXPLODE) forced = true;
        if (action == YR_B_PIERCE && !exhausted) {
            pierced = true;
            collided = forced = false;
            impact = IMPACT_NONE;
        }
        return Outcome::Proceed;
    }

    bool Finish(bool finalSegment) {
        if (finalSegment && !pierced) forced = true;
        return clipped && !pierced;
    }
    bool ContinueFlight(bool managed) const {
        return pierced || (managed && !forced && !collided && impact == IMPACT_NONE);
    }
};
}
