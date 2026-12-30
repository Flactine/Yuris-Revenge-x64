// SPDX-License-Identifier: GPL-3.0-or-later
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include <climits>
#include <cstdint>

namespace YR::ECS::AnimationTurn {
// The animation owns its timer and remaining loops. Do not cache a second
// deadline: extensions can change the type, delay or rate on the current turn.
enum class Work { Wait, Start, Play };
inline Work Begin(bool& skip, int& delay, bool active) {
    if (skip) {
        skip = false;
        return Work::Wait;
    }
    if (delay) {
        if (delay != INT_MIN) --delay;
        return !delay ? Work::Start : Work::Wait;
    }
    return active ? Work::Play : Work::Wait;
}

template<class Clock>
inline bool Advance(Clock& clock, bool powerOff, bool paused) {
    // A suspended clock retains HasChanged. A running clock clears it on
    // intermediate frames even when the next change is still far away.
    return !powerOff && !paused && clock.Graphic_Logic();
}

enum class Boundary { Continue, Bounce, Restart, Expire };
template<class Type>
inline Boundary Finish(const Type& type, bool reverse, int stage, unsigned char& remaining) {
    // Last pass uses the absolute end, earlier passes the loop length.
    // Ping-pong takes precedence over shadows, reverse and iteration debit.
    const bool last = remaining <= 1;
    const auto loop = int64_t(type.LoopEnd) - type.Start;
    const bool end = last ? stage >= type.End : stage >= loop;
    if (type.PingPong && (end || stage == (last ? 0 : type.Start))) return Boundary::Bounce;
    const bool backwards = type.Reverse || reverse;
    if (!end && !(backwards ? stage <= 0 : type.Shadow && stage >= loop)) return Boundary::Continue;
    if (remaining && remaining != UCHAR_MAX) --remaining;
    return remaining ? Boundary::Restart : Boundary::Expire;
}
}
