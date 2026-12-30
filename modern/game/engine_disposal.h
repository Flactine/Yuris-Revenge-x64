// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "engine_scenario.h"
#include "ecs/cell_signals.h"
#include "ecs/ordered_pass.h"
#include "ecs/variable_clocks.h"
#include "building_index.h"
#include "production_index.h"
#include "ares_sw.h"
#include "ares_radar_jam.h"
#include "ares_bounty.h"

namespace YR::Common::Engine {
// Bind derived-state retirement to the actual deletion of the object tables.
// Random-map regeneration and shutdown can bypass Clear_Scenario. A failed
// load also needs the same reset before disposing disconnected child records.
class WorldDisposal final {
    const MapDisposal disposal;
public:
    static void ClearIndices() {
        YR::ECS::DiskPass::Cleared();
        YR::ECS::TagPass::Cleared();
        YR::ECS::TeamPass::Cleared();
        YR::ECS::CellSignals::Clear();
        YR::ECS::VariableClocks::Invalidate();
        BuildingIndex::Clear();
        ProductionIndex::Clear();
        AresSW::ResetHover();
        AresRadarJam::Clear();
        AresBounty::Clear();
    }

    WorldDisposal() { ClearIndices(); }
};
}
