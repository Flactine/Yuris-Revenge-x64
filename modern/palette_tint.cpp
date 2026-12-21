// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Derived from the ADJUST_COLOR macro in src/winasm.asm. EA's GPL Section 7 terms apply (COPYING.md).

#include "palette_tint.h"
#include "simd/raster.h"

#include <algorithm>
#include <cstdint>

#include "getcpu.h"
#include "palette.h"

namespace {

struct Tint {
    int red;
    int green;
    int blue;
};

int MmxFactor(int factor)
{
    // PSRAD and PACKSSDW reduce each 16.16 coefficient to a signed 16-bit lane.
    return std::clamp(factor >> 4, -32768, 32767);
}

template<bool Mmx>
unsigned Scale(int component, int factor)
{
    if constexpr (Mmx) {
        // The original unpacks each color as component << 4 before PMULHW,
        // then uses PACKUSWB to clamp the result to an unsigned byte.
        return std::clamp((component * factor) >> 12, 0, 255);
    } else {
        // The scalar and CMOV paths use the low 32 product bits and clamp
        // the unsigned high word.
        const auto product = static_cast<std::uint32_t>(component) * static_cast<std::uint32_t>(factor);
        return std::min(product >> 16, std::uint32_t{255});
    }
}

template<int RedBits, int GreenBits, int BlueBits, bool Mmx>
void WritePalette(const PaletteClass& palette, unsigned short* translator,
    Tint tint, int intensity, const bool* mask)
{
    if constexpr (Mmx) {
        tint = {MmxFactor(tint.red), MmxFactor(tint.green), MmxFactor(tint.blue)};
        intensity = MmxFactor(intensity);
        if constexpr (RedBits == 5 && GreenBits == 6 && BlueBits == 5) {
            static_assert(sizeof(RGBClass) == 3 && PaletteClass::COLOR_COUNT == 256);
            if (const auto tint565 = YR::Simd::raster.tint) {
                tint565(reinterpret_cast<const unsigned char*>(&palette[0]), translator, mask,
                    {static_cast<short>(tint.red), static_cast<short>(tint.green),
                     static_cast<short>(tint.blue), static_cast<short>(intensity)});
                return;
            }
        }
    }
    const Tint untinted{intensity, intensity, intensity};
    translator[0] = 0;

    for (int i = 1; i < PaletteClass::COLOR_COUNT; ++i) {
        const auto& color = palette[i];
        const auto& factors = mask[i] ? tint : untinted;
        const auto red = Scale<Mmx>(color.Get_Red(), factors.red) >> (8 - RedBits);
        const auto green = Scale<Mmx>(color.Get_Green(), factors.green) >> (8 - GreenBits);
        const auto blue = Scale<Mmx>(color.Get_Blue(), factors.blue) >> (8 - BlueBits);
        translator[i] = static_cast<unsigned short>(
            (red << (GreenBits + BlueBits)) | (green << BlueBits) | blue);
    }
}

template<int RedBits, int GreenBits, int BlueBits>
void AdjustColor(const void* palette, void* translator, Tint tint, int intensity, const bool* mask)
{
    const auto& colors = *static_cast<const PaletteClass*>(palette);
    auto* row = static_cast<unsigned short*>(translator);
    if (Detect_MMX_Availability()) {
        WritePalette<RedBits, GreenBits, BlueBits, true>(colors, row, tint, intensity, mask);
    } else {
        WritePalette<RedBits, GreenBits, BlueBits, false>(colors, row, tint, intensity, mask);
    }
}

} // namespace

void __cdecl Adjust_Color_555(void* palette, void* translator, int red, int green, int blue, int intensity, bool* mask)
{
    AdjustColor<5, 5, 5>(palette, translator, {red, green, blue}, intensity, mask);
}

void __cdecl Adjust_Color_556(void* palette, void* translator, int red, int green, int blue, int intensity, bool* mask)
{
    AdjustColor<5, 5, 6>(palette, translator, {red, green, blue}, intensity, mask);
}

void __cdecl Adjust_Color_565(void* palette, void* translator, int red, int green, int blue, int intensity, bool* mask)
{
    AdjustColor<5, 6, 5>(palette, translator, {red, green, blue}, intensity, mask);
}

void __cdecl Adjust_Color_655(void* palette, void* translator, int red, int green, int blue, int intensity, bool* mask)
{
    AdjustColor<6, 5, 5>(palette, translator, {red, green, blue}, intensity, mask);
}
