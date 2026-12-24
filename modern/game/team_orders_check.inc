// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/team_orders.h"
#include "aircraft.h"
#include "airctype.h"
#include "fly.h"
#include "building.h"
#include "script.h"
#include "team.h"
#include "teamtype.h"

static void CheckTeamOrders(HouseClass& player)
{
    namespace O = GameExtensions::TeamOrders;
    Verify(O::Available(),"team orders service available");
    {
        CCINIClass map;
        ScriptTypeClass type("P5PATROL");
        map.Put_String(type.Name(),"Name","Timed patrol");
        map.Put_String(type.Name(),"0","10100,2");
        map.Put_String(type.Name(),"1","10101,0");
        map.Put_String(type.Name(),"2","10102,0");
        map.Put_String(type.Name(),"3","24,-1");
        map.Put_String(type.Name(),"4","24,2147483647");
        map.Put_String(type.Name(),"5","24,0");
        Verify(type.Read_INI(map) && type.MissionCount == 6,"native order script parser");
        ScriptClass script(&type);
        TeamTypeClass group("P5GUARD");
        TeamClass team(nullptr,&player);
        team.Class = &group;
        team.Script = &script;
        team.IsAltered = team.IsUnderStrength = false;
        team.IsMoving = team.IsFullStrength = true;
        team.AI();
        Verify(!team.IsNextMission && int(team.TimeOut) == 30,"10100 seconds use simulation ticks");
        team.TimeOut = 1;
        team.TargetNotAssigned = true;
        team.AI();
        Verify(!team.IsNextMission && int(team.TimeOut) == 1,"10100 retarget does not restart timer");
        team.TimeOut = 0;
        team.AI();
        Verify(team.IsNextMission,"10100 expiry completes");
        team.AI();
        Verify(team.IsNextMission,"10101 empty team advances");
        team.AI();
        Verify(team.IsNextMission,"10102 no leader advances");
        team.AI();
        Verify(team.IsNextMission && script.Get_Current_Mission().Mission==TMISSION_PLAY_SPEECH &&
            script.Get_Current_Mission().Data.Value==-1,"24 skips a negative speech index");
        team.AI();
        Verify(team.IsNextMission && script.Get_Current_Mission().Data.Value==INT32_MAX,
            "24 advances on an out-of-range speech index");
        team.AI();
        Verify(team.IsNextMission && script.Get_Current_Mission().Data.Value==0,
            "24 accepts index zero and advances without waiting for audio");
        team.Script = nullptr;
        team.Class = nullptr;
    }
    struct Plane final : AircraftClass {
        bool airborne{true};
        int issued{};
        bool In_Air() const override { return airborne; }
        LONG STDMETHODCALLTYPE Landing_Altitude() override { return 64; }
        int Get_Height_AGL() const override { return 64; }
        void Assign_Target(AbstractClass* target) override { TarCom = target; }
        void Assign_Destination(AbstractClass* dest, bool) override { NavCom = dest; }
        void QueueMission(MissionType m, bool) override { MissionQueue = m; ++issued; }
        void Init(AircraftTypeClass& type, HouseClass& owner) {
            Class = &type;
            House = &owner;
            IsActive = IsDown = IsInitiated = true;
            IsInLimbo = IsInTransport = IsSinking = Absorbed = false;
            Strength = 100;
            Ammo = 0;
            CurrentMission = MISSION_GUARD;
            MissionQueue = MISSION_NONE;
        }
        ~Plane() override {
            IsDown = false;
            IsInLimbo = true;
            Member = nullptr;
            NavCom = TarCom = SuspendedTarCom = nullptr;
            Class = nullptr;
            House = nullptr;
        }
    };
    AircraftTypeClass type("P5PLANE"), high("P5LEAD");
    type.IsAirportBound = high.IsAirportBound = true;
    type.MaxAmmo = high.MaxAmmo = 3;
    type.LeadershipRating = 1;
    high.LeadershipRating = 5;
    Plane a,b;
    a.Init(type,player);
    b.Init(high,player);
    TeamClass team(nullptr,&player);
    team.Member = &a;
    a.Member = &b;
    a.TarCom = &b;
    a.SuspendedTarCom = &b;
    Verify(!O::Step(team,10101,0,true) && a.MissionQueue == MISSION_ENTER && b.MissionQueue == MISSION_ENTER &&
        !a.TarCom && !a.SuspendedTarCom,"10101 both planes return and clear stale targets");
    b.CurrentMission = MISSION_ENTER;
    b.MissionQueue = MISSION_NONE;
    Verify(!O::Step(team,10101,0,false) && a.issued == 1 && b.issued == 1,"10101 preserves queued and active approaches");
    b.CurrentMission = MISSION_GUARD;
    b.airborne = false;
    a.Ammo = 3;
    a.MissionQueue = MISSION_NONE;
    Verify(!O::Step(team,10101,0,false) && b.issued == 1,"10101 waits on the ground without repeated landing");
    {
        struct Pad final : BuildingClass {
            Coord Docking_Coord(TechnoClass*) const override { return Coord(512,512,64); }
        } dock;
        FlyLocomotionClass flight;
        b.Locomotion.Attach(&flight);
        b.airborne = true;
        b.SetLinkCount(1);
        dock.SetLinkCount(1);
        b.DockNowHeadingTo = &dock;
        dock.RadioLinks[0] = &b;
        b.RadioLinks[0] = &dock;
        b.ObjectClass::Set_Coord(Coord(640,512,64));
        Verify(!O::Step(team,10101,0,false) && b.issued == 1,"10101 stationary linked plane at pad height is not sent back");
        b.ObjectClass::Set_Coord(Coord(641,512,64));
        Verify(!O::Step(team,10101,0,false) && b.issued == 2 && b.MissionQueue == MISSION_ENTER,
            "10101 a radio link outside the pad is insufficient");
        b.Locomotion.Detach();
        b.DockNowHeadingTo = nullptr;
        b.RadioLinks[0] = nullptr;
        dock.RadioLinks[0] = nullptr;
        b.MissionQueue = MISSION_NONE;
        b.airborne = false;
    }
    high.IsAirportBound = false;
    Verify(O::Step(team,10101,0,false),"10101 ignores non-airport aircraft");
    high.IsAirportBound = true;
    b.Ammo = 3;
    Verify(O::Step(team,10101,0,false),"10101 all reloaded");
    const auto radius = Rule->CloseEnoughDistance;
    Rule->CloseEnoughDistance = 256;
    a.ObjectClass::Set_Coord(Coord(512,512,0));
    b.ObjectClass::Set_Coord(Coord(1024,512,0));
    Verify(!O::Step(team,10102,0,true) && a.NavCom == &b && a.MissionQueue == MISSION_MOVE,
        "10102 follows available higher leadership");
    Verify(!O::Step(team,10102,0,false) && a.issued == 2,"10102 does not repeat move");
    a.ObjectClass::Set_Coord(Coord(768,512,0));
    a.CurrentMission = MISSION_ATTACK;
    a.MissionQueue = MISSION_NONE;
    Verify(O::Step(team,10102,0,false) && a.issued == 2,"10102 assembled at radius retains attack");
    a.CurrentMission = MISSION_GUARD;
    Verify(!O::Step(team,10102,2,true) && int(team.TimeOut) == 30 && a.MissionQueue == MISSION_GUARD_AREA,
        "10102 timed rally holds gathered members");
    team.TimeOut = 0;
    Verify(O::Step(team,10102,2,false),"10102 timed rally releases");
    b.Ammo = 0;
    b.airborne = true;
    Verify(O::Step(team,10102,0,true) && b.MissionQueue == MISSION_ENTER,"10102 empty leader returns to base");
    b.IsInTransport = true;
    a.MissionQueue = MISSION_NONE;
    Verify(!O::Step(team,10100,INT32_MAX,true) && int(team.TimeOut) == INT32_MAX &&
        a.MissionQueue == MISSION_GUARD_AREA && b.MissionQueue == MISSION_ENTER,"10100 bounds duration and skips passengers");
    {
        UnitTypeClass ground("P5RELOAD");
        UnitClass vehicle;
        vehicle.Class = &ground;
        vehicle.House = &player;
        vehicle.IsActive = true;
        vehicle.IsInLimbo = false;
        vehicle.Strength = 100;
        vehicle.Ammo = 1;
        ground.MaxAmmo = 2;
        ground.Reload = 5;
        team.Member = &vehicle;
        Verify(!O::Step(team,10101,0,true),"10101 waits for a self-reloading vehicle");
        ground.Reload = 0;
        Verify(O::Step(team,10101,0,false),"10101 ignores finite ammo without self-reload");
        team.Member = nullptr;
        vehicle.IsInLimbo = true;
        vehicle.Class = nullptr;
        vehicle.House = nullptr;
    }
    Rule->CloseEnoughDistance = radius;
    team.Member = nullptr;
}
