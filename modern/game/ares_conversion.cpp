// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_ui.h"
#include "game/extensions/selected_display.h"
#include "game/extensions/sea_coverage.h"
#include "game/extensions/water_art.h"
#include "game/extensions/yrpp_a_claims.h"
#include "game/extensions/yrpp_a.h"
#include "weapon.h"
#include "warhead.h"
#include "game/extensions/site.h"
#include "game/building_index.h"
#include "building.h"
#include "builtype.h"
#endif
#include "geometry.h"
#include "ares_conversion.h"
#include "globals.h"
#include "_rules.h"
#include "rules.h"
#include "ccini.h"
#include "house.h"
#include "aircraft.h"
#include "airctype.h"
#include "infantry.h"
#include "infatype.h"
#include "unit.h"
#include "unittype.h"
#include "ilocos.h"
#include "cell.h"
#include "bomblist.h"
#include "_logic.h"
#include "logic.h"
#include "temporal.h"
#include "swizzle.h"
#include "crc.h"
#include "game/engine_conversion.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "capmgr.h"
#include "airstrike.h"
#include "parasite.h"
#include "slavemgr.h"
#include "spawnmgr.h"
#include "game/engine_combat.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/rule_views.h"
#include <memory>
#endif
#include "game/production_index.h"
#include "game/ares_sw.h"

