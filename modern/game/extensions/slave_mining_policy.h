// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace GameExtensions::Counters {
// States zero and six remain native spawn/respawn states. Waiting survives
// a missing provider so a hidden worker cannot be spawned or settled twice.
constexpr bool OwnsSlaveMining(int state,bool enabled,bool waiting) noexcept {
    return waiting || (enabled && state>=1 && state<=5);
}
}
