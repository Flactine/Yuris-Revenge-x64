// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <iterator>

namespace YR::Spawn::Replay {
// Presentation state only: never write Options.GameSpeed or simulation timers.
struct Controls {
    enum class Action { Pause, Faster, Slower };
    int fps = 0;
    bool paused = false, overridden = false;
    unsigned pressed = 0;

    static constexpr bool EscapeHeld(short state) { return state < 0; }

    static int RecordedFPS(int speed) { return speed <= 0 ? 60 : speed == 1 ? 45 : 60 / speed; }

    void Reset(int speed, int playbackFPS)
    {
        fps = playbackFPS > 0 ? playbackFPS : RecordedFPS(speed);
        paused = false;
        overridden = playbackFPS > 0;
        pressed = 0;
    }

    bool Recorded(int speed)
    {
        if (overridden || speed < 0) return false;
        const int next = RecordedFPS(speed);
        if (fps == next) return false;
        fps = next;
        return true;
    }

    // Each physical key owns one bit, so aliases and OS auto-repeat cannot
    // toggle pause repeatedly. Release events must reach this method too.
    bool Key(unsigned bit, bool down, Action action)
    {
        if (!down) { pressed &= ~bit; return false; }
        if (pressed & bit) return false;
        pressed |= bit;
        if (action == Action::Pause) { paused = !paused; return true; }
        // Binary search only on a new press. Nonstandard client FPS values
        // move to the nearest rung strictly in the requested direction.
        static constexpr int rates[]{10, 12, 15, 20, 30, 45, 60, 90, 120, 180, 240, 300, 500, 1000, 2000};
        const auto first = std::begin(rates), last = std::end(rates);
        int next = fps;
        if (action == Action::Faster) {
            const auto above = std::upper_bound(first, last, fps);
            if (above != last) next = *above;
        } else {
            const auto at = std::lower_bound(first, last, fps);
            if (at != first) next = at[-1];
        }
        overridden = true;
        const bool changed = fps != next;
        fps = next;
        return changed;
    }
};
}