namespace {
// Resolve only explicit entries in the source category's registry at INI load.
// Missing keys inherit earlier layers. Invalid or cleared entries remove the link.
void ReadTarget(CCINIClass const &ini, TechnoTypeClass const &from, char const *key, TechnoTypeClass *&to)
{
    char name[128];
    if (!ini.Get_String(from.Name(), key, "", name, sizeof(name))) return;
    to = nullptr;
    switch (from.Fetch_RTTI()) {
    case RTTI_UNITTYPE:
        if (int id = UnitTypeClass::From_Name(name); id >= 0) to = UnitTypes[id];
        break;
    case RTTI_INFANTRYTYPE:
        if (int id = InfantryTypeClass::From_Name(name); id >= 0) to = InfantryTypes[id];
        break;
    case RTTI_AIRCRAFTTYPE:
        if (int id = AircraftTypeClass::From_Name(name); id >= 0) to = AircraftTypes[id];
        break;
    }
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// TechnoClass::Init builds these managers from the first matching fixed
// weapon. A type swap keeps live victims and links, so check the inputs
// captured at construction before detaching anything or moving counters.
struct WeaponManagers {
    int control{},temporal{},temporalSlot{-1},parasiteSlot{-1};
    bool mind{},infinite{};
    bool operator==(const WeaponManagers&) const = default;
};
WeaponManagers ManagersFor(const TechnoTypeClass& type,bool foot,bool elite=false) noexcept {
    WeaponManagers out;
    auto read=[&](int slot) {
        const auto* weapon=elite && type.EliteWeapons[slot].Weapon
            ? type.EliteWeapons[slot].Weapon : type.GetWeapon(slot)->Weapon;
        const auto* wh=weapon ? weapon->WarheadPtr : nullptr;
        if (!wh) return;
        if (wh->MindControl && !out.mind) {
            out.mind=true;
            out.control=weapon->Attack;
            out.infinite=weapon->InfiniteMindControl;
        }
        if (wh->Temporal && out.temporalSlot<0) {
            out.temporalSlot=slot;
            out.temporal=weapon->Attack;
        }
        if (foot && wh->Parasite && out.parasiteSlot<0) out.parasiteSlot=slot;
    };
    read(0);
    read(1);
    return out;
}
bool CompatibleManagers(const TechnoTypeClass& old,const TechnoTypeClass& next,bool foot,
    bool& reset,WeaponManagers& wanted) noexcept {
    if (old.Spawns!=next.Spawns || old.Enslaves!=next.Enslaves) return false;
    if (old.Spawns && (old.SpawnsNumber!=next.SpawnsNumber || old.SpawnRegenRate!=next.SpawnRegenRate ||
        old.SpawnReloadRate!=next.SpawnReloadRate)) return false;
    if (old.Enslaves && (old.SlavesNumber!=next.SlavesNumber || old.SlaveRegenRate!=next.SlaveRegenRate ||
        old.SlaveReloadRate!=next.SlaveReloadRate)) return false;
    if ((old.AirstrikeTeam>0 || next.AirstrikeTeam>0) &&
        (old.AirstrikeTeam!=next.AirstrikeTeam || old.EliteAirstrikeTeam!=next.EliteAirstrikeTeam ||
         old.AirstrikeTeamType!=next.AirstrikeTeamType || old.EliteAirstrikeTeamType!=next.EliteAirstrikeTeamType ||
         old.AirstrikeRechargeTime!=next.AirstrikeRechargeTime ||
         old.EliteAirstrikeRechargeTime!=next.EliteAirstrikeRechargeTime)) return false;
    if (old.GetWeapon(0)->Weapon==next.GetWeapon(0)->Weapon &&
        old.GetWeapon(1)->Weapon==next.GetWeapon(1)->Weapon) return true;
    auto current=ManagersFor(old,foot);
    wanted=ManagersFor(next,foot);
    if (current==wanted) return true;
    if (!foot || (wanted.mind && wanted.control<=0)) return false;
    current.mind=wanted.mind;
    current.infinite=wanted.infinite;
    current.control=wanted.control;
    reset=true;
    return current==wanted;
}

// Ares 3.0p1 new/typeconversion.html disallows gaining a temporal, mind
// control or parasite weapon without its original controller. Preserve the
// controller when changing away so a later conversion can use it again.
// Check only the actor's fixed slots and direct links, before changing Class.
struct AresManagerChange {
    WeaponManagers wanted;
    bool mind{}, temporal{}, parasite{}, spawns{}, slaves{}, strike{};

    bool Prepare(const FootClass& actor,const TechnoTypeClass& from,const TechnoTypeClass& to) {
        // A node resize or type replacement would orphan live aircraft or
        // workers. A rate change leaves their running timers intact.
        if (from.Spawns!=to.Spawns || from.Enslaves!=to.Enslaves) return false;
        if (to.Spawns) {
            if (from.SpawnsNumber!=to.SpawnsNumber) return false;
            spawns=from.SpawnRegenRate!=to.SpawnRegenRate || from.SpawnReloadRate!=to.SpawnReloadRate;
            const auto* manager=actor.SpawnManager;
            if (spawns && (!manager || manager->Owner!=&actor || manager->SpawnType!=to.Spawns ||
                manager->SpawnCount!=to.SpawnsNumber)) return false;
        }
        if (to.Enslaves) {
            if (from.SlavesNumber!=to.SlavesNumber) return false;
            slaves=from.SlaveRegenRate!=to.SlaveRegenRate || from.SlaveReloadRate!=to.SlaveReloadRate;
            const auto* manager=actor.SlaveManager;
            if (slaves && (!manager || manager->Owner!=&actor || manager->SlaveType!=to.Enslaves ||
                manager->SlaveCount!=to.SlavesNumber)) return false;
        }
        if ((from.AirstrikeTeam>0)!=(to.AirstrikeTeam>0)) return false;
        strike=to.AirstrikeTeam>0 && (from.AirstrikeTeam!=to.AirstrikeTeam ||
            from.EliteAirstrikeTeam!=to.EliteAirstrikeTeam || from.AirstrikeTeamType!=to.AirstrikeTeamType ||
            from.EliteAirstrikeTeamType!=to.EliteAirstrikeTeamType ||
            from.AirstrikeRechargeTime!=to.AirstrikeRechargeTime ||
            from.EliteAirstrikeRechargeTime!=to.EliteAirstrikeRechargeTime);
        if (strike) {
            const auto* air=actor.Airstrike;
            if (!air || air->Owner!=&actor || air->IsOnMission || air->FirstObject || air->Target ||
                !to.AirstrikeTeamType || (to.EliteAirstrikeTeam>0 && !to.EliteAirstrikeTeamType)) return false;
        }

        // The Gunner passenger and vehicle must still exchange their
        // original controllers on exit, even when neither fixed slot changes.
        if (from.Gunner!=to.Gunner && actor.Cargo.Is_Something_Attached()) return false;
        const bool elite=actor.Veterancy.Is_Elite();
        if (from.Weapons[0].Weapon==to.Weapons[0].Weapon && from.Weapons[1].Weapon==to.Weapons[1].Weapon &&
            (!elite || (from.EliteWeapons[0].Weapon==to.EliteWeapons[0].Weapon &&
                        from.EliteWeapons[1].Weapon==to.EliteWeapons[1].Weapon))) return true;
        const auto prior=ManagersFor(from,true,elite);
        wanted=ManagersFor(to,true,elite);
        mind=prior.mind!=wanted.mind || prior.control!=wanted.control || prior.infinite!=wanted.infinite;
        if (mind) {
            const auto* manager=actor.CaptureManager;
            // Never evict a victim from inside a type change. The public
            // controller-reset service owns its own release transaction.
            if (wanted.mind && (!manager || (!wanted.infinite && wanted.control<=0))) return false;
            if (manager && (manager->Owner!=&actor || (!wanted.infinite &&
                manager->ControlNodes.Count()>wanted.control))) return false;
            mind=manager!=nullptr;
        }
        temporal=prior.temporalSlot!=wanted.temporalSlot || prior.temporal!=wanted.temporal;
        if (temporal) {
            // An occupied Gunner temporarily exchanges controllers with its
            // passenger. Neither side may rewrite the other one's slot.
            if ((from.Gunner && actor.Cargo.Is_Something_Attached()) ||
                (actor.Transporter && actor.Transporter->TClass && actor.Transporter->TClass->Gunner)) return false;
            temporal=wanted.temporalSlot>=0;
            if (temporal && (!actor.TemporalImUsing || actor.TemporalImUsing->Owner!=&actor)) return false;
        }
        if (prior.parasiteSlot!=wanted.parasiteSlot) {
            const auto* infection=actor.ParasiteImUsing;
            parasite=wanted.parasiteSlot>=0;
            if ((parasite && !infection) || (infection && (infection->Owner!=&actor || infection->Victim))) return false;
        }
        return true;
    }

    void Commit(FootClass& actor,const TechnoTypeClass& to) const {
        if (mind) {
            actor.CaptureManager->MaxControlNodes=wanted.control;
            actor.CaptureManager->InfiniteMindControl=wanted.infinite;
        }
        if (temporal) {
            actor.TemporalImUsing->WeaponSlot=wanted.temporalSlot;
            actor.TemporalImUsing->WarpPerStep=wanted.temporal;
        }
        if (parasite) actor.ParasiteImUsing->WeaponSlot=wanted.parasiteSlot;
        if (spawns) {
            actor.SpawnManager->RegenRate=to.SpawnRegenRate;
            actor.SpawnManager->ReloadRate=to.SpawnReloadRate;
        }
        if (slaves) {
            actor.SlaveManager->RegenRate=to.SlaveRegenRate;
            actor.SlaveManager->ReloadRate=to.SlaveReloadRate;
        }
        if (strike) {
            auto& air=*actor.Airstrike;
            air.AirstrikeTeam=to.AirstrikeTeam;
            air.EliteAirstrikeTeam=to.EliteAirstrikeTeam;
            air.AirstrikeTeamType=to.AirstrikeTeamType;
            air.EliteAirstrikeTeamType=to.EliteAirstrikeTeamType;
            air.AirstrikeRechargeTime=to.AirstrikeRechargeTime;
            air.EliteAirstrikeRechargeTime=to.EliteAirstrikeRechargeTime;
        }
    }
};
#endif

// Match the ordered sound choices. DynamicVector's comparison does not compare entries.
bool SameMoveSounds(TechnoTypeClass const &from, TechnoTypeClass const &to)
{
    if (from.MoveSound.Count() != to.MoveSound.Count()) return false;
    for (int i = 0; i < from.MoveSound.Count(); ++i)
        if (from.MoveSound[i] != to.MoveSound[i]) return false;
    return true;
}

void SyncPassengers(FootClass &transport, bool open)
{
    auto *rider = transport.Cargo.Attached_Object();
    for (int left = transport.Cargo.How_Many(); rider && left > 0; --left) {
        auto *next = rider->Next;
        rider->Transporter = &transport;
        if (open && !rider->InOpenToppedTransport) {
            rider->Set_Coord(transport.PositionCoord);
            transport.EnteredOpenTopped(rider);
        } else if (!open && rider->InOpenToppedTransport) {
            rider->Assign_Target(nullptr);
            rider->AbortMotion();
            rider->Set_Current_Weapon(0);
            transport.ExitedOpenTopped(rider);
            Logic.Remove(rider);
        }
        rider = next && next->Is_Foot() ? static_cast<FootClass *>(next) : nullptr;
    }
}

enum class ConversionPath { Ares, Deploy, Checked };
bool Convert(TechnoClass &object, TechnoTypeClass *to, ConversionPath path = ConversionPath::Ares, bool resettingManager = false)
{
    if (!to || !object.House || object.Strength <= 0 || !object.Is_Foot()) return false;
    auto const *from = object.Techno_Type_Class();
    if (!from || from == to || from->MaxStrength <= 0 || to->MaxStrength <= 0) return false;
    const auto category = to->Fetch_RTTI();
    const auto kind = object.Fetch_RTTI();
    if (from->Fetch_RTTI() != category ||
        !((kind == RTTI_UNIT && category == RTTI_UNITTYPE) ||
          (kind == RTTI_INFANTRY && category == RTTI_INFANTRYTYPE) ||
          (kind == RTTI_AIRCRAFT && category == RTTI_AIRCRAFTTYPE))) return false;

    // Only a stationary simple deploy may replace the locomotor. Complete the
    // fallible COM work before changing any ownership or tactical state.
    auto &foot = static_cast<FootClass &>(object);
    const bool deploying=path==ConversionPath::Deploy;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    AresManagerChange managers;
    if (path!=ConversionPath::Checked && !managers.Prepare(foot,*from,*to)) return false;
#endif
    ILocomotionPtr replacement;
    if (from->Locomotor != to->Locomotor) {
        if (!deploying || kind != RTTI_UNIT || foot.WarpingOut || foot.IsAttackedByLocomotor || foot.LocomotorSource ||
            FAILED(replacement.CreateInstance(to->Locomotor, nullptr, CLSCTX_ALL))) return false;
        // Jumpjet and Hover read their initial motion parameters from Class in
        // Link_To_Object. Restore the old identity before touching its counters.
        auto &unit = static_cast<UnitClass &>(foot);
        auto *original = unit.Class;
        unit.Class = static_cast<UnitTypeClass *>(to);
        const HRESULT linked = replacement->Link_To_Object(&foot);
        unit.Class = original;
        if (FAILED(linked)) return false;
    }
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    // The weapon-reset transaction prepares its own replacement. Otherwise
    // create a slot-only manager after validation and before changing type.
    if (!resettingManager && !GameExtensions::Counters::Slots::EnsureController(object,*to)) return false;
#endif
    if (object.TemporalImUsing && object.TemporalImUsing->Owner==&object && object.TemporalImUsing->Target)
        object.TemporalImUsing->LetGo();
    auto &owner = *object.House;
    const bool tracked = object.CountedAsOwned;
    const bool active = !object.IsInLimbo;
    const YR::Common::Conversion::Change change{object, object, *from};
    const bool sensorChanged = active && change.previous.SensorsSight != to->SensorsSight;
    if (sensorChanged && from->SensorsSight > 0) foot.RemoveSensorsAt(CELL_NONE);
    if (active) owner.Tracking_Active_Remove(&object, false);
    if (tracked) owner.Tracking_Remove(&object);
    switch (kind) {
    case RTTI_UNIT:
        static_cast<UnitClass &>(object).Class = static_cast<UnitTypeClass *>(to);
        object.BarrelPitch.Set(DirType(0x4000 - to->FireAngle * 256));
        break;
    case RTTI_INFANTRY:
        static_cast<InfantryClass &>(object).Class = static_cast<InfantryTypeClass *>(to);
        break;
    case RTTI_AIRCRAFT:
        static_cast<AircraftClass &>(object).Class = static_cast<AircraftTypeClass *>(to);
        break;
    }
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (path!=ConversionPath::Checked) managers.Commit(foot,*to);
    if (GameExtensions::Modules::claimed) GameExtensions::Modules::ForgetClaims(object.Fetch_ID());
#endif
    ProductionIndex::Converted(object);
    GameExtensions::SelectedDisplay::UniqueConverted(object);
    AresSW::ResetHover();
    // Integer scaling avoids losing a point to floating-point roundoff.
    const auto scaled = static_cast<long long>(object.Strength) * to->MaxStrength / from->MaxStrength;
    object.EstimatedHealth = object.Strength = scaled < 1 ? 1 : scaled > to->MaxStrength ? to->MaxStrength : int(scaled);
    if (object.Ammo < 0 || object.Ammo > to->MaxAmmo) object.Ammo = to->MaxAmmo;
    object.IsCloakable = to->IsCloakable || object.CrateCloakable;
    YR::Common::Conversion::Engine::CommitLinks(change);
    if (GameExtensions::Modules::cargoWatchActive || GameExtensions::Modules::retirementActive)
        GameExtensions::Modules::CargoRetired(object.Fetch_ID());
    object.PrimaryFacing.Set_ROT(to->ROT);
    object.SecondaryFacing.Set_ROT(to->Turret_Rate());
    if (object.CurrentWeaponNumber >= to->WeaponCount || object.CurrentWeaponNumber < 0) object.CurrentWeaponNumber = 0;
    if (from->IsGattling || to->IsGattling) {
        object.GattlingValue = 0;
        object.CurrentGattlingStage = 0;
    }
    if (to->Gunner) object.Set_Current_Weapon(object.CurrentWeaponNumber);
    else if (object.CurrentTurretNumber >= to->TurretCount) object.CurrentTurretNumber = -1;
    if (replacement != nullptr) {
        foot.Locomotion = replacement;
        if (to->BalloonHover && to->DeployToLand && to->Locomotor == CLSID_JumpjetLocomotion)
            foot.Locomotion->Move_To(foot.PositionCoord);
    }
    // The normal Foot AI picks the replacement sound only if still moving.
    if (foot.IsMoveSoundPlaying && (deploying || !SameMoveSounds(*from, *to))) {
        foot.MoveSoundAudioController.End();
        foot.IsMoveSoundPlaying = false;
        foot.MoveSoundDelay = 0;
    }
    if (from->OpenTopped != to->OpenTopped && object.Cargo.Is_Something_Attached())
        SyncPassengers(foot, to->OpenTopped);
    if (tracked) owner.Tracking_Add(&object);
    if (GameExtensions::Sea::enabled) GameExtensions::Sea::Update(object);
    if (object.IsSelected) GameExtensions::SelectionChanged();
    if (active) {
        if (!from->BombSight && to->BombSight) BombListInstance.AddDetector(&object);
        else if (from->BombSight && !to->BombSight) BombListInstance.RemoveDetector(&object);
        AresDefence::SyncLight(object);
        owner.Tracking_Active_Add(&object, true);
        if (sensorChanged && to->SensorsSight > 0) foot.AddSensorsAt(CELL_NONE);
        if (GameActive && object.IsDown) object.Mark(MARK_CHANGE);
    }
    owner.IsRecalcNeeded = true;
    // A changed target cost can cause real capture or release. Only do
    // that once both tracking counts refer to the replacement type.
    GameExtensions::Counters::Slots::ReconcileConvertedTarget(object);
    return true;
}
}

bool Convert_Actor_Type(TechnoClass &object, TechnoTypeClass &target)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    const auto* prior=object.Techno_Type_Class();
    bool resetControl=false;
    WeaponManagers wanted;
    if (!prior || prior->Fetch_RTTI()!=target.Fetch_RTTI() ||
        !CompatibleManagers(*prior,target,object.Is_Foot(),resetControl,wanted)) return false;
    if (object.Fetch_RTTI()==RTTI_BUILDING) {
        if (target.Fetch_RTTI()!=RTTI_BUILDINGTYPE) return false;
        auto& b=static_cast<BuildingClass&>(object);
        auto& next=static_cast<BuildingTypeClass&>(target);
        auto* old=b.Class;
        if (!old || old==&next || !b.House || b.Strength<=0 || !b.IsActive || b.IsInLimbo ||
            b.DestructionSettled || old->MaxStrength<=0 || next.MaxStrength<=0 ||
            b.Get_Mission()==MISSION_CONSTRUCTION || b.Get_Mission()==MISSION_DECONSTRUCTION ||
            b.Factory || b.IndependentFactory || b.IndependentInfantry || b.IndependentAircraft ||
            b.PluginOrder.type>=0 || GameExtensions::Site::Order(b) || b.LightSource ||
            b.UpgradeLevel || b.Contested || b.ContestDelay || b.TankBunkerState ||
            b.Cargo.Is_Something_Attached() || b.IsBeingWarpedOut() || b.IsWarpingIn()) return false;
        // No temporary Limbo: deleting and replacing a building can release
        // links, apply upgrades or consume its only valid placement. Keep the
        // native cell registrations and reject incompatible roles up front.
        auto supported=[](const BuildingTypeClass& t) {
            return !t.IsWall && !t.IsGate && !t.IsLaserFence && !t.IsLaserFencePost &&
                !t.IsBridgeRepairHut && !t.IsConstructionYard && !t.IsWeaponsFactory &&
                !t.IsCloakGenerator && !t.IsSensorArray && !t.GapGenerator && !t.PowersUnit &&
                !t.PowersUpBuilding[0] && !t.Capacity && !t.ResourceDestination &&
                !t.NaturalParticleSystem && !t.LightIntensity && !t.Spawns && !t.SensorsSight &&
                t.NumberOfDocks<=1 && !t.IsDockUnload && !t.Bunker && !t.HasSpotlight && !t.UndeploysInto;
        };
        // Native Map placement and removal both clamp height - 1 to at
        // least one. Art heights 1 and 2 share that cover only when the
        // same cells are hidden. Compare the fixed art offsets once here,
        // never scan or unregister the building's occupied map cells.
        auto sameHeightCover=[&] {
            if (old->OccupyHeight==next.OccupyHeight) return true;
            if (old->CustomFoundation || next.CustomFoundation ||
                !(old->OccupyHeight==1 && next.OccupyHeight==2 ||
                  old->OccupyHeight==2 && next.OccupyHeight==1) ||
                old->CanHideThings!=next.CanHideThings) return false;
            for (int i=0;i<ARRAY_SIZE(old->AddOccupy);++i)
                if (old->AddOccupy[i]!=next.AddOccupy[i] ||
                    old->RemoveOccupy[i]!=next.RemoveOccupy[i]) return false;
            return true;
        };
        if (!supported(*old) || !supported(next) || !old->Same_Foundation(next) ||
            old->NumberOfDocks!=next.NumberOfDocks || !sameHeightCover() || old->IsBibbed!=next.IsBibbed ||
            old->SuperWeapon!=next.SuperWeapon || old->SuperWeapon2!=next.SuperWeapon2 ||
            old->ToBuild!=next.ToBuild || old->Naval!=next.Naval || old->CanBeOccupied!=next.CanBeOccupied ||
            old->Power!=next.Power || old->ExtraPower!=next.ExtraPower ||
            old->IsPowerProvider!=next.IsPowerProvider || b.Power_Drain()!=0) return false;
        const auto scaled=static_cast<long long>(b.Strength)*next.MaxStrength/old->MaxStrength;
        const int health=scaled<1?1:scaled>next.MaxStrength?next.MaxStrength:int(scaled);
        if (const int count=b.Occupants.Count()) {
            if (!next.CanBeOccupied || old->Fort.Raidable || next.Fort.Raidable ||
                old->CanOccupyFire!=next.CanOccupyFire || count>next.MaxNumberOccupants ||
                unsigned(next.MaxNumberOccupants)>BuildingTypeClass::MaxGarrisonSlots ||
                unsigned(b.FiringOccupantIndex)>=unsigned(count) ||
                (next.Level==-1 && double(health)/next.MaxStrength<=Rule->ConditionRed)) return false;
            // At conversion only, check this fort's physical slots. A count
            // cannot prove eligibility under a different type filter.
            for (int i=0;i<count;++i) {
                auto* m=b.Occupants[i];
                if (!m || !m->Class || !m->Class->Occupier || !m->IsActive || !m->IsInLimbo ||
                    m->DestructionSettled || m->Strength<=0 || m->House!=b.House || m->Transporter ||
                    (next.Fort.Occupiers.Any() && !next.Fort.Occupiers.ContainsType(*m->Class))) return false;
            }
        }
        // Fixed native attachment slots have no active-count index. Check
        // only this building at conversion time, before touching its counters.
        for (auto* upgrade:b.Upgrades) if (upgrade) return false;
        for (int i=0;i<BANIM_COUNT;++i) if (b.Anims[i]) return false;
        if (!GameExtensions::Counters::Slots::EnsureController(b,next)) return false;
        const bool owned=b.CountedAsOwned;
        auto& owner=*b.House;
        const YR::Common::Conversion::Change change{b,b,*old};
        if (b.TemporalImUsing && b.TemporalImUsing->Target) b.TemporalImUsing->LetGo();
        owner.Tracking_Active_Remove(&b,false);
        if (owned) owner.Tracking_Remove(&b);
        if (GameExtensions::Modules::claimed) GameExtensions::Modules::ForgetClaims(b.Fetch_ID());
        const bool refreshArt=GameExtensions::WaterArt::active && b.IsActive && !b.IsInLimbo;
        if (refreshArt) GameExtensions::WaterArt::Change(b,b.Get_Cell(),true);
        b.Class=&next;
        BuildingIndex::RadarTypeChanged(owner,*old,next);
        BuildingIndex::SuperMembership(owner,b,true);
        if (refreshArt) GameExtensions::WaterArt::Change(b,b.Get_Cell(),false);
        b.EstimatedHealth=b.Strength=health;
        if (b.Ammo<0 || b.Ammo>next.MaxAmmo) b.Ammo=next.MaxAmmo;
        b.PrimaryFacing.Set_ROT(next.ROT);
        b.SecondaryFacing.Set_ROT(next.Turret_Rate());
        b.IsCloakable=next.IsCloakable || b.CrateCloakable;
        if (unsigned(b.CurrentWeaponNumber)>=unsigned(next.WeaponCount)) b.CurrentWeaponNumber=0;
        if (b.CurrentTurretNumber>=next.TurretCount) b.CurrentTurretNumber=-1;
        b.GattlingValue=b.CurrentGattlingStage=0;
        YR::Common::Conversion::Engine::CommitLinks(change);
        if (GameExtensions::Modules::cargoWatchActive || GameExtensions::Modules::retirementActive)
            GameExtensions::Modules::CargoRetired(b.Fetch_ID());
        if (b.PluginOrder.batch || b.PluginOrder.delay>=0) GameExtensions::UpgradeWork::Cancel(b,false);
        ProductionIndex::Converted(b);
        GameExtensions::SelectedDisplay::UniqueConverted(b);
        if (owned) owner.Tracking_Add(&b);
        owner.Tracking_Active_Add(&b,true);
        if (!old->BombSight && next.BombSight) BombListInstance.AddDetector(&b);
        else if (old->BombSight && !next.BombSight) BombListInstance.RemoveDetector(&b);
        AresDefence::SyncLight(b);
        AresSW::ResetHover();
        owner.IsRecalcNeeded=true;
        if (b.IsSelected) GameExtensions::SelectionChanged();
        if (GameActive && b.IsDown) b.Mark(MARK_CHANGE);
        GameExtensions::Counters::Slots::ReconcileConvertedTarget(b);
        return true;
    }
    if (object.Fetch_RTTI()==RTTI_INFANTRY) {
        const auto& infantry=static_cast<const InfantryClass&>(object);
        // Both pending orders were authorized with the old type's rules.
        // Keep the original mission and its deadline until it ends or is cancelled.
        if (infantry.CaptureFrames || infantry.AutoDeployCell) return false;
    }
    if (object.Fetch_RTTI()==RTTI_UNIT) {
        auto& unit=static_cast<UnitClass&>(object);
        if (unit.BoardingRider>=0 || unit.LiftRequest>=0 || unit.LiftedUnit>=0 || unit.AutoDeployCell)
            return false;
    }
    // An in-place change must never strand an existing passenger or gunner.
    if (object.Cargo.Is_Something_Attached()) {
        auto* from=object.Techno_Type_Class();
        if (!from || from->PassengersBySize!=target.PassengersBySize || from->Gunner!=target.Gunner ||
            target.MaxPassengers<=0) return false;
        // Equal or wider unrestricted cabins need no walk. For a narrower
        // cabin or an explicit admission list, the previous type's limits do
        // not describe the actual riders. Verify this manifest once before
        // any mutation. A second roster cache would charge every cargo edit.
        const int count=object.Cargo.How_Many();
        if (count<=0 || (!target.PassengersBySize && count>target.MaxPassengers)) return false;
        if (from->MaxPassengers>target.MaxPassengers || from->SizeLimit>target.SizeLimit ||
            target.Passengers.Allowed.Any() || target.Passengers.Disallowed.Any()) {
            auto* rider=object.Cargo.Attached_Object();
            int used=0;
            for (int i=0;i<count;++i) {
                if (!rider || rider->Transporter!=&object || !rider->IsActive || rider->Strength<=0)
                    return false;
                const auto* kind=rider->Techno_Type_Class();
                if (!target.Passengers.Permits(kind) || !(kind->Size>=0 && kind->Size<=target.SizeLimit))
                    return false;
                if (target.PassengersBySize) {
                    if (kind->Size>target.MaxPassengers-used) return false;
                    used=int(double(used)+kind->Size); // Same accumulation as CargoClass::GetTotalSize.
                }
                auto* next=rider->Next;
                if (next && !next->Is_Foot()) return false;
                rider=static_cast<FootClass*>(next);
            }
            if (rider) return false;
        }
    }
    if (resetControl) {
        if (prior==&target || prior->MaxStrength<=0 || target.MaxStrength<=0 ||
            prior->Locomotor!=target.Locomotor || object.IsBeingWarpedOut() || object.IsWarpingIn() ||
            !GameExtensions::Battle::ControlReset(object,target,wanted.control,wanted.infinite)) return false;
        const YR::Common::Combat::Engine::Identity holder(&object);
        const auto* owner=object.House;
        auto* manager=object.CaptureManager;
        const int count=manager ? manager->ControlNodes.Count() : 0;
        const int capacity=wanted.infinite ? count : (std::min)(wanted.control,count);
        const int keep=GameExtensions::Battle::UnitRule(YR_B_RULE_KEEP_LINKS,object,nullptr,
            capacity,0,capacity,count,target.Fetch_Heap_ID());
        // Choose the first departure before conversion, then release in stock tail order.
        // Only validate departing links. Removing a retained index shifts the tail by one.
        auto valid=[&](int index) {
            const auto* node=manager->ControlNodes[index];
            return node && node->OriginalOwner && node->Unit && node->Unit->MindControlledBy==&object &&
                node->Unit->IsActive && !node->Unit->IsInLimbo && node->Unit->Strength>0 &&
                !node->Unit->DestructionSettled;
        };
        int first=count-1;
        if (count>keep) {
            if (!valid(first)) return false;
            if (keep>0)
                first=GameExtensions::Battle::UnitRule(YR_B_RULE_RELEASE_INDEX,object,
                    manager->ControlNodes[first]->Unit,first,0,first,count,keep);
            if (first<keep && !valid(first)) return false;
            for (int i=count-2;i>=keep+(first<keep);--i)
                if (!valid(i)) return false;
        }
        const bool slotOnly=!wanted.mind && GameExtensions::Counters::Slots::ControllerType(target);
        std::unique_ptr<CaptureManagerClass> prepared;
        if ((wanted.mind || slotOnly) && !manager) {
            try { prepared=std::make_unique<CaptureManagerClass>(&object,slotOnly ? 1 : wanted.control,wanted.infinite); }
            catch (...) { return false; }
        }
        if (!Convert(object,&target,ConversionPath::Checked,true)) return false;
        auto current=[&] {
            return holder.Matches(&object) && object.IsActive && !object.IsInLimbo && object.Strength>0 &&
                !object.DestructionSettled && object.House==owner && object.Techno_Type_Class()==&target &&
                object.CaptureManager==manager && (!manager || manager->Owner==&object);
        };
        if (!current()) return false;
        if (!manager) {
            object.CaptureManager=prepared.release();
            object.Wake_Tactical_Marker();
            return true;
        }
        while (manager->ControlNodes.Count()>keep) {
            const int last=manager->ControlNodes.Count()-1;
            const int index=last==count-1 ? first : last;
            if (!valid(index) || !manager->FreeUnit(manager->ControlNodes[index]->Unit) ||
                !current() || manager->ControlNodes.Count()!=last) return false;
        }
        if (wanted.mind || slotOnly) {
            manager->MaxControlNodes=slotOnly ? 1 : wanted.control;
            manager->InfiniteMindControl=wanted.infinite;
        } else {
            object.CaptureManager=nullptr;
            delete manager;
        }
        return true;
    }
#endif
    return Convert(object, &target, ConversionPath::Checked);
}

