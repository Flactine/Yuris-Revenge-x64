// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno.h"
#include <bit>
#include <cstdint>
#include <immintrin.h>
#ifdef YR_ECS_THREAT_DISPATCH
#include "simd/dispatch.h"
#endif

namespace YR::ECS::ThreatBatch {
// Private E4 experiment. TechnoClass::Owner_HouseClass returns House for
// every native techno. Compare identity only, never order by address.
using Key = std::uintptr_t;
static_assert(sizeof(Key) == 8);
constexpr int Width = 8;

inline int Scalar(const Key* owners, Key owner) {
    int n = 0;
    while (n < Width && owners[n] == owner) ++n;
    return n;
}

inline int Sse2(const Key* owners, Key owner) {
    const auto expected = _mm_set1_epi64x(owner);
    unsigned different = 0;
    for (int i = 0; i < Width; i += 2) {
        const auto pair = _mm_loadu_si128(reinterpret_cast<const __m128i*>(owners + i));
        const auto eq = _mm_castsi128_ps(_mm_cmpeq_epi32(pair, expected));
        different |= (15u ^ unsigned(_mm_movemask_ps(eq))) << (2 * i);
    }
    // Each 64-bit pointer must match in both halves.
    return std::countr_zero(different | (1u << (2 * Width))) / 2;
}

#ifdef YR_ECS_THREAT_DISPATCH
// Keep the dispatching translation unit at the x64 baseline. Only this
// out-of-line function may execute AVX2 instructions after the OS check.
__declspec(noinline) inline int Avx2(const Key* owners, Key owner) {
    const auto expected = _mm256_set1_epi64x(owner);
    unsigned different = 0;
    for (int i = 0; i < Width; i += 4) {
        const auto group = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(owners + i));
        const auto eq = _mm256_castsi256_pd(_mm256_cmpeq_epi64(group, expected));
        different |= (15u ^ unsigned(_mm256_movemask_pd(eq))) << i;
    }
    return std::countr_zero(different | (1u << Width));
}

inline const bool useAvx2 = (Simd::HostMask() & (1u << Simd::AVX2)) != 0;
#endif

inline int Prefix(TechnoClass* const* objects, const HouseClass* rejected) {
    // Gather only the next complete group. Stop at the first differing
    // owner, since scoring that candidate may change later objects.
    Key owners[Width];
    for (int i = 0; i < Width; ++i) owners[i] = reinterpret_cast<Key>(objects[i]->House);
    const auto key = reinterpret_cast<Key>(rejected);
#if defined(YR_ECS_THREAT_PACKED)
    return Scalar(owners, key);
#elif defined(YR_ECS_THREAT_DISPATCH)
    return useAvx2 ? Avx2(owners, key) : Sse2(owners, key);
#else
    return Sse2(owners, key);
#endif
}
} // namespace YR::ECS::ThreatBatch
