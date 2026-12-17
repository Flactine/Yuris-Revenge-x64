// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/team_combat_orders.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "team.h"
#include "aircraft.h"
#include "airctype.h"
#include "infantry.h"
#include "infatype.h"
#include "building.h"
#include "builtype.h"
#include "weapon.h"
#include "warhead.h"
#include "bullettype.h"

static void CheckTeamCombatOrders(HouseClass& player)
{
    namespace Orders = GameExtensions::TeamCombatOrders;
    struct Soldier final : InfantryClass {
        int issued{}, orders{};
        void Assign_Destination(AbstractClass* dest, bool) override { NavCom = dest; ++issued; }
        void Assign_Target(AbstractClass* dest) override { TarCom = dest; ++issued; }
        void QueueMission(MissionType order, bool) override { MissionQueue = order; ++orders; }
        void Init(InfantryTypeClass& type, HouseClass& owner) {
            Class = &type;
            House = &owner;
            IsActive = IsDown = IsInitiated = true;
            IsInLimbo = IsSinking = IsInTransport = Absorbed = false;
            Strength = 100;
            CurrentMission = MISSION_GUARD;
            MissionQueue = MISSION_NONE;
            ObjectClass::Set_Coord(Coord(Cell(1,1)));
        }
        ~Soldier() override {
            Member = nullptr;
            NavCom = TarCom = SuspendedTarCom = nullptr;
            IsDown = false;
            IsInLimbo = true;
            Class = nullptr;
            House = nullptr;
        }
    };
    struct Site final : BuildingClass {
        bool air{};
        bool In_Air() const override { return air; }
        ~Site() override {
            IsDown = false;
            IsInLimbo = true;
            Class = nullptr;
            House = nullptr;
        }
    };
    struct Plane final : AircraftClass {
        bool air{};
        bool In_Air() const override { return air; }
        ~Plane() override {
            IsDown = false;
            IsInLimbo = true;
            Class = nullptr;
            House = nullptr;
        }
    };
    const int length = Map.Array.Length();
    const int key = 7 + MAP_CELL_H * 7;
    if (length <= key) Map.Array.Resize(key+1);
    auto* previous = key < length ? Map.Array[key] : nullptr;
    CellClass tile;
    tile.CellID = Cell(7,7);
    tile.Land = LAND_CLEAR;
    Map.Array[key] = &tile;
    BulletTypeClass round("P5CRND");
    WarheadTypeClass wh("P5CWH");
    WeaponTypeClass gun("P5CGUN");
    round.IsAntiGround = true;
    round.IsAntiAircraft = false;
    wh.Modifier[0] = 1.0;
    gun.Bullet = &round;
    gun.WarheadPtr = &wh;
    InfantryTypeClass type("P5CSOLD"), specialist("P5CSPEC");
    type.LeadershipRating = 10;
    specialist.LeadershipRating = 1;
    BuildingTypeClass building("P5CSITE");
    building.Armor = ArmorType(0);
    building.IsImmune = false;
    building.IsCaptureable = true;
    AircraftTypeClass planeType("P5CAIR");
    planeType.MaxAmmo = 3;
    planeType.IsAirportBound = true;
    planeType.LeadershipRating = 20;
    planeType.Weapons[0].Weapon = &gun;
    Site site;
    site.Class = &building;
    site.House = &player;
    site.IsActive = site.IsDown = true;
    site.IsInLimbo = false;
    site.Strength = 100;
    site.ObjectClass::Set_Coord(Coord(tile.CellID));
    Soldier a,b;
    a.Init(type,player);
    b.Init(specialist,player);
    Plane plane;
    plane.Class = &planeType;
    plane.House = &player;
    plane.Strength = 100;
    plane.IsActive = plane.IsDown = true;
    plane.IsInitiated = plane.IsInLimbo = plane.IsSinking = plane.IsInTransport = plane.Absorbed = false;
    plane.CurrentMission = MISSION_GUARD;
    plane.MissionQueue = MISSION_NONE;
    TeamClass team(nullptr,&player);
    team.Member = &a;
    a.Member = &b;
    Verify(!Orders::Leader(team,true) && Orders::Leader(team,false) == &a,
        "combat pacifists can still move");
    type.Weapons[0].Weapon = &gun;
    b.Member = &plane;
    plane.Ammo = 1;
    Verify(!Orders::Leader(team,true) && !Orders::Leader(team,false),
        "combat grounded airport plane blocks early departure");
    plane.air = true;
    Verify(Orders::Leader(team,true) == &plane, "combat armed airborne plane may lead");
    plane.Ammo = 0;
    Verify(Orders::Leader(team,true) == &a && !Orders::CanAttack(plane,site),
        "combat empty airborne plane cannot attack");
    plane.Ammo = 3;
    plane.CurrentMission = MISSION_ENTER;
    Verify(!Orders::CanAttack(plane,site), "combat does not interrupt approach");
    b.Member = nullptr;
    a.IsInTransport = true;
    Verify(Orders::Leader(team,false) == &b, "combat passenger cannot lead");
    a.IsInTransport = false;
    Verify(Orders::CanAttack(a,site), "combat valid AG weapon");
    site.air = true;
    Verify(!Orders::CanAttack(a,site), "combat AG weapon cannot select air targets");
    site.air = false;
    wh.Modifier[0] = 0.0;
    Verify(!Orders::CanAttack(a,site), "combat zero verses excludes target");
    wh.Modifier[0] = 1.0;
    specialist.IsEngineer = true;
    building.IsImmune = true;
    Verify(!Orders::CanAttack(a,site) && Orders::CanAttack(b,site), "combat capturable immune structure");
    building.IsImmune = false;
    Verify(Orders::Attack(team,site) && a.MissionQueue == MISSION_ATTACK && b.MissionQueue == MISSION_CAPTURE &&
        b.NavCom == &site && a.TarCom == &site && b.TarCom == &site, "combat mixed engineer and weapon orders");
    Verify(Orders::Attack(team,site) && a.orders == 1 && b.orders == 1 && a.issued == 1 && b.issued == 2,
        "combat stable orders do not restart");
    a.TarCom = &b;
    Orders::Stop(team,&site);
    Verify(!b.TarCom && !b.NavCom && b.MissionQueue == MISSION_GUARD && a.TarCom == &b, "combat clears only matching target");
    specialist.IsEngineer = false;
    specialist.IsCapture = specialist.IsAgent = true;
    building.Spyable = false;
    Verify(!Orders::CanAttack(b,site), "combat spy excludes unspyable building");
    building.Spyable = true;
    Verify(Orders::Attack(team,site) && b.MissionQueue == MISSION_CAPTURE && b.NavCom == &site && b.TarCom == &site,
        "combat spy uses native infiltration path");
    specialist.IsAgent = false;
    specialist.IsBomber = building.CanC4 = true;
    Verify(Orders::Attack(team,site) && b.MissionQueue == MISSION_SABOTAGE, "combat C4 uses sabotage");
    b.ObjectClass::Set_Coord(Coord(Cell(6,7),1024));
    type.LandTargeting = 1;
    Verify(!Orders::CanMoveTo(a,site), "combat sea-only leader excludes dry objective");
    type.LandTargeting = 0;
    Verify(Orders::CanMoveTo(a,site) && Orders::Move(team,a,site,1,1) && !a.NavCom && a.TarCom == &site,
        "combat any arrival preserves earlier members' orders");
    Verify(!Orders::Move(team,a,site,1,0) && a.NavCom == &tile && !a.TarCom && a.MissionQueue == MISSION_MOVE,
        "combat movement uses cell and waits for leader");
    const int issued = a.issued;
    Verify(Orders::Move(team,a,site,1,1) && !Orders::Move(team,a,site,1,2) && a.issued == issued,
        "combat any versus all uses horizontal radius without reissuing");
    a.ObjectClass::Set_Coord(Coord(Cell(7,6)));
    Verify(Orders::Move(team,a,site,1,0) && Orders::Move(team,a,site,1,2), "combat leader and team arrival inclusive");
#include "team_combat_check.inc"
    team.Member = a.Member = nullptr;
    type.Weapons[0].Weapon = planeType.Weapons[0].Weapon = nullptr;
    Map.Array[key] = previous;
    if (length <= key) Map.Array.Resize(length);
}