void AresConversion::Read(CCINIClass const &ini, TechnoTypeClass const &type)
{
    if (type.Fetch_RTTI() == RTTI_BUILDINGTYPE) return;
    ReadTarget(ini, type, "Promote.VeteranType", Veteran);
    ReadTarget(ini, type, "Promote.EliteType", Elite);
    VeteranExperience = ini.Get_Float(type.Name(), "Promote.VeteranExperience", VeteranExperience);
    EliteExperience = ini.Get_Float(type.Name(), "Promote.EliteExperience", EliteExperience);
    if (type.Fetch_RTTI() == RTTI_UNITTYPE) ReadTarget(ini, type, "Convert.Deploy", Deploy);
    ReadTarget(ini, type, "Convert.Water", Water);
    ReadTarget(ini, type, "Convert.Land", Land);
    ReadTarget(ini, type, "Convert.Script", Script);
}

void AresConversion::Detach(AbstractClass const *target)
{
    if (Veteran == target) Veteran = nullptr;
    if (Elite == target) Elite = nullptr;
    if (Deploy == target) Deploy = nullptr;
    if (Water == target) Water = nullptr;
    if (Land == target) Land = nullptr;
    if (Script == target) Script = nullptr;
}

void AresConversion::Swizzle()
{
    Swizzle_Pointer(&Veteran);
    Swizzle_Pointer(&Elite);
    Swizzle_Pointer(&Deploy);
    Swizzle_Pointer(&Water);
    Swizzle_Pointer(&Land);
    Swizzle_Pointer(&Script);
}

