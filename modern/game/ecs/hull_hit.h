// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <climits>

namespace YR::ECS {
// One synchronous hit. The caller owns the damage reference; shield callbacks
// can recursively deliver another hit, with independent local state.
struct HullHit {
    enum class Result { Damage, Complete, Removed };

    static int Negate(int value) { return value==INT_MIN ? INT_MAX : -value; }

    template<class Runtime>
    static Result Resolve(Runtime& target,int& damage,int& before,int& maximum,int distance,bool forced) {
        if (!forced) {
            const bool relative=target.Relative();
            // Technos already converted the percentage before house/veterancy scaling.
            if (relative && !target.Techno()) damage=target.Convert(damage);
            const int raw=damage;
            if (relative && raw<0)
                damage=distance<8 ? Negate(target.Armor(Negate(raw))) : 0;
            else
                damage=target.Armor(raw);

            if (raw>0 && damage>=0) {
                // Native shields have already committed the receipt before sharing.
                if (!damage && !relative && target.BuildingMinimum()) damage=1;
                if constexpr (requires { target.Absorb(damage,raw); }) if (target.Absorb(damage,raw)) {
                    if (!target.FinishBreak()) return Result::Removed;
                    // A break trigger or weapon may have changed health or type.
                    // The outer hit must not undo the nested change.
                    if (damage) {
                        before=target.Health();
                        maximum=target.Maximum();
                    }
                }
            }
            if (damage>0 && !target.ApplyEvasion(damage)) return Result::Removed;
        }
        if (damage>0) return Result::Damage;
        if (!damage) return Result::Complete;

        const int previous=target.Health();
        if (!target.Heal(0u-unsigned(damage),maximum)) return Result::Complete;
        if (!target.Credit(previous)) return Result::Removed;
        if (target.Health()!=previous) {
            const int frames=target.FlashDuration();
            if (frames>=0) target.Flash(frames ? frames : 7);
        }
        return Result::Complete;
    }
};
}
