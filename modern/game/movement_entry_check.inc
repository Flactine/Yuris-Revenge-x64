// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "mission_state_check.inc"
#include <climits>

static void CheckMovementEntry(HouseClass& owner)
{
    struct Probe final : MissionChecks::Actor {
        using MissionChecks::Actor::Actor;
        mutable int zones=0,entryChecks=0;
        MoveType Can_Enter_Cell(const CellClass*,FacingType,int,const CellClass*,bool) const override {
            ++entryChecks;
            return MOVE_NO;
        }
        bool Is_In_Same_Zone(const Coord&) const override {
            ++zones;
            // A missing entry check fails the assertion without consulting
            // any map cell or allowing the native pathfinder to run.
            return false;
        }
        ~Probe() override {
            TarCom=NavCom=SuspendedTarCom=SuspendedNavCom=nullptr;
            CurrentMission=MissionQueue=SuspendedMission=MISSION_NONE;
        }
    };
    YR::Common::Engine::Transition start(YR::Common::Phase::Initializing);
    start.Begin(GAME_NORMAL);
    start.Commit();
    UnitTypeClass type("E9_MOVEMENT_ENTRY");
    type.MaxStrength=100;
    {
        MissionChecks::Actor goal(type,owner);
        Probe actor(type,owner);
        actor.CurrentMission=MISSION_MOVE;
        actor.MissionQueue=MISSION_RETURN;
        actor.SuspendedMission=MISSION_GUARD;
        actor.TarCom=actor.NavCom=actor.SuspendedTarCom=actor.SuspendedNavCom=&goal;
        actor.Status=3;
        actor.IsMissionUnloadStandby=true;
        actor.MissionAccumulateTime=5;
        actor.Prime(11);
        actor.PathDelay=37;
        actor.BlockagePathDelay=41;
        actor.BaseAttackTimer=43;
        actor.TryTryAgain=7;
        const int began=actor.CurrentMissionStartTime;
        const auto unchanged=[&]() {
            return actor.CurrentMission==MISSION_MOVE && actor.MissionQueue==MISSION_RETURN &&
                actor.SuspendedMission==MISSION_GUARD && actor.TarCom==&goal && actor.NavCom==&goal &&
                actor.SuspendedTarCom==&goal && actor.SuspendedNavCom==&goal && actor.Status==3 &&
                actor.IsMissionUnloadStandby && actor.MissionAccumulateTime==5 &&
                actor.CurrentMissionStartTime==began && actor.Mission_Timer_Value()==11 &&
                actor.PathDelay.Value()==37 && actor.BlockagePathDelay.Value()==41 &&
                actor.BaseAttackTimer.Value()==43 && actor.TryTryAgain==7 &&
                !actor.targets && !actor.destinations && !actor.starts;
        };
        const auto reject=[&](int offset,MZoneType zone,Cell destination,int damaged,FacingType direction,
            const char* name) {
            type.MZone=zone;
            // Fixture-only bounded initialization of the native path array.
            // Every entry starts valid, so only the stated input is invalid.
            for (auto& step:actor.Path) step=FACING_N;
            if (damaged>=0) actor.Path[damaged]=direction;
            actor.zones=0;
            const bool found=actor.Basic_Path(destination,offset);
            Check(!found && actor.Path[0]==FACING_NONE && !actor.zones && unchanged(),name);
        };
        const Cell destination(7,7);
        reject(-1,MZONE_NORMAL,destination,-1,FACING_N,
            "E9 Basic_Path rejects a negative prefix before zone or map queries");
        reject(INT_MIN,MZONE_NORMAL,destination,-1,FACING_N,
            "E9 Basic_Path rejects the smallest offset without changing an existing order");
        reject(CONQUER_PATH_MAX,MZONE_NORMAL,destination,-1,FACING_N,
            "E9 Basic_Path rejects a prefix at the native array capacity");
        reject(INT_MAX,MZONE_NORMAL,destination,-1,FACING_N,
            "E9 Basic_Path rejects an oversized prefix without changing wait deadlines");
        reject(1,MZONE_NORMAL,destination,0,FACING_NONE,
            "E9 Basic_Path rejects END at the start of a retained prefix");
        reject(2,MZONE_NORMAL,destination,1,FACING_NONE,
            "E9 Basic_Path rejects END inside a retained prefix");
        reject(CONQUER_PATH_MAX-1,MZONE_NORMAL,destination,CONQUER_PATH_MAX-2,FACING_NONE,
            "E9 Basic_Path checks END at the last retained prefix entry");
        reject(1,MZONE_NORMAL,destination,0,FacingType(FACING_COUNT+1),
            "E9 Basic_Path rejects a past-end direction before zone or map queries");
        reject(2,MZONE_NORMAL,destination,1,FacingType(-2),
            "E9 Basic_Path rejects a negative direction inside a retained prefix");
        reject(CONQUER_PATH_MAX-1,MZONE_NORMAL,destination,CONQUER_PATH_MAX-2,FacingType(FACING_COUNT+1),
            "E9 Basic_Path checks invalid directions at the last retained prefix entry");
        reject(0,MZONE_NONE,destination,-1,FACING_N,
            "E9 Basic_Path rejects an absent movement zone without disturbing the order");
        reject(0,MZONE_COUNT,destination,-1,FACING_N,
            "E9 Basic_Path rejects a past-end movement zone before zone or map queries");
        reject(0,MZoneType(-2),destination,-1,FACING_N,
            "E9 Basic_Path rejects an invalid negative movement zone");
        type.MZone=MZONE_NORMAL;
        actor.Path[0]=FACING_COUNT; // tunnel
        actor.zones=0;
        Check(!actor.Basic_Path(destination,1) && actor.zones==1 && unchanged(),
            "E9 Basic_Path accepts a tunnel command before the zone probe");
        actor.Path[0]=FACING_E;
        actor.zones=0;
        Check(!actor.Basic_Path(destination,1) && actor.zones==1 && unchanged(),
            "E9 Basic_Path accepts a train continuation before the zone probe");
        reject(0,MZONE_NORMAL,CELL_NONE,-1,FACING_N,
            "E9 Basic_Path rejects CELL_NONE while preserving navigation and wait deadlines");

        // Isolate a real blocked building with no nearby legal cell. An empty
        // playable rectangle makes Nearby_Location fail without map traversal.
        using Motion=YR::ECS::MovementPath;
        BuildingClass building;
        CellClass tile,west,tail;
        tile.CellID=Cell(3,0);
        west.CellID=Cell(2,0);
        tail.CellID=Cell(1,0);
        tile.OccupierPtr=&building;
        const auto play=Map.PlayRect;
        const auto oldActive=GameActive;
        const int count=Map.CellZoneCount,length=Map.Array.Length();
        auto* oldCells=Map.CellZones;
        auto* labels=Map.Zones[MZONE_NORMAL];
        CellZoneStruct zone{};
        zone.ZoneID=0;
        unsigned short component=0;
        if (length<4) Map.Array.Resize(4);
        auto* old1=length>=2 ? Map.Array[1] : nullptr;
        auto* old2=length>=3 ? Map.Array[2] : nullptr;
        auto* old3=length>=4 ? Map.Array[3] : nullptr;
        Map.Array[1]=&tail; Map.Array[2]=&west; Map.Array[3]=&tile;
        Map.CellZoneCount=1; Map.CellZones=&zone; Map.Zones[MZONE_NORMAL]=&component;
        Map.PlayRect=Rect(0,0,0,0);
        actor.IsOnBridge=false;
        type.IsTrain=false;
        type.IsSubterranean=false;
        type.Speed=SPEED_TRACK;
        GameActive=true;
        Check(tile.Cell_Building()==&building &&
            Motion::Alternative(actor,type,tile.CellID)==CELL_NONE && actor.entryChecks==1 && unchanged(),
            "E9 blocked native building with no neighbours never assigns the invalid map cell");
        GameActive=oldActive;

        Probe first(type,owner),second(type,owner);
        actor.IsFollowing=false;
        actor.FollowingMe=&first;
        first.IsFollowing=second.IsFollowing=true;
        first.FollowingMe=&second;
        second.FollowingMe=nullptr;
        Check(Motion::Follow(actor,tile.CellID,FACING_NONE) &&
            Motion::Follow(actor,tile.CellID,FACING_COUNT) && !first.destinations && !second.destinations,
            "E9 no formation update for absent final direction or tunnel");
        Check(Motion::Follow(actor,tile.CellID,FACING_W) && first.destinations==1 && second.destinations==1 &&
            first.NavCom==&west && second.NavCom==&tail && first.zones==1 && second.zones==1,
            "E9 native cars line up in order behind the same last step");
        Check(Motion::Follow(actor,tile.CellID,FACING_W) && first.destinations==1 && second.destinations==1,
            "E9 cars already assigned to their position do not search a second time");
        Check(Motion::Follow(actor,tail.CellID,FACING_W) && first.destinations==1 && second.destinations==1,
            "E9 a missing formation cell never replaces the train's existing destination");
        actor.FollowingMe=first.FollowingMe=nullptr;
        first.NavCom=second.NavCom=nullptr;
        tile.OccupierPtr=nullptr;
        Map.PlayRect=play;
        Map.CellZones=oldCells; Map.CellZoneCount=count; Map.Zones[MZONE_NORMAL]=labels;
        Map.Array[1]=old1; Map.Array[2]=old2; Map.Array[3]=old3;
        if (length<4) Map.Array.Resize(length);
    }
    YR::Common::Engine::Retire();
}
