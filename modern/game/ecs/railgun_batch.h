// SPDX-License-Identifier: GPL-3.0-or-later
// Derived from the native particle update. EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "particle.h"
#include "ptype.h"
#include "ccrand.h"
#include <emmintrin.h>
#ifdef YR_ECS_RAILGUN_TRACE
#include "railgun_probe.h"
#endif

namespace YR::ECS::Railgun {
// Temporary columns for four independent positions. No extra particle state
// survives the call, and no 16-byte read crosses a 12-byte Vector3.
struct alignas(16) Axis {
    float position[4], direction[4];
    int coordinate[4];

    template<bool Vectorize>
    void Advance(const float* speed) {
        if constexpr (Vectorize) {
            const auto delta = _mm_mul_ps(_mm_load_ps(direction), _mm_load_ps(speed));
            const auto next = _mm_add_ps(_mm_load_ps(position), delta);
            _mm_store_ps(position, next);
            _mm_store_si128(reinterpret_cast<__m128i*>(coordinate), _mm_cvttps_epi32(next));
        } else {
            for (int i = 0; i < 4; ++i) {
                position[i] += direction[i] * speed[i];
                coordinate[i] = int(position[i]);
            }
        }
    }
};

template<bool Vectorize>
inline void Four(ParticleClass* const* group, const ParticleTypeClass& type) {
    Axis x, y, z;
    alignas(16) float speed[4];
    for (int i = 0; i < 4; ++i) {
        const auto& p = *group[i];
        speed[i] = p.Speed;
        x.position[i] = p.PrecisePosition.X;
        y.position[i] = p.PrecisePosition.Y;
        z.position[i] = p.PrecisePosition.Z;
        x.direction[i] = p.MovementDirection.X;
        y.direction[i] = p.MovementDirection.Y;
        z.direction[i] = p.MovementDirection.Z;
    }
    x.Advance<Vectorize>(speed);
    y.Advance<Vectorize>(speed);
    z.Advance<Vectorize>(speed);
    // Only motion is independent. Use pre-jitter speed above, then commit
    // both RNG draws and Set_Coord in native order for each particle.
    for (int i = 0; i < 4; ++i) {
        auto& p = *group[i];
        p.Speed += Random_Double(-0.5, 0.5) * 0.1;
        p.PrecisePosition.Set(x.position[i], y.position[i], z.position[i]);
        p.Set_Coord(Coord(x.coordinate[i], y.coordinate[i], z.coordinate[i]));
        p.ColorAccum += type.ColorSpeed + Random_Double(0.0, 0.05);
        if (p.ColorAccum > 1.0) {
            if (p.ColorIndex < type.ColorList.Count() - 2) {
                ++p.ColorIndex;
                p.ColorAccum = 0;
            } else p.ColorAccum = 1.0;
        }
        if (!--p.RemainingEC) p.IsToDie = true;
    }
}

template<bool Vectorize>
inline void Update(DynamicVectorClass<ParticleClass*>& particles, const ParticleTypeClass* held) {
    for (int i = 0; i < particles.Count();) {
        auto* p = particles[i];
        if (p->Class != held) {
            p->Behavior_AI();
        } else if (particles.Count() - i >= 4 && particles[i + 1]->Class == held &&
                   particles[i + 2]->Class == held && particles[i + 3]->Class == held) {
            Four<Vectorize>(&particles[i], *held);
#ifdef YR_ECS_RAILGUN_TRACE
            RailProbe::processed += 4;
#endif
            i += 4;
            continue;
        } else {
            p->Railgun_Behavior_AI();
            if (!--p->RemainingEC) p->IsToDie = true;
        }
        ++i;
    }
}
} // namespace YR::ECS::Railgun
