// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "terrain.h"
#include "warhead.h"

static void RelativeChecks(RulesClass &rules)
{
    const auto red = rules.ConditionRed, yellow = rules.ConditionYellow, veteranArmor = rules.VeteranArmor;
    rules.ConditionRed = 0.25;
    rules.ConditionYellow = 0.5;
    rules.VeteranArmor = 2;
    HouseTypeClass country("REL_COUNTRY");
    country.ArmorUnitsMult = 2;
    HouseClass owner(&country);
    VehicleOrder type("REL_UNIT");
    type.MaxStrength = 400;
    type.VeteranAbilities[ABILITY_STRONGER] = true;
    // Stop this synthetic victim at the native death callback. A retired
    // object is rejected before damage and cannot exercise culling.
    struct CullVictim final : Product {
        using Product::Product;
        void RegisterDestruction(TechnoClass*) override { IsActive = false; }
    };
    CullVictim target(type, owner, RTTI_UNIT);
    Product firer(type, owner, RTTI_UNIT);
    target.Strength = 320;
    WarheadTypeClass wh("REL_WH");
    Check(!wh.Uses_Relative_Damage() && !wh.Culling, "relative damage and culling are opt-in");
    CCINIClass ini;
    ini.Put_String(wh.Name(), "RelativeDamage", "yes");
    ini.Put_Int(wh.Name(), "RelativeDamage.Buildings", 15);
    ini.Put_Int(wh.Name(), "RelativeDamage.Aircraft", 30);
    ini.Put_Int(wh.Name(), "RelativeDamage.Infantry", -25);
    ini.Put_Int(wh.Name(), "RelativeDamage.Terrain", 50);
    Check(wh.Read_INI(ini) && wh.Uses_Relative_Damage() && wh.RelativePercent.Buildings == 15,
        "relative percentages load from the native warhead section");
    int damage = 99;
    target.Take_Damage(damage, 0, &wh);
    Check(!damage && target.Strength == 320, "an omitted relative category bypasses the minimum damage floor");
    type.Organic = true;
    Check(wh.Relative_Damage(target, 99) == 80 && wh.Relative_Damage(target, -1) == -80,
        "organic vehicles use the infantry percentage of current health and the dummy sign");
    type.Organic = false;
    type.ConsideredAircraft = true;
    Check(wh.Relative_Damage(target, 1) == 120, "aircraft-like vehicles use aircraft maximum health percentages");
    type.ConsideredAircraft = false;
    CCINIClass layer;
    layer.Put_Int(wh.Name(), "RelativeDamage.Vehicles", 40);
    layer.Put_String(wh.Name(), "Wood", "yes");
    wh.Read_INI(layer);
    TerrainTypeClass treeType("REL_TREE");
    treeType.MaxStrength = 100;
    TerrainClass tree(&treeType, CELL_NONE);
    damage = 1;
    tree.Take_Damage(damage, 0, &wh);
    Check(tree.Strength == 50 && damage == 50, "terrain receives its inherited percentage exactly once");
    target.Veterancy.Experience = 1.0f;
    wh.Modifier[type.Armor] = 0.5;
    damage = 1;
    target.Take_Damage(damage, 0, &wh);
    Check(target.Strength == 300 && damage == 20, "country, veterancy and Verses each scale relative damage once");
    damage = -1;
    target.Take_Damage(damage, 0, &wh);
    Check(target.Strength == 320 && damage == -20, "negative dummy damage heals using the same relative modifiers");
    damage = 7;
    target.Take_Damage(damage, 0, &wh, nullptr, true);
    Check(target.Strength == 313 && damage == 7, "forced damage bypasses relative conversion");
    {
        struct RepairSite final : BuildingClass {
            int flashed=0;
            void Clicked_As_Target(int frames) override {flashed=frames;}
            ~RepairSite() override {Class=nullptr;House=nullptr;IsInLimbo=true;}
        };
        BuildingTypeClass pad("E8_PAD");
        pad.MaxStrength=100;
        pad.Armor=ARMOR_NONE;
        pad.IsImmune=false;
        pad.CanC4=false;
        RepairSite site;
        site.Class=&pad;
        site.House=&owner;
        site.IsActive=true;
        site.Strength=90;
        WarheadTypeClass hull("E8_HULL");
        hull.Modifier[ARMOR_NONE]=0.;
        hull.FlashDuration=11;
        auto apply=[&](int amount,int distance=0,bool forced=false) {
            return site.ObjectClass::Take_Damage(amount,distance,&hull,nullptr,forced,false,nullptr);
        };
        Check(apply(8)==RESULT_LIGHT && site.Strength==89,"E8 non-C4 building receives one point after zero Verses");
        pad.CanC4=true;
        Check(apply(8)==RESULT_NONE && site.Strength==89,"E8 C4 building keeps zero armor result");
        pad.CanC4=false;
        Check(apply(-5,7)==RESULT_NONE && site.Strength==94 && site.flashed==11,
              "E8 non-C4 building keeps normal repair and requested flash");
        site.flashed=0;
        Check(apply(-5,8)==RESULT_NONE && site.Strength==94 && !site.flashed,
              "E8 repair miss does not cause minimum building damage");
        hull.RelativeDamage=true;
        Check(apply(8)==RESULT_NONE && site.Strength==94,"E8 relative hit bypasses building minimum");
        pad.IsImmune=true;
        Check(apply(9)==RESULT_NONE && site.Strength==94 && apply(9,0,true)==RESULT_LIGHT && site.Strength==85,
              "E8 forced hull hit bypasses native immunity and armor");
    }
    wh.Temporal = true;
    Check(!wh.Uses_Relative_Damage(), "temporal weapons keep their native special damage");
    wh.Temporal = false;
    wh.Psychedelic = true;
    Check(!wh.Uses_Relative_Damage(), "psychedelic weapons keep their native special damage");

    WarheadTypeClass cull("REL_CULL");
    CCINIClass settings;
    settings.Put_String(cull.Name(), "Culling", "yes");
    cull.Read_INI(settings);
    target.Strength = 200;
    const auto before = Scen->RandomNumber.Diagnostic_State_Hash();
    Check(!cull.Should_Cull(target, &firer), "rookie culling excludes yellow health by default");
    firer.Veterancy.Experience = 1.0f;
    Check(!cull.Should_Cull(target, &firer), "veteran culling also requires red health by default");
    firer.Veterancy.Experience = 2.0f;
    Check(cull.Should_Cull(target, &firer), "elite firers can cull yellow health by default");
    target.Strength = 100;
    Check(cull.Should_Cull(target, nullptr), "a hit without a firer uses the rookie health threshold");
    CCINIClass overrideIni;
    overrideIni.Put_Int(cull.Name(), "Culling.Chance", 0);
    overrideIni.Put_Int(cull.Name(), "Culling.RookieChance", 100);
    overrideIni.Put_Int(cull.Name(), "Culling.RookieBelowHealth", 25);
    overrideIni.Put_Int(cull.Name(), "Culling.VeteranBelowHealth", -2);
    overrideIni.Put_Int(cull.Name(), "Culling.VeteranChance", 47);
    cull.Read_INI(overrideIni);
    Check(!cull.Should_Cull(target, nullptr) && !cull.Should_Cull(target, &firer),
        "numeric thresholds are exclusive and a shared zero chance disables elite culling");
    target.Strength = 99;
    Check(cull.Should_Cull(target, nullptr) && Scen->RandomNumber.Diagnostic_State_Hash() == before,
        "certain, impossible and ineligible culls consume no synchronized randomness");
    target.Strength = 400;
    firer.Veterancy.Experience = 1.0f;
    auto expected = Scen->RandomNumber;
    const bool first = expected(1, 100) <= 47;
    const bool second = expected(1, 100) <= 47;
    Check(cull.Should_Cull(target, &firer) == first && cull.Should_Cull(target, &firer) == second &&
        Scen->RandomNumber.Diagnostic_State_Hash() == expected.Diagnostic_State_Hash(),
        "green-state culling makes one synchronized chance roll per eligible hit");
    target.Strength = 99;
    damage = 1;
    cull.Modifier[type.Armor] = 0;
    target.ObjectClass::Take_Damage(damage, 0, &cull);
    Check(target.Strength == 99 && !damage, "an ineffective hit cannot cull a target");
    cull.Modifier[type.Armor] = 1;
    damage = 1;
    // Inactive recipients leave before armor or culling. Exercise both
    // states with the same target, warhead, health and incoming damage.
    target.IsActive = false;
    Check(target.ObjectClass::Take_Damage(damage, 0, &cull) == RESULT_ALREADY_DESTROYED &&
        target.Strength == 99 && damage == 1, "an inactive target cannot be culled");
    target.IsActive = true;
    damage = 1;
    target.ObjectClass::Take_Damage(damage, 0, &cull);
    Check(!target.Strength && damage == 99 && !target.IsActive,
        "a successful conventional cull deals the remaining health");
    rules.ConditionRed = red;
    rules.ConditionYellow = yellow;
    rules.VeteranArmor = veteranArmor;
}
