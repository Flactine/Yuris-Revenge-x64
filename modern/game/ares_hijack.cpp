// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "ares_triggers.h"
#include "geometry.h"
#include "ares_hijack.h"
#include "extensions/yrpp_a.h"
#include "anim.h"
#include "capmgr.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "infatype.h"
#include "scenario.h"
#include "slavemgr.h"
#include "tag.h"
#include "voc.h"

namespace AresHijack {
bool RequiresOperator(TechnoTypeClass const &vehicle)
{
    return vehicle.AnyOperator || vehicle.Operators.Any();
}

bool IsOperator(TechnoTypeClass const &vehicle, TechnoTypeClass const &passenger)
{
    return vehicle.AnyOperator || vehicle.Operators.ContainsType(passenger);
}

Action Query(InfantryClass const &driver, TechnoClass const &vehicle)
{
    const auto *type = driver.Class;
    if (!type || (!type->IsVehicleThief && !type->CanDrive) || !driver.IsActive ||
        driver.Strength <= 0 || driver.IsInLimbo || driver.IsDeployed() || driver.Deactivated ||
        !driver.House || !vehicle.House || !vehicle.House->Class || driver.House == vehicle.House ||
        !vehicle.IsActive || vehicle.Strength <= 0 || vehicle.IsInLimbo) return Action::None;

    const auto kind = vehicle.Fetch_RTTI();
    if (kind != RTTI_UNIT && kind != RTTI_AIRCRAFT &&
        !(kind == RTTI_BUILDING && type->IsVehicleThief && vehicle.IsStrange())) return Action::None;
    const auto *target = vehicle.Techno_Type_Class();
    if (!target || target->IsTrain || target->BalloonHover || vehicle.BunkerLinkedItem ||
        vehicle.IsSinking || vehicle.IsCrashing || vehicle.IsFalling || vehicle.IsBeingWarpedOut() ||
        vehicle.IsWarpingIn() || vehicle.CurrentMission == MISSION_DECONSTRUCTION ||
        vehicle.IsIronCurtained() || vehicle.Get_Height_AGL() != 0) return Action::None;
    if (type->IsVehicleThief && !type->HijackerBreakMindControl &&
        (vehicle.IsMindControlled() || vehicle.MindControlledByHouse)) return Action::None;

    const auto &country = *vehicle.House->Class;
    const bool drivable = country.CanBeDriven < 0 ? country.IsMultiplayPassive : country.CanBeDriven != 0;
    if (type->CanDrive && kind != RTTI_BUILDING && drivable && target->CanBeDriven) return Action::Drive;
    if (!type->IsVehicleThief || !target->HijackerAllowed || country.IsMultiplayPassive ||
        vehicle.DriverKilled || driver.House->Is_Ally(vehicle.House)) return Action::None;
    return Action::Hijack;
}

void Clear(TechnoClass &vehicle)
{
    vehicle.EnteredByInfType = INFANTRY_NONE;
    vehicle.HijackerHouse = nullptr;
    vehicle.HijackerHealth = 0;
    vehicle.HijackerVeterancy = 0;
}

static CaptureManagerClass *Release(TechnoClass &unit)
{
    auto *manager = unit.MindControlledBy ? unit.MindControlledBy->CaptureManager : nullptr;
    if (manager) manager->FreeUnit(&unit);
    unit.MindControlledBy = nullptr;
    unit.MindControlledByAUnit = false;
    if (unit.MindControlledByHouse) {
        unit.MindControlledByHouse = nullptr;
        if (auto *original = unit.OriginallyOwnedByHouse) unit.Captured(original, true);
    }
    if (unit.MindControlRingAnim) {
        unit.MindControlRingAnim->Delete_Me();
        unit.MindControlRingAnim = nullptr;
    }
    return manager;
}

bool Enter(InfantryClass &driver, TechnoClass &vehicle)
{
    const auto action = Query(driver, vehicle);
    if (action == Action::None) return false;
    const auto &type = *driver.Class;
    const auto &target = *vehicle.Techno_Type_Class();
    const bool passenger = action == Action::Drive && RequiresOperator(target);
    const bool restart = vehicle.DriverKilled;
    if (vehicle.Tag) AresTriggers::Pair(vehicle, 70, driver.House, &driver);
    if (!vehicle.IsActive || !driver.IsActive) return !driver.IsActive;
    if (vehicle.Tag && passenger) vehicle.Tag->Spring(TEVENT_PLAYER_ENTERED, &driver);
    if (!driver.IsActive || !vehicle.IsActive) return !driver.IsActive;
    if (!passenger) vehicle.House->IsThieved = true;

    Release(vehicle);
    auto *controller = Release(driver);
    if (vehicle.House != driver.House && !vehicle.Captured(driver.House, true)) return false;
    if (!vehicle.IsActive || !driver.IsActive) return !driver.IsActive;
    vehicle.GotHijacked();
    driver.TakeVehicleMode = false;
    vehicle.DriverKilled = false;
    Clear(vehicle);
    if (action == Action::Hijack) {
        vehicle.EnteredByInfType = type.HeapID;
        vehicle.HijackerHouse = driver.House;
        vehicle.HijackerHealth = driver.Strength;
        vehicle.HijackerVeterancy = driver.Veterancy.Experience;
    }
    if (!passenger && driver.Tag && driver.Tag->Is_To_Inherit()) vehicle.Attach_Tag(driver.Tag);
    if (controller && controller->Owner && controller->Owner->IsActive &&
        controller->Owner != &vehicle) controller->CaptureUnit(&vehicle);
    if (type.HijackerEnterSound >= 0) VocClass::PlayAt(type.HijackerEnterSound, vehicle.PositionCoord);
    if (vehicle.SlaveManager) vehicle.SlaveManager->AllGuard();
    if (passenger) {
        driver.AbortMotion();
        driver.IsOnBridge = false;
        driver.Limbo();
        if (target.OpenTopped) vehicle.EnteredOpenTopped(&driver);
        driver.Transporter = &vehicle;
        vehicle.AddPassenger(&driver);
        driver.Hidden();
    } else {
        driver.Delete_Me();
    }
    if (restart && vehicle.Deactivated && (!passenger || IsOperator(target, type))) {
        if (vehicle.IsUnderEMP()) vehicle.EMPDeactivated = true;
        else if (!target.Needs_Power_Center() || vehicle.House->GainedPoweredCenter(&target)) vehicle.Reactivate();
        else if (target.PoweredBy.Any()) vehicle.PowerDeactivated = true;
    }
    vehicle.QueueMission(vehicle.House->Is_Human_Player() ? MISSION_GUARD : MISSION_HUNT, true);
    return true;
}

int Escape(TechnoClass &vehicle, bool forced, bool select)
{
    const int id = vehicle.EnteredByInfType;
    if (id == INFANTRY_NONE) return 0;
    auto *owner = vehicle.HijackerHouse;
    const int health = vehicle.HijackerHealth;
    const float rank = vehicle.HijackerVeterancy;
    Clear(vehicle);
    if (id < 0 || id >= InfantryTypes.Count()) return 0;
    const auto *type = InfantryTypes[id];
    if (!type || !type->IsVehicleThief) return 0;
    const int killed = type->HijackerKillPilots;
    if (forced || vehicle.DriverKilled || vehicle.IsInLimbo || type->HijackerOneTime ||
        !owner || owner->IsDefeated || health <= 0) return killed;

    auto *survivor = static_cast<InfantryClass *>(type->Create_One_Of(owner));
    if (!survivor) return killed;
    survivor->IsOnBridge = vehicle.IsOnBridge;
    survivor->Veterancy.Experience = rank;
    survivor->EstimatedHealth = survivor->Strength = Scen->RandomNumber(1, health > 1 ? health / 2 : 1);
    const auto pos = vehicle.PositionCoord;
    const bool airborne = vehicle.Get_Height_AGL() > LEVEL_LEPTON_H * 2;
    // A grounded aircraft can still occupy the wreck cell until Crash() retires it.
    // The stock passenger placement guard lets the survivor scatter clear afterwards.
    ++ScenarioInit;
    const bool placed = airborne ? survivor->Paradrop(pos) :
        survivor->Unlimbo(pos, static_cast<Dir256>(Scen->RandomNumber(0, 7) << 5));
    --ScenarioInit;
    if (!placed) {
        delete survivor;
        return killed;
    }
    if (!survivor->IsActive) return killed;

    // ObjectClass::Take_Damage already detached the dying unit from the manager.
    auto *controller = vehicle.MindControlledBy;
    vehicle.MindControlledBy = nullptr;
    if (controller && controller->IsActive && controller->CaptureManager)
        controller->CaptureManager->CaptureUnit(survivor);
    if (!airborne) survivor->Scatter(COORD_NONE, true);
    survivor->QueueMission(MISSION_GUARD, true);
    if (select && survivor->House->Is_Player_Control()) survivor->Select();
    if (vehicle.Tag && (GameExtensions::Modules::Survivors(*vehicle.Techno_Type_Class()) & YR_SURVIVOR_TAG_THIEF) &&
        vehicle.Tag->Is_To_Inherit()) survivor->Attach_Tag(vehicle.Tag);
    if (type->HijackerLeaveSound >= 0) VocClass::PlayAt(type->HijackerLeaveSound, pos);
    return killed;
}
}
