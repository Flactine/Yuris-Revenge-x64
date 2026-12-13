// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "building.h"
#include "builtype.h"
#include "house.h"
#include "rules.h"
#include "_rules.h"

namespace YR::TogglePower {
inline bool Eligible(BuildingClass const &b)
{
    if (!b.Class || !b.IsActive || b.IsInLimbo || !b.IsDown || b.Strength <= 0 ||
        b.EMPLockRemaining || b.IsBeingWarpedOut() || b.IsWarpingIn() ||
        b.Class->IsFirestormWall || !b.Class->IsCanTogglePower ||
        !(b.Class->Drain > 0 || b.Class->IsPowered)) return false;
    const auto mission = b.Get_Mission();
    return mission != MISSION_CONSTRUCTION && mission != MISSION_DECONSTRUCTION &&
        b.MissionQueue != MISSION_DECONSTRUCTION;
}

// Simulation checks must depend on the event sender, never the local PlayerPtr.
inline bool CanToggle(HouseClass const *sender, BuildingClass const *b)
{
    return Rule && Rule->TogglePowerAllowed && sender && !sender->IsDefeated &&
        b && b->House == sender && Eligible(*b);
}

inline bool CanClick(HouseClass const *player, ObjectClass *object, bool observer)
{
    if (observer || !object || object->RTTI != RTTI_BUILDING) return false;
    auto *b = static_cast<BuildingClass *>(object);
    return CanToggle(player, b) && !b->IsFogged && b->CanBeSelected() && !b->IsStrange();
}
}
