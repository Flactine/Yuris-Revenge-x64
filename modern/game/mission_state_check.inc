// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/ecs/mission_dispatch.h"
#include "aircraft.h"

namespace MissionChecks {
using namespace YR::ECS;

struct Actor : UnitClass {
    enum class OnTarget { Nothing, Redirect, Retire, ReplaceDestination, Settle };
    enum class OnDispatch { Nothing, StartNext, Retire, Replace, Other };
    OnTarget onTarget=OnTarget::Nothing;
    OnDispatch onDispatch=OnDispatch::Nothing;
    AbstractClass* replace=nullptr;
    int starts=0, targets=0, destinations=0, calls=0;
    bool ready=true;
    MissionType handled=MISSION_NONE;

    Actor(UnitTypeClass& type,HouseClass& owner) {
        Class=&type;
        Set_Owner(&owner);
        IsActive=true;
        IsInLimbo=true;
        Strength=100;
    }
    ~Actor() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
    void Prime(int ticks) { Set_Mission_Timer(ticks); }
    bool Ready_To_Next_Mission() const override { return ready; }
    bool Commence() override { ++starts; return MissionClass::Commence(); }
    void Assign_Destination(AbstractClass* value,bool) override { ++destinations; NavCom=value; }
    void Assign_Target(AbstractClass* value) override {
        ++targets;
        TarCom=value;
        switch (onTarget) {
            case OnTarget::Redirect: Set_Mission(MISSION_RETURN); break;
            case OnTarget::Retire: IsActive=false; break;
            case OnTarget::ReplaceDestination: Reregister(replace); break;
            case OnTarget::Settle: DestructionSettled=true; break;
            default: break;
        }
    }
    static void Reregister(AbstractClass* actor) {
        Check(actor && TargetTracker.Remove_Index(actor->ID) && TargetTracker.Add_Index(actor->ID,actor),
            "E9 fixture replaces a live registration without changing the pointer or ID");
    }
    int Step(MissionType mission) {
        ++calls;
        handled=mission;
        switch (onDispatch) {
            case OnDispatch::StartNext: QueueMission(MISSION_RETURN,true); break;
            case OnDispatch::Retire: IsActive=false; break;
            case OnDispatch::Replace: Reregister(this); break;
            case OnDispatch::Other: Reregister(replace); break;
            default: break;
        }
        return 5;
    }
#define YR_CHECK_MISSION(name) int Do_MISSION_##name() override { return Step(MISSION_##name); }
    YR_CHECK_MISSION(SLEEP)
    YR_CHECK_MISSION(HARMLESS)
    YR_CHECK_MISSION(AMBUSH)
    YR_CHECK_MISSION(ATTACK)
    YR_CHECK_MISSION(CAPTURE)
    YR_CHECK_MISSION(EATEN)
    YR_CHECK_MISSION(GUARD)
    YR_CHECK_MISSION(GUARD_AREA)
    YR_CHECK_MISSION(HARVEST)
    YR_CHECK_MISSION(HUNT)
    YR_CHECK_MISSION(MOVE)
    YR_CHECK_MISSION(RETREAT)
    YR_CHECK_MISSION(RETURN)
    YR_CHECK_MISSION(STOP)
    YR_CHECK_MISSION(UNLOAD)
    YR_CHECK_MISSION(ENTER)
    YR_CHECK_MISSION(CONSTRUCTION)
    YR_CHECK_MISSION(DECONSTRUCTION)
    YR_CHECK_MISSION(REPAIR)
    YR_CHECK_MISSION(MISSILE)
    YR_CHECK_MISSION(OPEN)
    YR_CHECK_MISSION(RESCUE)
    YR_CHECK_MISSION(PATROL)
    YR_CHECK_MISSION(PARADROP_APPROACH)
    YR_CHECK_MISSION(PARADROP_OVERFLY)
    YR_CHECK_MISSION(WAIT)
    YR_CHECK_MISSION(SPYPLANE_APPROACH)
    YR_CHECK_MISSION(SPYPLANE_OVERFLY)
#undef YR_CHECK_MISSION
};

static void Orders(Actor& actor,Actor& first,Actor& second) {
    actor.Set_Mission(MISSION_MOVE);
    actor.IsMissionUnloadStandby=true;
    actor.QueueMission(MISSION_MOVE,false);
    Check(actor.IsMissionUnloadStandby && actor.MissionQueue==MISSION_NONE,
        "E9 redundant request retains standby without creating an order");
    actor.QueueMission(MISSION_PATROL,false);
    actor.QueueMission(MISSION_MOVE,false);
    Check(actor.MissionQueue==MISSION_MOVE && !actor.IsMissionUnloadStandby,
        "E9 a request for the current mission can replace a conflicting queued order");
    actor.ready=false;
    actor.QueueMission(MISSION_ATTACK,true);
    Check(actor.MissionQueue==MISSION_ATTACK && actor.Get_Mission()==MISSION_MOVE && !actor.starts,
        "E9 actor readiness delays immediate commencement");
    actor.ready=true;
    actor.QueueMission(MISSION_NONE,true);
    Check(actor.starts==1 && actor.Get_Mission()==MISSION_ATTACK && actor.MissionQueue==MISSION_NONE,
        "E9 empty request can commence an existing order through virtual dispatch");
    actor.IsMissionUnloadStandby=true;
    actor.Status=8;
    actor.MissionAccumulateTime=12;
    actor.MissionQueue=MISSION_MOVE;
    actor.Prime(9);
    actor.Set_Mission(MISSION_ATTACK);
    Check(!actor.Status && !actor.IsMissionUnloadStandby && !actor.MissionAccumulateTime &&
        actor.CurrentMissionStartTime==::Frame && actor.MissionQueue==MISSION_NONE && !actor.Mission_Timer_Value(),
        "E9 direct assignment resets the native state even for the same mission");

    actor.TarCom=&first;
    actor.NavCom=&second;
    actor.SuspendedTarCom=&second;
    actor.SuspendedNavCom=&first;
    actor.SuspendedMission=MISSION_STOP;
    const auto rejected=[&](MissionType current,MissionType request,bool settled) {
        actor.CurrentMission=current;
        actor.MissionQueue=MISSION_HUNT;
        actor.IsMissionUnloadStandby=true;
        actor.DestructionSettled=settled;
        actor.Override_Mission(request,&second,&first);
        actor.QueueMission(request,true);
        actor.DestructionSettled=false;
        return actor.CurrentMission==current && actor.MissionQueue==MISSION_HUNT && actor.IsMissionUnloadStandby &&
            actor.SuspendedMission==MISSION_STOP && actor.TarCom==&first && actor.NavCom==&second &&
            actor.SuspendedTarCom==&second && actor.SuspendedNavCom==&first &&
            !actor.targets && !actor.destinations && actor.starts==1;
    };
    Check(rejected(MISSION_WAIT,MISSION_GUARD,false),"E9 wait rejects guard before changing target or destination");
    Check(rejected(MISSION_DECONSTRUCTION,MISSION_MOVE,false),"E9 deconstruction retains both suspended links");
    Check(rejected(MISSION_MOVE,MISSION_ATTACK,true),"E9 settled actor rejects override and queuing");
    Check(rejected(MISSION_MOVE,MISSION_COUNT,false),"E9 out-of-range request leaves all six mission links intact");
    actor.Status=4;
    actor.Prime(12);
    actor.Override_Mission(MISSION_ATTACK,&second,&first);
    Check(actor.CurrentMission==MISSION_ATTACK && actor.MissionQueue==MISSION_HUNT &&
        actor.SuspendedMission==MISSION_HUNT && actor.SuspendedTarCom==&first && actor.SuspendedNavCom==&second &&
        actor.TarCom==&second && actor.NavCom==&first && actor.targets==1 && actor.destinations==1 &&
        actor.Mission_Timer_Value()==12 && actor.Status==4 && !actor.IsMissionUnloadStandby,
        "E9 temporary attack suspends queued order and preserves its native phase");
    actor.DestructionSettled=true;
    Check(!actor.Restore_Mission() && actor.SuspendedMission==MISSION_HUNT && actor.targets==1,
        "E9 settlement cannot resume a suspended order");
    actor.DestructionSettled=false;
    Check(actor.Restore_Mission() && !actor.Restore_Mission() && actor.CurrentMission==MISSION_HUNT &&
        actor.SuspendedMission==MISSION_NONE && actor.TarCom==&first && actor.NavCom==&second &&
        actor.targets==2 && actor.destinations==2 && actor.Status==4 && actor.Mission_Timer_Value()==12,
        "E9 resume restores the prior links exactly once");
    actor.MissionQueue=MISSION_COUNT;
    Check(!actor.Commence() && actor.MissionQueue==MISSION_NONE && actor.CurrentMission==MISSION_HUNT,
        "E9 invalid queue cancels without changing active mission");
    actor.IsInLimbo=false;
    actor.Strength=0;
    actor.MissionQueue=MISSION_MOVE;
    Check(!actor.Commence() && actor.MissionQueue==MISSION_NONE,"E9 destroyed actor cannot commence");
    actor.IsInLimbo=true;
    actor.MissionQueue=MISSION_CONSTRUCTION;
    Check(actor.Commence() && actor.CurrentMission==MISSION_CONSTRUCTION,
        "E9 placement in limbo may start its initial mission");
    actor.Strength=100;
}

static void Interruptions(Actor& actor,Actor& first,Actor& second) {
    const int saved=actor.destinations;
    actor.Set_Mission(MISSION_MOVE);
    actor.NavCom=&first;
    actor.onTarget=Actor::OnTarget::Redirect;
    actor.Override_Mission(MISSION_ATTACK,&first,&second);
    Check(actor.CurrentMission==MISSION_RETURN && actor.destinations==saved && actor.NavCom==&first,
        "E9 target callback supersedes pending destination");
    actor.onTarget=Actor::OnTarget::Retire;
    Check(actor.Restore_Mission() && !actor.IsActive && actor.destinations==saved,
        "E9 resume cannot move a withdrawn actor");
    actor.IsActive=true;
    actor.onTarget=Actor::OnTarget::Settle;
    actor.Override_Mission(MISSION_ATTACK,&first,&second);
    Check(actor.DestructionSettled && actor.destinations==saved,"E9 settlement interrupts destination assignment");
    actor.DestructionSettled=false;
    actor.replace=&second;
    actor.onTarget=Actor::OnTarget::ReplaceDestination;
    actor.Override_Mission(MISSION_MOVE,&first,&second);
    Check(actor.destinations==saved && actor.NavCom==&first,
        "E9 destination cannot be reused across a change of registration");
    actor.onTarget=Actor::OnTarget::Nothing;
    actor.TarCom=actor.NavCom=actor.SuspendedTarCom=actor.SuspendedNavCom=nullptr;
    actor.SuspendedMission=MISSION_NONE;
}

static void AircraftOrders(Actor& first,Actor& second) {
    // A default aircraft registers normally without loading a type or a
    // locomotor. Rejected orders must not reach either link assignment.
    AircraftClass plane;
    plane.IsInLimbo=true;
    plane.TarCom=&first;
    plane.NavCom=&second;
    plane.SuspendedTarCom=&second;
    plane.SuspendedNavCom=&first;
    plane.SuspendedMission=MISSION_HUNT;
    plane.MissionQueue=MISSION_PATROL;
    plane.IsMissionUnloadStandby=true;
    plane.Status=7;
    plane.MissionAccumulateTime=9;
    const int timer=plane.Mission_Timer_Value();
    const int started=plane.CurrentMissionStartTime;
    const auto unchanged=[&](MissionType current) {
        return plane.CurrentMission==current && plane.MissionQueue==MISSION_PATROL &&
            plane.SuspendedMission==MISSION_HUNT && plane.TarCom==&first && plane.NavCom==&second &&
            plane.SuspendedTarCom==&second && plane.SuspendedNavCom==&first &&
            plane.IsMissionUnloadStandby && plane.Status==7 && plane.MissionAccumulateTime==9 &&
            plane.Mission_Timer_Value()==timer && plane.CurrentMissionStartTime==started;
    };
    // Bounded fixture table exercises the real aircraft wrappers, then the
    // common rejection below them, without running an aircraft mission.
    const struct { MissionType current,request; } rejected[] = {
        {MISSION_RETREAT,MISSION_MOVE},
        {MISSION_PARADROP_APPROACH,MISSION_ATTACK},
        {MISSION_PARADROP_OVERFLY,MISSION_NONE},
        {MISSION_SPYPLANE_APPROACH,MISSION_GUARD},
        {MISSION_SPYPLANE_OVERFLY,MISSION_RETURN},
        {MISSION_WAIT,MISSION_GUARD},
        {MISSION_DECONSTRUCTION,MISSION_MOVE},
        {MISSION_GUARD,MISSION_COUNT}
    };
    for (const auto& order:rejected) {
        plane.CurrentMission=order.current;
        plane.QueueMission(order.request,true);
        Check(unchanged(order.current),"E9 native aircraft rejected queue preserves every mission and link");
        plane.Override_Mission(order.request,&second,&first);
        Check(unchanged(order.current),"E9 native aircraft rejected override preserves every mission and link");
    }
    // Retire the ordinarily constructed aircraft with no borrowed links.
    plane.TarCom=plane.NavCom=plane.SuspendedTarCom=plane.SuspendedNavCom=nullptr;
    plane.CurrentMission=plane.MissionQueue=plane.SuspendedMission=MISSION_NONE;
}

static void Timers(Actor& actor) {
    actor.Set_Mission(MISSION_GUARD);
    actor.QueueMission(MISSION_MOVE,false);
    actor.MissionClass::AI();
    Check(actor.handled==MISSION_GUARD && actor.calls==1 && actor.Mission_Timer_Value()==5,
        "E9 pending movement does not displace a due guard");
    ::Frame+=4;
    actor.MissionClass::AI();
    Check(actor.calls==1 && actor.Mission_Timer_Value()==1,"E9 no poll before the existing frame deadline");
    ++::Frame;
    actor.MissionClass::AI();
    Check(actor.calls==2 && actor.Mission_Timer_Value()==5,"E9 one task runs at the deadline");
    actor.Shorten_Mission_Timer();
    actor.MissionClass::AI();
    Check(actor.calls==3,"E9 native wakeup remains immediate");
    actor.Shorten_Mission_Timer();
    actor.IsActive=false;
    actor.MissionClass::AI();
    actor.IsActive=true;
    actor.Strength=0;
    actor.MissionClass::AI();
    actor.Strength=100;
    Check(actor.calls==3 && !actor.Mission_Timer_Value(),"E9 inactive and zero-strength actors skip dispatch");
    actor.onDispatch=Actor::OnDispatch::StartNext;
    actor.MissionClass::AI();
    Check(actor.calls==4 && actor.handled==MISSION_GUARD && actor.Get_Mission()==MISSION_RETURN &&
        actor.Mission_Timer_Value()==5,"E9 a handler can start another mission but cannot dispatch twice");
    actor.Shorten_Mission_Timer();
    actor.onDispatch=Actor::OnDispatch::Retire;
    actor.MissionClass::AI();
    Check(actor.calls==5 && !actor.IsActive && !actor.Mission_Timer_Value(),
        "E9 inactive actor receives no late timer");
    actor.IsActive=true;
    actor.onDispatch=Actor::OnDispatch::Other;
    actor.MissionClass::AI();
    Check(actor.calls==6 && actor.Mission_Timer_Value()==5,"E9 unrelated replacement preserves the timer");
    actor.Shorten_Mission_Timer();
    actor.onDispatch=Actor::OnDispatch::Replace;
    actor.MissionClass::AI();
    Check(actor.calls==7 && !actor.Mission_Timer_Value(),"E9 same address and ID with a new registration gets no old timer");
    actor.onDispatch=Actor::OnDispatch::Nothing;
}

static void Table(Actor& actor) {
    // Fixture only. Exercise every native dispatch slot, including both
    // ends outside the mission table, without indexing the table there.
    for (int slot=MISSION_NONE;slot<=MISSION_COUNT;++slot) {
        const auto mission=MissionType(slot);
        actor.CurrentMission=mission;
        actor.Shorten_Mission_Timer();
        const auto count=actor.calls;
        actor.MissionClass::AI();
        auto expected=mission;
        if (mission==MISSION_STICKY) expected=MISSION_GUARD;
        if (mission==MISSION_SABOTAGE) expected=MISSION_CAPTURE;
        if (mission==MISSION_QMOVE || mission==MISSION_ATTACK_MOVE || mission==MISSION_NONE || mission==MISSION_COUNT)
            expected=MISSION_SLEEP;
        Check(actor.calls==count+1 && actor.handled==expected && actor.Mission_Timer_Value()==5,
            "E9 native mission dispatch and aliases");
    }
    MissionControlClass invalid;
    invalid.Mission=MISSION_COUNT;
    Check(!std::strcmp(invalid.Name(),"<none>") && !std::strcmp(actor.Mission_Name(MISSION_NONE),"<none>") &&
        &actor.Current_Mission_Control()==&MissionControl[MISSION_SLEEP] &&
        !actor.Is_Recruitable_Mission(MISSION_COUNT) && actor.Is_Recruitable_Mission(MISSION_NONE),
        "E9 mission table access excludes invalid, empty and past-end slots");
    actor.Set_Mission(MISSION_NONE);
    actor.QueueMission(MISSION_MOVE,false);
    Check(actor.Get_Mission()==MISSION_MOVE && &actor.Current_Mission_Control()==&MissionControl[MISSION_SLEEP],
        "E9 queued mission is effective for readers but does not select a control slot yet");
    Check(!MissionPolicy::Aircraft(MISSION_RETREAT,MISSION_MOVE,false) &&
        !MissionPolicy::Aircraft(MISSION_PARADROP_APPROACH,MISSION_ATTACK,false) &&
        !MissionPolicy::Aircraft(MISSION_SPYPLANE_OVERFLY,MISSION_NONE,false) &&
        MissionPolicy::Aircraft(MISSION_RETREAT,MISSION_SPYPLANE_APPROACH,false) &&
        MissionPolicy::Aircraft(MISSION_PARADROP_OVERFLY,MISSION_MOVE,true) &&
        MissionPolicy::Aircraft(MISSION_RETURN,MISSION_MOVE,false),
        "E9 transport and reconnaissance flight locks preserve the airstrike exception");
}
}

static void CheckMissionState(HouseClass& owner) {
    const int frame=::Frame;
    YR::Common::Engine::Transition start(YR::Common::Phase::Initializing);
    start.Begin(GAME_NORMAL);
    start.Commit();
    UnitTypeClass type("E9_MISSION");
    type.MaxStrength=100;
    {
        MissionChecks::Actor first(type,owner),second(type,owner),actor(type,owner);
        MissionChecks::Orders(actor,first,second);
        MissionChecks::Interruptions(actor,first,second);
        MissionChecks::AircraftOrders(first,second);
        MissionChecks::Timers(actor);
        MissionChecks::Table(actor);
    }
    ::Frame=frame;
    YR::Common::Engine::Retire();
}
