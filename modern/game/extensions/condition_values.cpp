// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "condition_values.h"
#include "unit_runtime.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "suprtype.h"
#include "side.h"
#include "infatype.h"
#include "unittype.h"
#include "airctype.h"
#include "builtype.h"
#include "game/building_index.h"
#include "super.h"
#include "game/common_counts.h"
#include "game/ares_requirements.h"
#include <algorithm>

namespace GameExtensions::ConditionValues {
const TechnoTypeClass* Resolve(int object) {
    if (object <= 0) return nullptr;
    const int key = object - 1, id = key / 4;
    switch (key % 4) {
    case 0:
        return id < InfantryTypes.Count() ? InfantryTypes[id] : nullptr;
    case 1:
        return id < UnitTypes.Count() ? UnitTypes[id] : nullptr;
    case 2:
        return id < AircraftTypes.Count() ? AircraftTypes[id] : nullptr;
    default:
        return id < BuildingTypes.Count() ? BuildingTypes[id] : nullptr;
    }
}
const HouseClass* Neutral() {
    const auto side = SideClass::From_Name("Civilian");
    if (side == SIDE_NONE) return nullptr;
    // Configuration/restore only; retain native first civilian side semantics.
    for (int i = 0; i < Houses.Count(); ++i)
        if (Houses[i] && Houses[i]->Class && Houses[i]->Class->Side == side) return Houses[i];
    return nullptr;
}
bool Count(const HouseClass& owner, int object, double& value) {
    const auto* type = Resolve(object);
    if (!type) return false;
    if (type->Fetch_RTTI() == RTTI_BUILDINGTYPE &&
        (static_cast<const BuildingTypeClass*>(type)->PowersUpBuilding[0] || Units::Universal(type->Name()))) {
        value = BuildingIndex::UpgradeCount(&owner, type->Fetch_Heap_ID());
    } else
        value = YR::Common::Active(owner, YR::Common::TypeKey::From(*type));
    return true;
}
bool SuperWeapon(const HouseClass& owner, int object, double& value) {
    if (object <= 0 || object > SuperWeaponTypes.Count() || object > owner.SuperWeapon.Count()) return false;
    auto* super = owner.SuperWeapon[object - 1];
    if (!super || !super->Class || super->House != &owner || super->Class != SuperWeaponTypes[object - 1] ||
        !super->IsPresent)
        return false;
    const int total = super->GetRechargeTime();
    value = super->IsReady ? 100.0
            : total > 0    ? 100.0 * std::clamp(1.0 - double(super->Control()) / total, 0.0, 1.0)
                           : 0.0;
    return true;
}
double Money(const HouseClass& owner) { return const_cast<HouseClass&>(owner).Available_Money(); }
double Surplus(const HouseClass& owner) { return double(owner.Power) - double(owner.Drain); }
bool LowPower(const HouseClass& owner) { return owner.Power_Fraction() < 1.0; }
bool Prerequisite(const HouseClass& owner, int object) {
    const auto* type = Resolve(object);
    return type && AresRequirements::Satisfied(owner, *type);
}
} // namespace GameExtensions::ConditionValues
