// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/ecs/hull_damage.h"

namespace YR::ECS {
// One synchronous notification chain, owned by the hit that changed health.
// A map action can repair, transfer, untag or destroy either endpoint.
struct HullEvents {
    enum class Result { Survived, Destroyed, Removed };
    enum class Ares { DamageAny=83, DamageBy=84, DestroyedBy=85 };

    template<class Runtime>
    static Result Resolve(Runtime& target,int before,HullDamage::Severity severity) {
        bool fatal=target.Health()<=0;
        const bool alreadySettled=target.Settled();
        // Credit includes synchronous attached-effect reactions. It validates
        // its own callbacks and can replace the tag or invalidate the source.
        if (!target.Credit(before) || !target.Active() ||
            (!alreadySettled && target.Settled()) || (!fatal && target.Health()<=0))
            return Result::Removed;
        if (target.Health()>0) fatal=false;
        if (!target.Tagged() && !fatal) {
            target.Redraw();
            return Result::Survived;
        }

        target.Watch();
        auto resume=[&] {
            if (!target.Refresh() || (!alreadySettled && target.Settled())) return false;
            // Zero was legal on entry for a lethal hit. Once repaired, another
            // death belongs to the nested action, including delayed explosions.
            if (target.Health()>0) fatal=false;
            return fatal || target.Health()>0;
        };
        auto spring=[&](auto event,bool withSource=false) {
            if (!target.Tagged()) return true;
            target.Spring(event,withSource);
            return resume();
        };
        if (target.Tagged()) {
            if (severity==HullDamage::Severity::Half &&
                ((target.Sourced() && !spring(Runtime::Yellow)) || !spring(Runtime::YellowAny)))
                return Result::Removed;
            if (severity==HullDamage::Severity::Major &&
                ((target.Sourced() && !spring(Runtime::Red)) || !spring(Runtime::RedAny)))
                return Result::Removed;
            // The native first-damage sequence raises the ANY event twice
            // when sourced. Only the second dispatch carries the attacker.
            if (target.Tagged() && target.Health()!=before && target.WasFull(before) &&
                ((target.Sourced() && !spring(Runtime::First)) || !spring(Runtime::FirstAny) ||
                 (target.Sourced() && !spring(Runtime::FirstAny,true))))
                return Result::Removed;
        }

        if (target.Tagged() && target.Health()<before) {
            // Hold the original house for this pair even when 84 captures
            // or removes the attacker. Event 85 prefers the explicit killer.
            auto* actor=target.Actor();
            auto damage=[&](Ares event,auto* house) {
                if (!target.Tagged()) return true;
                target.DamageEvent(event,house);
                return resume();
            };
            if ((actor && !damage(Ares::DamageBy,actor)) || !damage(Ares::DamageAny,actor))
                return Result::Removed;
            auto* killer=target.Killer();
            if (fatal && (killer || actor) && !damage(Ares::DestroyedBy,killer ? killer : actor))
                return Result::Removed;
        }

        if (fatal) {
            if (!alreadySettled) {
                target.Death();
                if (!target.Refresh()) return Result::Removed;
            }
            target.Detach();
            if (!target.Refresh()) return Result::Removed;
            target.Redraw();
            return Result::Destroyed;
        }

        if (target.Tagged() && target.Sourced() && target.Provokes()) {
            if (!spring(Runtime::Attacked,true) ||
                (target.Sourced() && !spring(Runtime::AttackedBy,true))) return Result::Removed;
        }
        target.Redraw();
        return Result::Survived;
    }
};
}
