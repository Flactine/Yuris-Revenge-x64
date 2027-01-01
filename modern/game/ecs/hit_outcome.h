// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_combat.h"
#include <climits>

namespace YR::ECS {
// A receipt is scoped to one hull commit. Effects may change current health
// again, but must never change the amount credited to this impact.
struct HitOutcome {
    enum class Path { Stop, Survivor, Death };
    enum class Resume { Continue, Transferred, Removed };
    struct Decision {ResultType result;Path path;};

    Common::Combat::Impact impact;
    int damage;
    bool negative,forced;

    static int Truncate(double n) {
        if (n!=n) return 0;
        if (n>=INT_MAX) return INT_MAX;
        if (n<=INT_MIN) return INT_MIN;
        return int(n);
    }
    static int Delay(int frames,double atMax,double spread,int distance) {
        if (!(spread>0.) || !distance || !frames) return frames;
        return Truncate(frames+(atMax-1.)*frames*distance/spread);
    }
    static int Anger(int cost,int damage,int maximum) {
        return maximum>0 ? Truncate(cost*(double(damage)/maximum)) : 0;
    }
    int Loss() const {return Truncate(-double(impact.health.Delta()));}

    template<class Runtime>
    Decision Resolve(Runtime& target) const {
        constexpr Decision stop{RESULT_ALREADY_DESTROYED,Path::Stop};
        auto result=impact.result;
        if (result==RESULT_ALREADY_DESTROYED) return stop;
        const int loss=Loss();
        target.Report(loss);
        if (loss>0) target.Notify(loss);
        // A synchronous counter action can retire this recipient. Older
        // observers only consume the receipt and have no continuation result.
        const auto settle=[&] { return target.Counters(loss,impact.health.before,result==RESULT_DESTROYED); };
        if constexpr (requires { !settle(); }) {
            if (!settle()) return stop;
        } else settle();
        if (!negative && impact.Survived() && impact.DealtDamage() && target.Health()>0)
            target.DelayHealing();
        if (!forced && target.Health()>0 && target.Effects()) {
            // Triggered repairs may already have restored the hull. The hit
            // effect gate uses incoming damage rather than the final HP delta.
            switch (target.Apply(result!=RESULT_NONE && damage>0,negative)) {
                case Resume::Removed:return stop;
                case Resume::Transferred:return {result,Path::Stop};
                default:break;
            }
        }
        target.Anger(damage);
        if (result==RESULT_DESTROYED && target.DelayDeath()) return stop;
        if (result!=RESULT_NONE) {
            target.Flash();
            if (result!=RESULT_DESTROYED) target.Reveal(Truncate(double(damage)*2.));
        }
        if (!target.Health()) result=RESULT_DESTROYED;
        if (result==RESULT_DESTROYED) return {result,Path::Death};
        if (result!=RESULT_NONE && loss>0 && target.Health()>0 && target.Trigger(loss)) {
            switch (target.AfterHit(loss)) {
                case Resume::Removed:return stop;
                case Resume::Transferred:return {result,Path::Stop};
                default:break;
            }
        }
        return {result,Path::Survivor};
    }
};
}
