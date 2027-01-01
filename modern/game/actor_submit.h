// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ecs/marker_run.h"
#include <cstdint>

namespace YR::Display {
class BattlePresentTail;
struct SpriteDraw;

// Cross-tick work is purely geometric. No authoritative actor state or
// sprite binding is carried from one status pass to the next.
struct MarkerCommandTotals {
    std::uint64_t prepared{}, recorded{}, reused{}, horizontal{}, diagonal{}, partial{}, paced{};
};
inline thread_local MarkerCommandTotals markerCommandTotals;
struct ActorCommandTotals {
    std::uint64_t shapes{}, rows{}, rle{}, raw{}, shadows{}, blends{}, depthPlanes{}, boundRows{}, bytes{};
};
inline thread_local ActorCommandTotals actorCommandTotals;
inline thread_local bool collectingActorCommands{};
void Prepare_Actor_Commands(const BattlePresentTail& previous) noexcept;
void Prepare_Paced_Actor_Commands(const BattlePresentTail& current) noexcept;
int Queue_Marker_Run(const SpriteDraw& first, ECS::MarkerRun run);
} // namespace YR::Display
