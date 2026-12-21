// SPDX-License-Identifier: GPL-3.0-or-later
#include "dispatch.h"
#include "raster_impl.inl"
#include <immintrin.h>

namespace YR::Simd {

template<unsigned short Value>
__declspec(noinline) std::size_t Avx512(const unsigned short* pixels, std::size_t count) noexcept
{
    return Scan<Value>(pixels, count, [](const unsigned short* block) {
        const auto v = _mm512_set1_epi16(static_cast<short>(Value));
        return _mm512_cmpeq_epi16_mask(_mm512_loadu_si512(block), v) == 0xffffffffu;
    });
}

template std::size_t Avx512<0xffffu>(const unsigned short*, std::size_t) noexcept;
template std::size_t Avx512<127>(const unsigned short*, std::size_t) noexcept;

} // namespace YR::Simd
