// SPDX-License-Identifier: GPL-3.0-or-later
#include "dispatch.h"
#include "raster_impl.inl"
#include <immintrin.h>

namespace YR::Simd {

template<unsigned short Value>
__declspec(noinline) std::size_t Avx2(const unsigned short* pixels, std::size_t count) noexcept
{
    return Scan<Value>(pixels, count, [](const unsigned short* block) {
        const auto* p = reinterpret_cast<const __m256i*>(block);
        const auto a = _mm256_loadu_si256(p);
        const auto b = _mm256_loadu_si256(p + 1);
        const auto v = _mm256_set1_epi16(static_cast<short>(Value));
        if constexpr (Value == 0xffffu) {
            return _mm256_movemask_epi8(_mm256_cmpeq_epi16(_mm256_and_si256(a, b), v)) == -1;
        } else {
            const auto both = _mm256_and_si256(_mm256_cmpeq_epi16(a, v), _mm256_cmpeq_epi16(b, v));
            return _mm256_movemask_epi8(both) == -1;
        }
    });
}

template std::size_t Avx2<0xffffu>(const unsigned short*, std::size_t) noexcept;
template std::size_t Avx2<127>(const unsigned short*, std::size_t) noexcept;

} // namespace YR::Simd
