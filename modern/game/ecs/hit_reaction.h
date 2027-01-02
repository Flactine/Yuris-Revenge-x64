// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno.h"
#include "techtype.h"
#include "house.h"
#include "capmgr.h"
#include "infantry.h"
#include "infatype.h"
#include "unit.h"
#include "unittype.h"
#include "builtype.h"
#include "team.h"
#include "teamtype.h"
#include "weapon.h"
#include "warhead.h"
#include "game/extensions/shields.h"

namespace YR::ECS {
// Keep the chosen slot, never the borrowed weapon pointer. The type and its
// extension-provided slots can change on the next operation.
struct ReturnFire {
    template<class Permitted>
    static int Select(TechnoClass& unit,ObjectClass* attacker,bool smartDefense,Permitted permitted) {
        if (!attacker || !attacker->Is_Techno() || !unit.House ||
            !unit.Techno_Type_Class()->CanRetaliate || !permitted()) return -1;
        if (unit.SlaveOwner || unit.SlaveManager || (unit.DrainTarget && !unit.House->IsHuman) ||
            (unit.CaptureManager && unit.CaptureManager->CannotControlAnyMore()) || unit.SpawnManager)
            return -1;
        const bool human=unit.House->Is_Human_Player();
        if ((human && unit.TarCom) || unsigned(unit.CurrentMission)>=MISSION_COUNT ||
            !unit.Current_Mission_Control().IsRetaliate ||
            unit.House->Is_Ally(attacker) || attacker->IsDisguisedAs(unit.House) ||
            unit.Combat_Damage()<=0 || !unit.Is_Weapon_Equipped()) return -1;

        const int slot=unit.What_Weapon_Should_I_Use(attacker);
        if (unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS) return -1;
        const auto kind=unit.Fetch_RTTI();
        const bool blocked=kind==RTTI_UNIT && static_cast<const UnitClass&>(unit).Movement_Blocked(true);
        const auto error=blocked ? unit.Can_Fire(attacker,slot,true) :
            FireErrorType(unit.GetFireErrorWithoutRange(attacker,slot));
        if (error==FIRE_ILLEGAL || error==FIRE_CANT) return -1;
        if (kind==RTTI_INFANTRY && static_cast<const InfantryClass&>(unit).Movement_Blocked(false) &&
            !unit.In_Range(attacker,slot)) return -1;

        if (human) {
            if (attacker->RTTI==RTTI_BUILDING &&
                ((kind==RTTI_INFANTRY && static_cast<const InfantryTypeClass*>(unit.Techno_Type_Class())->IsBomber) ||
                 unit.Has_Ability(ABILITY_C4))) return -1;
            if (kind==RTTI_UNIT) {
                const auto* deploy=static_cast<const UnitClass&>(unit).Class->DeploysInto;
                if (deploy && deploy->IsArtillary) return -1;
            }
            if (!smartDefense && kind!=RTTI_BUILDING && unit.CurrentMission!=MISSION_GUARD_AREA &&
                unit.CurrentMission!=MISSION_GUARD && unit.CurrentMission!=MISSION_PATROL) return -1;
        }
        if (unit.Is_Foot()) {
            const auto* team=static_cast<FootClass&>(unit).Team;
            if (team && team->Class && team->Class->IsSuicide) return -1;
        }
        // TarCom can be a cell, a terrain object or an incoming projectile.
        // Only combat objects have the state required by Target_Threat.
        if (!human && unit.TarCom && unit.TarCom->Is_Techno() &&
            unit.Target_Threat(static_cast<TechnoClass*>(unit.TarCom))>=
                unit.Target_Threat(static_cast<TechnoClass*>(attacker))) return -1;
        if (unit.Is_Foot() && attacker==static_cast<FootClass&>(unit).ParasiteEatingMe) return -1;

        const auto* data=unit.Get_Class_Weapon_Data(slot);
        if (!data || !data->Weapon) return -1;
        const auto* warhead=data->Weapon->WarheadPtr;
        const auto* type=attacker->Techno_Type_Class();
        return !warhead || (type && warhead->Can_Retaliate(
            ArmorType(GameExtensions::Shield::Armor(*static_cast<TechnoClass*>(attacker),warhead)))) ? slot : -1;
    }
};

struct HitReaction {
    // The fallback scatter and scatter after a valid counterattack are
    // intentionally different in YR. Never reinterpret a veto as permission.
    template<class Runtime>
    static void Respond(Runtime& unit) {
        const int weapon=unit.Weapon();
        if (weapon>=0) {
            if (unit.InRange(weapon) || !unit.Human() || unit.Nearby()) unit.Attack();
            // The order may have changed the current target or movement.
            if (unit.IdleFoot() && unit.CanScatter()) unit.Scatter();
        } else if (unit.IdleFoot() && unit.MobileForScatter() &&
            (!unit.Human() || unit.CanScatter())) unit.Scatter();
    }

    template<class Runtime>
    static void Apply(Runtime& unit,ResultType result,bool healing) {
        if (result==RESULT_DESTROYED || result==RESULT_ALREADY_DESTROYED) return;
        if (result==RESULT_HALF) unit.Feedback();
        else if (result!=RESULT_NONE && result!=RESULT_MAJOR) {
            unit.DamageSound();
            unit.AlertBase();
        }
        unit.RememberHostile();
        unit.Shimmer();
        if (unit.AboveYellow()) unit.ClearSmoke();
        else if (result==RESULT_HALF || result==RESULT_MAJOR) unit.StartSmoke();
        if (!healing && !unit.DriverLost()) Respond(unit);
    }
};
}
