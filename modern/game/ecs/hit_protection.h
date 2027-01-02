// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <climits>

namespace YR::ECS {
// The sign of the incoming request survives relative and provider scaling.
// Recomputing it after a conversion changes healing, armor and curtain gates.
struct HitProtection {
    enum class Route { Hull, Blocked, Removed, Frenzy };
    bool forced,negative,relative;

    static int Readiness(int rounds,int capacity,int damage,int maximum,double multiplier) {
        if (maximum<=0) return rounds;
        const double ratio=double(damage)/maximum*multiplier;
        const double remaining=rounds-capacity*ratio;
        if (remaining!=remaining) return rounds;
        // Native repairs can increase readiness beyond the nominal capacity.
        return remaining<=0 ? 0 : remaining>=INT_MAX ? INT_MAX : int(remaining);
    }

    template<class Runtime>
    Route Resolve(Runtime& target,int& damage) const {
        return Resolve(target,damage,!forced && target.Curtain() ? target.Protection(damage) : 0);
    }

    // A prior intake owns the policy decision. The physical curtain may
    // still appear or expire during callbacks before the hull is reached.
    template<class Runtime>
    Route Resolve(Runtime& target,int& damage,int protection) const {
        const auto block=[&] {damage=0;return Route::Blocked;};
        if (negative && protection<0) return block();
        if (!forced && !damage && target.Warhead()) {
            if (!relative && !target.AllowZero()) return Route::Blocked;
            if (target.Health()<=0) return Route::Blocked;
            if (protection<=0 && target.Curtain()) {
                target.Penetrate();
                return Route::Blocked;
            }
            if (target.Effects() && !target.Warping() && !target.Immune() && !target.SameType() &&
                !target.ZeroEffects(negative)) return Route::Removed;
            return Route::Blocked;
        }

        if (!forced) {
            if ((!negative || relative) && !target.Armor(damage)) return Route::Removed;
            if (!negative) {
                if (damage<1) damage=1;
                if (target.SameType()) return Route::Blocked;
                // Armor animations can change protection. Recheck the curtain.
                if (protection<=0 && target.Curtain()) {
                    target.Penetrate();
                    target.Light(damage>INT_MAX/2 ? INT_MAX : damage*2);
                    return block();
                }
            }
            if (target.Warping()) return block();
        }
        // Readiness is affected before bunker and warhead-specific immunity.
        target.Readiness(damage);
        if (!target.Warhead()) return Route::Hull;
        if ((!forced && target.Bunker()) || target.Immune()) return block();
        if (target.Psychedelic()) return target.Frenzy(damage) ? Route::Frenzy : Route::Blocked;
        return Route::Hull;
    }
};
}
