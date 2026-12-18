// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/spawn.h"
#include "game/common_input.h"
#include <algorithm>
#include <cstdint>

namespace YR::Spawn::Replay {
// Frame is the next tick to execute. Never edit it or skip an order to seek.
// A change of viewpoint also needs the original scenario initialization.
struct Navigation {
    int last = 0, target = -1, seat = 0;
    bool restarting = false;
    bool follow = true, selections = true, visible = false;
    int overrideFPS = 0;
    bool paused = false;
    bool exitRequested = false;
    bool singleStep = false;

    // A press may have been released by the next tick. Keep it until the
    // playback loop handles it or ClosePlayback resets the navigation state.
    void EscapeDown(bool focused, std::intptr_t flags)
    {
        if (focused && YR::Common::InitialKeyPress(flags)) exitRequested = true;
    }

    bool CanResume(int frame, int savedSeat) const
    {
        return restarting && frame > 0 && frame <= target && target <= last && seat == savedSeat;
    }

    bool Seeking() const { return target >= 0; }

    void Seek(int now, std::int64_t frame)
    {
        singleStep = false;
        target = int((std::clamp<std::int64_t>)(frame, 0, last));
        restarting = target < now;
        if (target == now) target = -1;
    }

    // A forward step runs an ordinary tick, including its messages and orders.
    // Seeking would skip presentation or load a later checkpoint. A backward
    // step needs the normal rewind path, including world and cursor restore.
    bool RequestStep(int now, bool forward)
    {
        if (Seeking() || restarting || now < 0 || now > last) return false;
        if (forward) {
            if (now == last || singleStep) return false;
            singleStep = true;
        } else {
            if (!now) return false;
            Seek(now, now - 1);
        }
        return true;
    }

    // Called only after scenario holds, immediately before reading a frame.
    bool TakeTick(bool stopped)
    {
        if (!singleStep) return !stopped || Seeking();
        singleStep = false;
        return true;
    }

    bool Switch(int now, int requested, const Config& cfg)
    {
        if (requested == seat || requested < -1 || requested >= 8 ||
            (requested > 0 && (cfg.mode != Mode::Network || requested >= cfg.playerCount))) return false;
        singleStep = false;
        seat = requested;
        target = now;
        restarting = true;
        return true;
    }

    bool Arrived(int now)
    {
        if (!Seeking() || now < target || restarting) return false;
        target = -1;
        return true;
    }
};
inline Navigation navigation;
}
