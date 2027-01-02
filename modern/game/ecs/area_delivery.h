// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"
#include <cmath>

namespace YR::ECS {
struct AreaPresence {
    template<class Unit>
    static bool Carrier(const Unit& unit) {
        return unit.LiftedUnit>=0 && unit.IsActive && unit.IsDown && !unit.IsInLimbo && unit.Strength>0;
    }

    template<class Unit, class Payload>
    static bool Suspended(const Unit& cargo, const Unit& carrier, Payload payload) {
        return Carrier(carrier) && cargo.IsActive && cargo.IsInLimbo && cargo.Strength>0 &&
            cargo.Class && cargo.Transporter==&carrier && carrier.LiftedUnit==cargo.Fetch_ID() && payload(cargo);
    }

    template<class Foot, class Layer>
    static bool Underground(const Foot& unit, Layer underground) {
        return unit.Layer==underground && unit.IsActive && !unit.IsDown && !unit.IsInLimbo &&
            unit.Strength>0 && !unit.IsSinking && !unit.IsIronCurtained() && unit.In_Which_Layer()==underground;
    }

    static int DepthDistance(const Coord& at,const Coord& point,double reach,bool flat) {
        const double dx=double(point.X)-at.X, dy=double(point.Y)-at.Y, dz=flat ? 0. : double(point.Z)-at.Z;
        const double squared=dx*dx+dy*dy+dz*dz;
        return squared<=reach*reach ? int(std::sqrt(squared)) : -1;
    }
};

// One plan per explosion. The first eligible footprint cell owns the
// one-shot effects. The last curtain cell takes damage before protection.
struct AreaDelivery {
    bool timing, fracture, trigger, release, ammo, emp;
    bool onlyBreak, damage;

    bool NeedsPulse() const { return timing || fracture || trigger || release || ammo || emp; }

    template<class Runtime, class Apply>
    bool Commit(Runtime& target, bool first, bool affect, bool effects, bool curtain, Apply apply) const {
        bool hit=false;
        if (first && affect) {
            if (!onlyBreak && timing) target.Timing();
            if ((fracture || (!onlyBreak && (trigger || release))) && !apply(hit)) return true;
            if (onlyBreak) return hit;
            if (ammo && target.Ammo()) hit=true;
        }
        if (onlyBreak) return hit;
        if (first && effects && emp) {
            hit=true;
            if (target.Emp() || !target.Refresh()) return true;
        }
        if (affect && damage) {
            hit=true;
            const bool destroyed=target.Damage();
            if (curtain && (destroyed || !target.Refresh())) return true;
        }
        if (curtain && effects) {
            target.Curtain();
            return true;
        }
        return hit;
    }

    // Separate callbacks can retire the target between any two effects.
    template<class Runtime>
    bool Commit(Runtime& target, bool first, bool affect, bool effects, bool curtain) const {
        return Commit(target,first,affect,effects,curtain,[&](bool& hit) {
            if (fracture && target.Fracture()) {
                hit=true;
                if (!target.Refresh()) return false;
            }
            if (onlyBreak) return true;
            if (trigger && target.Trigger() && !target.Refresh()) return false;
            if (release && target.Release()) {
                hit=true;
                if (!target.Refresh()) return false;
            }
            return true;
        });
    }
};
}
