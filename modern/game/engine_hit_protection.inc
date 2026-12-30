// SPDX-License-Identifier: GPL-3.0-or-later
// Private to techno.cpp. Read type and ownership again after effect callbacks.
#include "game/ecs/hit_protection.h"

namespace {
struct NativeHitProtection {
    TechnoClass& unit;
    TechnoClass*& source;
    HouseClass* house;
    const WarheadTypeClass* warhead;
    bool allied;

    bool Warhead() const {return warhead!=nullptr;}
    bool AllowZero() const {return warhead->AllowZeroDamage;}
    bool Effects() const {return warhead->Has_Hit_Effects();}
    bool Curtain() const {return unit.IsIronCurtained();}
    int Health() const {return unit.Strength;}
    bool Warping() const {return unit.IsBeingWarpedOut();}
    bool Psychedelic() const {return warhead->Psychedelic;}
    int Protection(int damage) const {
        return GameExtensions::Battle::Protection(unit,warhead,source,house,damage,true);
    }
    bool SameType() const {
        if (!source) return false;
        const auto* type=unit.Techno_Type_Class();
        return type->IsTypeImmune && type==source->Techno_Type_Class() && unit.House==source->House;
    }
    bool Immune() const {
        const auto* type=unit.Techno_Type_Class();
        return (warhead->Radiation && (type->ImmuneToRadiation || unit.Has_Ability(ABILITY_RAD_IMMUNE))) ||
            (warhead->PsychicDamage && (type->ImmuneToPsionicWeapons || unit.Has_Ability(ABILITY_PSIONIC_WEAPON_IMMUNE))) ||
            (warhead->Poison && (type->ImmuneToPoison || unit.Has_Ability(ABILITY_POISON_IMMUNE)));
    }
    void Penetrate() const {
        if (warhead && warhead->Effect.Penetrate && !warhead->EffectsRequireDamage &&
            (!warhead->EffectsRequireVerses || warhead->Versus(unit.Techno_Type_Class()->Armor)>0.))
            unit.Effects.Apply(unit,*warhead,source);
    }
    bool ZeroEffects(bool negative) const {
        const YR::Common::Combat::Engine::Identity target(warhead->KillDriver ? &unit : nullptr);
        const bool settled=unit.DestructionSettled;
        unit.Apply_Hit_Effects(*warhead,false,negative,source);
        return target.Matches(&unit) && unit.IsActive && (settled || !unit.DestructionSettled);
    }
    bool Armor(int& damage) const {
        namespace PAE=GameExtensions::Obs::PAE;
        GameExtensions::Obs::VisualStarts starts;
        damage=PAE::Truncate(double(damage)/(unit.House->GetArmorMultiplier(unit.Techno_Type_Class()) *
            unit.ArmorBias * unit.Effects.Armor * PAE::Armor(unit,warhead,
                source && source->House ? source->House : house,PAE::ArmorQuery::Impact,&starts)));
        if (!starts.Flush(unit,&source)) return false;
        if (unit.Has_Ability(ABILITY_STRONGER)) damage=PAE::Truncate(damage/Rule->VeteranArmor);
        return true;
    }
    void Light(int amount) const {
        if (warhead ? warhead->CurtainLight(Rule->IronCurtainFlash) : Rule->IronCurtainFlash)
            Combat_Lighting(unit.Position,amount,warhead,true,unit.ForceShielded==1 ? 6 : 1);
    }
    void Readiness(int damage) const {
        const auto* type=unit.Techno_Type_Class();
        if (!type->DamageReducesReadiness || type->MaxStrength<=0) return;
        YR::ECS::Magazine magazine(unit);
        magazine.rounds=YR::ECS::HitProtection::Readiness(magazine.rounds,type->MaxAmmo,damage,
            type->MaxStrength,type->ReadinessReductionMultiplier);
        unit.StartReloading();
    }
    bool Bunker() const {
        if (!unit.BunkerLinkedItem) return false;
        if (unit.Fetch_RTTI()==RTTI_BUILDING) return warhead->PenetratesBunker;
        if (warhead->PenetratesBunker) return false;
        auto* cell=unit.Get_Cell_Ptr();
        return cell && cell->Cell_Building()==unit.BunkerLinkedItem;
    }
    bool Frenzy(int& damage) const {
        if ((unit.House->Is_Ally(house) && !(allied && warhead->AffectsAllies)) ||
            unit.Immune_To_Berserk() || unit.Fetch_RTTI()==RTTI_BUILDING) return false;
        damage=Modify_Damage(damage,warhead,unit.Class_Of()->Armor,0);
        const auto policy=GameExtensions::Modules::hitRulesActive ?
            GameExtensions::Modules::HitFor(*unit.TClass,*warhead) : GameExtensions::Modules::HitRule{};
        if (policy.duration) {
            unit.BerzerkDurationLeft=policy.Duration(unit.BerzerkDurationLeft,damage);
            if (!unit.BerzerkDurationLeft) return false;
        } else unit.BerzerkDurationLeft=damage;
        if (!unit.Berzerk) {
            unit.Berzerk=true;
            if (unit.Is_Foot()) static_cast<FootClass&>(unit).Remove_From_Team();
            unit.Assign_Target(nullptr);
            if (!GameExtensions::Battle::BeginFrenzy(unit)) unit.QueueMission(MISSION_HUNT,false);
        }
        return true;
    }
};
} // namespace
