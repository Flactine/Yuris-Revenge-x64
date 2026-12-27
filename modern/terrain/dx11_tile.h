// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace YR::Display {

inline constexpr int TerrainDiamondWidth = 60;
inline constexpr int TerrainDiamondRows = 29;
inline constexpr unsigned TerrainDiamondBytes = 900;

// The TMP land code describes a whole cell for simulation. This independent
// classification describes only the visible texels, in original source order.
struct TileWaterMask {
    enum Kind : unsigned { Automatic, Bank, Littoral, Mixed };
    Kind kind = Automatic;
    std::vector<unsigned> words;
};

struct TerrainRect {
    int x;
    int y;
    int width;
    int height;
};

struct TerrainDiamondRow {
    unsigned firstColumn;
    unsigned pixelCount;
    unsigned sourceOffset;
};

struct TerrainDiamond {
    TerrainRect bounds{};
    std::array<TerrainDiamondRow, TerrainDiamondRows> rows{};
};

// TMP packs only the visible diamond bytes. Its thirtieth row is empty.
// Preserve each remaining row's original byte offset after clipping.
inline TerrainDiamond Prepare_Terrain_Diamond(int x, int y, TerrainRect clip) noexcept
{
    const auto left = (std::max)(x, clip.x);
    const auto top = (std::max)(y, clip.y);
    const auto right = (std::min)(std::int64_t{x} + TerrainDiamondWidth, std::int64_t{clip.x} + clip.width);
    const auto bottom = (std::min)(std::int64_t{y} + TerrainDiamondRows, std::int64_t{clip.y} + clip.height);
    if (left >= right || top >= bottom) return {};

    TerrainDiamond diamond{};
    diamond.bounds = {left, top, static_cast<int>(right - left), static_cast<int>(bottom - top)};
    unsigned sourceOffset = 0;
    for (int row = 0; row < TerrainDiamondRows; ++row) {
        const auto rowY = std::int64_t{y} + row;
        const int rowWidth = 4 * (std::min)(row + 1, TerrainDiamondRows - row);
        if (rowY >= top && rowY < bottom) {
            const auto rowLeft = std::int64_t{x} + (TerrainDiamondWidth - rowWidth) / 2;
            const auto visibleLeft = (std::max)(rowLeft, std::int64_t{left});
            const auto visibleRight = (std::min)(rowLeft + rowWidth, right);
            if (visibleLeft < visibleRight) {
                diamond.rows[static_cast<unsigned>(rowY - top)] = {
                    static_cast<unsigned>(visibleLeft - left), static_cast<unsigned>(visibleRight - visibleLeft),
                    sourceOffset + static_cast<unsigned>(visibleLeft - rowLeft)};
            }
        }
        sourceOffset += rowWidth;
    }
    return diamond;
}

} // namespace YR::Display
