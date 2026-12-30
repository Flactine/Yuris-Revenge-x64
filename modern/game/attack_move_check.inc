// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mission_state_check.inc"
#include "event.h"

namespace AttackMoveChecks {
struct Actor : MissionChecks::Actor {
    bool canAttackMove=true,cancelDuringSearch=false,replaceDuringSearch=false;
    AbstractClass *found=nullptr,*within=nullptr;
    int scans=0;
    bool InAuxiliarySearchRange(AbstractClass* target) const override { return within && within==target; }
    bool Is_Weapon_Equipped() const override { return true; }
    bool Target_Something_Nearby(const Coord&,ThreatType) override {
        ++scans;
        TarCom=found;
        if (cancelDuringSearch) ClearMegaMissionData();
        if (replaceDuringSearch) Reregister(this);
        return found!=nullptr;
    }
    using MissionChecks::Actor::Actor;
    bool CanAttackOnTheMove() const override { return canAttackMove; }
    ~Actor() override {
        ClearMegaMissionData();
        TarCom=NavCom=SuspendedTarCom=SuspendedNavCom=nullptr;
        CurrentMission=MissionQueue=SuspendedMission=MISSION_NONE;
    }
};

static bool Clear(const Actor& actor) {
    return actor.MegaMission==MISSION_NONE && !actor.MegaDestination && !actor.MegaTarget &&
        !actor.HasAttackMoveTarget;
}

static void Continue(Actor& actor,MissionType mission,AbstractClass* goal,const char* name) {
    // Isolate only dispatch effects. Keep the real stored mega command, native
    // QueueMission/Commence and identity checks. Actor's virtual assignments
    // record the chosen object without requiring map cells or a locomotor.
    actor.Set_Mission(MISSION_GUARD);
    actor.MissionQueue=MISSION_NONE;
    actor.TarCom=actor.NavCom=nullptr;
    actor.targets=actor.destinations=0;
    actor.HasAttackMoveTarget=true;
    const bool continued=actor.ContinueMegaMission();
    if (mission==MISSION_NONE) {
        Check(!continued && Clear(actor) && !actor.targets && !actor.destinations &&
            actor.CurrentMission==MISSION_GUARD && actor.MissionQueue==MISSION_NONE,name);
    } else {
        const bool move=mission==MISSION_MOVE;
        Check(continued && actor.CurrentMission==mission && actor.MissionQueue==MISSION_NONE &&
            actor.MegaMission==MISSION_ATTACK_MOVE && !actor.HasAttackMoveTarget &&
            actor.destinations==int(move) && actor.targets==int(!move) &&
            actor.NavCom==(move ? goal : nullptr) && actor.TarCom==(move ? nullptr : goal),name);
    }
}
}

