// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace YR::Spawn {
// Protocol 0 uses the existing reliable PROCESS_TIME payload for the link
// sample. Only a synchronized TIMING command may change the simulation clock.
struct Latency {
    static constexpr unsigned Lead(unsigned level)
    {
        return level == 1 ? 4 : level == 2 ? 6 : level * 4;
    }

    static constexpr unsigned Level(unsigned ticks)
    {
        return ticks <= 4 ? 1 : ticks <= 6 ? 2 : ticks <= 12 ? 3 :
            ticks >= 36 ? 9 : (ticks + 3) / 4;
    }

    unsigned next = 0, peak = 0, proposed = 0;

    void Begin(unsigned frame)
    {
        next = frame + 242;
        peak = proposed = 0;
    }

    bool SampleDue(unsigned frame) const { return frame >= next; }

    // Levels only rise during a match. A running maximum gives the same
    // result as rescanning every player's recent reports after each update.
    void Observe(unsigned ticks, unsigned cap)
    {
        const unsigned measured = Level(ticks);
        const unsigned level = measured < cap ? measured : cap;
        if (level > peak) peak = level;
    }

    unsigned Pending() const { return peak > proposed ? peak : 0; }
};
}
