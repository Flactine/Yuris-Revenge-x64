// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "ares_emp.h"
#include "ares_hijack.h"
#include "game/ares_operator.h"
#include "globals.h"
#include "_rules.h"
#include "rules.h"
#include "aircraft.h"
#include "anim.h"
#include "animtype.h"
#include "building.h"
#include "builtype.h"
#include "capmgr.h"
#include "ccini.h"
#include "cell.h"
#include "house.h"
#include "infatype.h"
#include "slavemgr.h"
#include "spawnmgr.h"
#include "team.h"
#include "tag.h"
#include "revent.h"
#include "vox.h"
#include "temporal.h"
#include "unittype.h"
#include "warhead.h"
#include "weapon.h"
#include <climits>
#include <cstring>

namespace AresEMP {
int ReadThreshold(CCINIClass const& ini, char const* section, int fallback)
{
    char value[48];
    if (!ini.Get_String(section, "EMP.Threshold", "", value, sizeof(value))) return fallback;
    if (!_stricmp(value, "yes")) return 1;
    if (!_stricmp(value, "no")) return 0;
    if (!_stricmp(value, "inair")) return -1;
    return ini.Get_Int(section, "EMP.Threshold", fallback);
}

void ReadSparkles(CCINIClass const& ini, char const* section, AnimTypeClass const*& anim, bool& specified)
{
    char name[128];
    if (!ini.Get_String(section, "EMP.Sparkles", "", name, sizeof(name))) return;
    specified = true;
    anim = !_stricmp(name, "none") || !_stricmp(name, "<none>") ? nullptr : AnimTypeClass::Find_Or_Make(name);
}

// Ares 3.0p1 restored/emp. Cap zero means unlimited stacking for damage
// and full removal for healing. Never shorten a stronger pulse with a weak one.
int Duration(int current, int change, int cap, double modifier)
{
    if (change < 0) {
        int next = current + change;
        if (next <= 0) return 0;
        return cap >= 0 && next > cap ? cap : next;
    }
    if (!change || !(modifier > 0)) return current;
    double scaled = change * modifier;
    int frames = scaled >= INT_MAX ? INT_MAX : static_cast<int>(scaled);
    if (cap < 0) return current > frames ? current : frames;
    int limit = cap ? cap : INT_MAX;
    if (current >= limit) return current;
    return frames >= limit - current ? limit : current + frames;
}

bool Immune(TechnoTypeClass const& type)
{
    if (type.ImmuneToEMP >= 0) return type.ImmuneToEMP != 0;
    switch (type.Fetch_RTTI()) {
    case RTTI_BUILDINGTYPE: {
        auto& b = static_cast<BuildingTypeClass const&>(type);
        return !(b.IsPowered && b.Drain > 0) && !b.IsRadar && b.SuperWeapon == SUPER_NONE &&
            b.SuperWeapon2 == SUPER_NONE && !b.UndeploysInto && !b.PowersUnit && !b.GapGenerator &&
            !b.IsScanner && !b.IsLaserFencePost;
    }
    case RTTI_INFANTRYTYPE:
        return !static_cast<InfantryTypeClass const&>(type).IsCyborg;
    default:
        return type.Organic;
    }
}

bool Destructive(int frames, int threshold, bool airborne)
{
    if (!threshold || !frames || (threshold < 0 && !airborne)) return false;
    auto limit = threshold < 0 ? -static_cast<long long>(threshold) : threshold;
    return limit == 1 || frames > limit;
}

namespace {
bool OwnEMPWeapon(TechnoTypeClass const& type, bool elite)
{
    // An EMP weapon in any of the current rank's weapon slots grants
    // same-house TypeImmune. Read only on an otherwise eligible own hit.
    auto& slots = elite ? type.EliteWeapons : type.Weapons;
    for (auto const& slot : slots) {
        if (slot.Weapon && slot.Weapon->WarheadPtr && slot.Weapon->WarheadPtr->EMPDuration) return true;
    }
    return false;
}

void Sparkles(TechnoClass& target, AnimTypeClass const* anim)
{
    if (!anim || target.EMPAnim) return;
    target.EMPAnim = new AnimClass(anim, target.Center_Coord());
    if (target.EMPAnim) {
        target.EMPAnim->RemainingIterations = UCHAR_MAX;
        target.EMPAnim->Attach_To(&target);
    }
}

void BuildingPower(BuildingClass& building, bool restoring)
{
    if (restoring) {
        // Restore the manual power switch separately from grid availability.
        // IsPowerOnline still checks the grid and other outages.
        if (building.IsOn) building.Power_On();
    } else {
        building.Power_Off();
    }
    if (auto* owner = building.House) {
        owner->RecalcPower = true;
        owner->Production_Status_Changed();
        if (building.Class->ToBuild != RTTI_NONE) {
            owner->Update_Factories(building.Class->ToBuild, building.Class->Naval, 0);
            if (building.Class->ToBuild == RTTI_BUILDINGTYPE) owner->Update_Factories(RTTI_BUILDINGTYPE, false, 5);
        }
        if (building.Class->IsRadar || building.Class->SpySat) owner->RecalcRadar = true;
    }
}

void Stop(TechnoClass& target)
{
    if (!target.Is_Foot() || target.Deactivated || target.Get_Mission() == MISSION_UNLOAD) return;
    auto& foot = static_cast<FootClass&>(target);
    if (foot.Locomotion == nullptr) return;
    bool harvesting = target.Get_Mission() == MISSION_HARVEST;
    target.Deactivate();
    if (target.Deactivated) {
        target.EMPDeactivated = true;
        target.EMPWasHarvesting = harvesting;
    }
}

void Disable(TechnoClass& target, TechnoClass* source)
{
    if (target.Fetch_RTTI() == RTTI_BUILDING) BuildingPower(static_cast<BuildingClass&>(target), false);
    if (target.IsWarpingSomethingOut() && target.TemporalImUsing) target.TemporalImUsing->LetGo();
    if (target.LocomotorTarget) target.ReleaseLocomotor(true);
    if (target.Is_Foot()) {
        auto& foot = static_cast<FootClass&>(target);
        if (foot.Team) foot.Team->Remove(&foot, -1, true);
        Stop(target);
    }
    if (target.CaptureManager) target.CaptureManager->FreeAll();
    if (target.SlaveManager) target.SlaveManager->AllGuard();
    if (target.SpawnManager) {
        auto& nodes = target.SpawnManager->SpawnedNodes;
        target.SpawnManager->ResetTarget();
        // Only deployed aircraft belonging to this launcher crash. Docked
        // aircraft and expendable missiles are not EMP casualties.
        for (int i = nodes.Count() - 1; i >= 0; --i) {
            auto* node = nodes[i];
            if (!node || !node->Unit || node->IsSpawnMissile || node->Status == SPAWN_IDLE ||
                node->Status == SPAWN_RELOADING || node->Status == SPAWN_DEAD) continue;
            int damage = node->Unit->Strength;
            if (damage > 0) node->Unit->Take_Damage(damage, 0, Rule->C4Warhead, source, true);
        }
    }
}

// Only transitions caused by a pulse raise events. Natural expiry is silent.
// A trigger can destroy its subject or replace the tag before the next event.
bool Notify(TechnoClass &target, TechnoClass *source, bool enabled)
{
    if (target.Tag && source)
        target.Tag->Spring(TEventType(enabled ? 63 : 65), &target, CELL_NONE, false, source);
    if (target.IsActive && target.Strength > 0 && target.Tag)
        target.Tag->Spring(TEventType(enabled ? 62 : 64), &target);
    return !target.IsActive || target.Strength <= 0;
}

void Announce(TechnoClass &target)
{
    if (!PlayerPtr || target.House != PlayerPtr) return;
    const auto &type = *target.Techno_Type_Class();
    if (type.ResourceGatherer || (target.Fetch_RTTI() == RTTI_UNIT && static_cast<UnitTypeClass const &>(type).Harvester)) {
        if (RadarEventClass::Create(RADAREVENT_HARVESTER_ATTACKED, target.Destination_Coord().As_Cell()))
            VoxClass::Play("EVA_OreMinerUnderAttack");
    } else if (target.Fetch_RTTI() == RTTI_BUILDING && !type.IsInsignificant && !target.IsStrange()) {
        PlayerPtr->Attacked(static_cast<BuildingClass *>(&target));
    }
}

void Restore(TechnoClass& target)
{
    if (target.EMPAnim) {
        target.EMPAnim->RemainingIterations = 0;
        target.EMPAnim = nullptr;
    }
    if (target.Fetch_RTTI() == RTTI_BUILDING) BuildingPower(static_cast<BuildingClass&>(target), true);
    const bool stopped = target.EMPDeactivated;
    const bool harvest = target.EMPWasHarvesting;
    target.EMPDeactivated = target.EMPWasHarvesting = false;
    if (!stopped || !target.Deactivated || target.DriverKilled || !target.House) return;
    auto* type = target.Techno_Type_Class();
    if (type->Needs_Power_Center() && !target.House->GainedPoweredCenter(type)) {
        if (type->PoweredBy.Any()) target.PowerDeactivated = true;
        return;
    }
    if (target.Fetch_RTTI() == RTTI_UNIT && !AresOperator::Operated(target)) {
        target.OperatorDeactivated = true;
        return;
    }
    target.Reactivate();
    if (harvest) target.QueueMission(MISSION_HARVEST, true);
    else if (!target.House->Is_Human_Player()) target.QueueMission(Rule->EMPAIRecoverMission, false);
}
}

bool Apply(TechnoClass& target, WarheadTypeClass const& wh, TechnoClass* source, HouseClass* house)
{
    auto* attacker = source && source->House ? source->House : house;
    if (!wh.EMPDuration || target.Strength <= 0 || target.IsInLimbo || target.IsBeingWarpedOut() ||
        target.IsIronCurtained() || !wh.Affects_House(attacker, target.House)) return false;
    auto& type = *target.Techno_Type_Class();
    if (!wh.Versus(type.Armor) || Immune(type) || target.Has_Ability(ABILITY_EMP_IMMUNE) ||
        (type.IsTypeImmune && attacker && attacker == target.House && OwnEMPWeapon(type, target.Veterancy.Is_Elite()))) return false;
    if (target.Is_Foot() && target.Fetch_RTTI() == RTTI_UNIT && target.IsTethered) {
        auto* link = target.FUN_0065AD30(0);
        if (link && link->Fetch_RTTI() == RTTI_BUILDING && static_cast<BuildingClass*>(link)->Class->IsWeaponsFactory) return false;
    }

    int current = static_cast<int>(target.EMPLockRemaining);
    int next = Duration(current, wh.EMPDuration, wh.EMPCap, type.EMPModifier);
    if (next == current) return false;
    target.EMPLockRemaining = next;
    if (!next) {
        Restore(target);
        return Notify(target, source, false);
    }
    bool airborne = false;
    if (target.Is_Foot() && !target.Parachute && (type.EMPThreshold < 0 || target.Fetch_RTTI() == RTTI_AIRCRAFT)) {
        auto& foot = static_cast<FootClass&>(target);
        airborne = !foot.IsAttackedByLocomotor && !foot.IsLetGoByLocomotor &&
            (target.Fetch_RTTI() == RTTI_AIRCRAFT ? target.Get_Height_AGL() > 0 : target.In_Air());
    }
    if ((airborne && target.Fetch_RTTI() == RTTI_AIRCRAFT) || Destructive(next, type.EMPThreshold, airborne)) {
        int damage = target.Strength;
        target.Take_Damage(damage, 0, Rule->C4Warhead ? Rule->C4Warhead : &wh, source, true, false, attacker);
        return true;
    }
    if (!current) {
        Disable(target, source);
        if (wh.Malicious) Announce(target);
        if (Notify(target, source, true)) return true;
    }
    if (!current || wh.HasEMPSparkles) {
        Sparkles(target, wh.HasEMPSparkles ? wh.EMPSparkles :
            type.HasEMPSparkles ? type.EMPSparkles : Rule->EMPulseSparkles);
    }
    return false;
}

void Tick(TechnoClass& target)
{
    if (!target.EMPLockRemaining) return;
    if (!--target.EMPLockRemaining) Restore(target);
    else if (!target.Deactivated && target.Is_Foot()) Stop(target);
}

void Transfer(TechnoClass const& from, TechnoClass& to)
{
    if (!from.EMPLockRemaining) return;
    to.EMPLockRemaining = from.EMPLockRemaining;
    Disable(to, nullptr);
    if (from.EMPAnim) Sparkles(to, from.EMPAnim->Type);
}
}
