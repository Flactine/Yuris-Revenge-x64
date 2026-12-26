// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace GameInput {
// The bits describe blocked edges (N=1, E=2, S=4, W=8). Ares names
// describe the remaining directions. Return logical cursor IDs so that
// [MouseCursors] can override the stock frames, rates and hotspots.
inline constexpr MouseType CoastCursor(unsigned blocked) noexcept
{
    switch (blocked) {
    case 1:  return MouseType(62); // ScrollESW
    case 3:  return MouseType(63); // ScrollSW
    case 2:  return MouseType(64); // ScrollNSW
    case 6:  return MouseType(65); // ScrollNW
    case 4:  return MouseType(66); // ScrollNEW
    case 12: return MouseType(67); // ScrollNE
    case 8:  return MouseType(68); // ScrollNES
    case 9:  return MouseType(69); // ScrollES
    default: return MouseType(61); // Scroll, also for fully constrained axes
    }
}
}