static void CheckAttackMove(HouseClass& owner) {
    YR::Common::Engine::Transition start(YR::Common::Phase::Initializing);
    start.Begin(GAME_NORMAL);
    start.Commit();
    UnitTypeClass type("E9_ATTACK_MOVE");
    type.MaxStrength=100;
    {
        AttackMoveChecks::Actor first(type,owner),second(type,owner),actor(type,owner);
        // Normal constructors register all three objects for real TargetClass
        // encoding/lookup. Only the actor leaves fixture limbo: Continue checks
        // that flag after queuing. Never unlimbo into a map or execute events;
        // RespondMegaEventMission and ContinueMegaMission are the tested seams.
        actor.IsInLimbo=false;
        const auto order=[&](MissionType mission,AbstractClass* target,AbstractClass* destination) {
            EventClass event(owner.HeapID,TargetClass(&actor),mission,TargetClass(target),
                TargetClass(destination),TargetClass());
            return actor.RespondMegaEventMission(&event);
        };
        const auto state=[&](AbstractClass* destination,AbstractClass* target) {
            return actor.MegaMission==MISSION_ATTACK_MOVE && actor.MegaDestination==destination &&
                actor.MegaTarget==target && !actor.HasAttackMoveTarget;
        };
        Check(TargetClass(&first).As_Abstract()==&first && TargetClass(&second).As_Abstract()==&second,
            "E9 attack-move fixture uses registered native event targets");

        Check(order(MISSION_ATTACK_MOVE,nullptr,&first)==MISSION_MOVE && state(&first,nullptr),
            "E9 attack-move destination starts a movement command");
        actor.HasAttackMoveTarget=true;
        Check(order(MISSION_ATTACK_MOVE,&second,nullptr)==MISSION_ATTACK && state(nullptr,&second),
            "E9 consecutive destination-to-target command removes the old mega destination");
        AttackMoveChecks::Continue(actor,MISSION_ATTACK,&second,
            "E9 continue destination-to-target selects the last attack target");

        Check(order(MISSION_ATTACK_MOVE,&first,nullptr)==MISSION_ATTACK && state(nullptr,&first),
            "E9 attack-move target replaces the previous target");
        actor.HasAttackMoveTarget=true;
        Check(order(MISSION_ATTACK_MOVE,nullptr,&second)==MISSION_MOVE && state(&second,nullptr),
            "E9 consecutive target-to-destination command removes the old mega target");
        AttackMoveChecks::Continue(actor,MISSION_MOVE,&second,
            "E9 continue target-to-destination selects the last destination");

        Check(order(MISSION_ATTACK_MOVE,&first,&second)==MISSION_MOVE && state(&second,nullptr),
            "E9 attack-move event with both fields retains destination priority");
        AttackMoveChecks::Continue(actor,MISSION_MOVE,&second,
            "E9 continue event with both fields moves to its destination");
        // Preserve the existing destination-first interpretation of an older
        // dual-field state as well as the priority of a new dual-field event.
        actor.MegaDestination=&first;
        actor.MegaTarget=&second;
        AttackMoveChecks::Continue(actor,MISSION_MOVE,&first,
            "E9 continue existing dual-field state retains destination priority");

        Check(order(MISSION_ATTACK_MOVE,nullptr,nullptr)==MISSION_ATTACK_MOVE && AttackMoveChecks::Clear(actor),
            "E9 empty attack-move command clears the previous mega state");
        AttackMoveChecks::Continue(actor,MISSION_NONE,nullptr,
            "E9 continue empty attack-move has no old destination or target");

        // Each downgrade starts with a real supported attack-move command, so
        // a capability change cannot hide stale state behind an empty fixture.
        const struct { bool target,destination; MissionType mission; } downgraded[] = {
            {true,false,MISSION_ATTACK}, {false,true,MISSION_MOVE},
            {true,true,MISSION_ATTACK}, {false,false,MISSION_MOVE}
        };
        for (const auto& input:downgraded) {
            actor.canAttackMove=true;
            order(MISSION_ATTACK_MOVE,&first,&second);
            actor.HasAttackMoveTarget=true;
            actor.canAttackMove=false;
            Check(order(MISSION_ATTACK_MOVE,input.target ? &first : nullptr,
                input.destination ? &second : nullptr)==input.mission && AttackMoveChecks::Clear(actor),
                "E9 unsupported attack-move downgrades with native target priority and clears mega state");
            AttackMoveChecks::Continue(actor,MISSION_NONE,nullptr,
                "E9 continue downgraded order cannot resume an old mega command");
        }
        actor.canAttackMove=true;
        for (const auto mission:{MISSION_MOVE,MISSION_ATTACK,MISSION_STOP}) {
            order(MISSION_ATTACK_MOVE,&first,&second);
            actor.HasAttackMoveTarget=true;
            Check(order(mission,&second,&first)==mission && AttackMoveChecks::Clear(actor),
                "E9 ordinary movement attack and stop clear every attack-move field");
            AttackMoveChecks::Continue(actor,MISSION_NONE,nullptr,
                "E9 continue ordinary order cannot resume an old mega command");
        }

        actor.Set_Mission(MISSION_MOVE);
        actor.TarCom=nullptr;
        order(MISSION_ATTACK_MOVE,nullptr,&first);
        actor.found=&second;
        actor.UpdateAttackMove();
        Check(actor.CurrentMission==MISSION_ATTACK && actor.HasAttackMoveTarget && actor.TarCom==&second &&
            actor.MegaDestination==&first && actor.scans==1,
            "E9 attack-move scan engages one incidental target and retains its route");
        actor.within=&second;
        actor.UpdateAttackMove();
        Check(actor.scans==1 && actor.TarCom==&second && actor.HasAttackMoveTarget,
            "E9 an incidental target still in auxiliary range suppresses reselection");
        actor.TarCom=nullptr;
        Check(actor.RefreshMegaMission() && actor.NavCom==&first && !actor.HasAttackMoveTarget &&
            actor.CurrentMission==MISSION_MOVE,"E9 completed engagement resumes the original ground order");
        actor.found=nullptr;
        actor.within=nullptr;
        order(MISSION_ATTACK_MOVE,&second,nullptr);
        actor.UpdateAttackMove();
        Check(actor.scans==2 && actor.TarCom==&second && !actor.HasAttackMoveTarget,
            "E9 no incidental target restores the primary attack objective");
        actor.within=&second;
        actor.UpdateAttackMove();
        Check(actor.scans==2,"E9 reachable primary attack objective suppresses incidental scan");
        actor.Set_Mission(MISSION_UNLOAD);
        type.IsSimpleDeployer=true;
        actor.UpdateAttackMove();
        Check(actor.CurrentMission==MISSION_UNLOAD && actor.MegaTarget==&second && actor.scans==2,
            "E9 explicit simple deployment survives a due attack-move update");
        type.IsSimpleDeployer=false;
        actor.Set_Mission(MISSION_MOVE);
        actor.within=actor.TarCom=nullptr;
        actor.found=&first;
        actor.cancelDuringSearch=true;
        actor.UpdateAttackMove();
        Check(actor.scans==3 && AttackMoveChecks::Clear(actor) && actor.CurrentMission==MISSION_MOVE,
            "E9 a replacement order during search cannot be overwritten by a late acquisition");
        actor.cancelDuringSearch=false;
        actor.TarCom=nullptr;
        order(MISSION_ATTACK_MOVE,nullptr,&first);
        actor.replaceDuringSearch=true;
        actor.UpdateAttackMove();
        Check(actor.scans==4 && !actor.HasAttackMoveTarget && actor.CurrentMission==MISSION_MOVE,
            "E9 a replacement registration cannot inherit the previous unit's attack-move scan");
    }
    YR::Common::Engine::Retire();
}
