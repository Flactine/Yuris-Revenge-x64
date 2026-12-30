// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "effect_turn.h"
#include <cstdint>

class WaveClass;
namespace YR::ECS::WaveTurn {
using Advance = EffectTurn<WaveClass,true>;
using Impact = EffectTurn<WaveClass>;
inline void Retire(WaveClass* wave) {
    Advance::Retire(wave);
    Impact::Retire(wave);
}

// The native wave samples its center and at most one edge between 0 and
// 1 inclusive. Keep the original floating-point step and traversal order.
// Only the admission test is hashed; it never supplies the damage order.
inline constexpr float Step = 0.05f;
inline constexpr int MaxCells = 2 * (1 + int(1.0 / double(Step) + .5));
static_assert(MaxCells == 42);
class CellSet final {
    std::uint32_t keys[64]{};
    int count{};
public:
    bool First(int x, int y) noexcept {
        if (count == MaxCells) return false;
        const auto key = 1u + std::uint32_t(x) + (std::uint32_t(y)<<16);
        auto index = (key*2654435769u)>>26;
        while (keys[index]) {
            if (keys[index] == key) return false;
            index = (index+1)&63;
        }
        keys[index] = key;
        ++count;
        return true;
    }
};
}
