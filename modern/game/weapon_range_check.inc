// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/weapon_range.h"
#include "warhead.h"

static void CheckWeaponRange(HouseClass& owner)
{
    using namespace YR::ECS;
    WeaponReach reach{400};
    reach.Movement(20);
    reach.Add(32);
    reach.Occupy(2, 6, true);
    Check(reach.value == 964, "E8 independent garrison keeps movement and air modifiers");
    reach.Occupy(2, 6, false);
    reach.Cells(1);
    reach.Foundation(2, 3);
    Check(reach.value == 2624, "E8 shared garrison replaces reach before bunker and foundation bonuses");
    reach.value = INT_MAX;
    reach.Movement(0);
    reach.Cells(1);
    Check(reach.value == INT_MAX, "E8 large positive reach cannot wrap negative");
    reach.Movement(INT_MAX);
    Check(reach.value == INT_MAX / 2, "E8 movement allowance leaves room for terrain");
    reach.Movement(INT_MIN);
    Check(reach.value == 0, "E8 negative movement allowance stops at zero");

    ShotGeometry shot{Coord(3,4,12)};
    Check(!shot.TooClose(13) && shot.TooClose(14) && shot.Within(5,true) &&
        !shot.Within(12,false) && shot.Within(13,false),
        "E8 minimum is spatial even with a planar maximum, both limits inclusive");
    ShotGeometry fraction{Coord(10,1,0)};
    Check(fraction.Within(10,false) && !fraction.TooClose(10),
        "E8 preserves integer truncation on range boundaries");
    const auto hill = RangeElevation::Read(8,1,2,1.5,3.75);
    Check(hill.horizontal == 768 && hill.Direct() == Coord(768,0,7*LEVEL_LEPTON_H).Length() &&
        RangeElevation::Read(1,8,2,1.5,3.75).Direct() == 0,
        "E8 elevation caps whole-cell bonus, direct fire also accounts for height");
    Check(!RangeElevation::Read(9,0,0,1.0,5.0).Direct() &&
        !RangeElevation::Read(9,0,-1,1.0,5.0).horizontal,
        "E8 invalid elevation step disables bonus without division");

    struct Target final : CellClass {
        bool airborne = false;
        bool On_Ground() const override { return !airborne; }
        bool In_Air() const override { return airborne; }
    } target;
    target.CellID = Cell(20,20);
    target.Ramp = target.Height = 0;
    target.Land = LAND_CLEAR;
    target.IsUnderBridge = false;
    const int length = Map.Array.Length();
    constexpr int index = 20 + 20 * MAP_CELL_W;
    if (length <= index) Map.Array.Resize(index+1);
    auto* previous = length > index ? Map.Array[index] : nullptr;
    Map.Array[index] = &target;

    UnitTypeClass type("E8_RANGE_UNIT");
    BulletTypeClass round("E8_ROUND");
    WeaponTypeClass gun("E8_RANGE_GUN");
    WarheadTypeClass warhead("E8_RANGE_WH");
    gun.Bullet = &round;
    gun.WarheadPtr = &warhead;
    gun.Range = 95;
    gun.MinimumRange = 0;
    gun.CellRangefinding = false;
    gun.Burst = 1;
    round.IsAntiGround = true;
    round.IsArcing = round.SubjectToElevation = false;
    round.SubjectToCliffs = round.SubjectToWalls = round.SubjectToBuildings = false;
    type.AirRangeBonus = 1;
    type.LandTargeting = type.NavalTargeting = 0;
    struct Shooter final : UnitClass {
        mutable int reads = 0, groundReads = 0;
        bool air = false;
        WeaponDataStruct bank{};
        bool In_Air() const override { return air; }
        bool On_Ground() const override { ++groundReads; return !air; }
        const WeaponDataStruct* Get_Class_Weapon_Data(int which) const override {
            ++reads;
            return which == TechnoTypeClass::MAX_WEAPONS-1 ? &bank : nullptr;
        }
        ~Shooter() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
    } actor;
    actor.Class = &type;
    actor.House = &owner;
    actor.IsActive = true;
    actor.IsInLimbo = false;
    actor.Ammo = 10;
    actor.Arm = 0;
    actor.Cloak = UNCLOAKED;
    actor.Position = target.Center_Coord();
    actor.Position.X -= 96;
    actor.bank.Weapon = &gun;
    constexpr int last = TechnoTypeClass::MAX_WEAPONS - 1;
    Check(!actor.In_Range(&target,-1) && !actor.Weapon_Range(last+1) && !actor.reads,
        "E8 rejected slot indices never reach virtual weapon storage");
    Check(!actor.In_Range(&target,0) && !actor.Weapon_Range(1) &&
        !actor.TechnoClass::Fire_At(&target,0) && actor.TechnoClass::Can_Fire(&target,0,true) == FIRE_CANT,
        "E8 missing virtual slot is not fireable");
    Check(actor.Weapon_Range(last) == 95 && !actor.In_Range(&target,last) &&
        actor.In_Move_Range(&target,last,1) && !actor.In_Range(&target,last) && gun.Range == 95,
        "E8 final numbered slot accepts movement allowance without editing the weapon");
    Check(actor.TechnoClass::Can_Fire(&target,last,false) == FIRE_OK &&
        actor.TechnoClass::Can_Fire(&target,last,true) == FIRE_RANGE,
        "E8 range check preserves native optional firing verdict");
    target.airborne = true;
    Check(actor.In_Range(&target,last), "E8 current target altitude enables air range bonus");
    target.airborne = false;
    gun.Range = 96;
    gun.MinimumRange = 96;
    Check(actor.In_Range(&target,last), "E8 native shot exactly at minimum and maximum is accepted");
    gun.MinimumRange = 97;
    Check(!actor.In_Range(&target,last), "E8 minimum range is read again within a frame");
    gun.MinimumRange = 0;
    gun.CellRangefinding = true;
    gun.Range = 1;
    Check(actor.In_Range(&target,last), "E8 cell rangefinding uses the shooter's tile center");
    target.IsUnderBridge = true;
    Check(!actor.In_Range(&target,last), "E8 shot from beneath a bridge cannot cross its deck");
    actor.IsOnBridge = true;
    Check(actor.In_Range(&target,last), "E8 deck origin and target each receive exactly one bridge lift");
    actor.IsOnBridge = target.IsUnderBridge = false;
    gun.CellRangefinding = false;
    gun.Range = 96;
    actor.Position.Z = 512;
    actor.air = true;
    Check(actor.In_Range(&target,last), "E8 airborne shooter uses the target altitude for reach");
    actor.Position.Z = 0;
    actor.air = false;
    round.IsArcing = round.SubjectToElevation = true;
    actor.groundReads = 0;
    gun.Range = 95;
    Check(!actor.In_Range(&target,last) && actor.groundReads == 1,
        "E8 ballistic shot does not sample discarded direct elevation");
    gun.Range = -512;
    gun.MinimumRange = INT_MAX;
    actor.groundReads = 0;
    Check(actor.In_Range(&target,last) && !actor.groundReads,
        "E8 unlimited weapon bypasses minimum and elevation");
    actor.bank.Weapon = nullptr;
    Check(!actor.In_Range(&target,last) && !actor.Weapon_Range(last),
        "E8 removing the same slot invalidates reach immediately");
    Map.Array[index] = previous;
    if (length <= index) Map.Array.Resize(length);
}
