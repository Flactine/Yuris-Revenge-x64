// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "warhead.h"

#include "_rules.h"
#include "game/ares_movies.h"
#include "game/ares_ui_colors.h"

static void AresControlColorChecks()
{
    AresUI::ControlColors colors;
    CCINIClass ini, empty;
    const char *s = "UISettings";
    ini.Put_String(s, "Color.Text", " 2, 3, 255 ");
    ini.Put_String(s, "Color.Selection", "12,13,14");
    ini.Put_String(s, "Color.Disabled", "23,24,25");
    ini.Put_String(s, "Color.Button.Text", "0,0,0");
    ini.Put_String(s, "Color.Slider.Text", "0,1,256");
    ini.Put_String(s, "Color.Label.Text", "3,4,5,6");
    ini.Put_String(s, "Color.List.Selection", "17,18,19");
    ini.Put_String(s, "Color.Border2", "32,33,34");
    colors.Read(ini);
    Check(colors.Text == 0xff0302 && colors.Label == colors.Text && colors.Slider == colors.Text &&
        colors.Edit == colors.Text && colors.Button == 0 && colors.Border2 == 0x222120,
        "control RGB parsing preserves black and falls back on invalid components");
    Check(colors.ComboSelection == 0x0e0d0c && colors.ListSelection == 0x131211 &&
        colors.CheckboxDisabled == 0x191817 && colors.ButtonDisabled == -1 &&
        colors.Observer == 0xeeeeee && colors.ObserverSelection == 0x626262 && colors.ObserverDisabled == 0x8f8f8f,
        "observer and disabled button colors stay independent of global UI overrides");
    ini.Put_String(s, "Color.Button.Disabled", "25,0,0");
    ini.Put_String(s, "Color.Observer.Disabled", "5,6,7");
    ini.Put_String(s, "Color.Observer.Text", "1,2,3");
    ini.Put_String(s, "Color.Observer.Selection", "4,5,6");
    colors.Read(ini);
    Check(colors.ButtonDisabled == 25 && colors.ObserverDisabled == 0x070605 &&
        colors.Observer == 0x030201 && colors.ObserverSelection == 0x060504,
        "explicit disabled button and observer UI colors");
    colors.Read(empty);
    Check(colors.Button == 0xffff && colors.ButtonDisabled == -1 && colors.ListSelection == 0xff &&
        colors.Border1 == 0xc5bea7 && colors.Border2 == 0x807a68 && colors.Disabled == 0x9f,
        "UI reload without settings restores native colors");
}

static void AresMovieChecks()
{
    CCINIClass list, settings, empty;
    AresMovies::Catalog catalog;
    catalog.Read(empty, settings);
    Check(!catalog.Active(), "empty movie list falls back to the two campaign tracks");
    list.Put_String("Movies", "z", "BRIEF02");
    list.Put_String("Movies", "a", "OPENING");
    list.Put_String("Movies", "1", "BRIEF01");
    list.Put_String("Movies", "2", "brief02");
    list.Put_String("Movies", "3", "NOLABEL");
    list.Put_String("Movies", "4", "LOCKED");
    list.Put_String("BRIEF02", "Description", "Name:Brief2");
    list.Put_String("OPENING", "Description", "Name:Opening");
    list.Put_Bool("OPENING", "Unlockable", false);
    list.Put_String("BRIEF01", "Description", "Name:Brief1");
    list.Put_String("LOCKED", "Description", "Name:Locked");
    settings.Put_Bool("UnlockedMovies", "BRIEF01", true);
    catalog.Read(list, settings);
    auto const &shown = catalog.Visible();
    Check(catalog.Active() && shown.size() == 2 && !strcmp(shown.begin()->second->Filename, "OPENING") &&
        !strcmp(shown.rbegin()->second->Description, "Name:Brief1"),
        "movie listing preserves INI order and restores independent progress");
    auto *intro = shown.empty() ? nullptr : shown.begin()->second;
    Check(catalog.Unlock("brief02", settings) && shown.size() == 3 &&
        !strcmp(shown.begin()->second->Filename, "BRIEF02") && shown.at(1) == intro &&
        settings.Get_Bool("UnlockedMovies", "BRIEF02", false),
        "new movie inserts at its configured position without invalidating dialog item data");
    Check(!catalog.Unlock("BRIEF02", settings) && !catalog.Unlock("OPENING", settings) &&
        !catalog.Unlock("NOLABEL", settings) && !catalog.Unlock(nullptr, settings) &&
        !settings.Is_Present("UnlockedMovies", "OPENING") && !settings.Is_Present("UnlockedMovies", "LOCKED"),
        "movie unlock ignores duplicates, missing descriptions, permanent entries and unknown names");
    catalog.Read(list, settings);
    Check(shown.size() == 3 && !strcmp(shown.begin()->second->Description, "Name:Brief2"),
        "movie unlock survives catalog reconstruction");
    catalog.Read(list, empty);
    Check(shown.size() == 1 && !strcmp(shown.begin()->second->Filename, "OPENING"),
        "movie list reload does not leak prior profile progress");
    catalog.Read(empty, settings);
    Check(shown.empty() && !catalog.Active(), "removing movie definitions releases the custom list");
}

