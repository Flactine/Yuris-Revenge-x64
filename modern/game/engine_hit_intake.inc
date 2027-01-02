// SPDX-License-Identifier: GPL-3.0-or-later
// Private to techno.cpp. Nested hits get their own policy, shield candidates
// and directional decision. No engine pointers are queued here.
#include "game/ecs/hit_intake.h"

namespace {
struct NativeHitIntake {
    TechnoClass& unit;
    TechnoClass*& source;
    HouseClass* house;
    const WarheadTypeClass* warhead;
    const GameExtensions::Directional::Shot* projectile;
    const GameExtensions::Directional::Shot* credit;
    int distance;
    bool forced,noCrew,shared;
    GameExtensions::Battle::HitDecision policy{};
    GameExtensions::Obs::ShieldHit pending{};
    GameExtensions::Directional::DamageResult bearing{};

    bool Policy(int amount) {
        if (warhead) policy=GameExtensions::Battle::HitPolicy(
            forced ? YR_B_POLICY_AREA : YR_B_POLICY_RECEIVE,unit,source,house,*warhead,amount,distance,-1,projectile);
        if (policy.deny) return false;
        // Snapshot the water layer before feedback, criticals or relative
        // damage can reintroduce a suppressed hit. Scripted removal bypasses it.
        if (forced || !warhead || !GameExtensions::Sea::Unified(unit)) return true;
        const auto sea=GameExtensions::Sea::Impact(warhead);
        const bool blocked=!sea.damage && GameExtensions::Sea::Submerged(unit);
        if (!blocked && (amount || !sea.rise)) return true;
        // A zero-damage pulse can still surface a valid, unprotected recipient.
        const auto* type=unit.Techno_Type_Class();
        if (sea.rise && sea.frames!=0 && unit.Strength>0 && unit.IsActive && !unit.IsInLimbo &&
            !unit.IsSinking && !unit.IsBeingWarpedOut() && !type->IsImmune && warhead->Versus(type->Armor)>0. &&
            AffectsHouse() && !PayloadImmune(amount) && (!unit.IsIronCurtained() ||
                GameExtensions::Battle::Protection(unit,warhead,source,house,amount,true)>0) &&
            !(warhead->Radiation && (type->ImmuneToRadiation || unit.Has_Ability(ABILITY_RAD_IMMUNE))) &&
            !(warhead->PsychicDamage && (type->ImmuneToPsionicWeapons || unit.Has_Ability(ABILITY_PSIONIC_WEAPON_IMMUNE))) &&
            !(warhead->Poison && (type->ImmuneToPoison || unit.Has_Ability(ABILITY_POISON_IMMUNE))) &&
            !(source && type->IsTypeImmune && type==source->Techno_Type_Class() && unit.House==source->House))
            GameExtensions::Sea::Hold(static_cast<UnitClass&>(unit),sea.frames);
        return !blocked && warhead->AllowZeroDamage;
    }
    void Preview(int amount) const {
        GameExtensions::Battle::Wreck::Hit(unit,warhead,amount);
        GameExtensions::Battle::CombatPreview(&unit,source,house,warhead,amount,distance);
    }
    bool PayloadImmune(int amount) const {return GameExtensions::Units::PayloadDamageImmune(unit,amount);}
    void Timing(int amount) const {
        if (warhead && GameExtensions::Battle::Enabled(YR_B_TARGET_TIMING))
            GameExtensions::Battle::TargetTiming(YR_B_AT_RECEIVE,unit,source,house,*warhead,amount,distance,
                {unit.Position.X,unit.Position.Y,unit.Position.Z});
    }
    bool Infiltrate() const {
        if (GameExtensions::Obs::echo || unit.RTTI!=RTTI_BUILDING || !warhead || !unit.IsActive ||
            unit.IsInLimbo || unit.Strength<=0 || unit.CurrentMission==MISSION_CONSTRUCTION ||
            unit.CurrentMission==MISSION_DECONSTRUCTION) return true;
        auto& site=static_cast<BuildingClass&>(unit);
        if (!site.Class || !site.Class->Spyable || !unit.House || !GameExtensions::RulesActive()) return true;
        const auto* api=GameExtensions::WeaponPolicy::Service();
        if (!api || !api->infiltrates || !api->infiltrates(warhead->Name())) return true;
        auto* spy=house ? house : source ? source->House : nullptr;
        if (!spy || spy==unit.House || spy->Is_Ally(unit.House) || unit.IsBeingWarpedOut()) return true;
        // Native infiltration can sell the building or run a nested detonation.
        const YR::Common::Combat::Engine::Identity target(&unit);
        const YR::Common::Combat::Engine::HitSource attacker(source);
        const bool settled=unit.DestructionSettled;
        site.Infiltrate(spy);
        if (!target.Matches(&unit) || !unit.IsActive || unit.IsInLimbo || unit.Strength<=0 ||
            (!settled && unit.DestructionSettled)) return false;
        attacker.Refresh(source,unit);
        return true;
    }
    int receipt=0,beforeDirection=0,protection=0;
    bool rejected=false,shieldContact=false,negative=false;
    bool Receipt(int amount) {
        receipt=amount;
        negative=amount<0;
        if (!warhead || !amount) return true;
        const YR::Common::Combat::Engine::HitSource attacker(source);
        if (!GameExtensions::Battle::ReceiveEffects(unit,source,house,*warhead,amount,distance,projectile)) return false;
        attacker.Refresh(source,unit,&house);
        return true;
    }
    bool AffectsHouse() {
        rejected=warhead && !warhead->Affects_House(source && source->House ? source->House : house,unit.House);
        // The shield still applies its own minimum and combat clocks on a rejected hit.
        return !rejected || (receipt && GameExtensions::Shield::enabled && GameExtensions::Shield::PrepareReceipt(unit));
    }
    bool Relative() const {return warhead && warhead->Uses_Relative_Damage();}
    int Scale(int amount) {
        if (policy.sourceHealth || policy.targetHealth) {
            double multiplier=1.;
            if (source && source->TClass && source->TClass->MaxStrength>0)
                multiplier+=policy.sourceHealth*(double(source->Strength)/source->TClass->MaxStrength);
            if (unit.TClass && unit.TClass->MaxStrength>0)
                multiplier+=policy.targetHealth*(double(unit.Strength)/unit.TClass->MaxStrength);
            policy.factor*=multiplier;
        }
        return policy.Scale(amount);
    }
    int Convert(int amount) const {return shared ? amount : warhead->Relative_Damage(unit,amount);}
    bool Observe(int& amount,int raw) {
        return GameExtensions::Obs::Hit(unit,warhead,amount,raw,source,house,forced,noCrew,pending,projectile);
    }
    bool Attach() const {
        return shared || GameExtensions::Obs::PAE::Hit(unit,warhead,source,house,false);
    }
    void PrepareDamage(int& amount) const {
        if (warhead && !GameExtensions::Battle::OnReceipt(*warhead))
            GameExtensions::Battle::ContactAmmo(unit,source,house,warhead,amount,distance);
        amount=Modify(amount);
    }
    bool Intercept(int& amount,bool relative) {
        // Decide once, before direction, shield absorption and sharing change the amount.
        protection=!forced && unit.IsIronCurtained()
            ? GameExtensions::Battle::Protection(unit,warhead,source,house,amount,true) : 0;
        beforeDirection=amount;
        // A peer resolves the same angle against its own facing without a projectile.
        const int incoming=shared && credit ? credit->incoming : projectile ? projectile->incoming : -1;
        bearing=relative && !shared
            ? GameExtensions::Directional::Apply(projectile,unit,warhead,amount,distance,forced)
            : GameExtensions::Directional::Resolve(projectile,incoming,unit,warhead,amount,distance,forced,receipt,policy);
        amount=bearing.amount;
        if (!relative) negative=amount<0;
        const bool bound=!forced && warhead && GameExtensions::Shield::enabled && amount &&
            (rejected || GameExtensions::Shield::PrepareReceipt(unit));
        shieldContact=bound && (!unit.IsIronCurtained() || protection>0);
        if (bound) {
            if (shieldContact && !rejected) PrepareDamage(amount);
            if (!GameExtensions::Shield::Receive(unit,source,*warhead,amount,distance,house,!shieldContact)) return false;
        }
        // Mix consumes a protected lethal remainder before sharing damage.
        if (!rejected && !forced && amount>0 && warhead && unit.Strength>0 && (!unit.IsIronCurtained() || protection>0) &&
            !unit.IsBeingWarpedOut() && !unit.TClass->IsImmune &&
            (GameExtensions::WarheadPolicy::SuppressKill(warhead) || GameExtensions::PhobosUnkillable(unit)) &&
            Modify_Damage(amount,warhead,unit.TClass->Armor,distance)>=unit.Strength) {
            YR::Common::Combat::Engine::SetHealth(unit,1,YR::Common::Combat::Change::Damage);
            unit.EstimatedHealth=1;
            amount=0;
        }
        return true;
    }
    int Modify(int amount) const {
        if (!GameExtensions::Battle::Enabled(YR_B_DAMAGE)) return amount;
        const auto* type=unit.Techno_Type_Class();
        return GameExtensions::Battle::Damage(YR_B_DAMAGE,source,&unit,house,amount,
            warhead ? warhead->Fetch_ID() : -1,distance,type ? int(type->Armor) : -1);
    }
    double Rebate() const {
        if (!source || source==&unit || !source->House || (house && house!=source->House) ||
            !warhead || unit.Strength<=0 || unit.DestructionSettled || !credit ||
            credit->reflected || !credit->weapon || credit->weapon->WarheadPtr!=warhead ||
            credit->attacker<=0 || credit->attacker!=source->Fetch_ID() ||
            !GameExtensions::Counters::Active(YR_CT_REBATE)) return 0.;
        return GameExtensions::Counters::RebateBeforeHit(*source,unit,credit->weapon->Name());
    }
};
} // namespace
