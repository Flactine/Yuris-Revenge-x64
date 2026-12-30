// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "game/ecs/mission_state.h"
#include "game/ecs/callback_registration.h"

namespace YR::ECS {
// The timer is the existing simulation-frame deadline. Do not dispatch the
// queued order until Commence, or run a second mission inside the same step.
struct MissionDispatch {
    static int Invoke(MissionClass& actor) {
        switch (actor.CurrentMission) {
            case MISSION_SLEEP:return actor.Do_MISSION_SLEEP();
            case MISSION_HARMLESS:return actor.Do_MISSION_HARMLESS();
            case MISSION_ENTER:return actor.Do_MISSION_ENTER();
            case MISSION_CONSTRUCTION:return actor.Do_MISSION_CONSTRUCTION();
            case MISSION_DECONSTRUCTION:return actor.Do_MISSION_DECONSTRUCTION();
            case MISSION_ATTACK:return actor.Do_MISSION_ATTACK();
            case MISSION_RETREAT:return actor.Do_MISSION_RETREAT();
            case MISSION_HARVEST:return actor.Do_MISSION_HARVEST();
            case MISSION_GUARD_AREA:return actor.Do_MISSION_GUARD_AREA();
            case MISSION_RETURN:return actor.Do_MISSION_RETURN();
            case MISSION_STOP:return actor.Do_MISSION_STOP();
            case MISSION_AMBUSH:return actor.Do_MISSION_AMBUSH();
            case MISSION_UNLOAD:return actor.Do_MISSION_UNLOAD();
            case MISSION_REPAIR:return actor.Do_MISSION_REPAIR();
            case MISSION_OPEN:return actor.Do_MISSION_OPEN();
            case MISSION_MISSILE:return actor.Do_MISSION_MISSILE();
            case MISSION_GUARD:return actor.Do_MISSION_GUARD();
            case MISSION_CAPTURE:return actor.Do_MISSION_CAPTURE();
            case MISSION_EATEN:return actor.Do_MISSION_EATEN();
            case MISSION_MOVE:return actor.Do_MISSION_MOVE();
            case MISSION_HUNT:return actor.Do_MISSION_HUNT();
            case MISSION_RESCUE:return actor.Do_MISSION_RESCUE();
            case MISSION_PATROL:return actor.Do_MISSION_PATROL();
            case MISSION_PARADROP_APPROACH:return actor.Do_MISSION_PARADROP_APPROACH();
            case MISSION_PARADROP_OVERFLY:return actor.Do_MISSION_PARADROP_OVERFLY();
            case MISSION_SPYPLANE_APPROACH:return actor.Do_MISSION_SPYPLANE_APPROACH();
            case MISSION_SPYPLANE_OVERFLY:return actor.Do_MISSION_SPYPLANE_OVERFLY();
            case MISSION_WAIT:return actor.Do_MISSION_WAIT();
            case MISSION_STICKY:return actor.Do_MISSION_GUARD();
            case MISSION_SABOTAGE:return actor.Do_MISSION_CAPTURE();
            default:return actor.Do_MISSION_SLEEP();
        }
    }
    template<class Index>
    static void Run(MissionClass& actor,MissionState::Clock& timer,const Index& index) {
        if (!actor.IsActive || timer.Value()!=0 || actor.Strength<=0) return;
        const CallbackRegistration dispatch(actor,index);
        const int delay=Invoke(actor);
        // A handler can start the next mission. Preserve its native return
        // delay unless the callback removed or replaced the actor itself.
        if (dispatch.Current(index) && actor.IsActive) timer=delay;
    }
};
}
