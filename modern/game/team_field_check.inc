// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mission_state_check.inc"
#include "team.h"
#include "teamtype.h"
#include "script.h"
#include "scenario.h"
#include "map.h"
#include "_map.h"
#include "cell.h"

static void CheckTeamField(HouseClass& owner)
{
    struct Probe final : MissionChecks::Actor {
        using MissionChecks::Actor::Actor;
        mutable int entries=0,centers=0;
        mutable const CellClass* lastEntry=nullptr;
        mutable bool replaceOnEntry=false;
        bool denyEntry=false,leaveOnQueue=false,left=false,advanceOnLeave=false;
        int queues=0;
        Coord Center_Coord() const override { ++centers; return Get_Coord(); }
        int Get_Height_AGL() const override { return 0; }
        bool In_Air() const override { return false; }
        bool IsWarpingIn() const override { return false; }
        int Risk() const override { return 0; }
        MoveType Can_Enter_Cell(const CellClass* cell,FacingType,int,const CellClass*,bool) const override {
            ++entries;
            lastEntry=cell;
            if (replaceOnEntry) {
                replaceOnEntry=false;
                MissionChecks::Actor::Reregister(const_cast<Probe*>(this));
            }
            return denyEntry ? MOVE_NO : MOVE_OK;
        }
        void QueueMission(MissionType mission,bool immediate) override {
            ++queues;
            MissionClass::QueueMission(mission,immediate);
            if (leaveOnQueue) {
                leaveOnQueue=false;
                auto* previous=Team;
                left=previous && previous->Remove(this,-1,true);
                if (left && advanceOnLeave) previous->IsNextMission=true;
                // Keep the detached actor playable: the interrupted caller
                // must stop explicitly, rather than relying on initiation.
                IsInitiated=true;
            }
        }
        bool Enter_Idle_Mode(bool,bool) override {
            MissionClass::Set_Mission(MISSION_GUARD);
            return true;
        }
        void Reset(Cell at) {
            ObjectClass::Set_Coord(Coord(at));
            IsActive=IsInitiated=IsInPlayfield=true;
            IsInLimbo=IsSinking=DestructionSettled=false;
            Strength=100;
            CurrentMission=MISSION_GUARD;
            MissionQueue=SuspendedMission=MISSION_NONE;
            TarCom=NavCom=SuspendedTarCom=SuspendedNavCom=nullptr;
            Member=nullptr;
            centers=entries=queues=starts=targets=destinations=0;
            lastEntry=nullptr;
            replaceOnEntry=denyEntry=leaveOnQueue=left=advanceOnLeave=false;
        }
        ~Probe() override {
            Team=nullptr; Member=nullptr;
            TarCom=NavCom=SuspendedTarCom=SuspendedNavCom=nullptr;
        }
    };
    const int frame=Frame,stray=Rule->StrayDistance;
    const auto session=Session.Type;
    const auto initializing=ScenarioInit;
    const auto local=owner.LocalControl.Saved;
    const auto play=Map.PlayRect,view=Map.LocalRect;
    Session.Type=GAME_NORMAL;
    ScenarioInit=false;
    owner.LocalControl.Saved=false;
    Rule->StrayDistance=256;
    YR::Common::Engine::Transition begin(YR::Common::Phase::Initializing);
    begin.Begin(GAME_NORMAL);
    begin.Commit();

    CellClass a,b,goal,exit;
    a.CellID=Cell(10,10); b.CellID=Cell(11,10);
    goal.CellID=Cell(14,10); exit.CellID=Cell(1,1);
    CellClass* tiles[]={&a,&b,&goal,&exit};
    int slots[4]{};
    CellClass* previous[4]{};
    const int length=Map.Array.Length();
    const int needed=goal.CellID.X+goal.CellID.Y*MAP_CELL_W+1;
    if (length<needed) Map.Array.Resize(needed);
    // Four bounded fixture slots only; no terrain or occupancy reconstruction.
    for (int i=0;i<4;++i) {
        tiles[i]->Ramp=tiles[i]->Height=0;
        tiles[i]->Land=LAND_CLEAR;
        tiles[i]->IsUnderBridge=false;
        slots[i]=tiles[i]->CellID.X+tiles[i]->CellID.Y*MAP_CELL_W;
        previous[i]=slots[i]<length ? Map.Array[slots[i]] : nullptr;
        Map.Array[slots[i]]=tiles[i];
    }
    Map.PlayRect=Rect(0,0,16,16);
    Map.LocalRect=Rect(0,0,16,16);
    const int waypoints[]={123450001,123450002,123450003};
    Cell saved[3]{};
    bool existed[3]{};
    for (int i=0;i<3;++i) existed[i]=Scen->WaypointAt(waypoints[i],saved[i]);
    Scen->Set_Waypoint(waypoints[0],goal.CellID);
    Scen->Set_Waypoint(waypoints[1],exit.CellID);
    Scen->Clear_Waypoint(waypoints[2]);
    Check(Map.Is_Valid(a.CellID) && Map.Is_Valid(goal.CellID) && Map.In_Local_Radar(&a) &&
        Map.In_Local_Radar(&goal) && !Map.In_Local_Radar(&exit) &&
        Scen->Is_Valid_Waypoint(waypoints[0]) && Scen->Is_Valid_Waypoint(waypoints[1]),
        "E9 field fixture supplies real local cells and a valid off-radar sparse waypoint");
    {
        UnitTypeClass type("E9_TEAM_FIELD_UNIT");
        type.MaxStrength=100;
        type.MaxPassengers=0;
        type.LeadershipRating=1;
        TeamTypeClass group("E9_TEAM_FIELD_GROUP");
        group.IsReinforcable=group.IsAggressive=group.IsGuardSlower=false;
        group.Retarget=0;
        ScriptTypeClass program("E9_TEAM_FIELD_SCRIPT");
        program.MissionCount=2;
        program.MissionList[1]=TeamMissionClass(TMISSION_GUARD,10);
        ScriptClass script(&program);
        Probe first(type,owner),second(type,owner);
        TeamClass team(nullptr,&owner);
        team.Class=&group;
        team.Script=&script;
        const auto prepare=[&](TeamMissionType mission,int argument,bool entering=false) {
            first.Reset(a.CellID);
            second.Reset(goal.CellID);
            first.Team=&team; second.Team=nullptr;
            team.Member=&first;
            team.Total=1; team.Risk=0;
            team.Zone=&a; team.ClosestMember=&first;
            team.Target=team.MissionTarget=nullptr;
            team.IsMoving=team.IsFullStrength=team.IsHasBeen=true;
            team.IsAltered=team.JustAltered=team.IsUnderStrength=team.IsReforming=false;
            team.IsNextMission=entering;
            team.TargetNotAssigned=team.IsLagging=team.Suspended=team.IsLeaveMap=false;
            team.TimeOut=37;
            program.MissionList[0]=TeamMissionClass(mission,argument);
            script.Set_Line(entering ? -1 : 0);
        };

        prepare(TMISSION_GUARD,10);
        team.AI();
        Check(team.Zone==&a && team.ClosestMember==&first && first.entries==1 &&
            !first.queues && !first.destinations && team.TimeOut.Value()==37 && !team.IsNextMission,
            "E9 stable real-cell GUARD samples its center without repeating member commands");
        team.AI();
        Check(team.Zone==&a && first.entries==2 && !first.queues && !first.destinations,
            "E9 repeated real-cell GUARD keeps the same center and standing member");
        first.ObjectClass::Set_Coord(Coord(b.CellID));
        team.AI();
        Check(team.Zone==&b && team.ClosestMember==&first && first.lastEntry==&b &&
            !first.queues && !first.destinations && team.TimeOut.Value()==37,
            "E9 GUARD recomputes a changed real center without restarting the deadline");
        first.denyEntry=true;
        team.AI();
        Check(team.Zone==&first && team.ClosestMember==&first && first.lastEntry==&b &&
            !first.queues && !first.destinations,
            "E9 an unenterable GUARD center falls back to the native closest member");
        first.denyEntry=false;
        first.IsInLimbo=true;
        team.AI();
        Check(!team.Zone && !team.ClosestMember && !first.queues && !first.destinations,
            "E9 hiding the only member clears the previously borrowed GUARD center");
        first.IsInLimbo=false;
        team.AI();
        Check(team.Zone==&b && team.ClosestMember==&first && !first.queues,
            "E9 a returning member restores its real GUARD center");

        prepare(TMISSION_GUARD,10);
        first.ObjectClass::Set_Coord(Coord(b.CellID));
        first.replaceOnEntry=true;
        team.AI();
        Check(team.Zone==&a && !first.queues && !first.destinations && !team.IsNextMission,
            "E9 registration replacement during center admission prevents publishing the old sample");
        team.AI();
        Check(team.Zone==&b && !first.queues && !first.destinations,
            "E9 the next guard review accepts the replacement registration and fresh center");

        prepare(TMISSION_MOVE,waypoints[0],true);
        team.AI();
        Check(script.Current_Line()==0 && team.Target==&goal && team.MissionTarget==&goal &&
            !team.IsLeaveMap && !team.IsNextMission && first.NavCom==&goal &&
            first.CurrentMission==MISSION_MOVE && first.starts==1 && first.entries==2 && first.lastEntry==&goal,
            "E9 native MOVE resolves a sparse in-radar waypoint and commands its ready leader");
        prepare(TMISSION_MOVE,waypoints[1],true);
        team.AI();
        Check(team.IsLeaveMap && team.Target==&exit && team.MissionTarget==&exit && first.NavCom==&exit &&
            !team.IsNextMission && first.CurrentMission==MISSION_MOVE && first.entries==1 && first.lastEntry==&a,
            "E9 exit MOVE preserves the off-radar waypoint without projecting or checking its entry");
        prepare(TMISSION_MOVE,waypoints[2],true);
        team.AI();
        Check(script.Current_Line()==0 && team.IsNextMission && !team.Target && !team.MissionTarget &&
            !first.queues && !first.destinations && team.TimeOut.Value()==37,
            "E9 missing sparse waypoint completes only the current MOVE row without a destination");

        prepare(TMISSION_MOVE,waypoints[0],true);
        team.Member=nullptr; first.Team=nullptr; team.Total=0; team.IsHasBeen=false;
        team.AI();
        Check(script.Current_Line()==0 && team.TargetNotAssigned && !team.IsNextMission && !team.Target &&
            !first.queues && !first.destinations && team.TimeOut.Value()==37,
            "E9 MOVE without a leader waits for retargeting rather than advancing the row");
        team.AI();
        Check(script.Current_Line()==0 && team.TargetNotAssigned && !team.IsNextMission,
            "E9 repeated leaderless MOVE keeps waiting on the same script row");
        team.Member=&first; first.Team=&team; team.Total=1; team.IsHasBeen=true;
        team.AI();
        Check(script.Current_Line()==0 && !team.TargetNotAssigned && team.Target==&goal &&
            first.NavCom==&goal && first.CurrentMission==MISSION_MOVE && !team.IsNextMission,
            "E9 a newly available leader resolves the waiting MOVE using its original waypoint");

        // The nearby escort candidate is sampled once by Calc_Center
        // and once for the member-to-goal arrival check. An extra world
        // search would observe its center a third time.
        prepare(TMISSION_HOUND_DOG,0);
        first.CurrentMission=MISSION_MOVE;
        first.NavCom=&second;
        second.centers=0;
        team.AI();
        Check(team.Zone==&second && team.Target==&second && team.ClosestMember==&first &&
            second.centers==2 && !first.queues && !team.IsNextMission,
            "E9 continuing escort reuses the ally search from center collection exactly once");
        prepare(TMISSION_HOUND_DOG,0,true);
        team.AI();
        Check(team.Zone==&second && team.Target==&second && first.NavCom==&second &&
            first.CurrentMission==MISSION_MOVE && !team.IsNextMission,
            "E9 initial escort resolves the new script target after the previous center sample");

        prepare(TMISSION_SCOUT,0);
        team.HouseToScout=&owner;
        team.Target=team.MissionTarget=&goal;
        first.MissionQueue=MISSION_MOVE;
        first.leaveOnQueue=first.advanceOnLeave=true;
        team.AI();
        Check(first.left && !first.starts && !first.destinations && team.IsNextMission,
            "E9 scout does not overwrite a nested script advance after an interrupted movement order");
        team.HouseToScout=nullptr;

        prepare(TMISSION_DO,int(MISSION_GUARD_AREA));
        first.Member=&second; second.Team=&team; team.Total=2;
        first.IsInitiated=first.IsInPlayfield=false;
        first.CurrentMission=MISSION_NONE;
        first.leaveOnQueue=true;
        team.AI();
        Check(first.left && !first.Team && team.Member==&second && team.Total==1 && first.queues==1 &&
            !first.targets && !first.destinations && !second.queues && !second.destinations && !team.IsNextMission,
            "E9 DO stops after Conscript removes a member even when that detached actor remains playable");

        team.Member=nullptr;
        team.Target=team.MissionTarget=team.Zone=team.ClosestMember=nullptr;
        team.Script=nullptr; team.Class=nullptr;
        first.Team=second.Team=nullptr;
        first.Member=second.Member=nullptr;
    }
    for (int i=0;i<3;++i) {
        if (existed[i]) Scen->Set_Waypoint(waypoints[i],saved[i]);
        else Scen->Clear_Waypoint(waypoints[i]);
    }
    for (int i=0;i<4;++i) Map.Array[slots[i]]=previous[i];
    if (length<needed) Map.Array.Resize(length);
    Map.PlayRect=play; Map.LocalRect=view;
    Rule->StrayDistance=stray;
    Frame=frame; Session.Type=session; ScenarioInit=initializing; owner.LocalControl.Saved=local;
    YR::Common::Engine::Retire();
}
