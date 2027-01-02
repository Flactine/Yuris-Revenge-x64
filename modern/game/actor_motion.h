// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_view.h"
#include "common_object.h"
#include "ecs/render_motion.h"
#include "tactical.h"
#include "_tactica.h"

namespace YR::Display {
// Neither visibility nor audience is inferred from the existence of a
// segment. The tactical walk owns admission, the game thread owns sealing.
inline bool MotionCandidate(const TechnoClass& actor) noexcept
{
    return PlayerPtr && actor.House == PlayerPtr && actor.IsActive && actor.IsVisible &&
        !actor.IsInLimbo && actor.Strength > 0 && !actor.IsInTransport && !actor.Transporter &&
        !actor.BeingWarpedOut && !actor.WarpingOut && actor.Cloak == UNCLOAKED;
}

inline bool MotionEndpoint(ECS::RenderMotion::Slot& slot, std::uint64_t generation) noexcept
{
    const auto* actor = Common::Resolve({generation, slot.id, RTTIType(slot.kind), slot.registration}).object;
    if (!actor || !MotionCandidate(*actor) || actor->IsOnBridge != slot.bridge) return false;
    const auto& end = slot.segment.to;
    const auto& p = actor->Position;
    if (p.X != end.x || p.Y != end.y || p.Z != end.z) return false;
    if (slot.commands.queued && TacticalMap) {
        const auto a = slot.segment.from;
        const auto start = TacticalMap->Coord_To_Pixel_Absolute(Coord(a.x, a.y, a.z));
        const auto finish = TacticalMap->Coord_To_Pixel_Absolute(p);
        slot.shiftX = finish.X - start.X;
        slot.shiftY = finish.Y - start.Y;
    }
    return true;
}
} // namespace YR::Display
