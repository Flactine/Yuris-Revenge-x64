// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_masks.h"
#include "yrpp_b2_team.h"
#include "globals.h"
#include "_map.h"
#include "game/common_space.h"
#include "house.h"
#include "houstype.h"
#include "foot.h"
#include "building.h"
#include "builtype.h"
#include "unittype.h"
#include "weapon.h"
#include "warhead.h"
#include "rules.h"
#include "_rules.h"

namespace GameExtensions::TeamMasks {
namespace {
template<class Predicate>
bool ActiveWeapon(TechnoClass& object, const TechnoTypeClass& type, Predicate accept)
{
    const auto check = [&](int index) {
        if (unsigned(index) >= TechnoTypeClass::MAX_WEAPONS) return false;
        const auto* slot = object.Get_Class_Weapon_Data(index);
        return slot && slot->Weapon && accept(*slot->Weapon);
    };
    if (type.TurretCount > 0 && !type.IsGattling)
        return check(object.CurrentWeaponNumber == -1 ? 0 : object.CurrentWeaponNumber);
    const int stage = type.IsGattling ? object.CurrentGattlingStage : 0;
    if (unsigned(stage) >= (TechnoTypeClass::MAX_WEAPONS + 1) / 2) return false;
    return check(stage * 2) || check(stage * 2 + 1);
}

bool Threat(TechnoClass& object, const TechnoTypeClass& type, bool neutral, FootClass& leader,const YR_TargetPlanV1& plan)
{
    AbstractClass* target = object.TarCom;
    if (!target || !target->Is_Techno() || !leader.House) return false;
    if (static_cast<TechnoClass*>(target)->House == leader.House) return true;
    if (neutral) return false;
    const auto* leaderType = leader.Techno_Type_Class();
    const int distance = leader.Distance(&object);
    if (leaderType && leaderType->ThreatRange > 0 && distance <= int64_t(plan.threat_scale) * leaderType->ThreatRange) return true;
    return ActiveWeapon(object, type, [&](const WeaponTypeClass& weapon) {
        const auto range = object.CanOccupyFire() && Rule
            ? (int64_t(Rule->OccupyWeaponRange) + object.GetOccupyRangeBonus()) * CELL_LEPTON
            : int64_t(weapon.Range);
        return distance <= plan.weapon_scale * range;
    });
}
}

bool Match(TechnoClass& candidate, int mask, FootClass& leader)
{
    return Test(candidate,B2::Target(nullptr,mask),leader);
}
bool Test(TechnoClass& candidate,const YR_TargetPlanV1& plan,FootClass& leader)
{
    const int mask=plan.predicate;
    if (mask < YR_B2_ANY || mask > YR_B2_LAND || !candidate.House || !candidate.House->Class) return false;
    const bool neutral = candidate.House->Class->IsMultiplayPassive;
    if ((neutral && !plan.neutral) || (!neutral && plan.neutral==2)) return false;
    if (mask == YR_B2_PASSIVE) return neutral;
    const auto* type = candidate.Techno_Type_Class();
    if (!type) return false;
    const auto kind = candidate.Fetch_RTTI();
    const auto* b = kind == RTTI_BUILDING ? static_cast<const BuildingTypeClass*>(type) : nullptr;
    const auto* u = kind == RTTI_UNIT ? static_cast<const UnitTypeClass*>(type) : nullptr;
    const auto onWater = [&](bool expected) {
        const auto* tile = YR::Common::Space::Lookup(Map, candidate.Get_Coord());
        return tile && (tile->Land_Type() == LAND_WATER) == expected;
    };
    switch (mask) {
    case YR_B2_ANY: return true;
    case YR_B2_STRUCTURE: return b && !b->IsVehicle();
    case YR_B2_GATHERER: return (u && u->Harvester) || ((b || u) && type->ResourceGatherer);
    case YR_B2_INFANTRY: return kind == RTTI_INFANTRY;
    case YR_B2_VEHICLE: return u || kind == RTTI_AIRCRAFT || (b && b->IsVehicle());
    case YR_B2_FACTORY: return b && b->Is_Factory();
    case YR_B2_DEFENSE: return b && b->IsBaseDefense;
    case YR_B2_THREAT: return Threat(candidate, *type, neutral, leader,plan);
    case YR_B2_POWER: return b && b->Power > 0;
    case YR_B2_OCCUPIED: return b && static_cast<BuildingClass&>(candidate).Occupants.Count() > 0;
    case YR_B2_ENGINEER: return b && b->IsCaptureable && b->NeedsEngineer;
    case YR_B2_REFINERY: return (b && (b->IsRefinery || b->ResourceGatherer)) || (u && !u->Harvester && u->ResourceGatherer);
    case YR_B2_MIND_CONTROL: return ActiveWeapon(candidate, *type, [](const WeaponTypeClass& w) {
        return w.WarheadPtr && w.WarheadPtr->MindControl;
    });
    case YR_B2_AIR: return kind == RTTI_AIRCRAFT || type->JumpJet || candidate.In_Air();
    case YR_B2_WATER: return type->Naval || onWater(true);
    case YR_B2_DISRUPTOR: return type->RadarJamRadius > 0 || type->InhibitorRange >= 0 || (b && (b->GapGenerator || b->IsCloakGenerator));
    case YR_B2_GROUND_VEHICLE: return !type->Naval && ((b && b->IsVehicle()) || (u && !candidate.In_Air()));
    case YR_B2_ECONOMY: return (b && (b->IsRefinery || b->OrePurifier || b->ResourceGatherer))
        || (u && (u->Harvester || u->ResourceGatherer));
    case YR_B2_INFANTRY_FACTORY: return b && b->ToBuild == RTTI_INFANTRYTYPE;
    case YR_B2_LAND_FACTORY: return b && b->ToBuild == RTTI_UNITTYPE && !b->Naval;
    case YR_B2_AIR_FACTORY: return b && (b->ToBuild == RTTI_AIRCRAFTTYPE || b->IsHelipad);
    case YR_B2_RADAR: return b && (b->IsRadar || b->SpySat);
    case YR_B2_TECH: return b && Rule && Rule->BuildTech.Is_In_List(b);
    case YR_B2_SHIPYARD: return b && b->ToBuild == RTTI_UNITTYPE && b->Naval;
    case YR_B2_SUPER_SITE: return b && (b->SuperWeapon >= 0 || b->SuperWeapon2 >= 0 || b->ExtraSupers.Count() > 0);
    case YR_B2_BASE: return (b && b->ToBuild == RTTI_BUILDINGTYPE && b->IsConstructionYard)
        || (u && Rule && Rule->BaseUnit.Is_In_List(u));
    case YR_B2_GAP: return b && (b->GapGenerator || b->IsCloakGenerator);
    case YR_B2_JAMMER: return type->RadarJamRadius > 0;
    case YR_B2_INHIBITOR: return type->InhibitorRange >= 0;
    case YR_B2_WATER_FOOT: return candidate.Is_Foot() && (type->Naval || onWater(true));
    case YR_B2_MOBILE_OR_RESOURCE: return !b || b->IsVehicle() || b->ResourceGatherer;
    case YR_B2_CAPTURE:
    case YR_B2_BRIDGE_REPAIR: return b && ((mask == YR_B2_CAPTURE && b->IsCaptureable)
        || (b->IsBridgeRepairHut && Map.Can_Repair_Bridge(candidate.Get_Coord().As_Cell())));
    case YR_B2_IN_RANGE: return leader.Techno_Type_Class() && leader.Distance(&candidate) <= leader.Threat_Range(1);
    case YR_B2_UNIT_FACTORY: return b && b->ToBuild == RTTI_UNITTYPE;
    case YR_B2_NON_DEFENSE: return b && !b->IsBaseDefense && !b->IsVehicle();
    case YR_B2_DEPLOY_FACTORY: return ((b && b->Is_Factory()) || (u && u->DeploysInto && u->DeploysInto->Is_Factory())) && onWater(false);
    case YR_B2_DEPLOY_LAND: return (b || (u && u->DeploysInto)) && onWater(false);
    case YR_B2_LAND: return onWater(false);
    default: return false;
    }
}
}
