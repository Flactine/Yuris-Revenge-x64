// SPDX-License-Identifier: GPL-3.0-or-later
// Included once per ISA translation unit. Keep all intrinsic helpers local:
// the linker must never merge an AVX implementation into a baseline call.
#include "raster.h"
#include "damage_impl.inl"
#include <immintrin.h>

namespace YR::Simd {
namespace {

#if defined(__AVX512F__)
using V = __m512i;
inline V Load(const void* p) { return _mm512_loadu_si512(p); }
inline void Store(void* p, V v) { _mm512_storeu_si512(p, v); }
inline V Widen(const void* p) { return _mm512_cvtepu8_epi16(_mm256_loadu_si256(static_cast<const __m256i*>(p))); }
inline V Splat(int x) { return _mm512_set1_epi16(static_cast<short>(x)); }
inline V And(V a, V b) { return _mm512_and_si512(a, b); }
inline V Or(V a, V b) { return _mm512_or_si512(a, b); }
inline V Add(V a, V b) { return _mm512_add_epi16(a, b); }
inline V SubSat(V a, V b) { return _mm512_subs_epu16(a, b); }
inline V Mul(V a, V b) { return _mm512_mullo_epi16(a, b); }
inline V MulHigh(V a, V b) { return _mm512_mulhi_epi16(a, b); }
inline V ClampByte(V a) { return _mm512_min_epi16(_mm512_max_epi16(a, Splat(0)), Splat(255)); }
template<int N> inline V Left(V a) { return _mm512_slli_epi16(a, N); }
template<int N> inline V Right(V a) { return _mm512_srli_epi16(a, N); }
inline V Select(V a, V b, V x, V y) { return _mm512_mask_blend_epi16(_mm512_cmpeq_epi16_mask(a, b), y, x); }
inline V Shuffle(V a, __m128i map) { return _mm512_shuffle_epi8(a, _mm512_broadcast_i32x4(map)); }
inline V RgbBlocks(const unsigned char* p)
{
    // Four groups of eight RGB triples. Each pair of loads overlaps by
    // eight bytes inside its own group, including at the end of the palette.
    V v = _mm512_castsi128_si512(_mm_loadu_si128(reinterpret_cast<const __m128i*>(p)));
    v = _mm512_inserti32x4(v, _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 24)), 1);
    v = _mm512_inserti32x4(v, _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 48)), 2);
    return _mm512_inserti32x4(v, _mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 72)), 3);
}
#elif defined(__AVX2__)
using V = __m256i;
inline V Load(const void* p) { return _mm256_loadu_si256(static_cast<const V*>(p)); }
inline void Store(void* p, V v) { _mm256_storeu_si256(static_cast<V*>(p), v); }
inline V Widen(const void* p) { return _mm256_cvtepu8_epi16(_mm_loadu_si128(static_cast<const __m128i*>(p))); }
inline V Splat(int x) { return _mm256_set1_epi16(static_cast<short>(x)); }
inline V And(V a, V b) { return _mm256_and_si256(a, b); }
inline V Or(V a, V b) { return _mm256_or_si256(a, b); }
inline V Add(V a, V b) { return _mm256_add_epi16(a, b); }
inline V SubSat(V a, V b) { return _mm256_subs_epu16(a, b); }
inline V Mul(V a, V b) { return _mm256_mullo_epi16(a, b); }
inline V MulHigh(V a, V b) { return _mm256_mulhi_epi16(a, b); }
inline V ClampByte(V a) { return _mm256_min_epi16(_mm256_max_epi16(a, Splat(0)), Splat(255)); }
template<int N> inline V Left(V a) { return _mm256_slli_epi16(a, N); }
template<int N> inline V Right(V a) { return _mm256_srli_epi16(a, N); }
inline V Select(V a, V b, V x, V y) { return _mm256_blendv_epi8(y, x, _mm256_cmpeq_epi16(a, b)); }
inline V Shuffle(V a, __m128i map) { return _mm256_shuffle_epi8(a, _mm256_broadcastsi128_si256(map)); }
inline V RgbBlocks(const unsigned char* p)
{
    return _mm256_set_m128i(_mm_loadu_si128(reinterpret_cast<const __m128i*>(p + 24)),
        _mm_loadu_si128(reinterpret_cast<const __m128i*>(p)));
}
#else
// AVX1 has VEX-encoded 128-bit integer operations. Its 256-bit operations
// cannot perform the packed word arithmetic used by these kernels.
using V = __m128i;
inline V Load(const void* p) { return _mm_loadu_si128(static_cast<const V*>(p)); }
inline void Store(void* p, V v) { _mm_storeu_si128(static_cast<V*>(p), v); }
inline V Widen(const void* p) { return _mm_unpacklo_epi8(_mm_loadl_epi64(static_cast<const V*>(p)), _mm_setzero_si128()); }
inline V Splat(int x) { return _mm_set1_epi16(static_cast<short>(x)); }
inline V And(V a, V b) { return _mm_and_si128(a, b); }
inline V Or(V a, V b) { return _mm_or_si128(a, b); }
inline V Add(V a, V b) { return _mm_add_epi16(a, b); }
inline V SubSat(V a, V b) { return _mm_subs_epu16(a, b); }
inline V Mul(V a, V b) { return _mm_mullo_epi16(a, b); }
inline V MulHigh(V a, V b) { return _mm_mulhi_epi16(a, b); }
inline V ClampByte(V a) { return _mm_min_epi16(_mm_max_epi16(a, Splat(0)), Splat(255)); }
template<int N> inline V Left(V a) { return _mm_slli_epi16(a, N); }
template<int N> inline V Right(V a) { return _mm_srli_epi16(a, N); }
inline V Select(V a, V b, V x, V y)
{
    const auto eq = _mm_cmpeq_epi16(a, b);
    return Or(And(eq, x), _mm_andnot_si128(eq, y));
}
#if defined(__AVX__)
inline V Shuffle(V a, __m128i map) { return _mm_shuffle_epi8(a, map); }
inline V RgbBlocks(const unsigned char* p) { return Load(p); }
#endif
#endif

