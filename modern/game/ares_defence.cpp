// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_defence.h"
#include "game/engine_combat.h"
#include "game/ecs/projectile_impact.h"
#include "globals.h"
#include "_rules.h"
#include "rules.h"
#include "anim.h"
#include "animtype.h"
#include "building.h"
#include "builtype.h"
#include "blight.h"
#include "bullet.h"
#include "bullettype.h"
#include "ccini.h"
#include "cell.h"
#include "crc.h"
#include "house.h"
#include "houstype.h"
#include "infantry.h"
#include "infatype.h"
#include "scenario.h"
#include "side.h"
#include "_map.h"
#include "inline.h"
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace AresDefence {
void UnitSettings::Read(CCINIClass const &ini, char const *s)
{
    if (ini.Is_Present(s, "Unsellable")) Unsellable = ini.Get_Bool(s, "Unsellable", Unsellable > 0);
    AssaulterLevel = ini.Get_Int(s, "Assaulter.Level", AssaulterLevel);
    HasSpotlight = ini.Get_Bool(s, "HasSpotlight", HasSpotlight);
    StartHeight = ini.Get_Int(s, "Spotlight.StartHeight", StartHeight);
    if (StartHeight < 0) StartHeight = 0;
    Distance = ini.Get_Int(s, "Spotlight.Distance", Distance);
    char part[32];
    if (ini.Get_String(s, "Spotlight.AttachedTo", "", part, sizeof(part)))
        Turret = !_stricmp(part, "turret");
    const char *keys[] = {"Spotlight.DisableColor", "Spotlight.DisableRed",
                          "Spotlight.DisableGreen", "Spotlight.DisableBlue"};
    for (unsigned i = 0; i < 4; ++i) {
        unsigned bit = 1u << i;
        if (ini.Get_Bool(s, keys[i], (Disable & bit) != 0)) Disable |= bit;
        else Disable &= ~bit;
    }
}

void UnitSettings::CRC(CRCEngine &crc) const
{
    crc(Unsellable); crc(AssaulterLevel); crc(StartHeight); crc(Distance);
    crc(static_cast<int>(Disable)); crc(HasSpotlight); crc(Turret);
}

void Rubble::Read(CCINIClass const &ini, char const *s, char const *prefix)
{
    char name[128], key[64];
    if (ini.Is_Present(s, prefix)) {
        ini.Get_String(s, prefix, "", name, sizeof(name));
        Type = BuildingTypeClass::From_Name(name);
    }
    std::snprintf(key, sizeof(key), "%s.Remove", prefix);
    Remove = ini.Get_Bool(s, key, Remove);
    std::snprintf(key, sizeof(key), "%s.Strength", prefix);
    Strength = ini.Get_Int(s, key, Strength);
    std::snprintf(key, sizeof(key), "%s.Anim", prefix);
    if (ini.Is_Present(s, key)) {
        ini.Get_String(s, key, "", name, sizeof(name));
        Anim = AnimTypeClass::From_Name(name);
    }
    std::snprintf(key, sizeof(key), "%s.Owner", prefix);
    if (ini.Get_String(s, key, "", name, sizeof(name))) {
        Owner = !_stricmp(name, "civilian") ? 1 : !_stricmp(name, "special") ? 2 :
                !_stricmp(name, "neutral") ? 3 : 0;
    }
}

int Rubble::Health(int maximum) const
{
    if (Strength > 0 && Strength <= maximum) return Strength;
    if (Strength < 0 && Strength >= -99) {
        int health = static_cast<int>(-Strength * static_cast<long long>(maximum) / 100);
        return health > 0 ? health : 1;
    }
    return maximum;
}

void Rubble::CRC(CRCEngine &crc) const
{
    crc(Type); crc(Anim); crc(Owner); crc(Strength); crc(Remove);
}

void Structure::Read(CCINIClass const &ini, char const *s)
{
    if (ini.Is_Present(s, "CanBeOccupiedBy")) {
        Occupiers.Words.Clear();
        Occupiers.Read(ini, s, "CanBeOccupiedBy", true);
    }
    if (ini.Is_Present(s, "UnitSell")) UnitSell = ini.Get_Bool(s, "UnitSell", UnitSell > 0);
    if (ini.Is_Present(s, "EngineerRepairable"))
        EngineerRepairable = ini.Get_Bool(s, "EngineerRepairable", EngineerRepairable > 0);
    if (ini.Is_Present(s, "GateDownSound")) GateDown = ini.Get_VocType(s, "GateDownSound", VOC_NONE);
    if (ini.Is_Present(s, "GateUpSound")) GateUp = ini.Get_VocType(s, "GateUpSound", VOC_NONE);
    SolidHeight = ini.Get_Int(s, "SolidHeight", SolidHeight);
    SolidLevel = ini.Get_Int(s, "SolidLevel", SolidLevel);
    Passable = ini.Get_Bool(s, "IsPassable", Passable);
    Raidable = ini.Get_Bool(s, "Bunker.Raidable", Raidable);
    PassThrough = ini.Get_Float(s, "UC.PassThrough", PassThrough);
    FatalRate = ini.Get_Float(s, "UC.FatalRate", FatalRate);
    Multiplier = ini.Get_Float(s, "UC.DamageMultiplier", Multiplier);
    if (ini.Is_Present(s, "IsTrench")) ini.Get_String(s, "IsTrench", "", Trench, sizeof(Trench));
    Destroyed.Read(ini, s, "Rubble.Destroyed");
    Intact.Read(ini, s, "Rubble.Intact");
}

void Structure::CRC(CRCEngine &crc) const
{
    Occupiers.CRC(crc);
    crc(UnitSell); crc(EngineerRepairable); crc(GateDown); crc(GateUp);
    crc(SolidHeight); crc(SolidLevel); crc(Passable); crc(Raidable);
    crc(PassThrough); crc(FatalRate); crc(Multiplier);
    for (auto p = Trench; *p; ++p) crc(static_cast<int>(*p));
    Destroyed.CRC(crc); Intact.CRC(crc);
}

bool CanSell(TechnoClass const &unit, BuildingTypeClass const &pad)
{
    int blocked = unit.Techno_Type_Class()->Defence.Unsellable;
    return !unit.BunkerLinkedItem && !(blocked < 0 ? Rule->UnitsUnsellable : blocked != 0) &&
        (pad.Fort.UnitSell < 0 ? pad.IsCanUnitRepair : pad.Fort.UnitSell != 0);
}

bool Repairable(BuildingTypeClass const &type)
{
    return type.Fort.EngineerRepairable < 0 ? type.IsRepairable : type.Fort.EngineerRepairable != 0;
}

void SyncLight(TechnoClass &unit)
{
    if (unit.Fetch_RTTI() == RTTI_BUILDING) return;
    if (!unit.IsInLimbo && unit.Techno_Type_Class()->Defence.HasSpotlight) {
        if (!unit.MobileLight) unit.MobileLight = new BuildingLightClass(&unit);
    } else if (unit.MobileLight) {
        unit.MobileLight->Delete_Me();
        unit.MobileLight = nullptr;
    }
}

bool Obstacle(CellClass const *source, CellClass const *target, CellClass const *cell, int z,
              BulletTypeClass const *type, HouseClass const *owner)
{
    if (!type->SubjectToBuildings || cell == source || cell == target) return false;
    auto b = cell->Cell_Building();
    if (!b || !b->Class->Fort.SolidHeight || b == source->Cell_Building() || b == target->Cell_Building()
        || (b->Class->IsGate && b->Is_Gate_Open())
        || (Rule->AlliedSolidTransparency && owner && owner->Is_Ally(b))) return false;
    int height = b->Class->Fort.SolidHeight;
    if (height < 0) height = b->Class->ZHeight;
    return z < b->PositionCoord.Z + static_cast<long long>(height) * CELL_LEPTON;
}

void SyncRaid(BuildingClass &b)
{
    if (!b.Class->Fort.Raidable || b.IsInLimbo || !b.IsActive || b.Strength <= 0) return;
    if (b.Occupants.Count()) {
        auto claimant = b.Occupants[0]->House;
        if (claimant && claimant != b.House && b.BeforeRaid < 0) {
            int previous = b.House->HeapID;
            b.Captured(claimant, false);
            if (b.House == claimant) b.BeforeRaid = previous;
        }
    } else if (b.BeforeRaid >= 0) {
        int id = b.BeforeRaid;
        b.BeforeRaid = -1;
        if (id < Houses.Count() && b.House != Houses[id]) b.Captured(Houses[id], false);
    }
}

bool Transfer(BuildingClass &from, BuildingClass &to, bool execute)
{
    if (&from == &to || !from.IsActive || !to.IsActive || from.IsInLimbo || to.IsInLimbo ||
        !from.Strength || !to.Strength || !from.Occupants.Count() ||
        !from.Class->Fort.Trench[0] || _stricmp(from.Class->Fort.Trench, to.Class->Fort.Trench) ||
        from.Class->Width() != 1 || from.Class->Height() != 1 || to.Class->Width() != 1 ||
        to.Class->Height() != 1 || from.PositionCoord.Distance_To(to.PositionCoord) > CELL_LEPTON) return false;
    const int count = from.Occupants.Count();
    int kept = 0;
    for (int i = 0; i < count; ++i) {
        auto unit = from.Occupants[i];
        if (to.Occupants.Count() < to.Class->MaxNumberOccupants && unit->Class->Occupier &&
            unit->House == from.House && to.CanBeOccupiedBy(unit)) {
            if (!execute) return true;
            if (to.Occupants.Add(unit)) continue;
        }
        // Compact once, preserving firing order even for mixed garrisons.
        if (kept != i) from.Occupants.Replace(kept, unit);
        ++kept;
    }
    if (kept != count) {
        from.Occupants.Set_Active(kept);
        from.FiringOccupantIndex = 0;
        SyncRaid(to);
        SyncRaid(from);
        from.UpdateThreatInCell(from.Get_Cell_Ptr());
        to.UpdateThreatInCell(to.Get_Cell_Ptr());
        from.Mark(MARK_CHANGE);
        to.Mark(MARK_CHANGE);
    }
    return kept != count;
}

static bool Chance(float chance)
{
    return chance >= 1 || (chance > 0 && Scen->RandomNumber(0, 999999) < chance * 1000000);
}

bool HitOccupant(BulletClass &bullet, BuildingClass &target, int damage, TechnoClass *source, HouseClass *house)
{
    auto const &fort = target.Class->Fort;
    int count = target.Occupants.Count();
    if (!count || fort.PassThrough <= 0 || (bullet.Class->SubjectToTrenches && !Chance(fort.PassThrough))) return false;
    auto victim = target.Occupants[Scen->RandomNumber(0, count - 1)];
    bool fatal = Chance(fort.FatalRate);
    int amount = YR::ECS::ProjectileImpact::OccupantDamage(damage,fort.Multiplier,fatal,victim->Strength);
    const YR::Common::Combat::Engine::Identity building(&target);
    const bool active = target.IsActive, placed = !target.IsInLimbo;
    if (victim->Take_Damage(amount, 0, bullet.Warhead, source, fatal, true, house) == RESULT_DESTROYED) {
        // The hit may also have retired or replaced the enclosing building.
        if (!building.Matches(&target) || (active && !target.IsActive) || (placed && target.IsInLimbo)) return true;
        target.Occupants.Delete(victim);
        target.FiringOccupantIndex = 0;
        SyncRaid(target);
        target.UpdateThreatInCell(target.Get_Cell_Ptr());
        target.Mark(MARK_CHANGE);
    }
    return true;
}

// A captured tech structure can reset to a damaged neutral copy of
// itself. The replacement has positive health and a new lifetime, so
// this is a terminal edge for validation, not an immediate second death.
static bool NeutralReset(const BuildingTypeClass &type)
{
    const auto &rule = type.Fort.Destroyed;
    return !rule.Remove && rule.Type == type.HeapID && (rule.Owner == 1 || rule.Owner == 3) &&
        rule.Strength != 0 && type.MaxStrength > 0 && rule.Health(type.MaxStrength) < type.MaxStrength &&
        type.IsCaptureable && !type.CanBeOccupied && type.MaxPassengers <= 0 && !type.Fort.Intact.Enabled();
}

// Called after all type sections and art foundations have been read.
// Walk only configured destruction links. A longer chain must be cyclic.
bool ValidRubble(BuildingTypeClass const &type)
{
    auto &rebuild = type.Fort.Intact;
    if (!rebuild.Remove && rebuild.Type >= 0 && (rebuild.Type >= BuildingTypes.Count() ||
        BuildingTypes[rebuild.Type] == &type || !type.Same_Foundation(*BuildingTypes[rebuild.Type]))) return false;
    auto current = &type;
    for (int left = BuildingTypes.Count(); ; --left) {
        auto &rule = current->Fort.Destroyed;
        if (rule.Remove || rule.Type < 0) return true;
        if (!left || rule.Type >= BuildingTypes.Count()) return false;
        current = BuildingTypes[rule.Type];
        if (!type.Same_Foundation(*current) || current->CanBeOccupied || current->MaxPassengers > 0) return false;
        if (current->IsCaptureable)
            return (rule.Owner == 1 || rule.Owner == 3) && NeutralReset(*current);
    }
}

static HouseClass *RubbleOwner(HouseClass *fallback, int owner)
{
    if (!owner) return fallback;
    auto side = SideClass::From_Name("Civilian");
    auto country = HouseTypeClass::From_Name(owner == 2 ? "Special" : "Neutral");
    for (int i = 0; i < Houses.Count(); ++i) {
        auto h = Houses[i];
        if (owner == 1 ? h->Class->Side == side : h->Class->HeapID == country) return h;
    }
    return fallback;
}

bool Replace(BuildingClass &b, bool repair)
{
    auto const &rule = repair ? b.Class->Fort.Intact : b.Class->Fort.Destroyed;
    if (!rule.Enabled()) return false;
    auto pos = b.PositionCoord;
    auto center = b.Center_Coord();
    BuildingClass *next = nullptr;
    if (!rule.Remove) {
        if (rule.Type >= BuildingTypes.Count()) return false;
        auto type = BuildingTypes[rule.Type];
        if (!type->Same_Foundation(*b.Class) || (type == b.Class && (repair || !NeutralReset(*type)))) return false;
        next = new BuildingClass(type, RubbleOwner(b.House, rule.Owner));
        if (!next) return false;
        next->Strength = next->EstimatedHealth = rule.Health(type->MaxStrength);
    }
    if (!b.IsInLimbo && !b.Limbo()) {
        if (next) next->Delete_Me();
        return false;
    }
    if (next) {
        ++ScenarioInit;
        bool placed = next->Unlimbo(pos, DIR_N);
        if (!placed && repair) b.Unlimbo(pos, DIR_N);
        --ScenarioInit;
        if (!placed) {
            next->Delete_Me();
            return false;
        }
    }
    if (rule.Anim >= 0 && rule.Anim < AnimTypes.Count()) new AnimClass(AnimTypes[rule.Anim], center);
    b.Delete_Me();
    return true;
}
}
