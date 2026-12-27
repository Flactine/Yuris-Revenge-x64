// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "render_api.h"
#include <cstdint>

namespace GameExtensions::Rendering {
// A zero range is silent. Scheduling follows a rendered flash, never a
// simulated weapon, and uses real milliseconds regardless of game speed.
struct ThunderCue { unsigned metres{}, index{}; };
ThunderCue UpdateSky(unsigned tick, unsigned theater, std::uint64_t now) noexcept;
bool KineticRound(const char* weapon) noexcept;
void EmitImpact(YR_ImpactV1 event) noexcept;
} // namespace GameExtensions::Rendering