constexpr std::size_t lanes = sizeof(V) / sizeof(unsigned short);

#if defined(__AVX__)
template<int C>
inline V Channel(V a, V b)
{
    const auto lo = _mm_setr_epi8(C,-1,3+C,-1,6+C,-1,9+C,-1, -1,-1,-1,-1,-1,-1,-1,-1);
    const auto hi = _mm_setr_epi8(-1,-1,-1,-1,-1,-1,-1,-1, 4+C,-1,7+C,-1,10+C,-1,13+C,-1);
    return Or(Shuffle(a, lo), Shuffle(b, hi));
}
#else
inline V Channel(const unsigned char* p)
{
    return _mm_setr_epi16(p[0], p[3], p[6], p[9], p[12], p[15], p[18], p[21]);
}
#endif

__declspec(noinline) void Tint565(const unsigned char* rgb, unsigned short* out,
    const bool* mask, TintFactors f) noexcept
{
    static_assert(sizeof(bool) == 1);
    for (std::size_t i = 0; i < 256; i += lanes) {
        const auto* p = rgb + i * 3;
#if defined(__AVX__)
        const auto a = RgbBlocks(p), b = RgbBlocks(p + 8);
        const auto red = Channel<0>(a, b), green = Channel<1>(a, b), blue = Channel<2>(a, b);
#else
        const auto red = Channel(p), green = Channel(p + 1), blue = Channel(p + 2);
#endif
        const auto flags = Widen(mask + i);
        const auto scale = [&](V c, short factor) {
            const auto m = Select(flags, Splat(0), Splat(f.intensity), Splat(factor));
            return ClampByte(MulHigh(Left<4>(c), m));
        };
        Store(out + i, Or(Left<11>(Right<3>(scale(red, f.red))),
            Or(Left<5>(Right<2>(scale(green, f.green))), Right<3>(scale(blue, f.blue)))));
    }
    out[0] = 0;
}

