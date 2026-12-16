// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "always.h"
#include "geometry.h"
#include "_rules.h"
#include "globals.h"
#include "anim.h"
#include "building.h"
#include "builtype.h"
#include "capmgr.h"
#include "house.h"
#include "game/engine_lifetime.h"
#include "rules.h"
#include "techno.h"
#include "techtype.h"
#include "warhead.h"
#include <climits>

namespace {
int SaturateTime(double frames)
{
    return frames > 0 ? (frames >= INT_MAX ? INT_MAX : static_cast<int>(frames)) : 0;
}
}

int WarheadTypeClass::Warp_Time(int strength, int maximum) const
{
    if (maximum <= 0) return 0;
    const int bounded = strength < 0 ? 0 : strength < maximum ? strength : maximum;
    return SaturateTime((maximum - (maximum - bounded) * TemporalHealthFactor) * 10.0);
}

int WarheadTypeClass::Deployed_Damage(int amount) const
{
    if (Uses_Relative_Damage()) return amount;
    const double adjusted = amount * DeployedDamage;
    return adjusted <= INT_MIN ? INT_MIN : adjusted >= INT_MAX ? INT_MAX : static_cast<int>(adjusted);
}

bool TechnoClass::Immune_To_Berserk() const
{
    const auto *type = Techno_Type_Class();
    return type->ImmuneToBerserk < 0 ? type->ImmuneToPsionics || Has_Ability(ABILITY_PSIONICS_IMMUNE)
                                    : type->ImmuneToBerserk != 0;
}

int TechnoClass::Berserk_Delay(int frames) const
{
    const auto multiplier = Techno_Type_Class()->BerserkROFMultiplier;
    return SaturateTime(frames * (multiplier < 0 ? Rule->BerserkROFMultiplier : multiplier));
}

bool WarheadTypeClass::Can_Take_Control(TechnoClass const &target, HouseClass const *owner) const
{
    if (!MindControl || !PermanentControl || !owner || !target.House || !target.IsActive ||
        target.IsInLimbo || target.Strength <= 0 || target.House == owner ||
        target.IsIronCurtained() || target.IsBeingWarpedOut() ||
        (target.BunkerLinkedItem && target.Fetch_RTTI() == RTTI_UNIT) ||
        target.CurrentMission == MISSION_CONSTRUCTION || target.CurrentMission == MISSION_DECONSTRUCTION) return false;
    const auto *type = target.Techno_Type_Class();
    return type && !type->ImmuneToPsionics && !target.Has_Ability(ABILITY_PSIONICS_IMMUNE)
        && Affects_House(owner, target.House);
}

bool WarheadTypeClass::Take_Control(TechnoClass &target, HouseClass *owner) const
{
    if (!Can_Take_Control(target, owner)) return false;
    // Permanent control consumes no node. Free any previous temporary controller
    // before ownership changes, including the case where that restores our house.
    if (auto *controller = target.MindControlledBy) {
        if (controller->CaptureManager) controller->CaptureManager->FreeUnit(&target);
        if (!target.IsActive || target.Strength <= 0) return false;
    }
    YR::Common::Engine::OwnerTransfer transfer(target, owner, YR::Common::OwnerReason::PermanentControl);
    if (target.House != owner && !target.Captured(owner, true)) return false;
    if (!target.IsActive || target.House != owner) return false;
    target.MindControlledBy = nullptr;
    target.MindControlledByHouse = nullptr;
    target.OriginallyOwnedByHouse = nullptr;
    target.MindControlledByAUnit = true;
    target.QueueMission(MISSION_GUARD, false);
    if (target.MindControlRingAnim) {
        target.MindControlRingAnim->Delete_Me();
        target.MindControlRingAnim = nullptr;
    }
    if (Rule->PermaControlledAnimationType) {
        const bool building = target.Fetch_RTTI() == RTTI_BUILDING;
        const int z = building ? static_cast<BuildingClass &>(target).Class->ZHeight * LEVEL_LEPTON_H
                               : target.Techno_Type_Class()->MindControlRingOffset;
        const Coord pos = target.PositionCoord + Coord(0, 0, z);
        auto *ring = new AnimClass(Rule->PermaControlledAnimationType, pos, 0, 1, ShapeFlags_Type(0x600), 0, false);
        target.MindControlRingAnim = ring;
        if (ring) {
            ring->Attach_To(&target);
            if (building) ring->ZAdjust = -1024;
        }
    }
    transfer.Commit();
    return true;
}
