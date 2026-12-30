// SPDX-License-Identifier: GPL-3.0-or-later
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "game/ecs/effect_turn.h"
#include <climits>
#include <cstdint>

class VoxelAnimClass;
class AnimClass;

namespace YR::ECS::DebrisTurn {
using Voxel = EffectTurn<VoxelAnimClass,true>;
using Sprite = EffectTurn<AnimClass,true>;
using Impact = EffectTurn<AnimClass>;

enum class Work { Remove, Land, Move };
inline Work Begin(bool retired, int& remaining) {
    if (retired) return Work::Remove;
    if (remaining && remaining != INT_MIN) --remaining;
    return remaining <= 0 ? Work::Land : Work::Move;
}

// Keep the native number of draws even for a fixed velocity. A disallowed
// modulus used to fault when art.ini specified a zero horizontal span.
inline int PickOffset(int draw, double span) {
    if (!(span >= 1. && span <= INT_MAX)) return 0;
    const int tail = draw % int(span);
    return tail < 0 ? -tail : tail;
}
inline float Horizontal(int draw, double maximum) {
    if (!(maximum > 0. && maximum <= INT_MAX / 2.)) return 0.f;
    return float(PickOffset(draw, maximum + maximum) - maximum);
}
inline int MeteorLife(int duration, int draw) {
    const int cut = PickOffset(draw,20.);
    return duration < INT_MIN + cut ? INT_MIN : duration - cut;
}

// Custom trailers use a saved phase, not the randomized meteor lifetime.
// A native period does not acquire or discard that phase.
inline bool TrailDue(int frame, int period, int& phase) {
    if (period < 0) return frame % 2 == 0;
    if (phase == -1) phase = frame;
    return period <= 1 || (unsigned(frame) - unsigned(phase)) % unsigned(period) == 0;
}
}
