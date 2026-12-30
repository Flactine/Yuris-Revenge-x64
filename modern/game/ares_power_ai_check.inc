// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
namespace YR::Tests::PowerAI {
static void Run(void (*check)(bool, const char *))
{
    {
        // Prefixes remain visible to enhancer callbacks. A clamped prefix
        // must not destroy the true remainder for the next contribution.
        YR::ECS::HouseGrid totals(true);
        const int first=totals.AddSite(INT_MAX,INT_MAX);
        const int second=totals.AddSite(50,100);
        totals.Divert(70,7);
        totals.extraLoad-=130;
        check(first==INT_MAX && second==INT_MAX && totals.Demand(-3)==INT_MAX-20 &&
            totals.Supply()==INT_MAX-20 && !totals.CanManage() && !totals.drained,
            "E10 grid preserves wide intermediate loads and output across later corrections");
        totals.Divert(0,0,true);
        check(totals.drained && totals.Countdown(0,123,1,5)==-1,
            "E10 a whole-grid drain cancels pending load shedding");
        YR::ECS::HouseGrid negative(false);
        negative.AddSite(0,INT_MIN);
        check(negative.AddSite(0,-30)==INT_MIN && negative.Demand(INT_MIN)==-30,
            "E10 a negative prefix and minimum auxiliary input never wrap");
    }
    {
        BuildingTypeClass settings("E10POWERINI");
        CCINIClass ini, overlay, reset;
        ini.Put_Int(settings.Name(),"Power",INT_MIN);
        ini.Put_Int(settings.Name(),"ExtraPower",-200);
        check(settings.Read_INI(ini) && !settings.Power && settings.Drain==INT_MAX &&
            !settings.ExtraPower && settings.ExtraDrain==200,
            "E10 minimum signed power input saturates as a consumer");
        overlay.Put_Int(settings.Name(),"ExtraPower",30);
        check(settings.Read_INI(overlay) && settings.Drain==INT_MAX && !settings.Power &&
            settings.ExtraPower==30 && !settings.ExtraDrain,
            "E10 changing extra power sign clears the obsolete drain and keeps the base setting");
        reset.Put_Int(settings.Name(),"Power",0);
        reset.Put_Int(settings.Name(),"ExtraPower",0);
        check(settings.Read_INI(reset) && !settings.Power && !settings.Drain &&
            !settings.ExtraPower && !settings.ExtraDrain,
            "E10 zeroed power settings clear both generation and load");
    }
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

    owner.IsHuman=true;
    base.Drain=INT_MAX-8;
    base.ExtraDrain=9;
    regular.HasExtraPowerDrain=true;
    regular.Upgrades[0]=&extra;
    regular.UpgradeLevel=1;
    refresh();
    check(regular.Online_Drain()==INT_MAX && regular.Power_Drain()==INT_MAX &&
        owner.Drain==INT_MAX && owner.Power==150 && owner.Power_Fraction()<1.,
        "E10 building extras, upgrades and other consumers saturate without reversing the power balance");
    regular.Upgrades[0]=nullptr;
    regular.UpgradeLevel=0;
    regular.HasExtraPowerDrain=false;
    refresh();
    check(regular.Online_Drain()==INT_MAX-8 && owner.Drain==INT_MAX,
        "E10 several representable site loads can exceed the signed house field safely");
    base.Drain=50;
    owner.AuxiliaryPower=INT_MIN;
    refresh();
    check(owner.Drain==INT_MAX && owner.Power==150,
        "E10 auxiliary power can consume the full signed range without producing a surplus");
    owner.AuxiliaryPower=0;
    source.EMPLockRemaining=2;
    refresh();
    check(!owner.Power && owner.Drain==200 && source.Power_Drain()==50,
        "E10 EMP suppresses supply but keeps switched-on demand in the paired grid query");
    source.EMPLockRemaining=0;
    source.IsOn=false;
    refresh();
    check(!owner.Power && owner.Drain==150 && !source.Power_Drain(),
        "E10 a switched-off plant contributes neither supply nor demand");
    source.IsOn=true;
    refresh();
    check(owner.Power==150 && owner.Drain==200, "E10 the next grid reconciliation recovers from saturated demand");
    ++ScenarioInit;
    owner.Adjust_Drain(INT_MAX);
    --ScenarioInit;
    check(owner.Drain==INT_MAX, "E10 the incremental building registration path also saturates safely");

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
