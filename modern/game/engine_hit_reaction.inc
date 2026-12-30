// SPDX-License-Identifier: GPL-3.0-or-later
// Private to techno.cpp. Keep native mission writes and the two RNG streams
// on the simulation thread, after damage scripts have returned.
#include "game/ecs/hit_reaction.h"

namespace {
int ReturnFireWeapon(TechnoClass& unit,ObjectClass* attacker,const WarheadTypeClass* warhead)
{
    namespace Battle=GameExtensions::Battle;
    return YR::ECS::ReturnFire::Select(unit,attacker,Rule && Rule->IsSmartDefense,[&] {
        if (!Battle::ControlTarget(YR_B_CONTROL_RETURN_FIRE,unit,attacker) ||
            !Battle::Provokes(YR_B_RESPONSE_RETALIATE,unit,attacker,warhead)) return false;
        return !Battle::Enabled(YR_B_STANCE) || (unit.Is_Foot() && static_cast<FootClass&>(unit).Team) ||
            Battle::Intent::Stance(YR_B_STANCE_RETALIATE,unit.House,&unit,attacker,0,
                warhead ? warhead->Fetch_ID() : -1);
    });
}

struct NativeHitReaction {
    TechnoClass& unit;
    TechnoClass* source;
    const WarheadTypeClass* warhead;

    void Feedback() const {
        const auto& lines=unit.Techno_Type_Class()->VoiceFeedback;
        if (lines.Count() && NonCriticalRandomNumber(0,99)<30 && unit.House->Is_Player_Control())
            UnitVoice::PlayAt(lines.Pick(NonCriticalRandomNumber()),unit.Center_Coord());
    }
    void DamageSound() const {
        const auto* type=unit.Techno_Type_Class();
        if (type->DamageSound!=-1 && (unit.RTTI!=RTTI_BUILDING || GameExtensions::RuleViews::DamageSound(type)))
            VocClass::PlayIndexAtPos(type->DamageSound,unit.PositionCoord,0);
    }
    bool Human() const { return unit.House->Is_Human_Player(); }
    void AlertBase() const {
        if (source && (unit.Techno_Type_Class()->IsToProtect || unit.IsNeedingRescue) && !Human() &&
            GameExtensions::Battle::Provokes(YR_B_RESPONSE_BASE,unit,source,warhead))
            unit.Base_Is_Attacked(source);
    }
    void RememberHostile() const {
        if (source && !unit.House->Is_Ally(source)) unit.IsTickedOff=true;
    }
    void Shimmer() const {
        // Sonar and attached effects have their own reveal semantics.
        if (!GameExtensions::Modules::hitRulesActive || !warhead ||
            (unit.Cloak!=CLOAKED && unit.Cloak!=CLOAKING) ||
            !GameExtensions::Modules::HitFor(*unit.TClass,*warhead).keepCloak) unit.Do_Shimmer();
    }
    bool AboveYellow() const { return unit.HealthRatio>Rule->ConditionYellow; }
    void ClearSmoke() const {
        if (unit.ParticleSystems[3]) unit.ParticleSystems[3]->Delete_Me();
    }
    void StartSmoke() const {
        const auto& systems=unit.TClass->DamageSmoke;
        if (unit.ParticleSystems[3] || !systems.Count() || unit.HeightAGL<=-10) return;
        const auto spawn=unit.Techno_Type_Class()->GetParticleSysOffset();
        unit.ParticleSystems[3]=new ParticleSystemClass(systems[Scen->RandomNumber(0,systems.Count()-1)],
            unit.PositionCoord+spawn,nullptr,&unit,COORD_NONE,nullptr);
    }
    bool DriverLost() const { return unit.DriverKilled; }
    int Weapon() const { return ReturnFireWeapon(unit,source,warhead); }
    bool InRange(int weapon) const { return unit.In_Range(source,weapon); }
    bool Nearby() const {
        return double(unit.Distance_To(source))<=(double(unit.Techno_Type_Class()->SightRange)+.5)*CELL_LEPTON;
    }
    void Attack() const { unit.Override_Mission(MISSION_ATTACK,source,nullptr); }
    bool IdleFoot() const {
        return unit.Is_Foot() && !unit.TarCom && !static_cast<FootClass&>(unit).NavCom;
    }
    bool MobileForScatter() const {
        const auto& foot=static_cast<FootClass&>(unit);
        return unit.Fetch_RTTI()!=RTTI_AIRCRAFT && !unit.IsTethered &&
            unsigned(unit.CurrentMission)<MISSION_COUNT && unit.Current_Mission_Control().IsScatter &&
            foot.Locomotion && !foot.Locomotion->Is_Moving();
    }
    bool CanScatter() const { return Rule->IsScatter || unit.Has_Ability(ABILITY_SCATTER); }
    void Scatter() const {
        if (!GameExtensions::Battle::PreventScatter(unit,warhead)) unit.Scatter(COORD_NONE,true,false);
    }
};
} // namespace
