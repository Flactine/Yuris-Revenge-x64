// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::Display {

// Match the x64 SSSE3 unscaled YUV420P -> RGB565LE path in LegacyBink::Movie::Pixels.
// Use source coordinates for the 2x2 dither, before any crop, duplication or scaling.
inline constexpr char MovieColorShader[] = R"(
uint Movie_Pack_RGB565(int3 rgb, uint2 p)
{
    const bool odd = (p.x & 1u) != 0u;
    const int3 dither = (p.y & 1u) == 0u
        ? (odd ? int3(0, 1, 6) : int3(4, 3, 2))
        : (odd ? int3(6, 2, 0) : int3(2, 0, 4));
    const uint3 c = uint3(clamp(rgb + dither, 0, 255));
    return ((c.r >> 3u) << 11u) | ((c.g >> 2u) << 5u) | (c.b >> 3u);
}

// ITU 601 integer coefficients. Each signed product is shifted independently,
// including both terms of green. Combining the products changes boundary pixels.
uint Movie_RGB565(uint y, uint u, uint v, uint2 p)
{
    const int luma = ((int(y) - 16) * 9539) >> 13;
    const int cb = int(u) - 128;
    const int cr = int(v) - 128;
    return Movie_Pack_RGB565(luma + int3(
        (13075 * cr) >> 13,
        ((-3209 * cb) >> 13) + ((-6660 * cr) >> 13),
        (16525 * cb) >> 13), p);
}

uint Movie_RGB565_Full(uint y, uint u, uint v, uint2 p)
{
    const int cb = int(u) - 128;
    const int cr = int(v) - 128;
    return Movie_Pack_RGB565(int(y) + int3(
        (11485 * cr) >> 13,
        ((-2819 * cb) >> 13) + ((-5850 * cr) >> 13),
        (14516 * cb) >> 13), p);
}

#ifdef MOVIE_RGB888
// BT.601 with a single rounding after the matrix, before channel saturation.
// Signed Q16 intermediates stay below 2^26 even outside the studio range.
// Keep the four-phase dither confined to the legacy 565 conversion above.
uint3 Movie_RGB888(uint y, uint u, uint v, bool full)
{
    const int cb = int(u) - 128;
    const int cr = int(v) - 128;
    const int luma = full ? int(y) * 65536 : (int(y) - 16) * 76309;
    const int3 chroma = full
        ? int3(91881 * cr, -22553 * cb - 46802 * cr, 116130 * cb)
        : int3(104597 * cr, -25675 * cb - 53279 * cr, 132201 * cb);
    return uint3(clamp((luma + chroma + 32768) >> 16, 0, 255));
}
#endif
)";

} // namespace YR::Display
