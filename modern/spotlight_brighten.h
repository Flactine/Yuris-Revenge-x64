// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// The original 565 path expands by shifting, scales by 8.8 fixed point
// and shifts back. Scaling the native channels gives the same truncation.
inline unsigned short Spotlight565(unsigned pixel, unsigned mask, unsigned flags)
{
    const unsigned factor = (flags & 1) ? 256 - mask : 256 + mask;
    const auto channel = [&](unsigned value, unsigned limit, unsigned disable) {
        value &= limit;
        if (!(flags & 1) && (flags & disable)) return value;
        const unsigned scaled = value * factor >> 8;
        return scaled < limit ? scaled : limit;
    };
    return static_cast<unsigned short>((channel(pixel >> 11, 31, 2) << 11) |
        (channel(pixel >> 5, 63, 4) << 5) | channel(pixel, 31, 8));
}

// Generated masks are immutable until the lighting resources are rebuilt.
// Only the visible 255 by 127 texels participate, never the pitch padding.
struct SpotlightBounds {
    int x, y, width, height;
};

inline SpotlightBounds MeasureSpotlight(const unsigned char* pixels, int pitch)
{
    int left = 255, right = 0, top = 127, bottom = 0;
    for (int y = 0; y < 127; ++y, pixels += pitch) {
        int x = 0;
        while (x < 255 && !pixels[x]) ++x;
        if (x == 255) continue;
        if (x < left) left = x;
        if (y < top) top = y;
        bottom = y + 1;
        x = 255;
        while (!pixels[x - 1]) --x;
        if (x > right) right = x;
    }
    return right ? SpotlightBounds{left, top, right - left, bottom - top} : SpotlightBounds{};
}

// Entry points shared with SpotLightClass::Draw_It.
using SpotlightBrighten = void __cdecl(unsigned char* light, unsigned short* pixels,
    int lightPitch, int pixelPitch, int width, int height);
using SpotlightBrightenTable = void __cdecl(unsigned char* light, unsigned short* pixels,
    int lightPitch, int pixelPitch, int width, int height, int* colors);

extern "C" {
    SpotlightBrighten Brighten_Color_555;
    SpotlightBrighten Brighten_Color_556;
    SpotlightBrighten Brighten_Color_565;
    SpotlightBrighten Brighten_Color_655;
    SpotlightBrightenTable MMX_Brighten_Color_555;
    SpotlightBrightenTable MMX_Brighten_Color_556;
    SpotlightBrightenTable MMX_Brighten_Color_565;
    SpotlightBrightenTable MMX_Brighten_Color_655;
}
