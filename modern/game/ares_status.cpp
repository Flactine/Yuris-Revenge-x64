// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "ares_triggers.h"
#include "geometry.h"
#include "ares_status.h"
#include "extensions/yrpp_b_native.h"
#include "extensions/yrpp_a.h"
#include "ares_hijack.h"
#include "ares_conversion.h"
#include "game/engine_lifetime.h"
#include "game/engine_combat.h"
#include "globals.h"
#include "_rules.h"
#include "rules.h"
#include "aircraft.h"
#include "airctype.h"
#include "capmgr.h"
#include "anim.h"
#include "ccrand.h"
#include "scheme.h"
#include "building.h"
#include "builtype.h"
#include "cell.h"
#include "house.h"
#include "houstype.h"
#include "scenario.h"
#include "side.h"
#include "slavemgr.h"
#include "team.h"
#include "voc.h"
#include "vox.h"
#include "warhead.h"

namespace AresStatus {
void Promotion(TechnoClass &object, bool silent)
{
    const int rank = YR::Common::Combat::ReadStatus(object).remainingLevels;
    const int previous = object.CurrentRanking;
    if (previous == rank) return;
    object.CurrentRanking = rank;
    if (previous < 0) return;
    auto const *type = object.Techno_Type_Class();
    if (!type) return;
    if (type->PromotePassengers) {
        for (auto *p = object.Cargo.Attached_Object(); p;) {
            auto *next = p->Next && p->Next->Is_Foot() ? static_cast<FootClass *>(p->Next) : nullptr;
            if (p->Techno_Type_Class()->IsTrainable) {
                if (p->CurrentRanking < 0) p->CurrentRanking = p->Veterancy.Remaining_Levels();
                p->Veterancy = object.Veterancy;
                Promotion(*p, true);
            }
            p = next;
        }
    }
    if (rank >= previous || rank < 0 || rank > 1) return;
    if (!silent) {
        const int flash = type->PromotionFlash[rank];
        object.Flashing.FlashCount = flash >= 0 ? flash : rank ? Rule->VeteranFlashTimer : Rule->EliteFlashTimer;
        if (object.House && object.House->Is_Player_Control()) {
            const int sound = type->PromotionSounds[rank] == -2 ?
                (rank ? Rule->UpgradeVeteranSound : Rule->UpgradeEliteSound) : type->PromotionSounds[rank];
            if (sound >= 0) VocClass::PlayAt(sound, object.Transporter ? object.Transporter->PositionCoord : object.PositionCoord);
            const int voice = type->PromotionVoices[rank];
            if (voice == -2) VoxClass::Play("EVA_UnitPromoted");
            else if (voice >= 0) VoxClass::PlayIndex(voice);
        }
    }
    GameExtensions::Battle::RankAnimation(object,previous,rank,silent);
    Ares_Convert_Promotion(object);
    // Experience offsets can change the final rank. Do not chain promotions next tick.
    object.CurrentRanking = object.Veterancy.Remaining_Levels();
}

static HouseClass *Recipient(WarheadTypeClass::DriverHouse kind)
{
    using Kind = WarheadTypeClass::DriverHouse;
    const int side = kind == Kind::Civilian ? (int)SideClass::From_Name("Civilian") : -1;
    HouseClass *fallback = nullptr;
    for (int i = 0; i < Houses.Count(); ++i) {
        auto *h = Houses[i];
        if (!h || !h->Class) continue;
        if (!_stricmp(h->Class->IniName, "Special")) {
            if (kind == Kind::Special) return h;
            fallback = h;
        }
        if (kind == Kind::Neutral && !_stricmp(h->Class->IniName, "Neutral")) return h;
        if (kind == Kind::Civilian && side >= 0 && h->Class->Side == side) return h;
    }
    return fallback;
}

static void Evacuate(FootClass &vehicle, TechnoClass *source, bool passive)
{
    if (!vehicle.Cargo.Is_Something_Attached()) return;
    const auto &type = *vehicle.Techno_Type_Class();
    const auto flags = GameExtensions::Modules::Survivors(type);
    const bool keep = passive && (flags & YR_DRIVER_KEEP_PASSENGERS);
    const bool kill = (flags & YR_DRIVER_KILL_PASSENGERS)!=0;
    bool driver = AresHijack::RequiresOperator(type);
    if (keep) {
        if (auto *p = vehicle.Cargo.Detach_Operator(type)) {
            const YR::Common::Engine::UnloadScope unloading(p);
            if (type.Gunner && !vehicle.Cargo.How_Many()) vehicle.RemoveGunner(p);
            p->Transporter = nullptr;
            if (type.OpenTopped) vehicle.ExitedOpenTopped(p);
            p->RegisterDestruction(source);
            p->Delete_Me();
        }
        return;
    }
    while (vehicle.Cargo.Is_Something_Attached()) {
        auto *p = vehicle.RemoveFirstPassenger();
        if (!p) break;
        const YR::Common::Engine::UnloadScope unloading(p);
        p->Transporter = nullptr;
        if (type.OpenTopped) vehicle.ExitedOpenTopped(p);
        const bool operatorLoss = driver && AresHijack::IsOperator(type, *p->Techno_Type_Class());
        if (operatorLoss) {
            driver = false;
        } else if (!kill) {
            const bool airborne = vehicle.Get_Height_AGL() > LEVEL_LEPTON_H * 2;
            p->IsOnBridge = vehicle.IsOnBridge;
            const auto pos = vehicle.PositionCoord;
            ++ScenarioInit;
            const bool released = airborne ? p->Paradrop(pos) : p->Unlimbo(pos, DIR_N);
            --ScenarioInit;
            if (released) {
                if (!p->IsActive) continue;
                p->Assign_Target(nullptr);
                if (!airborne) p->Scatter(COORD_NONE, true);
                p->QueueMission(MISSION_GUARD, true);
                continue;
            }
        }
        p->RegisterDestruction(kill && !operatorLoss ? nullptr : source);
        p->Delete_Me();
    }
}

static bool Transfer(TechnoClass &object, WarheadTypeClass const *effect, TechnoClass *source, HouseClass *owner)
{
    const auto kind = object.Fetch_RTTI();
    if ((kind != RTTI_UNIT && kind != RTTI_AIRCRAFT) || !object.House || !object.IsActive ||
        object.IsInLimbo || object.Strength <= 0 || object.DriverKilled || object.IsSinking ||
        object.IsCrashing || object.IsBeingWarpedOut() || object.IsIronCurtained()) return false;
    auto &vehicle = static_cast<FootClass &>(object);
    const auto *type = object.Techno_Type_Class();
    if (!type || type->MaxStrength <= 0 || type->Organic || type->Natural || object.Has_Ability(ABILITY_PROTECTED_DRIVER)) return false;
    if (kind == RTTI_AIRCRAFT && (static_cast<AircraftTypeClass const *>(type)->IsAirportBound || type->Dock.Count())) return false;
    if (object.IsTethered && kind == RTTI_UNIT) {
        auto *link = object.FUN_0065AD30(0);
        if (link && link->Fetch_RTTI() == RTTI_BUILDING && static_cast<BuildingClass *>(link)->Class->IsWeaponsFactory) return false;
    }
    const double health = object.Get_Health_Ratio();
    const double limit = type->DriverMinHealth >= 0 ? type->DriverMinHealth : type->ProtectedDriver ? 0.0 : 1.0;
    if (health > limit || (effect && (health > effect->DriverBelow || effect->DriverChance <= 0))) return false;
    if (effect) owner = Recipient(effect->DriverOwner);
    if (!owner || owner == object.House) return false;
    if (effect && effect->DriverChance < 1.0 && Scen->RandomNumber(1, 1000000) > effect->DriverChance * 1000000) return false;

    if (object.MindControlledBy && object.MindControlledBy->CaptureManager)
        object.MindControlledBy->CaptureManager->FreeUnit(&object);
    if (object.CaptureManager) object.CaptureManager->FreeAll();
    object.MindControlledBy = nullptr;
    if (object.MindControlRingAnim) {
        object.MindControlRingAnim->Delete_Me();
        object.MindControlRingAnim = nullptr;
    }
    object.MindControlledByHouse = nullptr;
    object.MindControlledByAUnit = false;
    vehicle.Remove_From_Team();
    Evacuate(vehicle, source, owner->Class->IsMultiplayPassive);
    // Captured would otherwise transfer the linked slaves before releasing them.
    if (object.SlaveManager) {
        object.SlaveManager->Killed(source);
        object.SlaveManager->SetOwner(&object);
    }
    if (object.House != owner && !object.Captured(owner, true)) return false;
    if (!object.IsActive) return false;
    AresHijack::Clear(object);
    if (effect && effect->RemoveDriverVeterancy) {
        object.Veterancy.Experience = 0;
        object.CurrentRanking = object.Veterancy.Remaining_Levels();
    }
    object.DriverKilled = owner->Class->IsMultiplayPassive;
    if (object.DriverKilled) {
        if (!object.Deactivated && vehicle.Locomotion != nullptr) object.Deactivate();
        // Deactivate may be skipped (already offline) or refused at a dock.
        // Queuing alone leaves a moving unit's current and suspended orders intact.
        object.SuspendedMission = MISSION_NONE;
        object.SuspendedTarCom = vehicle.SuspendedNavCom = nullptr;
        vehicle.Clear_Navigation_List();
        vehicle.IsNavQueueLoop = false;
        vehicle.RouteQueue.Clear();
        if (vehicle.CurrentPath != PATH_NONE) vehicle.Set_Waypoint_Path(PATH_NONE, 0);
        if (object.CurrentMission != MISSION_HARMLESS || object.MissionQueue != MISSION_NONE ||
            object.TarCom || vehicle.NavCom || object.ArchiveTarget) object.Guard();
    }
    if (object.Tag) AresTriggers::Pair(object, 68, source ? source->House : nullptr, source);
    return true;
}

bool RemoveDriver(TechnoClass &object, HouseClass *owner)
{
    return Transfer(object, nullptr, nullptr, owner ? owner : Recipient(WarheadTypeClass::DriverHouse::Special));
}

bool Neutralize(TechnoClass &object, WarheadTypeClass const &effect, TechnoClass *source)
{
    return effect.KillDriver && Transfer(object, &effect, source, nullptr);
}

void TeamAction(FootClass *member, int action, int duration)
{
    if ((action == 69 || action == 70) && duration < 0) return;
    auto *owner = action == 66 && member ? Recipient(WarheadTypeClass::DriverHouse::Special) : nullptr;
    if (action == 66 && !owner) return;
    while (member) {
        auto *next = member->Member; // Losing a driver can detach this member.
        if (action == 66) Transfer(*member, nullptr, nullptr, owner);
        else if (action == 68) Ares_Convert_Script(*member);
        else if (action == 69 || action == 70) {
            auto &timer = action == 69 ? member->SonarLock : member->WeaponLock;
            if (!duration || duration > (int)timer) timer = duration;
            if (action == 69 && duration && (member->Cloak == CLOAKED || member->Cloak == CLOAKING))
                member->Do_Uncloak();
        }
        member = next;
    }
}
}

