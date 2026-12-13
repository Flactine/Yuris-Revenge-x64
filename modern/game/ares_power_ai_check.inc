// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
namespace YR::Tests::PowerAI {
static void Run(void (*check)(bool, const char *))
{
    const bool allowed = Rule->TogglePowerAllowed;
    const int delay = Rule->TogglePowerDelay, iq = Rule->IQTogglePower;
    HouseTypeClass country("AI_POWER");
    HouseClass owner(&country);
    BuildingTypeClass tower("AI_TOWER"), base("AI_BASE"), special("AI_SUPER"), extra("AI_EXTRA"), plant("AI_PLANT");
    tower.IsBaseDefense = true;
    tower.Drain = base.Drain = special.Drain = 50;
    tower.MaxStrength = base.MaxStrength = special.MaxStrength = plant.MaxStrength = 100;
    special.SuperWeapon = SUPER_IRON_CURTAIN;
    extra.Drain = 20;
    BuildingClass defense(&tower, &owner), regular(&base, &owner), sw(&special, &owner), source(&plant, &owner);
    for (auto site : {&defense, &regular, &sw, &source}) {
        site->IsInLimbo = false;
        site->IsDown = site->IsDiscoveredByPlayer = true;
        site->CurrentMission = MISSION_GUARD;
        owner.Buildings.Add(site);
    }

    owner.IQ = 2;
    owner.AuxiliaryPower = 100;
    auto refresh = [&] {
        owner.RecalcPower = true;
        owner.Update_Power_AI();
    };
    auto idle = [&] { return owner.TogglePowerCountdown == -1 && owner.Drain == 150; };
    Rule->TogglePowerAllowed = false;
    Rule->IQTogglePower = 2;
    Rule->TogglePowerDelay = 2;
    refresh();
    check(idle(), "power AI is gated by the global keyboard feature");
    Rule->TogglePowerAllowed = true;
    Rule->IQTogglePower = -1;
    refresh();
    check(idle(), "negative IQ disables power AI");
    Rule->IQTogglePower = 3;
    refresh();
    check(idle(), "insufficient IQ disables power AI");
    Rule->IQTogglePower = 2;
    Rule->TogglePowerDelay = -1;
    refresh();
    check(idle(), "negative power delay disables power AI");
    Rule->TogglePowerDelay = 2;
    owner.IsHuman = true;
    refresh();
    check(idle(), "human power decisions remain manual");
    owner.IsHuman = false;
    owner.PowerBlackoutTimer = 10;
    refresh();
    check(idle() && !owner.Power, "a blackout cannot trigger mass shutdown");
    owner.PowerBlackoutTimer = 0;
    plant.Power = 100;
    source.DrainingMe = &defense;
    refresh();
    check(idle() && owner.IsBeingDrained, "a drained grid cannot trigger power AI");
    plant.DrainLocal = true;
    owner.AuxiliaryPower = 0;
    refresh();
    check(idle() && !owner.IsBeingDrained && !owner.Power, "local drain also inhibits power AI");
    source.DrainingMe = nullptr;

    refresh();
    check(owner.TogglePowerCountdown == 2 && owner.Power == 100 && owner.Drain == 150,
        "grid recovery starts a fresh power AI delay");
    refresh();
    check(owner.TogglePowerCountdown == 1 && sw.IsOn,
        "another power recalculation cannot postpone the deadline");
    owner.Update_Power_AI();
    check(!sw.IsOn && regular.IsOn && defense.IsOn && owner.Drain == 100 && owner.TogglePowerCountdown == -1,
        "power AI sheds super weapons first and stops at balanced supply");
    Rule->TogglePowerDelay = 0;
    plant.Power = 50;
    refresh();
    check(!regular.IsOn && defense.IsOn && owner.Drain == 50,
        "zero delay allows immediate shedding while preserving defenses");
    plant.Power = 0;
    refresh();
    check(!defense.IsOn && !owner.Drain, "power AI resorts to defenses only when necessary");
    plant.Power = 50;
    refresh();
    check(defense.IsOn && !regular.IsOn && !sw.IsOn, "power AI restores a defense before other loads");
    regular.Upgrades[0] = &extra;
    regular.UpgradeLevel = 1;
    plant.Power = 100;
    refresh();
    check(!regular.IsOn && sw.IsOn && owner.Drain == 100,
        "restoration skips an unaffordable upgrade and fits the next candidate");
    plant.Power = 169;
    refresh();
    check(!regular.IsOn && owner.TogglePowerCountdown == -1,
        "insufficient surplus does not rescan a stable grid");
    plant.Power = 170;
    refresh();
    check(regular.IsOn && owner.Power == owner.Drain && owner.Drain == 170,
        "exact surplus restores the last upgraded consumer");
    regular.Upgrades[0] = nullptr;
    regular.UpgradeLevel = 0;
    plant.Power = 50;
    refresh();
    check(!sw.IsOn && !regular.IsOn && defense.IsOn && owner.Drain == 50,
        "a single power check can shed multiple consumers");
    plant.Power = 150;
    refresh();
    check(sw.IsOn && regular.IsOn && defense.IsOn && owner.Drain == 150,
        "a single power check can restore multiple consumers");
    Rule->TogglePowerDelay = 1;
    plant.Power = 100;
    refresh();
    sw.CurrentMission = MISSION_DECONSTRUCTION;
    owner.Update_Power_AI();
    check(sw.IsOn && !regular.IsOn && defense.IsOn && owner.Drain == 100,
        "a sale during the delay invalidates a shutdown candidate");
    sw.CurrentMission = MISSION_GUARD;
    Rule->TogglePowerDelay = 0;
    plant.Power = 150;
    refresh();
    base.IsCanTogglePower = tower.IsCanTogglePower = special.IsCanTogglePower = false;
    plant.Drain = 50;
    refresh();
    check(source.IsOn && owner.Power == 150 && owner.Drain == 200 && owner.TogglePowerCountdown == -1,
        "a net generator cannot be shed when consumers forbid power switching");

    for (auto site : {&defense, &regular, &sw, &source}) {
        owner.Buildings.Delete(site);
        site->IsDown = false;
        site->IsInLimbo = true;
    }
    special.SuperWeapon = SUPER_NONE;
    Rule->TogglePowerAllowed = allowed;
    Rule->IQTogglePower = iq;
    Rule->TogglePowerDelay = delay;
}
}
