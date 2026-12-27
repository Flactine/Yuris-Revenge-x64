// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdint>

namespace YR::Display {

// Render-only values. Keep RGBClass, COLORREF and the scene Z word separate.
struct RGB8 {
    std::uint8_t r, g, b;

    constexpr bool operator==(const RGB8&) const = default;

    constexpr std::uint32_t ColorRef() const {
        return r | (unsigned(g) << 8) | (unsigned(b) << 16);
    }
    static constexpr RGB8 FromColorRef(std::uint32_t value) {
        return {std::uint8_t(value), std::uint8_t(value >> 8), std::uint8_t(value >> 16)};
    }

    template<int R, int G, int B>
    constexpr std::uint16_t LegacyPixel() const {
        static_assert((R == 5 || R == 6) && (G == 5 || G == 6) && (B == 5 || B == 6)
            && R + G + B <= 16);
        return std::uint16_t(((r >> (8 - R)) << (G + B)) |
            ((g >> (8 - G)) << B) | (b >> (8 - B)));
    }

    // Match DSurface for lighting. Display output replicates the high bits.
    static constexpr RGB8 Expand565(std::uint16_t pixel) {
        return {std::uint8_t((pixel >> 8) & 248), std::uint8_t((pixel >> 3) & 252),
            std::uint8_t((pixel & 31) << 3)};
    }
    static constexpr RGB8 Display565(std::uint16_t pixel) {
        auto rgb = Expand565(pixel);
        rgb.r |= rgb.r >> 5;
        rgb.g |= rgb.g >> 6;
        rgb.b |= rgb.b >> 5;
        return rgb;
    }
};

// Trail intensity can exceed 255. DSurface and the shader truncate after
// packing, so narrowing individual channels first would change adjacent bits.
constexpr std::uint16_t PackLine565(int red, int green, int blue) {
    return std::uint16_t((unsigned(red >> 3) << 11) |
        (unsigned(green >> 2) << 5) | unsigned(blue >> 3));
}

// Straight alpha. 0xAARRGGBB, memory order B,G,R,A on x64.
struct BGRA8 {
    std::uint32_t word;

    static constexpr BGRA8 Pack(RGB8 rgb, std::uint8_t alpha = 255) {
        return {(unsigned(alpha) << 24) | (unsigned(rgb.r) << 16) | (unsigned(rgb.g) << 8) | rgb.b};
    }
    constexpr RGB8 Color() const {
        return {std::uint8_t(word >> 16), std::uint8_t(word >> 8), std::uint8_t(word)};
    }
    constexpr std::uint8_t Alpha() const { return std::uint8_t(word >> 24); }
};
static_assert(sizeof(BGRA8) == 4);

// Opaque scene, in the palette's display space. The blend labels specify
// background weight, not foreground opacity. Round once after adding both
// products so unchanged colors survive an arbitrary number of layers.
constexpr BGRA8 MixScene8(BGRA8 foreground, BGRA8 background, unsigned backgroundWeight)
{
    const auto weight = backgroundWeight < 256u ? backgroundWeight : 256u;
    const auto channel = [=](unsigned a, unsigned b) {
        return std::uint8_t((a * (256u - weight) + b * weight + 128u) >> 8);
    };
    const auto a = foreground.Color(), b = background.Color();
    return BGRA8::Pack({channel(a.r,b.r), channel(a.g,b.g), channel(a.b,b.b)});
}

} // namespace YR::Display
