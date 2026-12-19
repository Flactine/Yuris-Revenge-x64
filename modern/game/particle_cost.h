// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "frame_cost.h"

namespace FrameCost::Local {
enum class ParticleOp : unsigned {
    Smoke, Gas, Fire, Spark, Railgun, Other, DrawSystem, DrawShape, DrawPoint,
    NewSystem, FreeSystem, NewParticle, FreeParticle, End
};
void RecordParticle(ParticleOp op, long long elapsed, const char* name, unsigned count, long long before=accounted);
struct ParticleTimer {
    ParticleOp op;
    long long start = level >= 2 ? Now() : 0;
    const char* name{};
    unsigned count{};
    long long before=start ? accounted : 0;
    ~ParticleTimer() {
        if (start && level >= 2) RecordParticle(op,Now()-start,name,count,before);
    }
};
}