__declspec(noinline) void Blend565(unsigned short* dst, std::size_t count,
    unsigned short color, unsigned weight) noexcept
{
    // Unpack first. The maximum channel accumulator is 63 * 255.
    const auto bg = Splat(255 - weight);
    const auto red = Splat((color >> 11) * weight);
    const auto green = Splat(((color >> 5) & 63) * weight);
    const auto blue = Splat((color & 31) * weight);
    const auto blend = [&](V c) {
        const auto r = Add(red, Mul(Right<11>(c), bg));
        const auto g = Add(green, Mul(And(Right<5>(c), Splat(63)), bg));
        const auto b = Add(blue, Mul(And(c, Splat(31)), bg));
        return Or(Left<11>(Right<8>(r)), Or(Left<5>(Right<8>(g)), Right<8>(b)));
    };
    if (count >= lanes) {
        // Read the last vector before any stores. Its leading lanes can
        // overlap the previous block, but must never blend an output twice.
        const auto last = count - lanes;
        const auto tail = blend(Load(dst + last));
        for (std::size_t i = 0; i < last; i += lanes) Store(dst + i, blend(Load(dst + i)));
        Store(dst + last, tail);
        return;
    }
    for (std::size_t i = 0; i < count; ++i) {
        const auto channel = [&](unsigned m) {
            return (((color & m) * weight + (dst[i] & m) * (255 - weight)) >> 8) & m;
        };
        dst[i] = static_cast<unsigned short>(channel(0xf800) | channel(0x7e0) | channel(31));
    }
}

template<bool Darken>
__declspec(noinline) void Stamp(unsigned short* dst, const unsigned char* src, std::size_t count) noexcept
{
    const auto stamp = [&](std::size_t i) {
        const auto c = Widen(src + i);
        const auto old = Load(dst + i);
        if constexpr (Darken) return SubSat(old, SubSat(Splat(127), c));
        else return Select(c, Splat(254), old, c);
    };
    if (count >= lanes) {
        // Anchor the tail at the ring seam. Save original alpha before
        // overlapping stores so that a partial block darkens only once.
        const auto last = count - lanes;
        const auto tail = stamp(last);
        for (std::size_t i = 0; i < last; i += lanes) Store(dst + i, stamp(i));
        Store(dst + last, tail);
        return;
    }
    for (std::size_t i = 0; i < count; ++i) {
        if constexpr (Darken) {
            const int delta = 127 - src[i];
            if (delta > 0) dst[i] = dst[i] > delta ? static_cast<unsigned short>(dst[i] - delta) : 0;
        } else if (src[i] != 254) dst[i] = src[i];
    }
}

// Input and output are disjoint and at least one 64-byte block long.
// The last vector can overlap the preceding store. A keyed copy is
// idempotent, so already copied lanes keep their exact values.
template<unsigned Bytes>
__declspec(noinline) void KeyCopy(void* dest, const void* source, std::size_t pixels, unsigned short key) noexcept
{
    auto* dst = static_cast<unsigned char*>(dest);
    const auto* src = static_cast<const unsigned char*>(source);
    const auto transparent = Splat(Bytes == 1 ? (key & 255) * 257 : key);
    const auto block = [&](std::size_t i) {
        const auto c = Load(src + i);
#if defined(__AVX512F__)
        if constexpr (Bytes == 1)
            _mm512_mask_storeu_epi8(dst + i, _mm512_cmpneq_epi8_mask(c, transparent), c);
        else
            _mm512_mask_storeu_epi16(dst + i, _mm512_cmpneq_epi16_mask(c, transparent), c);
#else
        if constexpr (Bytes == 2) {
            Store(dst + i, Select(c, transparent, Load(dst + i), c));
        } else {
#if defined(__AVX2__)
            const auto mask = _mm256_cmpeq_epi8(c, transparent);
            Store(dst + i, _mm256_blendv_epi8(c, Load(dst + i), mask));
#else
            const auto mask = _mm_cmpeq_epi8(c, transparent);
            Store(dst + i, Or(And(mask, Load(dst + i)), _mm_andnot_si128(mask, c)));
#endif
        }
#endif
    };
    const auto last = pixels * Bytes - sizeof(V);
    for (std::size_t i = 0; i < last; i += sizeof(V)) block(i);
    block(last);
}

// At least eight RGB565 pixels. Unlike Fill_Rect_Trans, glyph coverage
// uses nearest-integer division by 255, including both exact endpoints.
__declspec(noinline) void Glyph565(unsigned short* dst, const unsigned char* mask,
    std::size_t count, unsigned short ink) noexcept
{
    if constexpr (lanes > 8) {
        if (count < lanes) return rasterSse2.glyph(dst, mask, count, ink);
    }
    const auto blend = [&](std::size_t i) {
        const auto c = Load(dst + i);
        const auto a = Widen(mask + i);
        const auto b = SubSat(Splat(255), a);
        const auto channel = [&](V old, unsigned fg) {
            // 0 <= v <= 63*255+128. The carry correction gives exactly
            // floor((old*(255-a) + fg*a + 127)/255) in this range.
            const auto v = Add(Add(Mul(old, b), Mul(Splat(fg), a)), Splat(128));
            return Right<8>(Add(v, Right<8>(v)));
        };
        const auto red = channel(Right<11>(c), ink >> 11);
        const auto green = channel(And(Right<5>(c), Splat(63)), (ink >> 5) & 63);
        const auto blue = channel(And(c, Splat(31)), ink & 31);
        return Or(Left<11>(red), Or(Left<5>(green), blue));
    };
    const auto last = count - lanes;
    const auto tail = blend(last);
    for (std::size_t i = 0; i < last; i += lanes) Store(dst + i, blend(i));
    Store(dst + last, tail);
}

