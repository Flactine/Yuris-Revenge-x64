// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/ecs/mission_targeting.h"

namespace TargetingChecks {
using YR::ECS::MissionTargeting;

struct Scanner final : MissionChecks::Actor {
    using Actor::Actor;
    mutable int checks=0,plans=0;
    int moves=0,searches=0;
    bool armed=true,attackMove=false,withdraw=false;
    AbstractClass* found=nullptr;
    bool Is_Weapon_Equipped() const override { ++checks; return armed; }
    bool MegaMissionIsAttackMove() const override { ++plans; return attackMove; }
    void UpdateAttackMove() override { ++moves; }
    Coord Center_Coord() const override { return Coord(256,256,0); }
    bool Target_Something_Nearby(const Coord&,ThreatType threat) override {
        ++searches;
        TarCom=found;
        if (withdraw) IsActive=false;
        return threat==THREAT_RANGE && found;
    }
};

struct Actions {
    enum class During { Idle, Freeze, Delay, Board, Retire, Replace };
    During during=During::Idle;
    AbstractClass* incoming=nullptr;
    int notified=0,queries=0,dispatches=0;
    MissionType dispatched=MISSION_NONE;
    bool rounds=true;
    void Lost(TechnoClass&) { ++notified; }
    bool HasRounds() const { return rounds; }
    AbstractClass* Incoming(TechnoClass&) { ++queries; return incoming; }
    void Dispatch(TechnoClass& actor) {
        ++dispatches;
        dispatched=actor.CurrentMission;
        switch (during) {
            case During::Freeze: actor.EMPLockRemaining=3; break;
            case During::Delay: actor.TargetingTimer=6; break;
            case During::Board: actor.IsInLimbo=true; break;
            case During::Retire: actor.IsActive=false; break;
            case During::Replace: MissionChecks::Actor::Reregister(&actor); break;
            default: break;
        }
    }
};

static void Intercept(Scanner& actor,MissionChecks::Actor& focus,UnitTypeClass& type) {
    Actions actions;
    actions.incoming=&focus;
    actor.Set_Mission(MISSION_MOVE);
    actor.NavCom=&focus;
    actor.TargetingTimer=15;
    type.OpportunityFire=false;
    Check(MissionTargeting::Advance(actor,actions) && !actions.queries && !actor.TarCom && !actor.plans,
        "E9 moving unit without opportunity fire leaves the intercept index alone");
    type.OpportunityFire=true;
    actor.QueueMission(MISSION_RETURN,false);
    Check(MissionTargeting::Advance(actor,actions) && !actions.queries && actor.MissionQueue==MISSION_RETURN,
        "E9 interception cannot steal queued orders");
    actor.MissionQueue=MISSION_NONE;
    Check(MissionTargeting::Advance(actor,actions) && actions.queries==1 && actor.TarCom==&focus &&
        actor.NavCom==&focus && !actor.destinations && actions.dispatched==MISSION_MOVE,
        "E9 moving interception changes only the weapon target");
    Check(MissionTargeting::Advance(actor,actions) && actions.queries==1,
        "E9 an existing target excludes another projectile lookup");
    actor.Set_Mission(MISSION_WAIT);
    actor.ShouldLoseTargetNow=true;
    Check(MissionTargeting::Advance(actor,actions) && actions.notified==1 && !actor.TarCom &&
        actions.queries==1 && actor.MissionAccumulateTime==1,"E9 passive release reports target loss before dispatch");
    actor.ShouldLoseTargetNow=false;
    actor.Set_Mission(MISSION_GUARD_AREA);
    actions.rounds=false;
    Check(MissionTargeting::Advance(actor,actions) && actions.queries==1,"E9 empty round index skips the intercept search");
    actions.rounds=true;
    Check(MissionTargeting::Advance(actor,actions) && actions.queries==2 && actions.dispatched==MISSION_ATTACK &&
        actor.SuspendedMission==MISSION_GUARD_AREA && actor.TarCom==&focus && !actor.NavCom && actor.Restore_Mission() &&
        actor.CurrentMission==MISSION_GUARD_AREA && !actor.TarCom && actor.NavCom==&focus,
        "E9 zone guard intercepts before dispatch and can resume its patrol destination");
}

static void Scan(Scanner& actor,MissionChecks::Actor& focus) {
    Actions actions;
    actor.Set_Mission(MISSION_GUARD);
    actor.TargetingTimer=0;
    actor.found=&focus;
    actor.EMPLockRemaining=3;
    actor.EMPDeactivated=true;
    Check(MissionTargeting::Advance(actor,actions) && !actions.dispatches && !actor.plans,
        "E9 disabled EMP actor skips both mission and scan");
    actor.EMPDeactivated=false;
    Check(MissionTargeting::Advance(actor,actions) && actions.dispatches==1 && !actor.plans,
        "E9 EMP without deactivation still runs missions but suppresses scans");
    actor.EMPLockRemaining=0;
    actions.during=Actions::During::Freeze;
    Check(MissionTargeting::Advance(actor,actions) && actions.dispatches==2 && !actor.plans,
        "E9 EMP triggered inside a mission takes effect before acquisition");
    actor.EMPLockRemaining=0;
    actions.during=Actions::During::Delay;
    Check(MissionTargeting::Advance(actor,actions) && !actor.plans && actor.TargetingTimer.Value()==6,
        "E9 mission can move the targeting deadline without an extra search");
    actor.TargetingTimer=0;
    actions.during=Actions::During::Idle;
    actor.attackMove=true;
    Check(MissionTargeting::Advance(actor,actions) && actor.moves==1 && !actor.searches && !actor.checks,
        "E9 attack move owns the due scan independently of opportunity fire");
    actor.attackMove=false;
    actor.armed=false;
    Check(MissionTargeting::Advance(actor,actions) && !actor.searches && actor.checks==1,"E9 weaponless guard exits before search");
    actor.armed=true;
    actor.checks=0;
    Check(MissionTargeting::Advance(actor,actions) && actor.searches==1 && actor.checks==1 &&
        actor.TarCom==&focus && actor.ShouldLoseTargetNow && actor.unknown_4FC==unsigned(::Frame),
        "E9 opportunity fire reads equipment once and records a newly acquired target");
    actor.ShouldLoseTargetNow=false;
    Check(actor.FUN_00709480() && !actor.ShouldLoseTargetNow && actor.checks==2 && actor.searches==2,
        "E9 independent teleport acquisition reads fresh equipment and preserves an unchanged target");
    actor.armed=false;
    Check(!actor.CanOpportunityFire() && !actor.CanPassiveAcquireTargets(),"E9 no weapon proof survives a call boundary");
    actor.armed=true;
    actor.IsInLimbo=false;
    actions.during=Actions::During::Board;
    Check(MissionTargeting::Advance(actor,actions) && actor.searches==2,
        "E9 boarding during a mission ends ground acquisition");
    actions.during=Actions::During::Idle;
    actor.InOpenToppedTransport=true;
    Check(MissionTargeting::Advance(actor,actions) && actor.searches==3,
        "E9 an already hidden passenger retains its explicit targeting tick");
    actor.InOpenToppedTransport=false;
    actions.during=Actions::During::Retire;
    Check(!MissionTargeting::Advance(actor,actions) && actor.searches==3,
        "E9 retirement inside a mission prevents subsequent scans");
    actor.IsActive=true;
    actions.during=Actions::During::Replace;
    Check(!MissionTargeting::Advance(actor,actions) && actor.searches==3,
        "E9 re-registration inside a mission prevents subsequent scans");
    actions.during=Actions::During::Idle;
    actor.withdraw=true;
    actor.TarCom=nullptr;
    Check(!MissionTargeting::Advance(actor,actions) && actor.searches==4 && !actor.ShouldLoseTargetNow,
        "E9 no late lose-target write when a scan retires its source");
}
}

static void CheckMissionTargeting(HouseClass& owner) {
    YR::Common::Engine::Transition start(YR::Common::Phase::Initializing);
    start.Begin(GAME_NORMAL);
    start.Commit();
    UnitTypeClass type("E9_SCAN");
    type.MaxStrength=100;
    type.CanPassiveAquire=true;
    {
        MissionChecks::Actor focus(type,owner);
        TargetingChecks::Scanner actor(type,owner);
        TargetingChecks::Intercept(actor,focus,type);
        TargetingChecks::Scan(actor,focus);
    }
    YR::Common::Engine::Retire();
}
