// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <xmmintrin.h>

namespace YR {
// The x64 executable deliberately starts with _RC_CHOP, unlike the
// original spawner DLL. Repair only rounding, DAZ and FTZ when a driver
// or other external code on the game thread changes them.
inline void RestoreSimulationFP() noexcept
{
    constexpr unsigned controls = _MM_ROUND_MASK | _MM_FLUSH_ZERO_MASK | 0x0040u;
    const unsigned state = _mm_getcsr();
    if ((state & controls) != _MM_ROUND_TOWARD_ZERO)
        _mm_setcsr((state & ~controls) | _MM_ROUND_TOWARD_ZERO);
}
}
