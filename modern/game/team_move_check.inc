// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mission_state_check.inc"
#include "team.h"
#include "teamtype.h"
#include "taskforc.h"
#include "script.h"

namespace TeamMoveChecks {
struct Actor final : MissionChecks::Actor {
    enum class DuringQueue { Nothing, Leave, Replace, Rejoin, NewGoal, NewScript, Redirect };
    using MissionChecks::Actor::Actor;
    Coord point{4096,4096,0};
    DuringQueue during=DuringQueue::Nothing;
    int queues=0,idles=0;
    bool airborne=false,left=false,rejoined=false,redirectOnBegin=false;
    Coord Center_Coord() const override { return point; }
    bool In_Air() const override { return airborne; }
    int Risk() const override { return 0; }
    bool Enter_Idle_Mode(bool,bool) override {
        ++idles;
        MissionClass::Set_Mission(MISSION_GUARD);
        return true;
    }
    bool Commence() override {
        const bool began=MissionChecks::Actor::Commence();
        if (redirectOnBegin) CurrentMission=MISSION_RETURN;
        return began;
    }
    void QueueMission(MissionType mission,bool start) override {
        ++queues;
        MissionClass::QueueMission(mission,start);
        const auto action=during;
        during=DuringQueue::Nothing;
        if (action==DuringQueue::Leave || action==DuringQueue::Rejoin) {
            auto* previous=Team;
            left=previous && previous->Remove(this,-1,true);
            if (left && action==DuringQueue::Rejoin) {
                const auto active=CurrentMission, pending=MissionQueue;
                CurrentMission=MissionQueue=MISSION_NONE;
                IsTeamRecruitable=true;
                rejoined=previous->Add(this);
                IsInitiated=true;
                CurrentMission=active;
                MissionQueue=pending;
            }
        } else if (action==DuringQueue::Replace) {
            MissionChecks::Actor::Reregister(this);
        } else if (action==DuringQueue::NewGoal) {
            MissionChecks::Actor::Reregister(Team->Target);
        } else if (action==DuringQueue::NewScript) {
            auto* active=Team->Script;
            active->Switch_Type(active->Current_Type(),active->Current_Line());
        } else if (action==DuringQueue::Redirect) {
            CurrentMission=MISSION_RETURN;
            MissionQueue=MISSION_NONE;
        }
    }
    void Reset(int distance) {
        point=Coord(4096+distance,4096,0);
        IsActive=IsInitiated=true;
        IsInLimbo=IsInPlayfield=false;
        Strength=100;
        HeightAGL=0;
        airborne=left=rejoined=redirectOnBegin=false;
        ready=true;
        during=DuringQueue::Nothing;
        CurrentMission=MISSION_GUARD;
        MissionQueue=SuspendedMission=MISSION_NONE;
        TarCom=NavCom=SuspendedTarCom=SuspendedNavCom=nullptr;
        starts=targets=destinations=queues=idles=0;
    }
    ~Actor() override {
        Team=nullptr;
        Member=nullptr;
        TarCom=NavCom=SuspendedTarCom=SuspendedNavCom=nullptr;
        CurrentMission=MissionQueue=SuspendedMission=MISSION_NONE;
    }
};
}

