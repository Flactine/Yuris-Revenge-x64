// SPDX-License-Identifier: GPL-3.0-or-later
#include "walk.h"
namespace YR::Tests::PowerSwitch {
void Run(void (*check)(bool, const char *))
{
    const auto allowed = Rule->TogglePowerAllowed;
    const int delay = Rule->TogglePowerDelay, iq = Rule->IQTogglePower;
    check(!allowed && delay == 45 && iq == -1, "power switching and AI default to disabled");
    HouseTypeClass country("TPHOUSE");
    HouseClass owner(&country), rival(&country);
    BuildingTypeClass type("TPCENTER"), other("TPALT");
    type.MaxStrength = other.MaxStrength = 100;
    type.Drain = 50;
    BuildingClass site(&type, &owner), backup(&other, &owner), second(&type, &owner);
    for (auto b : {&site, &backup, &second}) {
        b->IsDown = b->WasOnline = b->IsActive = true;
        b->IsInLimbo = false;
        b->CurrentMission = MISSION_GUARD;
        b->MissionQueue = MISSION_NONE;
        b->Strength = 100;
    }
    EventClass off(owner.HeapID, EventClass::POWEROFF, TargetClass(&site));
    EventClass on(owner.HeapID, EventClass::POWERON, TargetClass(&site));
    off.Execute();
    check(site.IsOn && site.Power_Drain() == 50, "global opt-out rejects queued power events");
    CCINIClass ini, overlay;
    ini.Put_String("General", "TogglePowerAllowed", "yes");
    ini.Put_Int("General", "TogglePowerDelay", 31);
    ini.Put_Int("IQ", "TogglePower", 3);
    Rule->General(ini);
    Rule->IQ(ini);
    overlay.Put_Int("General", "TogglePowerDelay", 0);
    Rule->General(overlay);
    Rule->IQ(overlay);
    check(Rule->TogglePowerAllowed && !Rule->TogglePowerDelay && Rule->IQTogglePower == 3,
        "map overrides only the specified power rules");
    IStream *stream = nullptr;
    RulesClass loaded;
    const auto savedSwap = Rule->ArtImageSwap;
    check(!loaded.ArtImageSwap, "new rules default to native art names");
    Rule->ArtImageSwap = true;
    check(SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) && SUCCEEDED(Rule->Save(stream)) &&
        SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) && SUCCEEDED(loaded.Load(stream)) &&
        SUCCEEDED(Swizzler.Reset()) && loaded.TogglePowerAllowed && !loaded.TogglePowerDelay && loaded.IQTogglePower == 3,
        "native rules stream preserves the power settings");
    if (stream) stream->Release();
    Rule->ArtImageSwap = savedSwap;
    check(loaded.ArtImageSwap, "native rules stream preserves the art image alias setting");
    check(TogglePower::CanToggle(&owner, &site) && !TogglePower::CanToggle(&rival, &site) &&
        !TogglePower::CanClick(&owner, &site, true), "only the owner can request a switch");
    auto invalid = off;
    invalid.ID = -1;
    invalid.Execute();
    check(site.IsOn, "out-of-range sender cannot touch the house table");
    type.IsCanTogglePower = false;
    off.Execute();
    check(site.IsOn && !TogglePower::Eligible(site), "TogglePower=no rejects hover and events");
    type.IsCanTogglePower = true;
    type.Drain = 0;
    check(!TogglePower::Eligible(site), "non-consuming unpowered sites cannot be switched");
    type.IsPowered = true;
    check(TogglePower::Eligible(site), "Powered=yes allows switching without drain");
    type.Drain = 50;
    site.House = &rival;
    off.Execute();
    site.House = &owner;
    check(site.IsOn, "capture invalidates an already queued command");
    site.EMPLockRemaining = 4;
    off.Execute();
    site.EMPLockRemaining = 0;
    check(site.IsOn, "EMP cannot be mistaken for a manual shutdown");
    site.IsInLimbo = true;
    off.Execute();
    site.IsInLimbo = false;
    check(site.IsOn, "removed target ignores pending shutdown");
    owner.RecalcPower = owner.RecalcRadar = owner.IsRecalcNeeded = false;
    off.Execute();
    off.Execute();
    check(!site.IsOn && !site.IsPoweredOn && !site.Power_Drain() && site.Online_Drain() == 50 &&
        owner.RecalcPower && owner.RecalcRadar && owner.IsRecalcNeeded,
        "synchronized shutdown sheds load once and invalidates radar and production");
    site.DisableTemporal();
    site.EnableTemporal();
    site.Power_On();
    check(!site.IsOn && !site.IsPoweredOn, "temporal restore and automatic power-on preserve manual shutdown");
    on.Execute();
    site.DisableTemporal();
    site.DisableTemporal();
    site.EnableTemporal();
    check(site.IsOn && site.IsPoweredOn && site.Power_Drain() == 50, "online site survives overlapping temporal disables");

    UnitTypeClass car("TPVEHICLE");
    CCINIClass config;
    config.Put_String(car.Name(), "PoweredBy", "TPCENTER,TPALT,TPCENTER");
    owner.PoweredUnitCenters = 1;
    check(car.TechnoTypeClass::Read_INI(config) && car.PoweredBy.Any() && type.IsPowerProvider &&
        other.IsPowerProvider && !owner.GainedPoweredCenter(&car), "PoweredBy ignores unrelated legacy power centers");
    stream = nullptr;
    AresFactories::Mask restored, truncated;
    bool saved = SUCCEEDED(CreateStreamOnHGlobal(nullptr, TRUE, &stream)) &&
        SUCCEEDED(car.PoweredBy.Words.Save(stream)) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        SUCCEEDED(restored.Words.Load(stream));
    check(saved && restored.Contains(type.HeapID) && restored.Contains(other.HeapID),
        "PoweredBy word stream preserves both building IDs");
    check(saved && SUCCEEDED(stream->SetSize({1})) && SUCCEEDED(stream->Seek({}, STREAM_SEEK_SET, nullptr)) &&
        FAILED(truncated.Words.Load(stream)) && !truncated.Any(), "truncated PoweredBy list cannot publish a source");
    if (stream) stream->Release();
    BuildingIndex::Synchronize(&site);
    BuildingIndex::Synchronize(&site);
    check(owner.GainedPoweredCenter(&car) && !rival.GainedPoweredCenter(&car), "one matching provider powers its owner");
    site.DisableTemporal();
    check(!owner.GainedPoweredCenter(&car), "temporal suppression suspends the power provider");
    site.EnableTemporal();
    check(owner.GainedPoweredCenter(&car), "temporal restoration re-registers an active provider");
    BuildingIndex::Synchronize(&second);
    off.Execute();
    check(owner.GainedPoweredCenter(&car), "another instance of the same source keeps vehicles online");
    BuildingIndex::Remove(&second);
    check(!owner.GainedPoweredCenter(&car), "offline last source invalidates cached vehicle power");
    struct Vehicle final : UnitClass {
        Vehicle(UnitTypeClass &type, HouseClass &owner) {
            Class = &type; House = &owner; IsActive = true; IsInLimbo = false; Strength = 100;
        }
        ~Vehicle() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
        void Assign_Destination(AbstractClass *target, bool) override { NavCom = target; }
        int Get_Height_AGL() const override { return 0; }
    } unit(car, owner);
    WalkLocomotionClass motion;
    motion.Link_To_Object(&unit);
    unit.Locomotion.Attach(&motion);
    unit.CurrentMission = MISSION_GUARD;
    AresOperator::Update(unit);
    check(unit.Deactivated && unit.PowerDeactivated && !motion.Is_Powered(),
        "loss of last provider stops the vehicle locomotor");
    BuildingIndex::Synchronize(&backup);
    unit.EMPLockRemaining = 1;
    AresOperator::Update(unit);
    check(unit.Deactivated && !motion.Is_Powered(), "restored provider cannot bypass EMP");
    unit.EMPLockRemaining = 0;
    car.AnyOperator = true;
    AresOperator::Update(unit);
    check(unit.Deactivated && !motion.Is_Powered(), "restored provider cannot bypass missing operator");
    car.AnyOperator = false;
    AresOperator::Update(unit);
    check(!unit.Deactivated && !unit.PowerDeactivated && motion.Is_Powered(),
        "restoring provider and crew restarts the vehicle locomotor");
    unit.Locomotion.Detach();
    check(owner.GainedPoweredCenter(&car), "alternate source alone satisfies PoweredBy");
    backup.House = &rival;
    BuildingIndex::Synchronize(&backup);
    check(!owner.GainedPoweredCenter(&car) && rival.GainedPoweredCenter(&car), "capturing a source transfers powered units coverage");
    backup.IsInLimbo = true;
    BuildingIndex::Synchronize(&backup);
    check(!rival.GainedPoweredCenter(&car), "limbo unregisters the provider");
    on.Execute();
    owner.Buildings.Add(&site);
    BuildingIndex::Rebuild();
    BuildingIndex::Rebuild();
    check(owner.GainedPoweredCenter(&car), "rebuilding restored sources twice is idempotent");
    config.Put_String(car.Name(), "PoweredBy", "TPALT");
    car.TechnoTypeClass::Read_INI(config);
    check(!owner.GainedPoweredCenter(&car), "rule override invalidates a previously matched provider");
    config.Put_String(car.Name(), "PoweredBy", "none");
    car.TechnoTypeClass::Read_INI(config);
    check(!car.PoweredBy.Any() && owner.GainedPoweredCenter(&car), "removing the explicit list restores legacy lookup");
    owner.Buildings.Delete(&site);
    backup.House = &owner;
    for (auto b : {&site, &backup, &second}) {
        BuildingIndex::Remove(b);
        b->IsDown = false;
        b->IsInLimbo = true;
    }
    Rule->TogglePowerAllowed = allowed;
    Rule->TogglePowerDelay = delay;
    Rule->IQTogglePower = iq;
}
}
