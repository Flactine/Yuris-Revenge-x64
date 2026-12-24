// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b.h"

namespace GameExtensions::Battle::LocalUI {
inline bool Flag(int kind) noexcept {
    if (!Enabled(YR_B_UI_OPTION)) return false;
    auto e = Event(YR_B_UI_OPTION);
    e.kind = kind;
    return Reduce(e,0,1) == 1;
}

inline int Seconds(int seconds, int speed, unsigned fps, bool multiplayer) noexcept {
    if (seconds <= 0 || !Enabled(YR_B_UI_OPTION)) return seconds;
    auto e = Event(YR_B_UI_OPTION,seconds);
    e.kind = YR_B_UI_TIMER_SECONDS;
    e.instance = speed;
    e.type_index = fps <= INT32_MAX ? int(fps) : INT32_MAX;
    e.position.x = multiplayer;
    return Reduce(e,0,INT32_MAX);
}

inline int Blink(int original, int count) noexcept {
    if (count <= 0) return -1;
    if (original < 0 || original >= count) original = -1;
    if (!Enabled(YR_B_UI_OPTION)) return original;
    auto e = Event(YR_B_UI_OPTION,original);
    e.kind = YR_B_UI_TIMER_BLINK;
    e.instance = count;
    return Reduce(e,0,count-1);
}
}
