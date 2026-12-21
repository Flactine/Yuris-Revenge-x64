// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <cstdint>

namespace YR::Simd {

// Inputs already reduced to signed 12-fractional-bit coefficients using
// the game's MMX rounding mode. The palette has 256 tightly packed RGBs.
struct TintFactors {
    short red, green, blue, intensity;
};
using TintKernel = void (*)(const unsigned char*, unsigned short*, const bool*, TintFactors) noexcept;
using BlendKernel = void (*)(unsigned short*, std::size_t, unsigned short, unsigned) noexcept;
using MaskKernel = void (*)(unsigned short*, const unsigned char*, std::size_t) noexcept;
using CopyKernel = void (*)(void*, const void*, std::size_t, unsigned short) noexcept;
using GlyphKernel = void (*)(unsigned short*, const unsigned char*, std::size_t, unsigned short) noexcept;

// In-place shadow tent filter. Coverage selects the facade variant.
// Caller checks 1..2048 columns and non-empty storage.
using ShadowFilter = void (*)(unsigned char*, int, int, const unsigned char*) noexcept;

struct RasterKernels {
    TintKernel tint;
    BlendKernel blend;
    MaskKernel replace;
    MaskKernel darken;
    CopyKernel copy8;
    CopyKernel copy16;
    GlyphKernel glyph;
    ShadowFilter shadow;
};

// Standalone terrain fixtures also compile shroud_blit.cpp without the engine.
// Preserve the original loops for such callers and before engine startup.
inline constinit RasterKernels raster{};
extern const RasterKernels rasterSse2, rasterAvx, rasterAvx2, rasterAvx512;

// The caller owns the traversal direction for aliased copies. Leave those
// rows to the original directional loop, including odd-byte displacements.
template<std::size_t PixelBytes>
inline bool TryKeyCopy(void* dst, const void* src, int length, unsigned short key = 0) noexcept
{
    static_assert(PixelBytes == 1 || PixelBytes == 2);
    if (length < int(64 / PixelBytes)) return false;
    const auto copy = PixelBytes == 1 ? raster.copy8 : raster.copy16;
    if (!copy) return false;
    const auto a = reinterpret_cast<std::uintptr_t>(dst);
    const auto b = reinterpret_cast<std::uintptr_t>(src);
    if ((a > b ? a - b : b - a) < std::size_t(length) * PixelBytes) return false;
    copy(dst, src, length, key);
    return true;
}

} // namespace YR::Simd
