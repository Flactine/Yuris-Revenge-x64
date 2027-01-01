// SPDX-License-Identifier: GPL-3.0-or-later
// Private to techno.cpp. Only the current victim, source and hit are borrowed.
#include "game/ecs/hit_outcome.h"

namespace {
struct NativeHitOutcome {
    using Outcome=YR::ECS::HitOutcome;
    using Resume=Outcome::Resume;
    using Identity=YR::Common::Combat::Engine::Identity;
    TechnoClass& unit;
    TechnoClass*& source;
    HouseClass* house;
    const WarheadTypeClass* warhead;
    const GameExtensions::Directional::Shot* projectile;
    const GameExtensions::Directional::Shot* credit;
    const GameExtensions::Directional::DamageResult& bearing;
    const YR::Common::Combat::Engine::HitSource& hitSource;
    int beforeDirection;
    int distance;
    bool forced;
    double rebate;

    int Health() const { return unit.Strength; }
    int Warhead() const { return warhead ? warhead->Fetch_ID() : -1; }
    void Report(int loss) const {
        hitSource.Refresh(source,unit);
        if (GameExtensions::Battle::Enabled(YR_B_DAMAGED))
            GameExtensions::Battle::Damage(YR_B_DAMAGED,source,&unit,house,loss,Warhead(),distance);
    }
    void Notify(int loss) const {
        GameExtensions::AIField::DefenseDamaged(unit,source);
        GameExtensions::AIField::Damaged(unit,source);
        GameExtensions::Battle::Voice(YR_B_HIT_VOICE,&unit,source,loss,Warhead());
        if (GameExtensions::Battle::Provokes(YR_B_RESPONSE_ALERT,unit,source,warhead))
            GameExtensions::Battle::CombatNotice(&unit,source,house,warhead,loss);
        if (source && source!=&unit && Health()>0 && !unit.TarCom && unit.Is_Passive_Mission() &&
            GameExtensions::Battle::Enabled(YR_B_ORDER_POLICY))
            GameExtensions::Battle::Rescan(unit,YR_B_SCAN_DAMAGED);
    }
    bool Counters(int loss,int before,bool lethal) {
        namespace C=GameExtensions::Counters;
        if (bearing.incoming>=0 && projectile && source && projectile->attacker==source->Fetch_ID() &&
            source!=&unit && source->House && Health()>0 && loss>0)
            C::RecordHit(unit,*source,bearing.incoming,bearing.weapon,beforeDirection);
        if (!warhead) return true;
        // Charge and hit counters can consume a zero or negative receipt.
        if (unit.House && Health()>0 && C::Active(YR_CT_CHARGE)) {
            const auto flags=C::Charge(unit,source,*warhead,loss,credit && credit->reflected,before);
            if (flags&YR_CT_ACTOR_LOST) return false;
            hitSource.Refresh(source,unit);
        }
        if (!source || source==&unit || !source->House) return true;
        if (lethal && Health()<=0 && rebate!=0. && credit && credit->weapon)
            C::Run(YR_CT_REBATE,source->House,credit->weapon->Name(),source,&unit,
                rebate<0 ? before : rebate,nullptr,rebate<0 ? nullptr : &rebate);
        if (C::Active(YR_CT_HIT)) C::Run(YR_CT_HIT,source->House,warhead->Name(),source,&unit,1);
        const auto change=loss>0 ? YR_CT_DAMAGE : YR_CT_HEAL;
        if (loss && C::Active(change))
            C::Run(change,source->House,warhead->Name(),source,&unit,std::abs(double(loss)));
        return true;
    }
    void DelayHealing() const {
        const int delay=unit.TClass->Healing.CombatDelay;
        if (delay>0) unit.SelfHealDelay=delay;
    }
    bool Effects() const { return warhead && warhead->Has_Hit_Effects(); }
    Resume Apply(bool positive,bool negative) const {
        const Identity target(warhead->KillDriver ? &unit : nullptr);
        const auto* owner=unit.House;
        const bool settled=unit.DestructionSettled;
        unit.Apply_Hit_Effects(*warhead,positive,negative,source);
        if (!target.Matches(&unit) || !unit.IsActive || (!settled && unit.DestructionSettled))
            return Resume::Removed;
        hitSource.Refresh(source,unit);
        return unit.DriverKilled || unit.House!=owner ? Resume::Transferred : Resume::Continue;
    }
    void Anger(int damage) const {
        if (!source || !source->House || !unit.House) return;
        const auto* type=unit.Techno_Type_Class();
        if (type->MaxStrength>0)
            unit.House->Add_Anger(Outcome::Anger(type->Raw_Cost(),damage,type->MaxStrength),source->House);
    }
    bool DelayDeath() const {
        if (!warhead || !warhead->CausesDelayKill || unit.Fetch_RTTI()!=RTTI_BUILDING) return false;
        auto& site=static_cast<BuildingClass&>(unit);
        if (!site.Class->EligibleForDelayKill) return false;
        const int delay=Outcome::Delay(warhead->DelayKillFrames,warhead->DelayKillAtMax,
            double(warhead->SpreadFactor)*CELL_LEPTON,distance);
        if (!site.IsGoingToBlow || delay<site.CountDown) {
            site.IsGoingToBlow=true;
            site.CountDown=delay;
        }
        // A scheduled explosion is already settled. The one HP placeholder
        // keeps the building visible and cannot grant a second kill.
        site.IsActive=true;
        site.Strength=1;
        return true;
    }
    void Flash() const { unit.RadarFlashTimer=Rule->RadarCombatFlashTime; }
    void Reveal(int frames) const {
        const auto* type=unit.Techno_Type_Class();
        if (!type->CanDisguise || type->PermaDisguise) return;
        if (unit.IsDisguised()) unit.ClearDisguise();
        unit.InfantryBlinkTimer=frames;
    }
    bool Trigger(int loss) const {
        return GameExtensions::Battle::Enabled(YR_B_TRIGGER_PLAN) &&
            ((source && source!=&unit) || GameExtensions::Battle::UnitRule(YR_B_RULE_AFTER_HIT_SOURCE,
                unit,source,0,0,1,source==&unit,loss));
    }
    Resume AfterHit(int loss) const {
        const Identity target(&unit);
        const auto* owner=unit.House;
        const bool settled=unit.DestructionSettled;
        GameExtensions::Battle::CombatTrigger(YR_B_AFTER_HIT,source,&unit,
            source && projectile && projectile->attacker==source->Fetch_ID() ? projectile->weapon : nullptr,
            warhead,loss,forced,house);
        if (!target.Matches(&unit) || Health()<=0 || !unit.IsActive || unit.IsInLimbo ||
            (!settled && unit.DestructionSettled)) return Resume::Removed;
        if (unit.House!=owner) return Resume::Transferred;
        hitSource.Refresh(source,unit);
        return Resume::Continue;
    }
};
} // namespace
