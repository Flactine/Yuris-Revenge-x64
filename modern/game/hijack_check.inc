// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "game/ares_hijack.h"

static void HijackCheck(HouseClass &owner, HouseTypeClass &country)
{
    using AresHijack::Action;
    // Substitute the world-facing callbacks while exercising the real handoff and cargo path.
    struct Driver final : InfantryClass {
        Driver(InfantryTypeClass *type, HouseClass *house) {
            Class = type; House = house; IsActive = true; IsInLimbo = false; Strength = 37;
        }
        ~Driver() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
        void Delete_Me() override { IsActive = false; }
        void RegisterDestruction(TechnoClass *) override { IsActive = false; }
        bool Limbo() override { IsInLimbo = true; return true; }
        bool Unlimbo(Coord const &, Dir256) override { IsInLimbo = false; return true; }
        void Scatter(Coord const &, bool, bool) override {}
        void QueueMission(MissionType mission, bool) override { CurrentMission = mission; }
    };
    struct ThiefType final : InfantryTypeClass {
        using InfantryTypeClass::InfantryTypeClass;
        mutable Driver *returned = nullptr;
        ObjectClass *Create_One_Of(HouseClass *house) const override {
            return returned = new Driver(const_cast<ThiefType *>(this), house);
        }
    } thief("HITHIEF");
    struct Vehicle final : UnitClass {
        ~Vehicle() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
        void Assign_Destination(AbstractClass *target, bool) override { NavCom = target; }
        void Assign_Target(AbstractClass *target) override { TarCom = target; }
        bool Captured(HouseClass *house, bool) override { House = house; return true; }
        void QueueMission(MissionType mission, bool) override { CurrentMission = mission; }
        int Get_Height_AGL() const override { return altitude; }
        int altitude = 0;
    };
    HouseTypeClass neutral("Special");
    HouseClass enemy(&country), civilian(&neutral);
    VehicleOrder hull("HICAR"), alternate("HIOTHER");
    Vehicle vehicle;
    vehicle.Class = &hull; vehicle.House = &enemy; vehicle.Strength = 100;
    vehicle.IsActive = true; vehicle.IsInLimbo = false;
    Driver driver(&thief, &owner);
    driver.Veterancy.Experience = 1.75f;
    const auto query = [&] { return AresHijack::Query(driver, vehicle); };
    Check(query() == Action::None && !thief.CanDrive && thief.HijackerBreakMindControl &&
        !thief.HijackerOneTime && !thief.HijackerKillPilots && hull.HijackerAllowed &&
        hull.CanBeDriven && thief.HijackerEnterSound == -1 && thief.HijackerLeaveSound == -1,
        "vehicle theft and driver defaults are independent");
    thief.IsVehicleThief = true;
    hull.NonVehicle = true;
    Check(query() == Action::Hijack, "NonVehicle does not disable Ares vehicle theft");
    hull.HijackerAllowed = false;
    Check(query() == Action::None, "VehicleThief.Allowed blocks even an enemy vehicle");
    hull.HijackerAllowed = true;
    vehicle.House = &owner;
    Check(query() == Action::None, "a thief cannot take its own vehicle");
    vehicle.House = &enemy;
    vehicle.altitude = 1;
    Check(query() == Action::None, "airborne vehicles cannot be taken");
    vehicle.altitude = 0;
    vehicle.MindControlledByAUnit = true;
    CCINIClass rules;
    rules.Put_String(thief.Name(), "VehicleThief.BreakMindControl", "no");
    rules.Put_Int(thief.Name(), "VehicleThief.KillPilots", -1);
    Check(thief.TechnoTypeClass::Read_INI(rules) && query() == Action::None &&
        !AresHijack::Enter(driver, vehicle) && driver.IsActive && vehicle.House == &enemy,
        "rejected entry neither consumes the infantry nor changes the owner");
    thief.HijackerBreakMindControl = true;
    Check(AresHijack::Enter(driver, vehicle) && vehicle.House == &owner && !vehicle.MindControlledByAUnit &&
        !driver.IsActive && vehicle.HijackerHouse == &owner && vehicle.HijackerHealth == 37 &&
        vehicle.HijackerVeterancy == 1.75f && vehicle.EnteredByInfType == thief.HeapID &&
        vehicle.CurrentMission == (owner.Is_Human_Player() ? MISSION_GUARD : MISSION_HUNT),
        "entry records the thief, clears mind control and assigns the new owner's mission");
    vehicle.House = &enemy;
    Check(AresHijack::Escape(vehicle, false, false) == -1 && thief.returned && thief.returned->House == &owner &&
        thief.returned->Strength >= 1 && thief.returned->Strength <= 18 && thief.returned->Veterancy.Experience == 1.75f &&
        !vehicle.HijackerHouse && vehicle.EnteredByInfType == INFANTRY_NONE && !AresHijack::Escape(vehicle, false, false),
        "escape consumes the record once and restores the thief's owner, rank and bounded health");
    delete thief.returned; thief.returned = nullptr;
    driver.IsActive = true;
    rules.Put_String(thief.Name(), "VehicleThief.OneTime", "yes");
    rules.Put_String(thief.Name(), "CanDrive", "yes");
    Check(thief.TechnoTypeClass::Read_INI(rules) && AresHijack::Enter(driver, vehicle) &&
        vehicle.EnteredByInfType == thief.HeapID && AresHijack::Escape(vehicle, false, false) == -1 &&
        !thief.returned, "one-time thieves retain grinder reimbursement but cannot escape");
    driver.IsActive = true;
    vehicle.House = &civilian; vehicle.DriverKilled = true;
    rules.Put_String(neutral.Name(), "MultiplayPassive", "yes");
    rules.Put_String(hull.Name(), "VehicleThief.Allowed", "no");
    rules.Put_String(hull.Name(), "Operator", "HITHIEF,HIOTHER");
    Check(neutral.Read_INI(rules) && hull.TechnoTypeClass::Read_INI(rules) && query() == Action::Drive &&
        AresHijack::IsOperator(hull, thief) && AresHijack::IsOperator(hull, alternate) &&
        !AresHijack::IsOperator(hull, hull), "drivers can reclaim protected passive vehicles with a mixed operator list");
    IStream *stream = nullptr;
    LARGE_INTEGER zero{};
    AresFactories::Mask restored;
    const bool loaded = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(hull.Operators.Words.Save(stream)) && SUCCEEDED(stream->Seek(zero, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(restored.Words.Load(stream));
    Check(loaded && restored.ContainsType(thief) && restored.ContainsType(alternate) && !restored.ContainsType(hull),
        "the operator mask round-trips both registry kinds");
    if (stream) stream->Release();
    rules.Put_String(neutral.Name(), "CanBeDriven", "no");
    Check(neutral.Read_INI(rules) && query() == Action::None, "country can forbid reclaiming a neutralized vehicle");
    neutral.CanBeDriven = 1;
    hull.CanBeDriven = false;
    Check(query() == Action::None, "vehicle CanBeDriven also gates reclaim");
    hull.CanBeDriven = true;
    thief.CanDrive = false;
    Check(query() == Action::None, "a thief alone cannot take a neutralized vehicle");
    thief.CanDrive = true;
    vehicle.House = &enemy;
    vehicle.DriverKilled = false;
    vehicle.Deactivated = true;
    hull.MaxStrength = 200;
    WarheadTypeClass hit("HIDRIVER");
    rules.Put_String(hit.Name(), "KillDriver", "yes");
    rules.Put_String(hit.Name(), "KillDriver.KillBelowPercent", "60%");
    rules.Put_String(hit.Name(), "KillDriver.RemoveVeterancy", "yes");
    rules.Put_String(hit.Name(), "EffectsRequireVerses", "no");
    rules.Put_String(hull.Name(), "ProtectedDriver", "yes");
    rules.Put_String(hull.Name(), "ProtectedDriver.MinHealth", "50%");
    rules.Put_String(hull.Name(), "Promote.IncludePassengers", "yes");
    rules.Put_Int(hull.Name(), "Promote.VeteranFlash", 27);
    Check(hit.Read_INI(rules) && hit.Has_Hit_Effects() && hit.DriverBelow == 0.6 &&
        hull.TechnoTypeClass::Read_INI(rules) && hull.DriverMinHealth == 0.5 && hull.ProtectedDriver,
        "driver health cutoffs are read independently from the type and effect");
    Driver first(&thief, &enemy), second(&thief, &enemy);
    first.Transporter = second.Transporter = &vehicle;
    first.IsInLimbo = second.IsInLimbo = true;
    vehicle.AddPassenger(&second);
    vehicle.AddPassenger(&first);
    vehicle.CurrentRanking = 2;
    vehicle.Veterancy.Experience = 1.25f;
    AresStatus::Promotion(vehicle);
    Check(first.CurrentRanking == 1 && second.CurrentRanking == 1 && (int)vehicle.Flashing.FlashCount == 27,
        "promotion propagates once to trainable cargo and uses the type flash");
    vehicle.Strength = 101;
    AresStatus::TeamAction(&vehicle, 66, 0);
    Check(vehicle.House == &enemy && vehicle.Cargo.How_Many() == 2, "driver script respects protected health");
    vehicle.Strength = 100;
    rules.Put_String(hull.Name(), "VeteranAbilities", "PROTECTED_DRIVER");
    Check(hull.TechnoTypeClass::Read_INI(rules) && vehicle.Has_Ability(ABILITY_PROTECTED_DRIVER),
        "driver protection reads the Ares veteran ability");
    vehicle.Apply_Hit_Effects(hit, true, false);
    Check(vehicle.House == &enemy, "veteran driver ability overrides the health cutoff");
    hull.VeteranAbilities[ABILITY_PROTECTED_DRIVER] = false;
    hit.DriverChance = 0;
    vehicle.Apply_Hit_Effects(hit, true, false);
    Check(vehicle.House == &enemy && vehicle.Veterancy.Is_Veteran(), "zero driver chance preserves owner and rank");
    hit.DriverChance = 1;
    hit.AllowZeroDamage = true;
    vehicle.ArchiveTarget = &driver;
    vehicle.TarCom = vehicle.NavCom = &driver;
    vehicle.SuspendedNavCom = vehicle.SuspendedTarCom = &driver;
    vehicle.NavQueue.Add(&driver);
    vehicle.RouteQueue.Add(&driver);
    vehicle.IsNavQueueLoop = true;
    vehicle.CurrentMission = MISSION_ATTACK;
    vehicle.SuspendedMission = vehicle.MissionQueue = MISSION_MOVE;
    int zeroDamage = 0;
    vehicle.TechnoClass::Take_Damage(zeroDamage, 0, &hit, nullptr, false, false, &owner);
    Check(vehicle.House == &civilian && vehicle.DriverKilled && vehicle.CurrentMission == MISSION_HARMLESS &&
        !vehicle.Veterancy.Experience && !vehicle.Cargo.How_Many() && !first.IsActive &&
        second.IsActive && !second.IsInLimbo && !second.Transporter, "driver loss removes only the first operator and ejects other passengers");
    Check(!vehicle.NavCom && !vehicle.TarCom && !vehicle.ArchiveTarget &&
        !vehicle.SuspendedTarCom && !vehicle.SuspendedNavCom && !vehicle.NavQueue.Count() &&
        !vehicle.RouteQueue.Count() && !vehicle.IsNavQueueLoop &&
        vehicle.SuspendedMission == MISSION_NONE && vehicle.MissionQueue == MISSION_NONE,
        "driver loss clears current, queued and suspended orders even under prior deactivation");
    vehicle.Guard();
    const bool harmless = vehicle.CurrentMission == MISSION_HARMLESS;
    vehicle.CurrentMission = MISSION_MOVE;
    vehicle.Enter_Idle_Mode(false, true);
    Check(harmless && vehicle.CurrentMission == MISSION_HARMLESS && vehicle.MissionQueue == MISSION_NONE,
        "guard and idle cannot resume an uncrewed vehicle's orders");
    vehicle.EMPDeactivated = true;
    vehicle.EMPLockRemaining = 1;
    AresEMP::Tick(vehicle);
    Check(vehicle.Deactivated && vehicle.DriverKilled && !vehicle.EMPDeactivated,
        "EMP expiry cannot revive an uncrewed vehicle");
    vehicle.EMPLockRemaining = 10;
    const bool reclaimed = AresHijack::Enter(driver, vehicle);
    auto *operatorUnit = vehicle.Cargo.Detach_Object();
    Check(reclaimed && !vehicle.DriverKilled && vehicle.House == &owner && vehicle.Deactivated && vehicle.EMPDeactivated &&
        driver.IsInLimbo && driver.Transporter == &vehicle && operatorUnit == &driver &&
        vehicle.EnteredByInfType == INFANTRY_NONE, "a removable operator takes over without cancelling EMP");
    vehicle.EMPLockRemaining = 0; vehicle.Deactivated = vehicle.EMPDeactivated = false;
    driver.Transporter = nullptr; driver.IsInLimbo = false;
    vehicle.House = &civilian;
    rules.Put_String(hull.Name(), "Operator", "_ANY_");
    Check(hull.TechnoTypeClass::Read_INI(rules) && AresHijack::IsOperator(hull, hull), "operator wildcard replaces the mask");
    rules.Put_String(hull.Name(), "Operator", "none");
    Check(hull.TechnoTypeClass::Read_INI(rules) && !AresHijack::RequiresOperator(hull) &&
        AresHijack::Enter(driver, vehicle) && !driver.IsActive && vehicle.House == &owner &&
        vehicle.EnteredByInfType == INFANTRY_NONE, "a permanent driver leaves no hidden thief or passenger");
}
