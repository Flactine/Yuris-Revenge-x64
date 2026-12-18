// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace YR::Input {
// Local held-key state. Only a normally dispatched release may make a tap
// selection. Recovery must never expand the player's current selection.
struct TypeSelectHold {
    unsigned char key = 0;
    unsigned char idle = 0;
    std::uint32_t pressedAt = 0;

    void Press(unsigned char vk, std::uint32_t now)
    {
        if (!vk) return;
        if (key != vk) pressedAt = now;
        key = vk;
        idle = 0;
    }

    void Cancel() { *this = {}; }

    bool Release(unsigned char vk, std::uint32_t now)
    {
        if (!key || key != vk) return false;
        const bool tap = now - pressedAt <= 500;
        Cancel();
        return tap;
    }

    void Sample(bool queued, bool down)
    {
        // Give a delayed release time to enter the one-event-per-frame queue.
        if (queued || down) idle = 0;
        else if (key && ++idle == 3) Cancel();
    }
};

inline TypeSelectHold typeSelect;
void ProcessTypeSelect(int input);
}
