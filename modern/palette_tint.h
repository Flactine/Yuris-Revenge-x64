// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once

#include "display/pixel_color.h"
#include <span>

class PaletteClass;

// Match LightConvertClass::Apply_Tint's existing assembly entry points.
extern "C" {
    void __cdecl Adjust_Color_555(void* palette, void* translator, int red, int green, int blue, int intensity, bool* mask);
    void __cdecl Adjust_Color_556(void* palette, void* translator, int red, int green, int blue, int intensity, bool* mask);
    void __cdecl Adjust_Color_565(void* palette, void* translator, int red, int green, int blue, int intensity, bool* mask);
    void __cdecl Adjust_Color_655(void* palette, void* translator, int red, int green, int blue, int intensity, bool* mask);
}

namespace YR::Display {

// LightConvertClass selects normal/ion tints for both paths. The ramp
// interpolation is shared, but the legacy 16.16 steps retain FP rounding.
struct LightRamp {
    int red, green, blue, levels;

    // The legacy floating-point reciprocal can turn a neutral step into
    // 65535 under the game's round-toward-zero mode. Quantize once, exactly.
    static constexpr LightRamp FromTint(int r, int g, int b, int neutral, int levels) {
        const auto step = [neutral](int tint) { return int(std::int64_t(tint) * 65536 / neutral); };
        return {step(r), step(g), step(b), levels};
    }

    struct Factors { int red, green, blue, intensity; };
    constexpr Factors At(int level) const {
        if (levels == 1) return {red, green, blue, 65536};
        const int last = levels - 1;
        const int cutoff = levels * 30 / 200 - 1;
        const int fade = cutoff < last / 2 ? cutoff : last / 2;
        // With 2..13 levels the original first row computed 0 / 0.
        // The black endpoint is followed by full untinted intensity.
        const int intensity = !level ? 0 : level >= fade ? 65536 : (level * 65536) / fade;
        return {2 * level * red / last, 2 * level * green / last, 2 * level * blue / last, intensity};
    }
};

// One source row, 256 entries. The mask selects RGB tint or uniform intensity.
// RGB888 keeps the full 16.16 factors independently of the legacy MMX path.
void TintRow888(const PaletteClass& palette, std::span<BGRA8, 256> row,
    int red, int green, int blue, int intensity, std::span<const bool, 256> mask);

// Build_Remap_Table brightness for a single row. Index zero retains its color,
// because the draw mode, not the RGB value, decides whether to skip a pixel.
bool RemapRow888(const PaletteClass& palette, std::span<BGRA8, 256> row, int level, int levels);

} // namespace YR::Display
