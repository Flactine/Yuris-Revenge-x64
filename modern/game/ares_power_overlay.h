// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/common_presentation.h"
#include "building.h"
#include "rules.h"
#include "shapeset.h"

namespace YR::PowerOverlay {

// BuildingTypeClass::Init resolves these two references once per theater.
// Even unloaded SHP references have the frame count in their common header.
struct Markers {
    ShapeSet const *wrench = nullptr;
    ShapeSet const *power = nullptr;

    template<class Emit>
    void Draw(Point2D center, unsigned tick, int period, Emit emit) const
    {
        const auto frame = [=](const ShapeSet* shape) { return Common::LocalFrame(shape, tick, period); };
        // Ares offsets apply only when the viewer actually sees both shapes.
        if (wrench) emit(wrench, frame(wrench), power ? center - Point2D(7, 7) : center);
        if (power) emit(power, frame(power), wrench ? center + Point2D(18, 18) : center);
    }
};

inline Markers Select(BuildingClass const &b, HouseClass const *viewer, bool observer, RulesClass const &rules)
{
    Markers result;
    // IsPoweredOn also reflects automatic outages and EMP. Only IsOn
    // represents the switch, and temporal displacement can clear it too.
    const bool offline = !b.IsOn && rules.TogglePowerAllowed && (observer || (viewer && viewer == b.House));
    if ((!offline && !b.IsRepairing) || b.IsBeingWarpedOut() || b.IsWarpingIn()) return result;
    if (offline) {
        auto *shape = static_cast<ShapeSet const *>(BuildingTypeClass::PowerOffShapes);
        if (shape && shape->Get_Count() > 0) result.power = shape;
    }
    if (b.IsRepairing && (observer || (b.House && viewer &&
        (b.House->Is_Ally(viewer) || (rules.EnemyWrench && b.Cloak != CLOAKED))))) {
        auto *shape = static_cast<ShapeSet const *>(BuildingTypeClass::WrenchShapes);
        if (shape && shape->Get_Count() > 0) result.wrench = shape;
    }
    return result;
}

} // namespace YR::PowerOverlay
