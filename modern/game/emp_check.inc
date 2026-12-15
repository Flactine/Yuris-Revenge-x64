// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
static void EMPChecks(RulesClass& rules)
{
    using namespace AresEMP;
    Check(Duration(5, 10, -1, 1) == 10 && Duration(20, 10, -1, 1) == 20 &&
        Duration(15, 10, 20, 1) == 20 && Duration(60, 10, 20, 1) == 60 &&
        Duration(25, 10, 0, 1) == 35, "EMP absolute, capped and additive durations");
    Check(Duration(50, -10, -1, 2) == 40 && Duration(50, -10, 20, 2) == 20 &&
        Duration(7, -10, -1, 2) == 0 && Duration(50, -1, 0, 2) == 0 &&
        Duration(INT_MAX - 2, 10, 0, 1) == INT_MAX, "EMP healing ignores modifier and stacking saturates");
    Check(!Destructive(100, -100, true) && Destructive(101, -100, true) &&
        !Destructive(101, -100, false) && Destructive(101, 100, false) &&
        Destructive(1, 1, false) && !Destructive(INT_MAX, INT_MIN, true),
        "EMP threshold is strict, airborne only for negative thresholds, safe for INT_MIN");

    HouseTypeClass side("EMP_COUNTRY");
    HouseClass owner(&side), enemy(&side);
    VehicleOrder type("EMP_UNIT");
    InfantryTypeClass infantry("EMP_INF");
    BuildingTypeClass tower("EMP_TOWER");
    Check(!Immune(type) && Immune(infantry) && Immune(tower), "EMP defaults distinguish vehicles, infantry and ordinary buildings");
    type.Organic = true;
    infantry.IsCyborg = true;
    tower.IsRadar = true;
    Check(Immune(type) && !Immune(infantry) && !Immune(tower), "organic, cyborg and radar EMP defaults");
    WarheadTypeClass wh("EMP_WH");
    CCINIClass ini;
    ini.Put_String(type.Name(), "ImmuneToEMP", "no");
    ini.Put_String(type.Name(), "EMP.Modifier", "50%");
    ini.Put_String(type.Name(), "EMP.Threshold", "no");
    ini.Put_String(type.Name(), "EMP.Sparkles", "none");
    ini.Put_String(type.Name(), "VeteranAbilities", "EMPIMMUNE");
    ini.Put_String(wh.Name(), "EMP.Sparkles", "none");
    ini.Put_Int(wh.Name(), "EMP.Duration", 12);
    ini.Put_Int(wh.Name(), "EMP.Cap", 20);
    ini.Put_String("CombatDamage", "EMPAIRecoverMission", "Guard");
    auto savedMission = rules.EMPAIRecoverMission;
    rules.Combat_Damage(ini);
    Check(type.TechnoTypeClass::Read_INI(ini) && wh.Read_INI(ini) && !Immune(type) &&
        type.EMPModifier == 0.5 && !type.EMPThreshold && type.HasEMPSparkles && !type.EMPSparkles &&
        wh.HasEMPSparkles && !wh.EMPSparkles && rules.EMPAIRecoverMission == MISSION_GUARD, "EMP rules and explicit sparkle suppression");
    rules.EMPAIRecoverMission = savedMission;
    type.MaxStrength = 200;
    Product unit(type, owner, RTTI_UNIT);
    unit.Strength = 150;
    unit.IsActive = unit.IsDown = true;
    unit.IsInLimbo = false;
    unit.Veterancy.Experience = 2;
    Apply(unit, wh, nullptr, &enemy);
    Check(!unit.EMPLockRemaining, "elite inherits veteran EMP immunity");
    unit.Veterancy.Experience = 0;
    wh.AffectsEnemies = false;
    Apply(unit, wh, nullptr, &enemy);
    wh.AffectsEnemies = true;
    wh.Modifier[type.Armor] = 0;
    Apply(unit, wh, nullptr, &enemy);
    Check(!unit.EMPLockRemaining, "EMP respects enemies and zero verses");
    wh.Modifier[type.Armor] = 0.1;
    WeaponTypeClass weapon("EMP_WPN");
    weapon.WarheadPtr = &wh;
    type.Weapons[0].Weapon = &weapon;
    type.IsTypeImmune = true;
    Apply(unit, wh, nullptr, &owner);
    Check(!unit.EMPLockRemaining, "same-house EMP carrier gains TypeImmune");
    type.Weapons[0].Weapon = nullptr;
    type.IsTypeImmune = false;

    const int oldSize = Map.Array.Length();
    if (oldSize < MAP_CELL_TOTAL) Map.Array.Resize(MAP_CELL_TOTAL);
    for (int i = oldSize; i < MAP_CELL_TOTAL; ++i) Map.Array[i] = nullptr;
    auto* oldA = Map.Array[0];
    auto* oldB = Map.Array[1];
    CellClass a, b;
    a.CellID = Cell(0, 0);
    b.CellID = Cell(1, 0);
    Map.Array[0] = &a;
    Map.Array[1] = &b;
    a.OccupierPtr = b.OccupierPtr = &unit;
    unit.Position = Coord(a.CellID);
    wh.SpreadFactor = 2;
    Explosion_Damage(Coord(a.CellID), 0, nullptr, &wh, false, &enemy);
    Check(unit.EMPLockRemaining == 6 && unit.Strength == 150, "zero-damage EMP affects a multi-cell target once without scaling by verses");
    a.OccupierPtr = b.OccupierPtr = nullptr;
    Map.Array[0] = oldA;
    Map.Array[1] = oldB;
    if (oldSize < MAP_CELL_TOTAL) Map.Array.Resize(oldSize);
    Tick(unit);
    wh.EMPDuration = -4;
    wh.EMPCap = -1;
    Apply(unit, wh, nullptr, &enemy);
    Check(unit.EMPLockRemaining == 1, "EMP countdown and healing share one counter");
    Tick(unit);
    Check(!unit.EMPLockRemaining && !unit.EMPAnim, "expiry removes EMP state");
    unit.IsInLimbo = true;
    unit.IsDown = false;

    BuildingClass building(&tower, &owner);
    building.Strength = 100;
    building.IsInLimbo = false;
    building.IsOn = true;
    tower.Power = tower.MaxStrength = 100;
    wh.EMPDuration = 1;
    Apply(building, wh, nullptr, &enemy);
    Check(building.EMPLockRemaining && !building.IsPoweredOn && !building.Power_Output(),
        "EMP cuts radar building power output");
    Tick(building);
    Check(building.IsPoweredOn && building.Power_Output() == 100, "EMP expiry restores powered building");
    tower.ToBuild = RTTI_UNITTYPE;
    building.CurrentMission = MISSION_GUARD;
    owner.Credits = 1000;
    owner.IsHuman = false;
    FactoryClass order;
    building.Factory = &order;
    Check(order.Set(type, owner, false) && order.Start(false), "start building-local AI production");
    auto* product = order.Get_Object();
    const auto credits = owner.Credits;
    const auto oldFrame = Frame;
    Apply(building, wh, nullptr, &enemy);
    Frame += 300;
    order.AI();
    Check(order.Is_Suspended() && order.Completion() == 0 && owner.Credits == credits &&
        order.Get_Object() == product, "EMP freezes local AI progress and spending");
    Tick(building);
    Check(order.Is_Building() && order.Get_Object() == product, "EMP expiry resumes original AI order");
    Apply(building, wh, nullptr, &enemy);
    building.IsOn = false;
    Tick(building);
    Check(order.Is_Suspended(), "manual power outage outlasts EMP");
    building.IsOn = true;
    building.Power_On();
    Check(order.Is_Building(), "restoring power resumes local AI production");
    order.Suspend(true);
    Apply(building, wh, nullptr, &enemy);
    Tick(building);
    Check(order.Is_Suspended(), "EMP recovery preserves manual hold");
    building.Factory = nullptr;
    order.Abandon();
    Frame = oldFrame;
    building.IsInLimbo = true;
}
