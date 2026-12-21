// SPDX-License-Identifier: GPL-3.0-or-later
#include "dispatch.h"
#include "raster_impl.inl"
#include <immintrin.h>

namespace YR::Simd {

template<unsigned short Value>
__declspec(noinline) std::size_t Avx(const unsigned short* pixels, std::size_t count) noexcept
{
    return Scan<Value>(pixels, count, [](const unsigned short* block) {
        const auto* p = reinterpret_cast<const __m256i*>(block);
        const auto a = _mm256_castsi256_ps(_mm256_loadu_si256(p));
        const auto b = _mm256_castsi256_ps(_mm256_loadu_si256(p + 1));
        // AVX has 256-bit logical operations and VPTEST but no 256-bit
        // integer comparisons. Test all bits including the non-sign bits.
        if constexpr (Value == 0xffffu) {
            return _mm256_testc_si256(_mm256_castps_si256(_mm256_and_ps(a, b)), _mm256_set1_epi32(-1));
        } else {
            const auto v = _mm256_castsi256_ps(_mm256_set1_epi16(Value));
            const auto diff = _mm256_castps_si256(_mm256_or_ps(_mm256_xor_ps(a, v), _mm256_xor_ps(b, v)));
            return _mm256_testz_si256(diff, diff);
        }
    });
}

template std::size_t Avx<0xffffu>(const unsigned short*, std::size_t) noexcept;
template std::size_t Avx<127>(const unsigned short*, std::size_t) noexcept;

} // namespace YR::Simd
