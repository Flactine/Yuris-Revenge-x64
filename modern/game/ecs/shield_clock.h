// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <climits>
#include <cstdint>

namespace YR::ECS {
// A view over the two native save fields. Binding or a hit can replace the
// deadline during this tick, so never copy it into a second timer queue.
struct ShieldClock {
    int& due;
    int& frozenAt;

    void Observe(int frame, bool frozen) const noexcept {
        if (frozen) {
            if (frozenAt < 0) frozenAt = frame;
        } else if (frozenAt >= 0) {
            if (due > 0) {
                const auto shifted = int64_t(due) + frame - frozenAt;
                due = shifted > INT_MAX ? INT_MAX : int(shifted);
            }
            frozenAt = -1;
        }
    }

    bool Waiting(int frame) const noexcept {
        return frozenAt >= 0 || !due || due > frame;
    }
    bool Ready(int frame) const noexcept {
        return frozenAt < 0 && due > 0 && due <= frame;
    }
};
} // namespace YR::ECS
