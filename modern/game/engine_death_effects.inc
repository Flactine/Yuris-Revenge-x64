// SPDX-License-Identifier: GPL-3.0-or-later
// Private to techno.cpp. This view is discarded before the derived class
// removes a destroyed object or starts its crash animation.
#include "game/ecs/death_effects.h"
namespace {
struct NativeDeathEffects {
    using Identity=YR::Common::Combat::Engine::Identity;
    TechnoClass& unit;
    TechnoClass* source;
    HouseClass* house;
    const WarheadTypeClass* warhead;
    const GameExtensions::Directional::Shot* projectile;
    bool forced;
    const YR::Common::Combat::Engine::HitSource& hitSource;
    Identity dying{&unit};
    GameExtensions::Battle::DeathLoadout replacement{};

    bool Resume() {
        if (!dying.Matches(&unit) || !unit.IsActive) return false;
        hitSource.Refresh(source,unit);
        return true;
    }
    bool Wreck() {
        if (unit.WreckPrepared || !GameExtensions::Battle::Enabled(YR_B_DELIVERY)) return true;
        GameExtensions::Battle::Wreck::Prepare(unit,warhead,source,house);
        return Resume();
    }
    bool AfterKill(int before) {
        if (!GameExtensions::Battle::Enabled(YR_B_TRIGGER_PLAN)) return true;
        GameExtensions::Battle::CombatTrigger(YR_B_AFTER_KILL,source,&unit,
            source && projectile && projectile->attacker==source->Fetch_ID() ? projectile->weapon : nullptr,
            warhead,before,forced,house);
        return Resume();
    }
    bool Revenge() {
        return !source || !unit.Observations ||
            (GameExtensions::Obs::PAE::Responses::Revenge(unit,source,warhead) && Resume());
    }
    bool ReleaseChildren() {
        GameExtensions::Units::OnDestroyed(unit);
        return Resume();
    }
    bool ForcedCargoLoss() const {
        return unit.Cargo.Is_Something_Attached() &&
            (GameExtensions::Modules::LossFor(unit.TClass,warhead).flags & YR_LOSS_NO_PASSENGERS);
    }
    bool KillCargo() {
        // Empty tunnels still have a native index to withdraw.
        unit.Kill_Cargo(source);
        return Resume();
    }
    void Remains() const {
        if (unit.Fetch_RTTI()==RTTI_BUILDING) return;
        if (AresOre::LeavesRemains(*unit.Techno_Type_Class())) AresOre::Scatter(unit);
        const auto* type=unit.Techno_Type_Class();
        if (!type->TiberiumSpill || Scen->Special.IsHarvesterImmune || unit.IsInLimbo ||
            !Tiberiums.Count() || !Tiberiums[0] || !Tiberiums[0]->Overlay || !Map.In_Local_Radar(unit.PositionCoord)) return;
        const int left=AresIncome::SpillBails(type->Capacity,unit.Storage.Get_Total_Amount());
        auto& center=Map[unit.PositionCoord];
        YR::ECS::OreSpill::Scatter(left,[] {return Random_Pick(0,2);},[&](int offset,int amount) {
            auto& cell=offset<0 ? center : center.Adjacent_Cell(static_cast<FacingType>(offset));
            if (&cell!=&InvalidCell) cell.Place_Tiberium(static_cast<TiberiumType>(0),amount);
        });
    }
    bool ReleaseSlaves() {
        if (!unit.SlaveManager) return true;
        unit.SlaveManager->Killed(source);
        return Resume();
    }
    void EndDrain() const {
        if (unit.DrainTarget) Stop_Drain(&unit);
        if (unit.DrainingMe) Stop_Drain(unit.DrainingMe);
    }
    void WithdrawSlots() const {
        if (unit.CounterData) {
            GameExtensions::Counters::EndFields(unit);
            GameExtensions::Counters::Slots::Removed(unit);
        }
    }
    bool ReleaseControl() {
        if (!unit.CaptureManager) return true;
        unit.CaptureManager->FreeAll();
        return Resume();
    }
    void Sound() const {
        const auto* type=unit.Techno_Type_Class();
        const int voice=warhead ? warhead->VoiceOverride : -2;
        const int sound=warhead ? warhead->DieOverride : -2;
        if (voice!=-1 && type->VoiceDie.Count() && unit.House->Is_Player_Control())
            UnitVoice::PlayAt(voice==-2 ? type->VoiceDie.Pick(NonCriticalRandomNumber()) : voice,unit.PositionCoord);
        if (sound!=-1 && type->DieSound.Count())
            VocClass::PlayAt(sound==-2 ? type->DieSound.Pick(NonCriticalRandomNumber()) : sound,unit.PositionCoord);
    }
    bool Disconnect() {
        unit.SendToEachLink(RADIO_OVER_OUT);
        if (!Resume()) return false;
        unit.Stun();
        return Resume();
    }
    void StopParticles() const {
        if (unit.ParticleSystems[0]) {
            unit.ParticleSystems[0]->Delete_Me();
            unit.ParticleSystems[0]=nullptr;
        }
    }
    bool WaterImpact() const {
        return unit.HeightAGL<=10 && unit.IsToExplode && Map[unit.Get_Coord()].Land_Type()==LAND_WATER;
    }
    void Debris() const {
        if (unit.Techno_Type_Class()->MaxDebris<=0) return;
        const int count=GameExtensions::Battle::DeathArt::Fragments(unit);
        const auto* type=unit.Techno_Type_Class();
        auto spawn=[&](const auto& animations) {
            for (int i=0;i<count;++i)
                new AnimClass(animations[Random_Pick(0,animations.Count()-1)],
                    unit.Center_Coord()+Coord(0,0,20),0,1,ShapeFlags_Type(0x600),0,false);
        };
        if (type->DebrisAnims.Count()) spawn(type->DebrisAnims);
        else if (!type->DebrisTypes.Count() && Rule->MetallicDebris.Count()) spawn(Rule->MetallicDebris);
    }
    bool Intercept() const {
        return unit.RTTI==RTTI_AIRCRAFT &&
            GameExtensions::Modules::InterceptDeath(static_cast<AircraftClass&>(unit).Class);
    }
    bool AllowExplosion() const {
        return GameExtensions::Battle::DeathGate(YR_B_DEATH_EXPLODES,unit,source,warhead,true);
    }
    bool Explodes() const {
        if (unit.Techno_Type_Class()->IsExploding || unit.Has_Ability(ABILITY_EXPLODES)) return true;
        auto* weapon=YR::ECS::WeaponAt(unit,unit.CurrentWeaponNumber);
        return weapon && weapon->Suicide;
    }
    bool AllowWeapon() const { return !warhead || !warhead->SuppressesDeath(*unit.Techno_Type_Class()); }
    bool SelectReplacement() {
        return GameExtensions::Battle::Enabled(YR_B_DEATH_LOADOUT) &&
            GameExtensions::Battle::DeathChoice(unit,source,warhead,replacement);
    }
    bool InheritCargoLoss() const {
        return (unit.RTTI!=RTTI_UNIT && unit.RTTI!=RTTI_AIRCRAFT) ||
            unit.TClass->PassengerChance[2-unit.Veterancy.Remaining_Levels()]<0;
    }
    bool AllowCargoLoss() const {
        return GameExtensions::Battle::DeathGate(YR_B_DEATH_CARGO,unit,source,warhead,true);
    }
    bool AllowReplacement() const {
        return unit.RTTI!=RTTI_BUILDING || GameExtensions::Site::DeathWeapon(static_cast<BuildingClass&>(unit));
    }
    bool FireReplacement() { return GameExtensions::Battle::FireReplacement(unit,replacement); }
    void FireNative() const { unit.FireDeathWeapon(0); }
    bool DetonateBomb() {
        if (!unit.AttachedBomb) return true;
        unit.AttachedBomb->Detonate();
        return Resume();
    }
};
} // namespace