bool AnimTypeClass::Makes_Infantry() const
{
    // Only the last animation in a Next= chain can spawn infantry. Follow
    // those links only, bounded by the type count to reject cyclic chains.
    auto const *anim = this;
    if (anim->Next) {
        int remaining = AnimTypes.Count();
        do {
            if (--remaining <= 0) return false;
            anim = anim->Next;
        } while (anim->Next);
    }
    return anim->MakeInfantry >= 0 && anim->MakeInfantry < Rule->AnimToInfantry.Count();
}

// X082: the firing animation has no victim. Resolve explicit spawn owners
// before its first draw/expiry, while leaving attachment/world position alone.
void AnimClass::Set_Firing_Owner(HouseClass* firer,int kind,bool remap)
{
    using Kind=WarheadTypeClass::DriverHouse;
    switch (kind) {
        case 0:case 1:case 2:Owner=firer;break;
        case 3:Owner=AresStatus::Recipient(Kind::Civilian);break;
        case 4:Owner=AresStatus::Recipient(Kind::Special);break;
        case 5:Owner=AresStatus::Recipient(Kind::Neutral);break;
        case 6:Owner=Houses.Count() ? Houses[Random_Pick(0,Houses.Count()-1)] : nullptr;break;
        default:return;
    }
    FiringOwnerResolved=Owner!=nullptr;
    if (remap && Owner && !Owner->IsDefeated && int(Owner->Scheme)>=0 &&
        int(Owner->Scheme)<ColorSchemes.Count() && ColorSchemes[Owner->Scheme])
        LightConvert=ColorSchemes[Owner->Scheme]->Converter;
}

