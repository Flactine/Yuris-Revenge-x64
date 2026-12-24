// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scenario_commands_api.h"
#include "local_events_api.h"

namespace GameExtensions::SimulationBridge {
bool Authorized(uint64_t token) noexcept;
bool WatchLocal(uint32_t,YR_LocalCallbackV1,void*) noexcept;
const YR_SimulationV1* Service() noexcept;
const YR_EffectCommandsV1* Effects() noexcept;
const YR_ScenarioVariablesV1* Variables() noexcept;
// Host-only. Call directly inside a matched deterministic observer, with
// a callback chosen by that observer, never by a local extension request.
bool Invoke(YR_SimulationCallbackV1 callback, void* context) noexcept;
}
