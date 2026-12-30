// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "game/ecs/mission_state.h"

namespace YR::ECS {
struct MissionTargeting {
    // Proofs live only for one synchronous scan. A subsequent mission, DLL
    // call or equipment change must always take its own sample.
    enum class Armament { Unknown, Equipped, Factory };
    enum class Intercept { Skip, Moving, Guard };

    static bool Passive(const TechnoClass& actor,Armament known);
    static bool Permitted(const TechnoClass& actor,Armament known);
    static bool Fire(TechnoClass& actor,Armament known);

    template<class Actions>
    static Intercept Interception(const TechnoClass& actor,Actions& actions) {
        if (actor.TarCom || actor.MissionQueue!=MISSION_NONE || !actions.HasRounds()) return Intercept::Skip;
        if (actor.CurrentMission==MISSION_GUARD || actor.CurrentMission==MISSION_GUARD_AREA)
            return Intercept::Guard;
        if (actor.CurrentMission==MISSION_MOVE) {
            const auto* type=actor.TClass;
            if (type && type->OpportunityFire) return Intercept::Moving;
        }
        return Intercept::Skip;
    }
    static bool Release(const TechnoClass& actor) {
        return actor.ShouldLoseTargetNow && actor.TarCom && actor.Is_Passive_Mission() &&
            !(actor.CurrentMission==MISSION_UNLOAD && FactoryDefense::Armed(actor));
    }
    static void Scan(TechnoClass& actor) {
        if (actor.MegaMissionIsAttackMove()) {
            actor.UpdateAttackMove();
        } else if (actor.Is_Moving_Guarding_Or_Harvesting()) {
            if (actor.Is_Weapon_Equipped()) Fire(actor,Armament::Equipped);
        } else if (actor.CurrentMission==MISSION_UNLOAD && !actor.TarCom && FactoryDefense::Armed(actor)) {
            Fire(actor,Armament::Factory);
        }
    }

    // The order is observable. In particular a mission can replace the
    // targeting deadline, change EMP state, or retire the actor. Never build
    // one speculative plan for all three phases at the beginning of a tick.
    template<class Actions>
    static bool Advance(TechnoClass& actor,Actions& actions) {
        if (!actor.IsActive) return false;
        const CallbackRegistration before(actor,TargetTracker);
        const bool placed=!actor.IsInLimbo;
        const auto live=[&]() { return before.Current(TargetTracker) && actor.IsActive; };
        if (Release(actor)) {
            actor.Assign_Target(nullptr);
            if (!live()) return false;
            if (!actor.TarCom) {
                actions.Lost(actor);
                if (!live()) return false;
            }
        }
        ++actor.MissionAccumulateTime;
        const auto intercept=Interception(actor,actions);
        if (intercept!=Intercept::Skip) {
            if (auto* incoming=actions.Incoming(actor)) {
                if (intercept==Intercept::Moving) actor.Assign_Target(incoming);
                else actor.Override_Mission(MISSION_ATTACK,incoming,nullptr);
                if (!live()) return false;
            }
        }
        if (!actor.EMPLockRemaining || !actor.EMPDeactivated) {
            actions.Dispatch(actor);
            if (!live()) return false;
        }
        // Existing hidden occupants have explicit ticks (e.g. OpenTopped).
        // A unit just withdrawn by its own mission has no further world scan.
        if (!actor.EMPLockRemaining && !actor.TargetingTimer.Value() && actor.Strength>0 &&
            !actor.DestructionSettled && (!placed || !actor.IsInLimbo)) {
            Scan(actor);
            return live();
        }
        return true;
    }
};
}