static void CheckTeamMove(HouseClass& owner) {
    const int frame=::Frame;
    const int stray=Rule->StrayDistance,close=Rule->CloseEnoughDistance;
    Rule->StrayDistance=256;
    Rule->CloseEnoughDistance=128;
    YR::Common::Engine::Transition start(YR::Common::Phase::Initializing);
    start.Begin(GAME_NORMAL);
    start.Commit();
    {
        UnitTypeClass type("E9_TEAM_MOVE");
        type.MaxStrength=100;
        TaskForceClass force("E9_MOVE_FORCE");
        force.ClassCount=1;
        force.Members[0].Class=&type;
        force.Members[0].Quantity=1;
        TeamTypeClass group("E9_TEAM_MOVE_GROUP");
        group.TaskForce=&force;
        group.IsReinforcable=group.IsAggressive=group.IsGuardSlower=false;
        group.Retarget=0;
        ScriptTypeClass program("E9_TEAM_MOVE_SCRIPT");
        program.MissionCount=2;
        program.MissionList[0]=TeamMissionClass(TMISSION_MOVE,0);
        program.MissionList[1]=TeamMissionClass(TMISSION_MOVE,0);
        ScriptClass script(&program);
        TeamMoveChecks::Actor first(type,owner),second(type,owner),goal(type,owner),other(type,owner);
        TeamClass team(nullptr,&owner);
        team.Class=&group;
        team.Script=&script;
        // Native objects and script dispatch are retained. The borrowed type,
        // script and member links are installed only for this fixture and are
        // unbound before destruction. Members are initiated but outside the
        // playfield so Update_Center does not consult map cells. Probe virtuals
        // supply coordinates, idle and assignment effects without a locomotor.
        // Existing MOVE steps bypass first-entry waypoint/map resolution.
        const auto prepare=[&](int distance,bool pair=false) {
            first.Reset(distance);
            second.Reset(distance);
            first.Member=pair ? &second : nullptr;
            second.Member=nullptr;
            first.Team=&team;
            second.Team=pair ? &team : nullptr;
            team.Member=&first;
            team.Total=pair ? 2 : 1;
            team.Risk=0;
            team.Zone=team.ClosestMember=nullptr;
            team.Target=team.MissionTarget=&goal;
            team.IsMoving=team.IsFullStrength=true;
            team.IsAltered=team.JustAltered=team.IsUnderStrength=team.IsReforming=false;
            team.IsNextMission=team.TargetNotAssigned=team.IsLagging=team.Suspended=false;
            team.IsLeaveMap=false;
            team.TimeOut=37;
            program.MissionList[0]=TeamMissionClass(TMISSION_MOVE,0);
            program.MissionList[1]=TeamMissionClass(TMISSION_MOVE,0);
            script.Set_Line(0);
        };

        prepare(512);
        team.AI();
        Check(!team.IsNextMission && first.CurrentMission==MISSION_MOVE && first.NavCom==&goal &&
            first.queues==1 && first.starts==1 && first.destinations==1 && script.Current_Line()==0,
            "E9 native team move queues commences and assigns a ready member once");
        ::Frame+=3;
        team.AI();
        Check(!team.IsNextMission && first.queues==1 && first.starts==1 && first.destinations==1 &&
            team.TimeOut.Value()==34 && script.Current_Line()==0,
            "E9 continuing team movement preserves its deadline and existing navigation");
        first.point=Coord(4352,4096,0);
        first.NavCom=nullptr;
        team.AI();
        Check(team.IsNextMission && first.idles==1 && first.CurrentMission==MISSION_GUARD &&
            !first.NavCom && script.Current_Line()==0,
            "E9 exact team arrival radius idles the member and defers script advancement");

        prepare(0);
        first.MissionQueue=MISSION_UNLOAD;
        team.AI();
        Check(!team.IsNextMission && first.MissionQueue==MISSION_UNLOAD && !first.queues && !first.destinations,
            "E9 queued unload prevents arrival without being replaced by movement");
        first.MissionQueue=MISSION_NONE;
        first.IsInLimbo=true;
        team.AI();
        Check(!team.IsNextMission && !first.queues && !first.destinations,
            "E9 a team with no playing member cannot report arrival");

        prepare(0);
        first.HeightAGL=-1;
        program.MissionList[1]=TeamMissionClass(TMISSION_GUARD,1);
        team.AI();
        Check(!team.IsNextMission && first.CurrentMission==MISSION_MOVE && first.NavCom==&goal,
            "E9 underground member cannot finish before a non-move script step");
        program.MissionList[1]=TeamMissionClass(TMISSION_MOVE,0);
        first.NavCom=nullptr;
        team.AI();
        Check(team.IsNextMission && first.idles==1,
            "E9 underground member may finish into another move step");
        // Use the native metric: its approximate square root can truncate
        // the 257-lepton sample to 256. Exercise both that quantized edge
        // and a clear miss inside twice the normal horizontal radius.
        prepare(257);
        first.airborne=true;
        first.point.Z=10000;
        const bool quantized=first.Planar_Distance(&goal)<=Rule->StrayDistance;
        team.AI();
        Check(team.IsNextMission==quantized && (first.NavCom==&goal)!=quantized,
            "E9 hover arrival follows the original rounded planar distance");

        prepare(384);
        first.airborne=true;
        first.point.Z=10000;
        Check(first.Planar_Distance(&goal)>Rule->StrayDistance &&
            first.Planar_Distance(&goal)<2*Rule->StrayDistance,
            "E9 hover fixture separates normal horizontal reach from doubled air reach");
        team.AI();
        Check(!team.IsNextMission && first.NavCom==&goal,
            "E9 airborne ground unit retains the horizontal team arrival radius");
        first.point=Coord(4352,4096,10000);
        first.NavCom=nullptr;
        team.AI();
        Check(team.IsNextMission && first.idles==1,
            "E9 airborne ground unit arrival ignores hover height at the radius boundary");

        prepare(512,true);
        first.CurrentMission=MISSION_MOVE;
        second.CurrentMission=MISSION_ATTACK;
        first.NavCom=&goal;
        first.TarCom=&other;
        second.NavCom=&other;
        second.TarCom=&goal;
        team.Assign_Mission_Target(&other);
        Check(team.MissionTarget==&other && team.Target==&other && !first.NavCom && first.TarCom==&other &&
            second.NavCom==&other && !second.TarCom && first.destinations==1 && second.targets==1 &&
            first.MissionQueue==MISSION_GUARD && second.MissionQueue==MISSION_GUARD && team.TimeOut.Value()==37,
            "E9 new team mission clears only member links that matched the old mission target");
        team.Target=&first;
        team.Assign_Mission_Target(&goal);
        Check(team.Target==&first && team.MissionTarget==&goal,
            "E9 changing mission target preserves a distinct temporary team target");

        prepare(512);
        team.Suspended=true;
        team.SuspendTimer=5;
        team.AI();
        ::Frame+=4;
        team.AI();
        Check(team.Suspended && !first.queues && team.SuspendTimer.Value()==1 && team.TimeOut.Value()==33,
            "E9 suspended team issues no movement before its existing timer expires");
        ++::Frame;
        team.AI();
        Check(!team.Suspended && first.NavCom==&goal && first.starts==1 && team.TimeOut.Value()==32,
            "E9 suspension expiry resumes movement without restarting the team deadline");

        prepare(512,true);
        first.during=TeamMoveChecks::Actor::DuringQueue::Leave;
        team.AI();
        Check(first.left && !first.Team && team.Member==&second && team.Total==1 &&
            !first.starts && !first.destinations && !second.queues && !second.destinations && !team.IsNextMission,
            "E9 member departure during queue pauses the old roster without late navigation or arrival");
        // The Remove call above updates the native roster/counters. Strength
        // reconstruction belongs to other tests; suppress that unrelated pass
        // and verify the surviving ready member on the next movement review.
        team.IsAltered=team.JustAltered=team.IsUnderStrength=false;
        team.AI();
        Check(second.CurrentMission==MISSION_MOVE && second.NavCom==&goal && second.starts==1 &&
            second.destinations==1 && !team.IsNextMission,
            "E9 next review moves the surviving ready member from the new native roster");

        prepare(512,true);
        first.during=TeamMoveChecks::Actor::DuringQueue::Replace;
        team.AI();
        Check(first.Team==&team && team.Member==&first && !first.starts && !first.destinations &&
            !second.queues && !second.destinations && !team.IsNextMission,
            "E9 same-address member registration replacement pauses old movement publication");
        first.Member=nullptr;
        second.Team=nullptr;
        team.Total=1;
        team.AI();
        Check(first.CurrentMission==MISSION_MOVE && first.NavCom==&goal && first.starts==1 &&
            first.destinations==1 && !team.IsNextMission,
            "E9 next review accepts the replacement registration and moves its ready member");

        prepare(512,true);
        first.during=TeamMoveChecks::Actor::DuringQueue::Rejoin;
        team.AI();
        Check(first.left && first.rejoined && first.Team==&team && first.Member==&second &&
            team.Member==&first && team.Total==2 && !first.starts && !first.destinations &&
            !second.queues && !team.IsNextMission,
            "E9 removal and immediate rejoin invalidate the old roster despite identical pointers and count");

        prepare(512,true);
        first.during=TeamMoveChecks::Actor::DuringQueue::NewGoal;
        team.AI();
        Check(team.Target==&goal && !first.starts && !first.destinations && !second.queues && !team.IsNextMission,
            "E9 same-address replacement of the movement goal stops publication to all remaining members");
        prepare(512,true);
        first.during=TeamMoveChecks::Actor::DuringQueue::NewScript;
        team.AI();
        Check(script.Current_Line()==0 && !first.starts && !first.destinations && !second.queues && !team.IsNextMission,
            "E9 new script activation on the same type and line interrupts the old movement batch");
        prepare(512);
        first.during=TeamMoveChecks::Actor::DuringQueue::Redirect;
        team.AI();
        Check(first.CurrentMission==MISSION_RETURN && !first.starts && !first.destinations && !team.IsNextMission,
            "E9 a return order installed during queueing prevents stale navigation");
        prepare(512);
        first.redirectOnBegin=true;
        team.AI();
        Check(first.CurrentMission==MISSION_RETURN && first.starts==1 && !first.destinations && !team.IsNextMission,
            "E9 a return order installed while commencing supersedes team navigation");

        prepare(512,true);
        first.NavCom=&goal;
        program.MissionList[0]=TeamMissionClass(TMISSION_GUARD,4);
        script.Stop_Script();
        team.IsNextMission=true;
        first.during=TeamMoveChecks::Actor::DuringQueue::Leave;
        team.AI();
        Check(first.left && team.Member==&second && script.Current_Line()==-1 &&
            team.IsNextMission && !first.destinations && team.TimeOut.Value()==37,
            "E9 interrupted target cleanup keeps the script row pending without starting a partial deadline");
        team.AI();
        Check(!team.Target && !team.MissionTarget && script.Current_Line()==0 &&
            !team.IsNextMission && team.TimeOut.Value()==4*TICKS_PER_SECOND,
            "E9 surviving roster retries row entry and starts the correct GUARD deadline");

        prepare(512);
        program.MissionList[0]=TeamMissionClass(TMISSION_MOVECELL,-1);
        script.Set_Line(-1);
        team.IsNextMission=true;
        team.AI();
        Check(team.IsNextMission && script.Current_Line()==0 && !team.Target && !team.MissionTarget &&
            !first.queues && !first.destinations && team.TimeOut.Value()==37,
            "E9 invalid move-cell first entry advances once without publishing a map destination");

        team.Member=nullptr;
        team.Target=team.MissionTarget=team.Zone=team.ClosestMember=nullptr;
        team.Script=nullptr;
        team.Class=nullptr;
        first.Team=second.Team=nullptr;
        first.Member=second.Member=nullptr;
    }
    Rule->StrayDistance=stray;
    Rule->CloseEnoughDistance=close;
    ::Frame=frame;
    YR::Common::Engine::Retire();
}
