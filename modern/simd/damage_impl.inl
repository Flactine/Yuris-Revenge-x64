// SPDX-License-Identifier: GPL-3.0-or-later
// Compiled in each raster translation unit. Loads never cross the end of
// the caller's contiguous interval, even at an unaligned physical ring seam.
#include "damage.h"
#include <bit>
#include <cstdint>
#include <immintrin.h>

namespace YR::Simd {
namespace {

// Preserve the 32-word boundary of the renderer's existing patch rule,
// independent of register width. An equal block ends a run.
inline bool SameBlock(const unsigned short* a, const unsigned short* b) noexcept
{
#if defined(__AVX512F__)
    return !_mm512_cmpneq_epi16_mask(_mm512_loadu_si512(a), _mm512_loadu_si512(b));
#elif defined(__AVX__)
    const auto diff = [](const unsigned short* x, const unsigned short* y) {
        return _mm256_xor_ps(_mm256_castsi256_ps(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(x))),
            _mm256_castsi256_ps(_mm256_loadu_si256(reinterpret_cast<const __m256i*>(y))));
    };
    const auto bits = _mm256_castps_si256(_mm256_or_ps(diff(a, b), diff(a + 16, b + 16)));
    return _mm256_testz_si256(bits, bits) != 0;
#else
    const auto* x = reinterpret_cast<const __m128i*>(a);
    const auto* y = reinterpret_cast<const __m128i*>(b);
    const auto same = [&](int i) { return _mm_cmpeq_epi16(_mm_loadu_si128(x + i), _mm_loadu_si128(y + i)); };
    const auto both = _mm_and_si128(_mm_and_si128(same(0), same(1)), _mm_and_si128(same(2), same(3)));
    return _mm_movemask_epi8(both) == 0xffff;
#endif
}

// Return the exact exclusive end, not the end of a dirty cache line.
// Without splitting, an untracked write already needs the bounding box,
// so skip the interior entirely and search from the right.
inline unsigned TrimEnd(const unsigned short* a, const unsigned short* b, unsigned end) noexcept
{
    if (end == 1 || a[end - 1] != b[end - 1]) return end;
#if defined(__AVX512F__)
    while (end >= 32) {
        end -= 32;
        const auto bits = _mm512_cmpneq_epi16_mask(_mm512_loadu_si512(a + end), _mm512_loadu_si512(b + end));
        if (bits) return end + std::bit_width(static_cast<unsigned>(bits));
    }
#else
    while (end >= 32 && SameBlock(a + end - 32, b + end - 32)) end -= 32;
#if defined(__AVX2__)
    while (end >= 16) {
        end -= 16;
        const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(a + end));
        const auto y = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(b + end));
        const auto bits = ~static_cast<unsigned>(_mm256_movemask_epi8(_mm256_cmpeq_epi16(x, y)));
        if (bits) return end + std::bit_width(bits) / 2;
    }
#else
    while (end >= 8) {
        end -= 8;
        const auto x = _mm_loadu_si128(reinterpret_cast<const __m128i*>(a + end));
        const auto y = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b + end));
        const auto bits = 0xffffu ^ _mm_movemask_epi8(_mm_cmpeq_epi16(x, y));
        if (bits) return end + std::bit_width(bits) / 2;
    }
#endif
#endif
    while (end > 1 && a[end - 1] == b[end - 1]) --end;
    return end;
}

} // namespace

// The first unequal word must be exact: the caller skips complete packed
// rows and uses the column as the anchor for the 32-pixel damage rule.
__declspec(noinline) std::size_t
#if defined(__AVX512F__)
matchAvx512
#elif defined(__AVX2__)
matchAvx2
#elif defined(__AVX__)
matchAvx
#else
matchSse2
#endif
    (const unsigned short* a, const unsigned short* b, std::size_t count) noexcept
{
    std::size_t i = 0;
#if defined(__AVX512F__)
    // Surfaces often share a stride and a nonzero cache-line offset.
    // Test the first full vector, then align one stream without reading
    // before the clipped row. Only the initial vector can overlap.
    if (count >= 256 && (reinterpret_cast<std::uintptr_t>(a) & 63)) {
        const auto bits = _mm512_cmpneq_epi16_mask(_mm512_loadu_si512(a), _mm512_loadu_si512(b));
        if (bits) return std::countr_zero(static_cast<unsigned>(bits));
        i = (64 - (reinterpret_cast<std::uintptr_t>(a) & 63)) / 2;
    }
    const auto difference = [&](std::size_t j) {
        return _mm512_cmpneq_epi16_mask(_mm512_loadu_si512(a + j), _mm512_loadu_si512(b + j));
    };
    for (; count - i >= 64; i += 64) {
        const auto lo = difference(i), hi = difference(i + 32);
        if (lo | hi) return i + std::countr_zero(lo | (static_cast<unsigned long long>(hi) << 32));
    }
    if (count - i >= 32) {
        const auto bits = difference(i);
        if (bits) return i + std::countr_zero(static_cast<unsigned>(bits));
        i += 32;
    }
    if (i != count) {
        const auto mask = (1u << (count - i)) - 1;
        const auto bits = _mm512_cmpneq_epi16_mask(_mm512_maskz_loadu_epi16(mask, a + i),
            _mm512_maskz_loadu_epi16(mask, b + i));
        if (bits) return i + std::countr_zero(static_cast<unsigned>(bits));
    }
    return count;
#else
    for (; count - i >= 32; i += 32) {
        if (!SameBlock(a + i, b + i)) break;
    }
#if defined(__AVX2__)
    while (count - i >= 16) {
        const auto x = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(a + i));
        const auto y = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(b + i));
        const auto bits = ~static_cast<unsigned>(_mm256_movemask_epi8(_mm256_cmpeq_epi16(x, y)));
        if (bits) return i + std::countr_zero(bits) / 2;
        i += 16;
    }
#else
    while (count - i >= 8) {
        const auto x = _mm_loadu_si128(reinterpret_cast<const __m128i*>(a + i));
        const auto y = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b + i));
        const auto bits = 0xffffu ^ _mm_movemask_epi8(_mm_cmpeq_epi16(x, y));
        if (bits) return i + std::countr_zero(bits) / 2;
        i += 8;
    }
#endif
    while (i < count && a[i] == b[i]) ++i;
    return i;
#endif
}

__declspec(noinline) ChangedRun
#if defined(__AVX512F__)
runAvx512
#elif defined(__AVX2__)
runAvx2
#elif defined(__AVX__)
runAvx
#else
runSse2
#endif
    (const unsigned short* a, const unsigned short* b,
    unsigned count, bool split) noexcept
{
    if (split) {
        // Start one pixel after the known edit. Stop at the first clean
        // cache line instead of first scanning the entire suffix backwards.
        for (unsigned i = 1; count - i >= 32; i += 32) {
            if (SameBlock(a + i, b + i)) return {TrimEnd(a, b, i), i + 32};
        }
    }
    return {TrimEnd(a, b, count), count};
}

} // namespace YR::Simd
