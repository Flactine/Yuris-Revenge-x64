// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "move.hh"
#include "facing.hh"

namespace YR::ECS {
// One live admission result. Only the price tables are shared. A cell's
// occupants, reservation and bridge observations expire with this edge.
struct AStarEdge {
    static constexpr float BaseCosts[MOVE_COUNT]{1.0f,1000.0f,1.0f,1.0f,60.0f,20.0f,8.0f,10000.0f};
    static constexpr float DirectionCosts[FACING_COUNT]{0.001f,0.005f,0.002f,0.006f,0.003f,0.007f,0.004f,0.008f};
    static_assert(MOVE_COUNT == 8 && FACING_COUNT == 8);

    enum class Traffic { Free, Blocked, Hard };
    MoveType admission;
    Traffic traffic = Traffic::Free;
    bool predicted = false;
    float bridge = 1.0f;

    static constexpr Traffic Moving(bool clear, bool avoiding, bool hard) {
        return hard ? Traffic::Hard : avoiding || !clear ? Traffic::Blocked : Traffic::Free;
    }
    constexpr float Cost() const {
        float value = BaseCosts[admission];
        if (admission == MOVE_MOVING_BLOCK && traffic != Traffic::Free)
            value = traffic == Traffic::Hard ? 1000.0f : 4.0f;
        if (predicted) value *= 4.0f;
        return value * bridge;
    }
    // Local flow integrates the same bias in thousandths of a cell.
    static constexpr unsigned Flow(int direction) {
        return 1000u + unsigned(DirectionCosts[direction & 7] * 1000 + 0.5f);
    }
    // The engine promotes a rounded float to double before applying the
    // multiplier and direction bias. Retain the final narrowing boundary.
    static constexpr float Score(double cost, float scale, FacingType direction) {
        return static_cast<float>(cost * scale + DirectionCosts[direction]);
    }
};
}
