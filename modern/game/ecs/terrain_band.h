// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include <cstdint>

namespace YR::ECS {

// The four tactical consumers use three different native scan footprints.
// In all of them one row advances (x,y) by (1,-1) for each column.
enum class GroundPass { Tile, Shadow, Overlay };

struct TerrainBand {
    // Absolute unraised top vertex in the engine's 60 x 30 projection.
    // A cell admitted by the radar diamond always has both axes positive.
    // This avoids the truncation of negative cell centres in Coord_Whole.
    struct Point {
        int x, y;
        static constexpr Point From(int cx, int cy) noexcept { return {(cx - cy) * 30, (cx + cy) * 15}; }
        constexpr Point Column(int i) const noexcept { return {x + i * 60, y}; }
    };
    struct Row {
        int x, y, count;
        constexpr Point Origin() const noexcept { return Point::From(x, y); }
    };
    int begin{}, end{}; // Absolute source row ordinals, even on a clipped map.
    int x{}, y{};
    struct Span { int first{}, count{}; } span[2]{};
    bool clipped{};

    static TerrainBand Make(GroundPass pass, int originX, int originY, int columns, int rows,
        int mapWidth, int mapHeight, bool clip = true) noexcept
    {
        const bool overlay = pass == GroundPass::Overlay;
        const bool shadow = pass == GroundPass::Shadow;
        // Retain the original short Cell conversion before adding the row.
        const int bx = std::int16_t(originX - (overlay ? 4 : 2));
        const int by = std::int16_t(originY + (overlay ? -2 : shadow ? 3 : 0));
        columns += shadow ? 7 : 4;
        rows += overlay ? 22 : shadow ? 20 : 17;
        TerrainBand band{0, rows, bx, by, {{0, columns}, {0, columns}}, false};
        // Preserve cell wrapping and native bounds checks on exceptional input.
        if (!clip || columns < 1 || rows < 1 || mapWidth < 1 || mapHeight < 1 ||
            mapWidth > INT16_MAX || mapHeight > INT16_MAX || columns > INT16_MAX || rows > INT16_MAX ||
            bx + (rows - 1) / 2 + columns - 1 > INT16_MAX ||
            by - columns + 1 < INT16_MIN || by + rows / 2 > INT16_MAX) return band;
        band.clipped = true;
        // MapClass::In_Radar: W < x+y <= W+2H. The sum advances by
        // exactly one per row, and PlayRect.X/Y do not participate.
        const int before = mapWidth - (bx + by) + 1;
        if (before > band.begin) band.begin = before;
        if (before + 2 * mapHeight < band.end) band.end = before + 2 * mapHeight;
        if (band.begin >= band.end) {
            band.begin = band.end = 0;
            return band;
        }
        // Strict -W < x-y < W. The odd row starts one lower, so the
        // entire band needs only two column spans, regardless of height.
        for (int parity = 0; parity < 2; ++parity) {
            const int d = bx - by - parity;
            const int first = d <= -mapWidth ? (-mapWidth - d) / 2 + 1 : 0;
            int stop = d < mapWidth ? (mapWidth - d + 1) / 2 : 0;
            if (stop > columns) stop = columns;
            band.span[parity] = stop > first ? Span{first, stop - first} : Span{};
        }
        return band;
    }

    Row At(int ordinal) const noexcept
    {
        const auto& s = span[ordinal & 1];
        return {x + ordinal / 2 + s.first, y + (ordinal + 1) / 2 - s.first, s.count};
    }

    template<bool Reverse, class Visit>
    void Rows(Visit visit) const
    {
        if constexpr (Reverse) {
            for (int i = end; i > begin; ) visit(At(--i));
        } else {
            for (int i = begin; i < end; ++i) visit(At(i));
        }
    }
};

} // namespace YR::ECS
