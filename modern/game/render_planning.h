// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include "ecs/battle_view.h"

class ShapeSet;
namespace YR::Display {
// The native waypoint icon always comes from MOUSE.SHA even if an
// extension owns the live cursor sheet. Neither is loaded by a draw call.
const ShapeSet* WaypointArt() noexcept;
struct PlanningPass {
    ECS::BattleView viewer;
    int tick{};
    bool accepted{}, extra{};
};
void Draw_Planning_Focus(PlanningPass pass);
// Diagnostics for the game-linked checks. The counters never drive simulation.
struct PlanningTotals {
    std::uint64_t samples{}, visits{}, masked{}, paths{}, nodes{}, fallbacks{}, invalidated{};
    std::uint64_t sharedEnds{}, memberBuilds{}, memberHits{};
};
inline thread_local PlanningTotals planningTotals;
// One time sample for all parallel strips of the same dashed line.
PlanningPass Draw_Planning_Overlay(unsigned clock);
} // namespace YR::Display
