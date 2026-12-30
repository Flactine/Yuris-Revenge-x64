// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "game/ecs/callback_registration.h"
#include "game/ecs/team_schedule.h"
#include "foot.h"
#include "script.h"
#include "team.h"
#include <climits>

namespace YR::ECS {
// Only borrow native state inside a synchronous order. A callback can change
// teams, switch to another activation of the same script, or retire a goal.
// No order snapshot is kept while walking members that need no commands.
class TeamOrders final {
    TeamTurn turn;
    const TeamClass& team;
    const TeamTypeClass* const type;
    const HouseClass* const house;
    const ScriptClass* const script;
    const int activation, line;
    const bool moving, next, retarget, suspended;
public:
    explicit TeamOrders(const TeamClass& t) : turn(t), team(t), type(t.Class), house(t.House),
        script(t.Script), activation(script ? script->ID : 0), line(script ? script->Current_Line() : -1),
        moving(t.IsMoving), next(t.IsNextMission), retarget(t.TargetNotAssigned), suspended(t.Suspended) {}

    bool Valid() const {
        return turn.Stable() && team.Class == type && team.House == house &&
            team.Script == script && (!script || (script->ID == activation && script->Current_Line() == line)) &&
            team.IsMoving == moving && team.IsNextMission == next && team.TargetNotAssigned == retarget &&
            team.Suspended == suspended;
    }
    bool Stop() const {
        turn.Interrupt();
        return false;
    }

    class Member final {
        const TeamOrders& batch;
        FootClass& unit;
        const CallbackRegistration subject;
        const TeamClass* const membership;
        const FootClass* const successor;
        const TechnoTypeClass* const type;
        const HouseClass* const owner;
        const AbstractClass* const goal;
        const AbstractClass* const target;
        const AbstractClass* const original;
        const AbstractClass* const zone;
        const AbstractClass* const closest;
        const int key;
        const bool placed, alive;
    public:
        Member(const TeamOrders& b, FootClass& u, const AbstractClass* g) :
            batch(b), unit(u), subject(u,TargetTracker), membership(u.Team), successor(u.Member),
            type(u.TClass), owner(u.House), goal(g), target(b.team.Target), original(b.team.MissionTarget),
            zone(b.team.Zone), closest(b.team.ClosestMember), key(g && g->Is_Techno() ? g->ID : 0),
            placed(!u.IsInLimbo), alive(u.IsActive && u.Strength > 0 && !u.DestructionSettled) {}

        bool Current() const {
            // Never access the team or actor before its lifetime test.
            if (batch.Valid() && batch.team.Target == target && batch.team.MissionTarget == original &&
                batch.team.Zone == zone && batch.team.ClosestMember == closest &&
                subject.Current(TargetTracker) && subject.Current(TargetTracker,goal,key) &&
                unit.Team == membership && unit.Member == successor && unit.House == owner &&
                unit.TClass == type && (!placed || !unit.IsInLimbo) &&
                (!alive || (unit.IsActive && unit.Strength > 0 && !unit.DestructionSettled))) return true;
            return batch.Stop();
        }

        // Non-immediate native queueing may decline a request, but it
        // never starts a different mission or writes navigation itself.
        bool Queue(MissionType request) const {
            const auto before = unit.CurrentMission;
            const auto pending = unit.MissionQueue;
            auto* const nav = unit.NavCom;
            auto* const tar = unit.TarCom;
            unit.QueueMission(request,false);
            if (!Current()) return false;
            if (unit.CurrentMission != before || unit.NavCom != nav || unit.TarCom != tar ||
                (unit.MissionQueue != request && unit.MissionQueue != pending)) return batch.Stop();
            return true;
        }
        bool StartMove() const {
            if (!Queue(MISSION_MOVE)) return false;
            const auto expected = unit.MissionQueue;
            const auto before = unit.CurrentMission;
            const bool ready = unit.Ready_To_Next_Mission();
            if (!Current()) return false;
            if (unit.MissionQueue != expected || unit.CurrentMission != before) return batch.Stop();
            if (!ready) return true;
            unit.Commence();
            if (!Current()) return false;
            // A mission-begin callback can install a higher-priority order.
            if ((unit.CurrentMission != before && unit.CurrentMission != MISSION_MOVE) ||
                (unit.MissionQueue != expected && unit.MissionQueue != MISSION_NONE)) return batch.Stop();
            return true;
        }
    };
};

struct TeamGuard {
    static constexpr int Ticks(int seconds, int rate) {
        return seconds <= 0 || rate <= 0 ? 0 : seconds > INT_MAX / rate ? INT_MAX : seconds * rate;
    }
    // Only UnitClass is known to return from Assign_Destination(nullptr)
    // without clearing yield/parking/aircraft state in this exact case.
    static bool Standing(const FootClass& unit) {
        return unit.RTTI == RTTI_UNIT && unit.CurrentMission == MISSION_GUARD &&
            unit.MissionQueue == MISSION_NONE && !unit.NavCom && !unit.SpeedHeld &&
            !unit.UnlimboingInfantry;
    }
};

// A reduction for one ordered movement pass. Completion needs a participant
// and is vetoed by any waiting member, even if a later member has arrived.
struct TeamArrival {
    bool found = false;
    bool waiting = false;

    static constexpr int Scale(int value, int factor) {
        return value > INT_MAX/factor ? INT_MAX :
            value < INT_MIN/factor ? INT_MIN : value * factor;
    }
    static bool Unloading(const FootClass& unit) {
        return unit.Mission == MISSION_UNLOAD || unit.MissionQueue == MISSION_UNLOAD;
    }
    static bool HoldForNext(const FootClass& unit, const AbstractClass* goal, ScriptClass& script);
    static bool Navigating(const FootClass& unit, int distance, int radius);
    bool Complete() const { return found && !waiting; }
};
}
