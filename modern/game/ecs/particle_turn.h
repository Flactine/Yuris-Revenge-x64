// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/ecs/effect_turn.h"
#include <cmath>
#include <climits>
#include <cstdint>

class ParticleClass;
class ParticleSystemClass;

namespace YR::ECS::ParticleTurn {
using Emission = EffectTurn<ParticleSystemClass>;
using Delivery = EffectTurn<ParticleClass>;

// Views of native counters only: no second clock or ownership table.
inline bool Tick(int& remaining) {
    if (remaining != INT_MIN) --remaining;
    return remaining == 0;
}
inline bool Tick(unsigned short& remaining) {
    --remaining; // Native unsigned counters wrap, including zero.
    return remaining == 0;
}
inline int Modulo(int value, int divisor) {
    return !divisor || (value == INT_MIN && divisor == -1) ? 0 : value % divisor;
}
inline int SpawnOffset(int random, int radius) {
    if (radius != INT_MAX) return Modulo(random, radius + 1);
    return int(int64_t(random) % (int64_t(INT_MAX) + 1));
}
inline bool Due(int frame, int period) {
    return period != 0 && Modulo(frame, period) == 0;
}
inline bool Due(int frame, float period) {
    // Smoke's interval grows every turn. Validate before truncating it.
    return std::isfinite(period) && period >= float(INT_MIN) && double(period) <= INT_MAX && Due(frame, int(period));
}
inline bool StateDue(int id, int maximum, int remaining, int advance) {
    const int64_t period = int64_t(advance) + (id & 1);
    return period != 0 && (int64_t(maximum) - remaining + id) % period == 0;
}
inline bool WindDue(int frame, int effect) {
    return effect > 0 && Due(frame, 10 / effect);
}
inline bool FireDue(int frame, int period, bool reaimed) {
    return Due(frame, period) || (reaimed && Due(frame, 3));
}
}
