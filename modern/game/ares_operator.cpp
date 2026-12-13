// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_operator.h"
#include "ares_hijack.h"
#include "ares_emp.h"
#include "globals.h"
#include "_rules.h"
#include "rules.h"
#include "unit.h"
#include "unittype.h"
#include "infantry.h"
#include "infatype.h"
#include "aircraft.h"
#include "building.h"
#include "builtype.h"
#include "house.h"
#include "team.h"
#include "warhead.h"
#include "ilocos.h"

namespace AresOperator {
bool Operated(TechnoClass const &object)
{
    auto *type = object.Techno_Type_Class();
    if (!type || (!type->AnyOperator && !type->Operators.Any())) return true;
    switch (object.Fetch_RTTI()) {
    case RTTI_UNIT: {
        auto const &unit = static_cast<UnitClass const &>(object);
        if (unit.Deployed && unit.Class->IsSimpleDeployer) return true;
        break;
    }
    case RTTI_BUILDING:
        if (static_cast<BuildingTypeClass const *>(type)->IsCanUnitRepair) return true;
        break;
    default:
        return true;
    }
    auto &cargo = object.Cargo;
    if (!cargo.Is_Something_Attached()) return false;
    if (type->AnyOperator) return true;
    if (cargo.OperatorPresent < 0) {
        // Cached on the roster, invalidated by cargo edits and type conversion.
        cargo.OperatorPresent = 0;
        for (auto *p = cargo.Attached_Object(); p;) {
            if (p->Techno_Type_Class() && AresHijack::IsOperator(*type, *p->Techno_Type_Class())) {
                cargo.OperatorPresent = 1;
                break;
            }
            p = p->Next && p->Next->Is_Foot() ? static_cast<FootClass *>(p->Next) : nullptr;
        }
    }
    return cargo.OperatorPresent != 0;
}

void Update(UnitClass &unit)
{
    if (!unit.Class || unit.IsInLimbo || !unit.IsActive || unit.Strength <= 0 || !unit.House ||
        unit.DriverKilled || unit.EMPLockRemaining || unit.CurrentMission == MISSION_UNLOAD) return;
    const bool noPower = unit.Class->PoweredBy.Any() && !unit.House->GainedPoweredCenter(unit.Class);
    if (noPower || !Operated(unit)) {
        if (!unit.Deactivated && unit.Locomotion != nullptr) {
            // A factory or service depot can still be moving this unit off its exit cell.
            if (unit.IsTethered || unit.BunkerLinkedItem || unit.IsBeingWarpedOut()) return;
            unit.Deactivate();
            if (noPower) unit.PowerDeactivated = unit.Deactivated;
            else unit.OperatorDeactivated = unit.Deactivated;
        }
        return;
    }
    if ((unit.PowerDeactivated || unit.OperatorDeactivated) &&
        (unit.Class->PoweredBy.Any() || !unit.Class->PoweredUnit || unit.House->GainedPoweredCenter(unit.Class))) {
        if (unit.Deactivated && unit.Locomotion != nullptr) unit.Reactivate();
        if (!unit.Deactivated) unit.OperatorDeactivated = unit.PowerDeactivated = false;
    }
}

int Brightness(UnitClass const &unit, int value)
{
    const double factor = unit.EMPLockRemaining ? Rule->DeactivateDimEMP :
        !Operated(unit) ? Rule->DeactivateDimOperator : Rule->DeactivateDimPowered;
    const double scaled = value * factor;
    return scaled > 0 ? (scaled < 2147483647 ? static_cast<int>(scaled) : 2147483647) : 0;
}

TechnoClass *Nearest(InfantryClass const &driver)
{
    if (!driver.Class || (!driver.Class->IsVehicleThief && !driver.Class->CanDrive) ||
        !driver.IsActive || driver.IsInLimbo || driver.Deactivated) return nullptr;
    TechnoClass *best = nullptr;
    double minimum = 0;
    const auto origin = driver.PositionCoord;
    auto consider = [&](TechnoClass *candidate) {
        if (!candidate || !candidate->IsActive || candidate->IsInLimbo) return;
        const auto point = candidate->PositionCoord;
        const double dx = double(point.X) - origin.X, dy = double(point.Y) - origin.Y, dz = double(point.Z) - origin.Z;
        const double distance = dx * dx + dy * dy + dz * dz;
        if (best && (distance > minimum || (distance == minimum && candidate->ID >= best->ID))) return;
        if (AresHijack::Query(driver, *candidate) == AresHijack::Action::None) return;
        best = candidate;
        minimum = distance;
    };
    // The action has no radius. Query the two candidate registries only on
    // assignment or target loss, never as part of regular pursuit.
    for (int i = 0; i < Units.Count(); ++i) consider(Units[i]);
    for (int i = 0; i < Aircraft.Count(); ++i) consider(Aircraft[i]);
    return best;
}

bool TakeVehicle(InfantryClass &driver)
{
    auto *target = Nearest(driver);
    const bool retry = driver.TakeVehicleMode;
    driver.TakeVehicleMode = target != nullptr;
    if (!target) {
        if (retry) {
            driver.Assign_Target(nullptr);
            driver.Assign_Destination(nullptr, true);
            driver.QueueMission(MISSION_GUARD, true);
        }
        return false;
    }
    driver.Assign_Target(target);
    driver.Assign_Destination(target, true);
    driver.QueueMission(MISSION_CAPTURE, true);
    return true;
}

void Curtain(TechnoClass &object, WarheadTypeClass const &wh, HouseClass *attacker)
{
    if (!object.IsActive || object.Strength <= 0 || object.IsInLimbo || object.IsBeingWarpedOut() ||
        !wh.Affects_House(attacker, object.House)) return;
    auto const *type = object.Techno_Type_Class();
    if (!type || !wh.Versus(type->Armor)) return;
    const int previous = object.IronCurtainTimer;
    const int next = AresEMP::Duration(previous, wh.CurtainDuration, wh.CurtainCap, type->CurtainModifier);
    if (previous == next) return;
    if (next < previous) {
        object.IronCurtainTimer = next;
        if (!next) object.ForceShielded = 0;
    } else {
        object.IronCurtain(next, attacker, false);
    }
}
}
