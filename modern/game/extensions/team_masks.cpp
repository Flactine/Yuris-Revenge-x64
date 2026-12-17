// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_masks.h"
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

bool Threat(TechnoClass& object, const TechnoTypeClass& type, bool neutral, FootClass& leader)
{
    AbstractClass* target = object.TarCom;
    if (!target || !target->Is_Techno() || !leader.House) return false;
    if (static_cast<TechnoClass*>(target)->House == leader.House) return true;
    if (neutral) return false;
    const auto* leaderType = leader.Techno_Type_Class();
    const int distance = leader.Distance(&object);
    if (leaderType && leaderType->ThreatRange > 0 && distance <= 2LL * leaderType->ThreatRange) return true;
    return ActiveWeapon(object, type, [&](const WeaponTypeClass& weapon) {
        const auto range = object.CanOccupyFire() && Rule
            ? (int64_t(Rule->OccupyWeaponRange) + object.GetOccupyRangeBonus()) * CELL_LEPTON
            : int64_t(weapon.Range);
        return distance <= 4 * range;
    });
}
}

bool Match(TechnoClass& candidate, int mask, FootClass& leader)
{
    if (mask < 1 || mask > 40 || !candidate.House || !candidate.House->Class) return false;
    const bool neutral = candidate.House->Class->IsMultiplayPassive;
    if (mask == 27) return neutral;
    if (neutral && mask != 8 && mask != 10 && mask != 11 && mask != 33 && mask != 37) return false;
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
    case 1: return true;
    case 2: return b && !b->IsVehicle();
    case 3: return (u && u->Harvester) || ((b || u) && type->ResourceGatherer);
    case 4: return kind == RTTI_INFANTRY;
    case 5: return u || kind == RTTI_AIRCRAFT || (b && b->IsVehicle());
    case 6: return b && b->Is_Factory();
    case 7: return b && b->IsBaseDefense;
    case 8: return Threat(candidate, *type, neutral, leader);
    case 9: return b && b->Power > 0;
    case 10: return b && static_cast<BuildingClass&>(candidate).Occupants.Count() > 0;
    case 11: return b && b->IsCaptureable && b->NeedsEngineer;
    case 12: return (b && (b->IsRefinery || b->ResourceGatherer)) || (u && !u->Harvester && u->ResourceGatherer);
    case 13: return ActiveWeapon(candidate, *type, [](const WeaponTypeClass& w) {
        return w.WarheadPtr && w.WarheadPtr->MindControl;
    });
    case 14: return kind == RTTI_AIRCRAFT || type->JumpJet || candidate.In_Air();
    case 15: return type->Naval || onWater(true);
    case 16: return type->RadarJamRadius > 0 || type->InhibitorRange >= 0 || (b && (b->GapGenerator || b->IsCloakGenerator));
    case 17: return !type->Naval && ((b && b->IsVehicle()) || (u && !candidate.In_Air()));
    case 18: return (b && (b->IsRefinery || b->OrePurifier || b->ResourceGatherer))
        || (u && (u->Harvester || u->ResourceGatherer));
    case 19: return b && b->ToBuild == RTTI_INFANTRYTYPE;
    case 20: return b && b->ToBuild == RTTI_UNITTYPE && !b->Naval;
    case 21: return b && (b->ToBuild == RTTI_AIRCRAFTTYPE || b->IsHelipad);
    case 22: return b && (b->IsRadar || b->SpySat);
    case 23: return b && Rule && Rule->BuildTech.Is_In_List(b);
    case 24: return b && b->ToBuild == RTTI_UNITTYPE && b->Naval;
    case 25: return b && (b->SuperWeapon >= 0 || b->SuperWeapon2 >= 0 || b->ExtraSupers.Count() > 0);
    case 26: return (b && b->ToBuild == RTTI_BUILDINGTYPE && b->IsConstructionYard)
        || (u && Rule && Rule->BaseUnit.Is_In_List(u));
    case 28: return b && (b->GapGenerator || b->IsCloakGenerator);
    case 29: return type->RadarJamRadius > 0;
    case 30: return type->InhibitorRange >= 0;
    case 31: return candidate.Is_Foot() && (type->Naval || onWater(true));
    case 32: return !b || b->IsVehicle() || b->ResourceGatherer;
    case 33:
    case 37: return b && ((mask == 33 && b->IsCaptureable)
        || (b->IsBridgeRepairHut && Map.Can_Repair_Bridge(candidate.Get_Coord().As_Cell())));
    case 34: return leader.Techno_Type_Class() && leader.Distance(&candidate) <= leader.Threat_Range(1);
    case 35: return b && b->ToBuild == RTTI_UNITTYPE;
    case 36: return b && !b->IsBaseDefense && !b->IsVehicle();
    case 38: return ((b && b->Is_Factory()) || (u && u->DeploysInto && u->DeploysInto->Is_Factory())) && onWater(false);
    case 39: return (b || (u && u->DeploysInto)) && onWater(false);
    case 40: return onWater(false);
    default: return false;
    }
}
}