void AresConversion::CRC(CRCEngine &crc) const
{
    crc(Veteran ? Veteran->Fetch_Heap_ID() : -1);
    crc(Elite ? Elite->Fetch_Heap_ID() : -1);
    crc(Deploy ? Deploy->Fetch_Heap_ID() : -1);
    crc(Water ? Water->Fetch_Heap_ID() : -1);
    crc(Land ? Land->Fetch_Heap_ID() : -1);
    crc(Script ? Script->Fetch_Heap_ID() : -1);
    crc(VeteranExperience);
    crc(EliteExperience);
}

bool Ares_Convert_Promotion(TechnoClass &object)
{
    auto const *from = object.Techno_Type_Class();
    if (!from) return false;
    auto const &settings = from->Conversion;
    const int rank = object.Veterancy.Remaining_Levels();
    if (rank > 1 || !Convert(object, rank ? settings.Veteran : settings.Elite)) return false;
    const double delta = rank ? settings.VeteranExperience : settings.EliteExperience;
    if (delta != 0.0) {
        const double value = object.Veterancy.Experience + delta;
        object.Veterancy.Experience = static_cast<float>(value <= 0 ? 0 : value < Rule->VeteranCap ? value : Rule->VeteranCap);
    }
    return true;
}

bool Ares_Convert_Script(TechnoClass &object)
{
    auto const *from = object.Techno_Type_Class();
    return from && Convert(object, from->Conversion.Script);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool Ares_Can_Convert_Deploy(const UnitClass &unit)
{
    if (!unit.Class) return false;
    const auto* target=unit.Class->Conversion.Deploy;
    AresManagerChange managers;
    return target && target!=unit.Class && managers.Prepare(unit,*unit.Class,*target);
}
#endif

bool Ares_Convert_Deploy(UnitClass &unit)
{
    if (!unit.Deployed || !unit.Class || !unit.Class->IsSimpleDeployer || !unit.Class->Conversion.Deploy) return false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (unit.WarpingOut) return false;
#endif
    const int before=unit.Ammo;
    const auto* view=GameExtensions::RuleViews::Type(unit.Class);
    const int delta=view ? view->ammoDeploy.delta : 0;
    const bool apply=!unit.DeployAmmoApplied;
    const YR::Common::Combat::Engine::Identity identity(&unit);
    const bool converted=Convert(unit,unit.Class->Conversion.Deploy,ConversionPath::Deploy);
    if (!identity.Matches(&unit)) return converted;
    if (apply) GameExtensions::RuleViews::ApplyDeploymentAmmo(unit,before,delta);
    if (converted) unit.Deployed=false;
    return converted;
}

bool Ares_Convert_Terrain(FootClass &object)
{
    auto const &settings = object.Techno_Type_Class()->Conversion;
    if (object.IsInLimbo || (!settings.Water && !settings.Land)) return false;
    auto *cell = object.Get_Cell_Ptr();
    if (!cell) return false;
    const auto land = cell->Land_Type();
    const bool water = !object.IsOnBridge && (land == LAND_WATER || land == LAND_BEACH);
    return Convert(object, water ? settings.Water : settings.Land);
}