inline void StoreBytes(unsigned char* p, V v) noexcept
{
#if defined(__AVX512F__)
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(p), _mm512_cvtepi16_epi8(v));
#elif defined(__AVX2__)
    _mm_storeu_si128(reinterpret_cast<__m128i*>(p),
        _mm_packus_epi16(_mm256_castsi256_si128(v), _mm256_extracti128_si256(v, 1)));
#else
    _mm_storel_epi64(reinterpret_cast<__m128i*>(p), _mm_packus_epi16(v, v));
#endif
}

// Keep two horizontal rows in registers' native lane order. The projected
// mask rounds after EACH axis and leaves the last column/row untouched on
// that axis. Facades round only once, with neutral padding and coverage.
template<bool Facade>
void Tent(unsigned char* pixels, int width, int height, const unsigned char* coverage) noexcept
{
    unsigned short rows[2][Facade ? 512 : 2048];
    constexpr int edge = Facade ? 128 : 0;
    constexpr int block = int(lanes);
    for (int j=0; j<height+int(Facade); ++j) {
        auto* row = pixels + j*width;
        auto* older = rows[j&1];
        auto* last = rows[(j+1)&1];
        auto single = [&](int i) {
            int sum = j==height ? 4*edge : (i ? row[i-1] : edge) +
                2*row[i] + (i+1<width ? row[i+1] : edge);
            if constexpr (!Facade) sum = i+1==width ? row[i] : (sum+2)/4;
            if (j) {
                const int top = j>1 ? older[i] : 4*edge;
                const int value = top+2*last[i]+sum;
                if constexpr (Facade)
                    row[i-width] = coverage[(j-1)*width+i] ? (value+8)/16 : 128;
                else row[i-width] = (value+2)/4;
            }
            older[i] = static_cast<unsigned short>(sum);
        };
        single(0);
        int i=1;
        for (; i+block<width; i+=block) {
            V sum = j==height ? Splat(4*edge) :
                Add(Add(Widen(row+i-1), Widen(row+i+1)), Left<1>(Widen(row+i)));
            if constexpr (!Facade) sum = Right<2>(Add(sum, Splat(2)));
            if (j) {
                const V top = j>1 ? Load(older+i) : Splat(4*edge);
                const V total = Add(Add(top, sum), Left<1>(Load(last+i)));
                if constexpr (Facade) {
                    const V out = Right<4>(Add(total, Splat(8)));
                    StoreBytes(row+i-width, Select(Widen(coverage+(j-1)*width+i), Splat(0), Splat(128), out));
                } else StoreBytes(row+i-width, Right<2>(Add(total, Splat(2))));
            }
            Store(older+i, sum);
        }
        for (; i<width; ++i) single(i);
    }
    if constexpr (!Facade) {
        auto* out = pixels+(height-1)*width;
        auto* last = rows[(height-1)&1];
        for (int i=0; i<width; ++i) out[i]=static_cast<unsigned char>(last[i]);
    }
}

void FilterShadow(unsigned char* pixels, int w, int h, const unsigned char* coverage) noexcept
{
    if (coverage) Tent<true>(pixels,w,h,coverage);
    else Tent<false>(pixels,w,h,nullptr);
}

} // namespace

#if defined(__AVX512F__)
constinit const RasterKernels rasterAvx512
#elif defined(__AVX2__)
constinit const RasterKernels rasterAvx2
#elif defined(__AVX__)
constinit const RasterKernels rasterAvx
#else
constinit const RasterKernels rasterSse2
#endif
    {Tint565, Blend565, Stamp<false>, Stamp<true>, KeyCopy<1>, KeyCopy<2>, Glyph565, FilterShadow};

} // namespace YR::Simd
