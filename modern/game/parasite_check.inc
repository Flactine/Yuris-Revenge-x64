// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors

static void ParasiteChecks(RulesClass &rules)
{
    HouseTypeClass country("SP_COUNTRY");
    HouseClass owner(&country), enemy(&country);
    VehicleOrder type("SP_CAR");
    AnimTypeClass away("SP_AWAY"), death("SP_DEATH");
    WarheadTypeClass wh("SP_WH");
    WeaponTypeClass normal("SP_NORMAL"), elite("SP_ELITE");
    CCINIClass ini;
    const double savedDelay = rules.BerserkROFMultiplier;
    ini.Put_String("CombatDamage", "BerserkROFMultiplier", "75%");
    ini.Put_String(type.Name(), "VeteranAbilities", "PSIONICSIMMUNE,POISONIMMUNE,RADIMMUNE,UNWARPABLE,PSIONICWEAPONIMMUNE");
    ini.Put_String(type.Name(), "ImmuneToBerserk", "no");
    ini.Put_String(type.Name(), "Berserk.ROFMultiplier", "25%");
    ini.Put_String(wh.Name(), "Temporal.WarpAway", away.Name());
    ini.Put_String(wh.Name(), "Temporal.HealthFactor", "50%");
    ini.Put_String(wh.Name(), "InfDeathAnim", death.Name());
    ini.Put_String(wh.Name(), "Damage.Deployed", "150%");
    ini.Put_String(wh.Name(), "MindControl", "yes");
    ini.Put_String(wh.Name(), "MindControl.Permanent", "yes");
    ini.Put_String(wh.Name(), "Parasite", "yes");
    Check(wh.Warp_Time(10, 100) == 1000 && wh.Deployed_Damage(10) == 10, "unchanged default warp and deployed damage");
    rules.Combat_Damage(ini);
    Check(type.TechnoTypeClass::Read_INI(ini) && wh.Read_INI(ini) && wh.InfDeathAnim == &death &&
        wh.TemporalWarpAway == &away && wh.Warp_Time(50, 100) == 750 && wh.Warp_Time(INT_MAX, INT_MAX) == INT_MAX &&
        wh.Deployed_Damage(20) == 30 && wh.PermanentControl, "custom death, deployed damage, warp time and animation");
    {
        const int savedScheme = owner.Scheme;
        owner.Scheme = ColorSchemes.Count();
        ColorScheme scheme;
        // Identity only. No surface or drawing device is needed in this test.
        scheme.Converter = reinterpret_cast<LightConvertClass *>(&scheme);
        AnimClass effect;
        effect.Type = &death;
        death.IsFlamingGuy = true;
        effect.Set_Infantry_Owner(&owner, &enemy, &owner, true);
        Check(effect.Owner == &owner && !effect.LightConvert,
            "cosmetic InfDeathAnim keeps invoker ownership and animation palette");
        InfantryOrder spawned("SP_SPAWN");
        death.Next = &away;
        away.MakeInfantry = rules.AnimToInfantry.Count();
        rules.AnimToInfantry.Add(&spawned);
        effect.Set_Infantry_Owner(&owner, &enemy, &owner, true);
        Check(effect.Owner == &owner && effect.LightConvert == scheme.Converter,
            "mutation chain keeps the house converter");
        effect.LightConvert = nullptr;
        scheme.Converter = nullptr;
        owner.Scheme = savedScheme;
        death.Next = nullptr;
        away.MakeInfantry = -1;
        rules.AnimToInfantry.Delete(&spawned);
    }
    struct Host final : UnitClass {
        Host(UnitTypeClass &type, HouseClass &owner)
        {
            Class = &type;
            House = &owner;
            Strength = 100;
            IsActive = true;
            IsInLimbo = false;
            CurrentMission = MISSION_GUARD;
        }
        ~Host() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
        bool Captured(HouseClass *owner, bool) override { House = owner; return true; }
        void QueueMission(MissionType mission, bool) override { CurrentMission = mission; }
        void Assign_Destination(AbstractClass *target, bool) override { NavCom = target; }
        void Assign_Target(AbstractClass *target) override { TarCom = target; }
        bool Limbo() override { return IsInLimbo = true; }
        bool Enter_Idle_Mode(bool, bool) override { return true; }
    };
    Host host(type, owner), victim(type, enemy);
    victim.ParasiteEatingMe = &host;
    host.IsInLimbo = true;
    victim.Set_Coord(Coord(1024, 1280, 0));
    Check(host.PositionCoord == victim.PositionCoord, "limbo parasite follows its moving victim");
    host.IsInLimbo = false;
    victim.Set_Coord(Coord(1536, 1280, 0));
    Check(host.PositionCoord == Coord(1024, 1280, 0), "emerged parasite keeps its own position until detached");
    victim.ParasiteEatingMe = nullptr;
    normal.WarheadPtr = elite.WarheadPtr = &wh;
    type.Weapons[1].Weapon = &normal;
    type.EliteWeapons[1].Weapon = &elite;
    ParasiteClass parasite(&host);
    TemporalClass temporal(&host);
    parasite.WeaponSlot = temporal.WeaponSlot = 1;
    Check(parasite.Active_Weapon() == &normal && !temporal.Active_Weapon(), "secondary parasite slot ignores empty primary");
    host.Veterancy.Experience = 2;
    Check(parasite.Active_Weapon() == &elite, "parasite follows elite weapon changes");
    parasite.WeaponSlot = TechnoTypeClass::MAX_WEAPONS;
    Check(!parasite.Active_Weapon(), "invalid parasite slot is rejected");
    wh.Temporal = true;
    elite.Attack = 32;
    Check(temporal.GetWarpPerStep() == 32, "temporal damage follows active secondary slot");
    victim.Veterancy.Experience = 2;
    Check(!temporal.CanWarpTarget(&victim) && !wh.Can_Take_Control(victim, &owner) &&
        victim.Has_Ability(ABILITY_RAD_IMMUNE) && victim.Has_Ability(ABILITY_POISON_IMMUNE) &&
        victim.Has_Ability(ABILITY_PSIONIC_WEAPON_IMMUNE), "elite inherits all five veteran immunities");
    Check(!victim.Immune_To_Berserk() && victim.Berserk_Delay(20) == 5, "explicit berserk susceptibility and delay");
    type.ImmuneToBerserk = -1;
    type.BerserkROFMultiplier = -1;
    Check(victim.Immune_To_Berserk() && victim.Berserk_Delay(20) == 15, "berserk falls back to psionics immunity and global delay");
    rules.BerserkROFMultiplier = savedDelay;
    victim.Veterancy.Experience = 0;
    auto *ring = rules.PermaControlledAnimationType;
    rules.PermaControlledAnimationType = nullptr;
    Check(wh.Take_Control(victim, &owner) && victim.House == &owner && !victim.MindControlledBy &&
        victim.MindControlledByAUnit && !wh.Take_Control(victim, &owner) && wh.Take_Control(victim, &enemy),
        "permanent control requires no controller slot and an opponent can recapture");
    rules.PermaControlledAnimationType = ring;
    victim.MindControlledByAUnit = false;

    type.MaxStrength = 100;
    type.Size = type.SizeLimit = type.MaxPassengers = 1;
    type.Gunner = true;
    elite.Abductor = elite.AbductorTemporal = true;
    elite.AbductorBelow = 1;
    wh.AffectsAllies = wh.AffectsEnemies = true;
    TemporalClass lender(&victim);
    host.TemporalImUsing = &temporal;
    victim.TemporalImUsing = &lender;
    temporal.Target = &victim;
    victim.TemporalTargetingMe = &temporal;
    victim.BeingWarpedOut = true;
    Check(AresTriggers::Abduct(victim, host, elite, true) && !temporal.Target &&
        !victim.TemporalTargetingMe && !victim.BeingWarpedOut && victim.Transporter == &host &&
        host.TemporalImUsing == &lender && victim.TemporalImUsing == &temporal,
        "temporal abduction detaches the victim before the gunner hands over its controller");
    Check(host.RemoveFirstPassenger() == &victim && host.TemporalImUsing == &temporal &&
        victim.TemporalImUsing == &lender && lender.Owner == &victim && temporal.Owner == &host,
        "releasing the abducted gunner restores both distinct controllers");
    host.AddPassenger(&victim);
    host.Detach(&victim, true);
    Check(!host.Cargo.How_Many() && host.TemporalImUsing == &temporal &&
        victim.TemporalImUsing == &lender && lender.Owner == &victim,
        "direct gunner expiry returns the vehicle device before passenger destruction");
    host.TemporalImUsing = nullptr;
    host.AddPassenger(&victim);
    host.Detach(&victim, true);
    Check(!host.Cargo.How_Many() && !host.TemporalImUsing && victim.TemporalImUsing == &lender &&
        lender.Owner == &victim, "a vehicle with no native device returns the loan on direct gunner expiry");
    host.TemporalImUsing = victim.TemporalImUsing = victim.TemporalTargetingMe = nullptr;
    victim.Transporter = nullptr;
    temporal.Target = nullptr;
    {
        TemporalClass helper(&host), primary(&host);
        primary.Target = helper.Target = &victim;
        primary.PrevTemporal = &helper;
        helper.NextTemporal = &primary;
        primary.WarpRemaining = 43;
        victim.TemporalTargetingMe = &primary;
        victim.BeingWarpedOut = true;
        primary.FUN_0071AB60(&victim);
        Check(!primary.Target && !helper.NextTemporal && victim.TemporalTargetingMe == &helper &&
            helper.WarpRemaining == 43, "D19 losing one temporal link transfers progress to the remaining link");
        helper.FUN_0071AB60(&victim);
        Check(!helper.Target && !victim.TemporalTargetingMe && !victim.BeingWarpedOut,
            "D19 last target expiry clears both sides before the controller can be deleted");
        victim.TemporalTargetingMe = &primary;
        primary.Target = &victim;
        helper.Target = &victim;
        helper.FUN_0071AB60(&victim);
        Check(victim.TemporalTargetingMe == &primary, "D19 stale notification leaves a replacement link intact");
        primary.FUN_0071AB60(&victim);
        primary.Detach();
        Check(!primary.Target && !victim.TemporalTargetingMe, "D152 duplicate release after expiry is harmless");
        primary.Target = &victim;
        victim.TemporalTargetingMe = &primary;
        victim.BeingWarpedOut = true;
        primary.Detach();
        Check(!primary.Target && !victim.BeingWarpedOut && !victim.TemporalTargetingMe,
            "D152 normal release restores a live target");
    }
}