void AnimClass::Set_Infantry_Owner(HouseClass *killer, HouseClass *victim, HouseClass *invoker, bool remap)
{
    using Choice = AnimTypeClass::InfantryOwner;
    using Kind = WarheadTypeClass::DriverHouse;
    if (!Type) return;
    switch (Type->MakeInfantryOwner) {
        case Choice::Killer: Owner = killer; break;
        case Choice::Victim: Owner = victim; break;
        case Choice::Civilian: Owner = AresStatus::Recipient(Kind::Civilian); break;
        case Choice::Special: Owner = AresStatus::Recipient(Kind::Special); break;
        case Choice::Neutral: Owner = AresStatus::Recipient(Kind::Neutral); break;
        case Choice::Random: Owner = Houses.Count() ? Houses[Random_Pick(0, Houses.Count() - 1)] : nullptr; break;
        default: {
            // Keep the invoker for cosmetic deaths, but do not replace the
            // animation palette with its unit colors unless infantry spawn.
            Owner = invoker;
            const bool spawns = (!Owner || remap) && Type->Makes_Infantry();
            if (!Owner && spawns) Owner = AresStatus::Recipient(Kind::Neutral);
            if (!remap || !spawns) return;
            break;
        }
    }
    if (Owner && int(Owner->Scheme) >= 0 && int(Owner->Scheme) < ColorSchemes.Count() && ColorSchemes[Owner->Scheme])
        LightConvert = ColorSchemes[Owner->Scheme]->Converter;
}
