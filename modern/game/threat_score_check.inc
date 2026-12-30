// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/ecs/threat_score.h"

static void CheckThreatScore(HouseTypeClass& country, RulesClass& rules)
{
    using YR::ECS::ThreatRating;
    using YR::ECS::ThreatPriority;
    ThreatRating score{5, 3, 10, 16, -4};
    score.Reverse(true, 2);
    score.Special(0.5);
    score.Enemy(13);
    score.Forward(0.5);
    score.Health(0.25);
    Check(score.Finish(768,511,false) == 100010.5,
        "E8 reverse sign, special value, enemy, outgoing and health precede distance");
    score.Reverse(false, 2);
    Check(score.Finish(255,256,false) == 100006 && score.Finish(256,256,true) == 98986,
        "E8 ordinary and explicit origin retain different distance scales");
    score.Reverse(false,0);
    score.Special(1e16);
    score.Enemy(-1e17);
    score.Forward(0.5);
    Check(score.Finish(0,0,false) == 100002.5, "E8 small outgoing term survives cancellation in native order");

    Check(ThreatPriority::Health(11,0,101) == 5 && ThreatPriority::Health(-11,-1,101) == -5,
        "E8 depleted estimates halve toward zero");
    Check(ThreatPriority::Health(11,50,101) == 22 && ThreatPriority::Health(11,51,101) == 11,
        "E8 odd maximum uses inclusive truncated half health");
    Check(ThreatPriority::Health(INT_MAX,1,100) == -2,
        "E8 extreme health bonus preserves native low bits");
    BuildingTypeClass plant("E8_SCORE_PLANT");
    plant.Power = 2;
    plant.MaxNumberOccupants = 3;
    plant.NeedsEngineer = true;
    plant.ToBuild = RTTI_UNITTYPE;
    const int facilities = THREAT_POWER | ThreatPriority::Occupants | ThreatPriority::Engineer;
    int value = 1;
    Check(ThreatPriority::Structure(value,facilities | THREAT_FACTORIES,&plant) && value == 6001,
        "E8 power, occupancy and engineer bonuses accumulate on the hunt floor");
    plant.Power = -5;
    Check(ThreatPriority::Structure(value,facilities,&plant) && value == 4000,
        "E8 nonproducer zero remains eligible for later bonuses");
    plant.ToBuild = RTTI_NONE;
    Check(ThreatPriority::Structure(value,facilities | THREAT_FACTORIES,&plant) && !value,
        "E8 nonfactory reset runs after all structural bonuses");
    plant.NeedsEngineer = false;
    Check(!ThreatPriority::Structure(value,facilities,&plant) && value == 3000,
        "E8 missing engineer requirement veto keeps partial priority");
    plant.MaxNumberOccupants = 0;
    Check(!ThreatPriority::Structure(value,ThreatPriority::Occupants,&plant) && value == 3000,
        "E8 zero occupancy vetoes before engineer check");
    Check(ThreatPriority::Structure(value,THREAT_POWER | THREAT_FACTORIES,nullptr) && value == 3000 &&
        !ThreatPriority::Structure(value,ThreatPriority::Occupants,nullptr) &&
        !ThreatPriority::Structure(value,ThreatPriority::Engineer,nullptr),
        "E8 only strict structure searches veto nonbuildings");
    Check(ThreatPriority::Area(3,0.5) == 1 && ThreatPriority::Area(1,0.5) == 0 &&
        ThreatPriority::Area(-1,0.5) == 0 && ThreatPriority::Area(-2,0.5) == 1,
        "E8 area truncation drops zero before enforcing minimum nonzero score");

    HouseClass scanner(&country), rival(&country);
    UnitTypeClass type("E8_SCORE_UNIT");
    type.MaxStrength = 100;
    type.MaxSpeed = MPHType(5);
    type.MovementRestrictedTo = LAND_NONE;
    type.LandTargeting = 0;
    type.ThreatRange = 511;
    type.TargetDistanceCoefficient = -4;
    type.TargetStrengthCoefficient = 16;
    type.TargetSpecialThreatCoefficient = 10;
    type.SpecialThreatValue = 0.5;
    type.IsLegalTarget = true;
    type.IsInsignificant = false;
    type.VHPScan = 1;
    WeaponTypeClass turret("E8_SCORE_TURRET");
    turret.IsSupressed = false;
    struct Probe final : UnitClass {
        mutable int centers = 0, turrets = 0;
        AbstractClass* selected = nullptr;
        int assignments = 0;
        void Assign_Target(AbstractClass* next) override { ++assignments; selected = next; }
        WeaponDataStruct bank{};
        Coord Center_Coord() const override { ++centers; return Position; }
        int What_Weapon_Should_I_Use(AbstractClass*) const override { return -1; }
        const WeaponDataStruct* GetTurretWeapon() const override { ++turrets; return &bank; }
        FireErrorType Can_Fire(AbstractClass*,int,bool) const override { return FIRE_OK; }
        ~Probe() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
    } actor, target;
    actor.Class = target.Class = &type;
    actor.House = &scanner;
    target.House = &rival;
    scanner.Enemy = HOUSE_NONE;
    scanner.IsAllToHunt = false;
    scanner.IsThreatRatingNodeActive = true;
    actor.IsActive = target.IsActive = true;
    actor.IsInLimbo = target.IsInLimbo = false;
    actor.CurrentMission = target.CurrentMission = MISSION_GUARD;
    actor.Strength = 100;
    target.Strength = 25;
    target.EstimatedHealth = 50;
    target.IsInPlayfield = target.IsDiscoveredByPlayer = true;
    actor.Position = Coord(5120,5120,0);
    target.Position = Coord(5888,5120,0);
    actor.bank.Weapon = &turret;
    Check(actor.Target_Threat(&target) == 100001 && actor.centers == 1 && target.centers == 1,
        "E8 native rating uses active type weights and whole cell reach");
    Check(actor.Target_Threat(&target,Coord(5632,5120,0)) == 98989 && actor.centers == 1 && target.centers == 2,
        "E8 explicit origin avoids sampling the shooter center");
    type.TargetDistanceCoefficient = 0;
    actor.centers = target.centers = 0;
    Check(actor.Target_Threat(&target) == 100009 && !actor.centers && !target.centers,
        "E8 zero distance weight skips both centers");
    const double strength = rules.DumbTargetStrengthCoefficient;
    const double special = rules.DumbTargetSpecialThreatCoefficient;
    const double distance = rules.DumbTargetDistanceCoefficient;
    rules.DumbTargetStrengthCoefficient = 8;
    rules.DumbTargetSpecialThreatCoefficient = 20;
    rules.DumbTargetDistanceCoefficient = 0;
    scanner.IsThreatRatingNodeActive = false;
    Check(actor.Target_Threat(&target) == 100012, "E8 disabling rating node immediately restores rules weights");
    rules.DumbTargetStrengthCoefficient = strength;
    rules.DumbTargetSpecialThreatCoefficient = special;
    rules.DumbTargetDistanceCoefficient = distance;
    scanner.IsThreatRatingNodeActive = true;
    const auto scan = [&] {
        int priority = -1;
        return actor.CanAutoTargetObject(THREAT_RANGE,1<<RTTI_UNIT,-1,&target,priority) ? priority : -1;
    };
    actor.turrets = 0;
    Check(scan() == 200018 && actor.turrets == 1 && !target.centers,
        "E8 native search doubles half health without sampling an unsuppressed area");
    target.EstimatedHealth = 0;
    Check(scan() == 50004, "E8 native depleted search halves after base rating");
    scanner.IsAllToHunt = true;
    scanner.Enemy = scanner.HeapID;
    Check(scan() == 1, "E8 designated enemy preference overrides the health adjustment");
    scanner.IsAllToHunt = false;
    scanner.Enemy = HOUSE_NONE;
    turret.IsSupressed = true;
    const int radius = rules.SupressRadius;
    const auto bounds = Map.MapRect;
    Map.MapRect = Rect(23,20,1,1);
    rules.SupressRadius = CELL_LEPTON;
    target.centers = 0;
    Check(scan() == 50004 && !target.centers, "E8 empty suppression radius avoids the target center");
    rules.SupressRadius = 2 * CELL_LEPTON;
    Check(scan() == 50004 && target.centers == 1, "E8 suppression resolves a fresh center only for active rings");
    Map.MapRect = bounds;
    rules.SupressRadius = radius;

    UnitClass second, third, stale;
    auto& current = actor.CurrentTargets;
    auto& scores = actor.CurrentTargetThreatValues;
    auto& history = actor.AttackedTargets;
    history.Add(&stale);
    actor.Distribute_Fire();
    Check(!actor.assignments && !history.Count(), "E8 empty scan clears history without assigning a target");
    current.Add(&target); scores.Add(10);
    current.Add(&second); scores.Add(10);
    current.Add(&third); scores.Add(5);
    actor.Distribute_Fire();
    Check(actor.selected == &target && actor.assignments == 1 && !history.Count(),
        "E8 first positive target wins a tie with no history");
    history.Add(&target); history.Add(&stale); history.Add(&target);
    actor.Distribute_Fire();
    Check(actor.selected == &second && history.Count() == 2 && history[0] == &target && history[1] == &target,
        "E8 distributed fire prunes stale history without dropping duplicate live references");
    history.Add(&second);
    actor.Distribute_Fire();
    Check(actor.selected == &third && history.Count() == 3,
        "E8 distributed fire prefers a lower fresh score over a repeated target");
    scores[2] = 0;
    actor.Distribute_Fire();
    Check(!actor.selected && history.Count() == 3 && actor.assignments == 4,
        "E8 unscored fresh candidate blocks reset and assigns null");
    history.Add(&third);
    actor.Distribute_Fire();
    Check(actor.selected == &target && !history.Count(), "E8 exhausted round restarts at the first highest score");
    history.Add(&second);
    current.Add(&third); scores.Add(15);
    actor.Distribute_Fire();
    Check(actor.selected == &third && scores.Count() == 4 && current.Count() == 4 && history.Count() == 1,
        "E8 repeated fresh candidate can win with a later higher score");
    history.Clear(); current.Clear(); scores.Clear();
}
