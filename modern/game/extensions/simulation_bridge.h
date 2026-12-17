// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "simulation_api.h"

namespace GameExtensions::SimulationBridge {
const YR_SimulationV1* Service() noexcept;
// Host-only. Call directly inside a matched deterministic observer, with
// a callback chosen by that observer, never by a local extension request.
bool Invoke(YR_SimulationCallbackV1 callback, void* context) noexcept;
}
