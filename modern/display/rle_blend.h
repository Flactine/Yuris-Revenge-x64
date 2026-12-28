// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::Display {

// The existing tint field carries a blend mask for these commands. Capture
// the choice at submission so delayed CPU/GPU playback never rereads rules.
inline constexpr unsigned RleRoundedMask = 0xf7deu;
inline bool fixTransparencyBlitters = true;

inline unsigned RleBlendMask(unsigned mask) noexcept
{
    // Do not reinterpret RGB555, palette indices or arbitrary color masks.
    return fixTransparencyBlitters && (mask == 0x7befu || mask == 0x39e7u)
        ? RleRoundedMask : mask;
}

struct RleBlend565 {
    unsigned shift, mask, foreground, background;

    constexpr RleBlend565(unsigned percent, unsigned tint) noexcept
        : shift(percent == 50 ? 1u : 2u), mask(tint & 0xffffu),
          foreground(percent == 25 ? 3u : 1u), background(percent == 75 ? 3u : 1u) {}

    // Independent, upward-rounded half sums. Each channel loses only its
    // own low bit in the subtraction. Never read a neighboring palette word.
    static constexpr unsigned Half(unsigned a, unsigned b) noexcept
    {
        return (a | b) - (((a ^ b) & RleRoundedMask) >> 1);
    }

    constexpr unsigned short operator()(unsigned source, unsigned before) const noexcept
    {
        source &= 0xffffu;
        before &= 0xffffu;
        if (mask == RleRoundedMask) {
            if (shift == 1) return static_cast<unsigned short>(Half(source, before));
            // Put green in the high word, leaving two carry bits above
            // each channel. Add three per channel for ceil((3a + b) / 4).
            // This is identical to two rounded halves in the shader.
            constexpr unsigned channels = 0x07e0f81fu;
            const unsigned a = (source | (source << 16)) & channels;
            const unsigned b = (before | (before << 16)) & channels;
            const unsigned rounded = ((a * foreground + b * background + 0x00601803u) >> 2) & channels;
            return static_cast<unsigned short>(rounded | (rounded >> 16));
        }
        return static_cast<unsigned short>(((source >> shift) & mask) * foreground +
                                           ((before >> shift) & mask) * background);
    }
};

} // namespace YR::Display
