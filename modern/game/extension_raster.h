// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

class Surface;
template<class T> class TRect;
struct YR_BRasterV1;

namespace YR::Display {
// This is the host end of the existing B render/marker callback. Pixels
// belong to the provider only for the duration of the call. Charge a
// successful submission exactly once, including a CPU fallback.
bool Submit_Extension_Raster(Surface& dest, const TRect<int>& view,
    const YR_BRasterV1* raster, std::uint64_t& remaining) noexcept;

// Native and materialized 565 surfaces use the original integer contract:
// quantize the foreground before mixing. Zero alpha preserves every bit,
// and an opaque black pixel is an actual pixel, not a transparency key.
inline void Blend_Extension_Row(std::uint16_t* dest, const std::uint32_t* in, int width) noexcept
{
    for (int x = 0; x < width; ++x) {
        const unsigned c = in[x], a = c >> 24;
        if (!a) continue;
        const unsigned d = dest[x];
        const auto mix = [a](unsigned u, unsigned v) { return (u * a + v * (255 - a) + 127) / 255; };
        dest[x] = std::uint16_t(mix((c >> 19) & 31, d >> 11) << 11 |
            mix((c >> 10) & 63, (d >> 5) & 63) << 5 | mix((c >> 3) & 31, d & 31));
    }
}
} // namespace YR::Display
