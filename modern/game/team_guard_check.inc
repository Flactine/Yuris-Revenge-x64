// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mission_state_check.inc"
#include "team.h"
#include "teamtype.h"
#include "taskforc.h"
#include "script.h"

static void CheckTeamGuard(HouseClass& owner)
{
    struct Member final : MissionChecks::Actor {
        using MissionChecks::Actor::Actor;
        int orders=0;
        bool warping=false;
        int Risk() const override { return 0; }
        bool IsWarpingIn() const override { return warping; }
        Coord Center_Coord() const override { return Coord(512,512,0); }
        void QueueMission(MissionType mission,bool immediate) override {
            ++orders;
            MissionClass::QueueMission(mission,immediate);
        }
        ~Member() override {
            Team=nullptr;
            FootClass::Member=nullptr;
            TarCom=NavCom=SuspendedTarCom=SuspendedNavCom=nullptr;
        }
    };
    const int originalFrame=Frame;
    const auto session=Session.Type;
    const auto initializing=ScenarioInit;
    const auto local=owner.LocalControl.Saved;
    Session.Type=GAME_NORMAL;
    ScenarioInit=false;
    owner.LocalControl.Saved=false;
    YR::Common::Engine::Transition begin(YR::Common::Phase::Initializing);
    begin.Begin(GAME_NORMAL);
    begin.Commit();
    UnitTypeClass type("E9_TEAM_GUARD_UNIT");
    type.MaxStrength=100;
    TaskForceClass force("E9_TEAM_GUARD_FORCE");
    force.ClassCount=1;
    force.Members[0].Class=&type;
    force.Members[0].Quantity=1;
    TeamTypeClass group("E9_TEAM_GUARD");
    group.TaskForce=&force;
    group.IsReinforcable=false;
    group.IsAutocreate=false;
    group.IsGuardSlower=false;
    ScriptTypeClass scriptType("E9_TEAM_GUARD_SCRIPT");
    scriptType.MissionCount=4;
    scriptType.MissionList[0]=TeamMissionClass(TMISSION_GUARD,2);
    scriptType.MissionList[1]=TeamMissionClass(TMISSION_GUARD,0);
    scriptType.MissionList[2]=TeamMissionClass(TMISSION_GUARD,3);
    scriptType.MissionList[3]=TeamMissionClass(TMISSION_GUARD,1);
    {
        Member first(type,owner),second(type,owner);
        // Native Calc_Center ignores off-playfield members. GUARD can still
        // coordinate initiated live members at a null center (distance zero).
        // This isolates near-center orders without allocating map cells.
        first.IsInPlayfield=second.IsInPlayfield=false;
        first.IsInLimbo=second.IsInLimbo=false;
        first.IsTeamRecruitable=second.IsTeamRecruitable=true;
        first.CurrentMission=second.CurrentMission=MISSION_NONE;
        ScriptClass script(&scriptType);
        Check(script.Get_Current_Mission().Mission==TMISSION_NONE &&
            script.Get_Next_Mission().Mission==TMISSION_GUARD,
            "E9 the pre-entry script cursor exposes only the first upcoming mission");
        script.Set_Line(-2);
        Check(!script.Has_Missions_Remaining() && script.Get_Current_Mission().Mission==TMISSION_NONE &&
            script.Get_Next_Mission().Mission==TMISSION_NONE && !script.Next_Mission(),
            "E9 an invalid negative script cursor never indexes before the mission table");
        script.Set_Line(INT_MAX);
        Check(!script.Has_Missions_Remaining() && script.Get_Current_Mission().Mission==TMISSION_NONE &&
            script.Get_Next_Mission().Mission==TMISSION_NONE && !script.Next_Mission(),
            "E9 a past-end script cursor cannot overflow on lookahead or advance");
        script.Stop_Script();
        TeamClass team(nullptr,&owner);
        team.Class=&group;
        team.Script=&script;
        team.IsMoving=team.IsFullStrength=team.IsHasBeen=true;
        team.IsUnderStrength=team.IsReforming=false;
        const bool joined=team.Add(&first);
        Check(joined && first.Team==&team && team.Get_Member()==&first && team.Total==1,
            "E9 guard fixture joins through native team membership");
        if (joined) {
            first.CurrentMission=MISSION_MOVE;
            const int guardBegan=Frame;
            team.AI();
            Check(script.Current_Line()==0 && !team.IsNextMission && team.TimeOut.Value()==2*TICKS_PER_SECOND &&
                first.MissionQueue==MISSION_GUARD && first.orders==1 && first.destinations==1,
                "E9 native GUARD starts a seconds deadline and orders an available nearby member");
            first.Commence();
            const int issued=first.orders,cleared=first.destinations;
            team.AI();
            Check(script.Current_Line()==0 && !team.IsNextMission && first.orders==issued &&
                first.destinations==cleared && team.TimeOut.Value()==2*TICKS_PER_SECOND,
                "E9 repeated GUARD leaves a stable native guard and its deadline alone");
            Frame+=5;
            team.AI();
            Check(team.TimeOut.Value()==2*TICKS_PER_SECOND-5 && !team.IsNextMission && first.orders==issued,
                "E9 GUARD waits on the original simulation-frame deadline");
            team.TargetNotAssigned=true;
            team.AI();
            Check(script.Current_Line()==0 && !team.IsNextMission && !team.TargetNotAssigned &&
                team.TimeOut.Value()==2*TICKS_PER_SECOND-5,
                "E9 GUARD retargeting does not restart the current script line deadline");

            const bool reinforced=team.Add(&second);
            Check(reinforced && second.Team==&team && team.Total==2,
                "E9 a guard team accepts a new native member while its deadline runs");
            if (reinforced) {
                team.AI();
                Check(second.IsInitiated && second.MissionQueue==MISSION_GUARD && second.orders==1 &&
                    first.orders==issued && team.TimeOut.Value()==2*TICKS_PER_SECOND-5,
                    "E9 GUARD incorporates a new member without reordering stable peers or restarting time");
                second.Commence();
                second.NavCom=&first;
                const int secondOrders=second.orders,secondPaths=second.destinations;
                team.AI();
                Check(!second.NavCom && second.orders==secondOrders+1 && second.destinations==secondPaths+1,
                    "E9 nearby GUARD clears an old destination even when the member already guards");

                first.CurrentMission=MISSION_GUARD_AREA;
                first.NavCom=first.TarCom=&second;
                const int areaOrders=first.orders,areaPaths=first.destinations;
                team.AI();
                Check(first.CurrentMission==MISSION_GUARD_AREA && first.NavCom==&second && first.TarCom==&second &&
                    first.orders==areaOrders && first.destinations==areaPaths,
                    "E9 team GUARD preserves an existing area guard and both of its links");
                first.CurrentMission=MISSION_GUARD;
                first.NavCom=first.TarCom=nullptr;

                second.IsInLimbo=true;
                const int hiddenOrders=second.orders,hiddenPaths=second.destinations;
                team.AI();
                Check(second.orders==hiddenOrders && second.destinations==hiddenPaths && !team.IsNextMission,
                    "E9 GUARD skips a temporarily hidden member while retaining the active step");
                second.IsInLimbo=false;
                second.Strength=0;
                team.AI();
                Check(second.orders==hiddenOrders && second.destinations==hiddenPaths && !team.IsNextMission,
                    "E9 GUARD does not issue orders to a zero-strength member");
                second.Strength=100;
                Check(team.Remove(&second,-1,true) && !second.Team && team.Total==1,
                    "E9 a member can leave a live guard team through native removal");
                team.AI();
                Check(second.orders==hiddenOrders && team.TimeOut.Value()==2*TICKS_PER_SECOND-5,
                    "E9 removed guard members receive no later commands and do not restart the deadline");
                second.CurrentMission=MISSION_NONE;
                if (team.Add(&second)) {
                    team.AI();
                    Check(second.MissionQueue==MISSION_GUARD && second.orders==hiddenOrders+1 &&
                        team.TimeOut.Value()==2*TICKS_PER_SECOND-5,
                        "E9 a rejoining member is guarded using the remaining duration");
                    second.Commence();
                } else Check(false,"E9 native guard member can rejoin after removal");
            }

            first.CurrentMission=MISSION_MOVE;
            const int changedOrders=first.orders;
            team.AI();
            Check(first.MissionQueue==MISSION_GUARD && first.orders==changedOrders+1,
                "E9 changing a stable member mission wakes guard coordination");
            first.Commence();
            team.Suspended=true;
            team.SuspendTimer=2;
            const int suspendedOrders=first.orders;
            ++Frame;
            team.AI();
            Check(team.Suspended && first.orders==suspendedOrders && script.Current_Line()==0 &&
                team.TimeOut.Value()==2*TICKS_PER_SECOND-6,
                "E9 suspended guard teams skip orders while simulation deadlines continue");
            ++Frame;
            team.AI();
            Check(!team.Suspended && !team.IsNextMission && team.TimeOut.Value()==2*TICKS_PER_SECOND-7,
                "E9 guard resumes when suspension expires without a fresh deadline");
            Frame=guardBegan+2*TICKS_PER_SECOND-1;
            team.AI();
            Check(script.Current_Line()==0 && !team.IsNextMission && team.TimeOut.Value()==1,
                "E9 GUARD does not finish one frame before its deadline");
            ++Frame;
            team.AI();
            Check(script.Current_Line()==0 && team.IsNextMission && !team.TimeOut.Value(),
                "E9 GUARD expiry marks completion without executing the next script row");
            team.AI();
            Check(script.Current_Line()==1 && team.IsNextMission && !team.TimeOut.Value(),
                "E9 zero-duration GUARD completes only its own row in the next native call");
            team.AI();
            Check(script.Current_Line()==2 && !team.IsNextMission && team.TimeOut.Value()==3*TICKS_PER_SECOND,
                "E9 the following GUARD row starts exactly one new deadline");
            team.AI();
            Check(script.Current_Line()==2 && !team.IsNextMission && team.TimeOut.Value()==3*TICKS_PER_SECOND,
                "E9 repeated calls after advancing do not skip or restart the active guard row");

            first.CurrentMission=MISSION_GUARD;
            first.MissionQueue=MISSION_MOVE;
            team.AI();
            Check(first.MissionQueue==MISSION_GUARD && !team.IsNextMission,
                "E9 a queued departure wakes GUARD even while the active mission still guards");
            first.MissionQueue=MISSION_NONE;
            first.SpeedHeld=true;
            const int held=first.destinations;
            team.AI();
            Check(first.destinations==held+1,
                "E9 speed-held vehicles keep their native destination clearing callback");
            first.SpeedHeld=false;
            first.UnlimboingInfantry=true;
            team.AI();
            Check(first.destinations==held+2,
                "E9 units releasing infantry still receive the native stop order");
            first.UnlimboingInfantry=false;
            scriptType.MissionList[3]=TeamMissionClass(TMISSION_GUARD,INT_MAX);
            team.IsNextMission=true;
            team.AI();
            Check(script.Current_Line()==3 && !team.IsNextMission && team.TimeOut.Value()==INT_MAX,
                "E9 GUARD saturates a seconds duration that would overflow its frame counter");
            script.Set_Line(2);
            scriptType.MissionList[3]=TeamMissionClass(TMISSION_GUARD,-1);
            team.IsNextMission=true;
            team.AI();
            Check(script.Current_Line()==3 && team.IsNextMission && team.TimeOut.Value()==0,
                "E9 negative GUARD finishes the current row with a zero deadline");
        }
        // The team normally owns its script. Detach the stack fixture and
        // native members before its destructor can delete or retire them.
        if (second.Team==&team) team.Remove(&second,-1,true);
        if (first.Team==&team) team.Remove(&first,-1,true);
        team.Member=nullptr;
        team.Script=nullptr;
        team.Class=nullptr;
        team.Zone=team.ClosestMember=team.Target=team.MissionTarget=nullptr;
    }
    Frame=originalFrame;
    owner.LocalControl.Saved=local;
    ScenarioInit=initializing;
    Session.Type=session;
    YR::Common::Engine::Retire();
}
