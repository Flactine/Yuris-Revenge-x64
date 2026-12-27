// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "scene_color.h"

namespace YR::Display {

// Optional production provenance. Standalone UI fixtures can leave these
// unset or inject providers without linking the game palette/PCX owners.
struct UiColorSources888 {
    std::span<const BGRA8> (*palette)(const void*, std::size_t){};
    std::span<const BGRA8> (*image)(const void*, std::size_t pitchBytes, const void* current){};
};
inline UiColorSources888 uiColors888;

inline std::span<const BGRA8> UiPalette888(const void* table)
{
    if (!requestRgb888 || !table || !uiColors888.palette) return {};
    const auto colors = uiColors888.palette(table, 256);
    return colors.size() == 256 ? colors : std::span<const BGRA8>{};
}

} // namespace YR::Display
