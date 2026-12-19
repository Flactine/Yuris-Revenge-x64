// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
namespace GameExtensions::Heading {
using std::uint16_t;

namespace ghost_detail {

constexpr uint16_t Pack(unsigned r, unsigned g, unsigned b) noexcept {
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

constexpr uint16_t HalfBlend(uint16_t a, uint16_t b) noexcept {
    return Pack(
        (((a >> 11) & 31u) + ((b >> 11) & 31u)) / 2u,
        (((a >> 5) & 63u) + ((b >> 5) & 63u)) / 2u,
        ((a & 31u) + (b & 31u)) / 2u);
}

// RGB565 channels expand to eight bits before luminance quantization.
constexpr unsigned Intensity16(uint16_t art) noexcept {
    const unsigned r5 = (art >> 11) & 31u;
    const unsigned g6 = (art >> 5) & 63u;
    const unsigned b5 = art & 31u;
    const unsigned r8 = (r5 << 3) | (r5 >> 2);
    const unsigned g8 = (g6 << 2) | (g6 >> 4);
    const unsigned b8 = (b5 << 3) | (b5 >> 2);
    return ((77u * r8 + 150u * g8 + 29u * b8) >> 8) >> 4;
}

} // namespace ghost_detail

// Pure color operation; coverage is deliberately not inferred from art == 0.
constexpr uint16_t Tint565(
    uint16_t base, uint16_t art, bool canEnter, bool large) noexcept
{
    using namespace ghost_detail;

    if (large) {
        const unsigned intensity = Intensity16(art); // Exactly 0..15.
        const uint16_t tint = canEnter
            ? Pack(0, intensity * 63u / 15u, 0)
            : Pack(intensity * 31u / 15u, 0, 0);
        return HalfBlend(base, tint);
    }

    if (!canEnter) {
        // Mild red: 75% art + 25% red, then 50% over the framebuffer.
        art = Pack(
            (3u * ((art >> 11) & 31u) + 31u) / 4u,
            (3u * ((art >> 5) & 63u)) / 4u,
            (3u * (art & 31u)) / 4u);
    }

    return HalfBlend(base, art);
}
}
