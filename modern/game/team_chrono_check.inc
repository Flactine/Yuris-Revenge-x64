// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/team_chrono.h"
#include "game/extensions/team_chrono_api.h"
#include "game/ares_powers.h"
#include "team.h"
#include "teamtype.h"
#include "script.h"
#include "_map.h"
#include "_tactica.h"
#include "map.h"
#include "cell.h"
#include "tactical.h"
#include "revent.h"
#include <memory>

void Reset_Radar_Event_Cells(void);

static void CheckTeamChrono(HouseClass& player)
{
    namespace C = GameExtensions::TeamChrono;
    const auto* api = GameExtensions::Lookup<PhobosTeamChronoV1>(PH_TEAM_CHRONO_SERVICE,1);
    Verify(C::Available() && api,"10104 native chronoshift service");
    PH_ChronoRequestV1 request{1,0,100,.7f,5,-2,128,128,10*256+128,128};
    int32_t x{},y{};
    Verify(api->plan(&request,&x,&y) == PH_CHRONO_LAUNCH && x == 7 && y == 0,
        "10104 negative offset reduces the enemy standoff");
    request.extra_distance = INT_MAX;
    Verify(api->plan(&request,&x,&y) == PH_CHRONO_SKIP,"10104 extreme offset cannot wrap");
    CCINIClass cfg;
    {
        ScriptTypeClass scriptType("P5JUMP");
        cfg.Put_String(scriptType.Name(),"Name","Chronoshift");
        cfg.Put_String(scriptType.Name(),"0","10104,-2");
        Verify(scriptType.Read_INI(cfg) && scriptType.MissionCount == 1,"10104 native script parser");
        ScriptClass script(&scriptType);
        TeamTypeClass group("P5JGROUP");
        TeamClass team(nullptr,&player);
        team.Class = &group;
        team.Script = &script;
        team.IsAltered = team.IsUnderStrength = false;
        team.IsMoving = team.IsFullStrength = true;
        team.AI();
        Verify(team.IsNextMission,"10104 missing leader advances through native dispatch");
        team.Script = nullptr;
        team.Class = nullptr;
    }

    const auto play = Map.PlayRect, local = Map.LocalRect;
    const auto random = Scen->RandomNumber;
    const auto minimum = Rule->AIMinorSuperReadyPercent;
    const auto safe = Rule->AISafeDistance;
    const int length = Map.Array.Length();
    auto* previous = TacticalMap;
    const auto events = RadarEventClass::RadarEvents.Count();
    {
        Tactical view;
        Map.PlayRect = Map.LocalRect = Rect(0,0,12,12);
        if (length < MAP_CELL_TOTAL) {
            Map.Array.Resize(MAP_CELL_TOTAL);
            for (int i = length; i < MAP_CELL_TOTAL; ++i) Map.Array[i] = nullptr;
        }
        // Origin and the native clear 3x3 destination search plus projection.
        auto tiles = std::make_unique<CellClass[]>(11*9);
        CellClass* old[11*9]{};
        for (int i = 0; i < 11*9; ++i) {
            Cell cell(6 + i % 11, 8 + i / 11);
            int slot = cell.X + cell.Y * MAP_CELL_H;
            old[i] = Map.Array[slot];
            tiles[i].CellID = cell;
            Map.Array[slot] = &tiles[i];
        }
        SuperWeaponTypeClass sphere("P5SPHERE"), warp("P5WARP"), alt("P5ALT");
        sphere.Type = SUPER_CHRONO_SPHERE;
        warp.Type = alt.Type = SUPER_CHRONO_WARP;
        sphere.Powers.Warp = warp.HeapID;
        sphere.RechargeTime = 100;
        sphere.IsPowered = true;
        sphere.SW.Radius = 0;
        int32_t a = -1,b = -1;
        cfg.Put_String("General","AIChronoSphereSW",sphere.Name());
        C::Configure(&cfg,a,b,false);
        Verify(a == sphere.HeapID && b == warp.HeapID,"10104 resolves SW.PostDependent");
        cfg.Put_String("General","AIChronoWarpSW",alt.Name());
        C::Configure(&cfg,a,b,false);
        Verify(a == sphere.HeapID && b == alt.HeapID,"10104 explicit warp overrides the default");
        cfg.Put_String("General","AIChronoWarpSW",warp.Name());
        C::Clear();
        C::Configure(&cfg,a,b,true);

        HouseTypeClass ownType("P5COWN"), enemyType("P5CENEMY");
        auto ownHouse = std::make_unique<HouseClass>(&ownType);
        auto enemyHouse = std::make_unique<HouseClass>(&enemyType);
        HouseClass& owner = *ownHouse;
        HouseClass& enemy = *enemyHouse;
        owner.Enemy = enemy.HeapID;
        owner.BaseCenter = Cell(6,8);
        enemy.BaseCenter = Cell(12,8);
        Rule->AIMinorSuperReadyPercent = .7f;
        Rule->AISafeDistance = 4;
        auto& sw = *owner.SuperWeapon[sphere.HeapID];
        sw.IsPresent = true;
        sw.IsReady = false;
        sw.Control = 30;
        UnitTypeClass type("P5RAIDER");
        type.LeadershipRating = 1;
        type.Speed = SPEED_WINGED;
        UnitClass leader;
        leader.Class = &type;
        leader.House = &owner;
        leader.Strength = 100;
        leader.IsDown = leader.IsInitiated = leader.IsActive = true;
        leader.IsInLimbo = false;
        leader.ObjectClass::Set_Coord(Coord(owner.BaseCenter));
        TeamClass team(nullptr,&owner);
        team.Member = &leader;
        Verify(!C::Step(team,-2) && !sw.ShotsFired,"10104 waits from the charged threshold");
        sw.Control = 31;
        Verify(C::Step(team,-2) && !sw.ShotsFired,"10104 below the threshold continues");
        sw.Control = 0;
        sw.IsReady = true;
        owner.Drain = 1;
        owner.Power = 0;
        Verify(C::Step(team,-2) && sw.IsReady && !sw.ShotsFired,"10104 low power skips without discharge");
        owner.Power = 2;
        // Reject the selected second stage. A failed click must not leave the
        // source armed, spend its charge or install a mission target.
        SuperClass* primary=nullptr;
        SuperClass* partner=nullptr;
        Verify(C::ScriptPair(owner,primary,partner) && primary==&sw && partner==owner.SuperWeapon[alt.HeapID],
            "56/57 restored explicit pair overrides default warp");
        sw.IsSuspended=true;
        Verify(!C::ScriptPair(owner,primary,partner) && !primary && !partner,
            "56/57 suspended source clears both references");
        sw.IsSuspended=false;
        Verify(C::ScriptPair(owner,primary,partner) &&
            !C::IssuePair(*primary,*partner,owner.BaseCenter,owner.BaseCenter) &&
            !C::IssuePair(*primary,*partner,owner.BaseCenter,CELL_NONE) &&
            !C::IssuePair(*primary,*enemy.SuperWeapon[alt.HeapID],owner.BaseCenter,Cell(10,8)) &&
            owner.ChronoSourceIndex==-1 && sw.IsReady,"56/57 invalid or foreign pair does not select");
        alt.SW.AITarget = 32;
        Verify(!C::IssuePair(*primary,*partner,owner.BaseCenter,Cell(10,8)) &&
            sw.IsReady && !sw.ShotsFired && owner.ChronoSourceIndex==-1 &&
            !C::Detail::source && !C::Detail::destination,"56/57 failed destination releases selection");
        Verify(C::Step(team,-2) && sw.IsReady && !sw.ShotsFired && !team.MissionTarget &&
            owner.ChronoSourceIndex == -1,"10104 failed warp cancels selection");
        alt.SW.AITarget = 0;
        Verify(C::Step(team,-2) && sw.ShotsFired == 1 && !sw.IsReady && owner.ChronoSourceIndex == -1 &&
            team.MissionTarget == &Map[Cell(10,8)] && sw.ChronoMapCoords == owner.BaseCenter,
            "10104 native two-stage activation and enemy approach cell");
        Verify(AresPowers::WarpIndex(sphere) == warp.HeapID && !C::Detail::source && !C::Detail::destination,
            "10104 restores normal weapon pairing");
        sw.Control=0;
        sw.IsReady=true;
        Verify(C::IssuePair(*primary,*partner,owner.BaseCenter,Cell(10,8)) &&
            !sw.IsReady && sw.ShotsFired==2 && owner.ChronoSourceIndex==-1 &&
            !C::Detail::source && !C::Detail::destination,"56/57 explicit warp settles once");
        C::Clear();
        Verify(!C::ScriptPair(owner,primary,partner) && !primary && !partner,
            "56/57 scenario reset drops indices");
        team.Member = nullptr;
        team.Target = nullptr;
        team.MissionTarget = nullptr;
        leader.IsDown = false;
        leader.IsInLimbo = true;
        leader.Class = nullptr;
        leader.House = nullptr;
        C::Clear();
        while (RadarEventClass::RadarEvents.Count() > events)
            delete RadarEventClass::RadarEvents[RadarEventClass::RadarEvents.Count()-1];
        Reset_Radar_Event_Cells();
        for (int i = 0; i < 11*9; ++i) {
            const auto cell = tiles[i].CellID;
            Map.Array[cell.X + cell.Y * MAP_CELL_H] = old[i];
        }
    }
    if (length < MAP_CELL_TOTAL) Map.Array.Resize(length);
    Map.PlayRect = play;
    Map.LocalRect = local;
    TacticalMap = previous;
    Rule->AIMinorSuperReadyPercent = minimum;
    Rule->AISafeDistance = safe;
    Scen->RandomNumber = random;
}
