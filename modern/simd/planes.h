// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <emmintrin.h>

namespace YR::Simd {

using Prefix = std::size_t (*)(const unsigned short*, std::size_t) noexcept;

struct PlaneKernels {
    Prefix row;
    Prefix large;
};

extern PlaneKernels depth;
extern PlaneKernels alpha;

// Call once on the startup thread before rendering. No allocation or probing
// during a frame. All callers default to SSE2 until initialization.
struct Selection {
    const char* depthRow;
    const char* depthLarge;
    const char* alphaRow;
    const char* alphaLarge;
    const char* tint;
    const char* blend;
    const char* replace;
    const char* darken;
    const char* copy8;
    const char* copy16;
    const char* glyph;
    const char* changes;
    const char* matchRow;
    const char* matchLarge;
    const char* shadow;
};
Selection Initialize(const char* mode) noexcept;

// The renderer consumes only fully proven blocks. On a mismatch the whole
// block is dirty, even if some leading words in it have the expected value.
template<unsigned short Value, class Matches>
inline std::size_t Scan(const unsigned short* pixels, std::size_t count, Matches matches) noexcept
{
    std::size_t i = 0;
    for (; count - i >= 32; i += 32) {
        if (!matches(pixels + i)) return i;
    }
    while (i < count && pixels[i] == Value) ++i;
    return i;
}

template<unsigned short Value>
inline std::size_t Sse2(const unsigned short* pixels, std::size_t count) noexcept
{
    return Scan<Value>(pixels, count, [](const unsigned short* block) {
        const auto* p = reinterpret_cast<const __m128i*>(block);
        const auto expected = _mm_set1_epi16(static_cast<short>(Value));
        if constexpr (Value == 0xffffu) {
            const auto a = _mm_and_si128(_mm_loadu_si128(p), _mm_loadu_si128(p + 1));
            const auto b = _mm_and_si128(_mm_loadu_si128(p + 2), _mm_loadu_si128(p + 3));
            return _mm_movemask_epi8(_mm_cmpeq_epi16(_mm_and_si128(a, b), expected)) == 0xffff;
        } else {
            const auto a = _mm_or_si128(_mm_xor_si128(_mm_loadu_si128(p), expected),
                _mm_xor_si128(_mm_loadu_si128(p + 1), expected));
            const auto b = _mm_or_si128(_mm_xor_si128(_mm_loadu_si128(p + 2), expected),
                _mm_xor_si128(_mm_loadu_si128(p + 3), expected));
            return _mm_movemask_epi8(_mm_cmpeq_epi16(_mm_or_si128(a, b), _mm_setzero_si128())) == 0xffff;
        }
    });
}

template<unsigned short Value>
inline std::size_t PlanePrefix(const unsigned short* pixels, std::size_t count) noexcept
{
    static_assert(Value == 0xffffu || Value == 127);
    if (count < 512) return Sse2<Value>(pixels, count);
    // A non-neutral first block is common on dense frames. Reject it before
    // the indirect call and skip those exact 32 words in the selected kernel.
    if (Sse2<Value>(pixels, 32) != 32) return 0;
    const auto& kernels = Value == 0xffffu ? depth : alpha;
    return 32 + (count < 16384 ? kernels.row : kernels.large)(pixels + 32, count - 32);
}

} // namespace YR::Simd