static void AresCommandChecks(RulesClass &rules)
{
    AresControlColorChecks();
    AresMovieChecks();
    HouseTypeClass side("CMDHOUSE");
    HouseClass owner(&side);
    WarheadTypeClass warhead("CMDWH");
    VehicleOrder type("CMDUNIT");
    InfantryOrder medic("CMDMEDIC");
    BuildingTypeClass plant("CMDPLANT");
    Check(!type.NoManualFire && !type.NoManualUnload && !type.NoManualEnter && !medic.NoSelfGuardArea &&
        type.PassiveGuard && type.PassiveCloak && type.OmniCrusherAggressive && !type.GattlingCycle &&
        !type.DrainLocal && !type.DrainAmount && !type.CrushDamageWarhead && !type.CrushDamage[2],
        "command, guard, crushing, gattling and drain defaults");
    CCINIClass ini;
    const auto name = type.Name();
    ini.Put_String(name, "NoManualFire", "yes");
    ini.Put_String(name, "NoManualUnload", "yes");
    ini.Put_String(name, "NoManualEnter", "yes");
    ini.Put_String(medic.Name(), "NoSelfGuardArea", "yes");
    ini.Put_String(name, "CanPassiveAquire.Guard", "no");
    ini.Put_String(name, "CanPassiveAquire.Cloak", "no");
    ini.Put_String(name, "OmniCrusher", "yes");
    ini.Put_String(name, "OmniCrusher.Aggressive", "no");
    ini.Put_String(name, "Drain.Local", "yes");
    ini.Put_Int(name, "Drain.Amount", -1000);
    ini.Put_Int(name, "CrushDamage", 7);
    ini.Put_Int(name, "CrushDamage.Rookie", 3);
    ini.Put_Int(name, "CrushDamage.Elite", 19);
    ini.Put_String(name, "CrushDamage.Warhead", warhead.Name());
    ini.Put_String(name, "IsGattling", "yes");
    ini.Put_String(name, "Gattling.Cycle", "yes");
    ini.Put_Int(name, "WeaponStages", 2);
    ini.Put_Int(name, "Stage1", 5);
    ini.Put_Int(name, "Stage2", 10);
    ini.Put_Int(name, "EliteStage1", 6);
    ini.Put_Int(name, "EliteStage2", 14);
    ini.Put_Int(name, "RateUp", 1);
    ini.Put_Int(name, "RateDown", 2);
    Check(type.TechnoTypeClass::Read_INI(ini) && medic.TechnoTypeClass::Read_INI(ini) &&
        type.NoManualEnter && type.NoManualFire && type.NoManualUnload && medic.NoSelfGuardArea &&
        type.OmniCrusher && !type.OmniCrusherAggressive && type.CrushDamage[0] == 3 &&
        type.CrushDamage[1] == 7 && type.CrushDamage[2] == 19 && type.CrushDamageWarhead == &warhead,
        "manual controls and aggressive approach are independent of crushing damage");
    CCINIClass layer;
    layer.Put_Int(name, "CrushDamage", 0);
    layer.Put_Int(name, "CrushDamage.Veteran", 12);
    type.TechnoTypeClass::Read_INI(layer);
    Check(!type.CrushDamage[0] && type.CrushDamage[1] == 12 && !type.CrushDamage[2] &&
        type.CrushDamageWarhead == &warhead, "base crush tag resets ranks before same-layer overrides");
    type.Detach(&warhead, true);
    Check(!type.CrushDamageWarhead, "expired crush warhead falls back to C4");

    Product unit(type, owner, RTTI_UNIT);
    BuildingClass site(&plant, &owner);
    type.MaxPassengers = 4;
    Check(unit.Manual_Unload_Blocked() && !unit.Player_Assign_Mission(MISSION_ATTACK, &site, nullptr, nullptr),
        "mixed selection cannot bypass a manual order restriction");
    unit.BunkerLinkedItem = &site;
    Check(!unit.Manual_Unload_Blocked(), "bunker exit remains available");
    unit.BunkerLinkedItem = nullptr;
    owner.IsHuman = true;
    unit.CurrentMission = MISSION_GUARD;
    Check(unit.Holds_Fire_On_Guard(), "human guard can hold fire even when visible");
    type.PassiveGuard = true;
    Check(!unit.Holds_Fire_On_Guard(), "ordinary guard can acquire under cloak-only restriction");
    unit.CrateCloakable = true;
    Check(unit.Holds_Fire_On_Guard(), "crate cloak suppresses acquisition before cloaking");
    unit.CrateCloakable = false;
    type.VeteranAbilities[ABILITY_CLOAK] = true;
    unit.Veterancy.Experience = 1;
    Check(unit.Holds_Fire_On_Guard(), "veteran cloak suppresses guard acquisition");
    unit.CurrentMission = MISSION_GUARD_AREA;
    Check(!unit.Holds_Fire_On_Guard(), "area guard can acquire");
    owner.IsHuman = owner.IsPlayerControl = false;
    unit.CurrentMission = MISSION_GUARD;
    Check(!unit.Holds_Fire_On_Guard(), "AI guards ignore human hold-fire rules");

    unit.TarCom = &site;
    unit.CurrentGattlingStage = 1;
    unit.GattlingValue = 10;
    unit.GattlingRateUp(1);
    Check(!unit.GattlingValue && !unit.CurrentGattlingStage && unit.TarCom == &site,
        "gattling wraps without losing target");
    unit.Veterancy.Experience = 2;
    unit.CurrentGattlingStage = 1;
    unit.GattlingValue = 13;
    unit.GattlingRateUp(1);
    Check(unit.GattlingValue == 14 && unit.CurrentGattlingStage == 1, "elite uses its own final threshold");
    unit.GattlingRateUp(1);
    Check(!unit.GattlingValue && !unit.CurrentGattlingStage && unit.TarCom == &site, "elite gattling cycles");
    unit.CurrentGattlingStage = 1;
    unit.GattlingValue = 9;
    unit.IsGattlingSoundPlaying = true;
    warhead.DisableWeaponsDuration = 12;
    unit.Apply_Hit_Effects(warhead, true, false);
    unit.GattlingRateUp(2);
    Check(unit.GattlingValue == 5 && !unit.CurrentGattlingStage && !unit.IsGattlingSoundPlaying &&
        unit.TarCom == &site, "DisableWeapons winds down gattling for all elapsed ticks and retains target");
    unit.WeaponLock = 0;
    unit.GattlingRateUp(1);
    Check(unit.GattlingValue == 6 && unit.TarCom == &site, "gattling resumes after weapon lock ends");
    unit.TarCom = nullptr;

    site.IsInLimbo = false;
    site.IsOn = site.IsDown = site.IsDiscoveredByPlayer = true;
    site.Strength = plant.MaxStrength = 100;
    plant.Power = 500;
    owner.Buildings.Add(&site);
    owner.AuxiliaryPower = 600;
    unit.DrainTarget = &site;
    site.DrainingMe = &unit;
    plant.DrainAmount = 800;
    owner.Recalc_Power_Drain();
    Check(owner.Power == 300 && !owner.IsBeingDrained, "plant maximum wins after drainer minimum");
    type.DrainLocal = false;
    plant.DrainLocal = true;
    type.DrainAmount = 200;
    plant.DrainAmount = -600;
    owner.Recalc_Power_Drain();
    Check(owner.Power == 500 && !owner.IsBeingDrained, "plant may enable local drain and override drainer maximum");
    plant.DrainAmount = INT_MIN;
    owner.Recalc_Power_Drain();
    Check(!owner.Power && !owner.IsBeingDrained, "excessive local drain saturates safely");
    plant.DrainLocal = false;
    owner.Recalc_Power_Drain();
    Check(!owner.Power && owner.IsBeingDrained, "default drain disables the grid");
    unit.FUN_0070FE50();
    Check(!site.DrainingMe && !unit.DrainTarget && owner.RecalcPower, "disconnect invalidates grid state");
    owner.Recalc_Power_Drain();
    Check(owner.Power == 1100 && !owner.IsBeingDrained, "grid recovers after disconnection");
    owner.Buildings.Delete(&site);
    site.IsDown = false;
    site.IsInLimbo = true;

    const bool ai = rules.AutoRepel, human = rules.PlayerAutoRepel, disk = rules.DiskLaserAnimEnabled;
    CCINIClass extra;
    extra.Put_String("CombatDamage", "AutoRepel", "yes");
    extra.Put_String("CombatDamage", "PlayerAutoRepel", "no");
    extra.Put_String("AudioVisual", "DiskLaserAnimEnabled", "yes");
    rules.Combat_Damage(extra);
    rules.Audio_Visual_Rules(extra);
    Check(rules.AutoRepel && !rules.PlayerAutoRepel && rules.DiskLaserAnimEnabled,
        "civilian response policies are independent of disk laser animations");
    rules.AutoRepel = ai;
    rules.PlayerAutoRepel = human;
    rules.DiskLaserAnimEnabled = disk;

    InfantryOrder cow("COW"), deso("DESO");
    Check(cow.IsCow && !cow.IsDesolator && deso.IsDesolator && !deso.IsCow && !medic.Saboteur,
        "special infantry properties default to their original IDs");
    extra.Put_String(cow.Name(), "IsCow", "no");
    extra.Put_String(deso.Name(), "IsDesolator", "no");
    extra.Put_String(medic.Name(), "IsCow", "yes");
    extra.Put_String(medic.Name(), "IsDesolator", "yes");
    extra.Put_String(medic.Name(), "Saboteur", "yes");
    extra.Put_String(medic.Name(), "Infiltrate", "yes");
    extra.Put_String(medic.Name(), "CivilianEnemy", "yes");
    extra.Put_String(medic.Name(), "FakeOf", type.Name());
    extra.Put_String(medic.Name(), "Image", "CMDSHP");
    extra.Put_String(medic.Name(), "AlternateTheaterArt", "yes");
    const auto theater = Scen->Theater;
    Scen->Theater = THEATER_DESERT;
    ArtINI.Put_Int("CMDSHPD", "FireUp", 13);
    Check(cow.Read_INI(extra) && deso.Read_INI(extra) && medic.Read_INI(extra) &&
        !cow.IsCow && !deso.IsDesolator && medic.IsCow && medic.IsDesolator && medic.Saboteur &&
        medic.IsCapture && medic.CivilianEnemy && medic.FakeOf == &type,
        "infantry ID overrides, saboteur, civilian hostility and cross-category decoy");
    Check(!strcmp(medic.Graphic_Name(), "CMDSHPD") && medic.FireLaunch == 13,
        "alternate SHP section supplies infantry art controls");
    ArtINI.Clear("CMDSHPD");
    Scen->Theater = theater;
    CCINIClass late;
    late.Put_Int(medic.Name(), "Strength", 100);
    medic.Read_INI(late);
    Check(!strcmp(medic.Graphic_Name(), "CMDSHP"), "missing variant restores unsuffixed SHP on layered read");
    medic.Detach(&type, true);
    Check(!medic.FakeOf, "decoy selection price reference detaches");

    plant.Level = -1;
    plant.CanC4 = plant.CanBeOccupied = true;
    Check(!plant.Allows_Sabotage(), "unbuildable occupiable buildings default to immune");
    plant.CanBeOccupied = false;
    Check(plant.Allows_Sabotage(), "ordinary C4 targets permit sabotage");
    extra.Put_String(plant.Name(), "CanC4", "no");
    extra.Put_String(plant.Name(), "ImmuneToSaboteurs", "no");
    Check(plant.Read_INI(extra) && !plant.CanC4 && plant.Allows_Sabotage(),
        "explicit sabotage setting overrides the CanC4 default");
}
