// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_sprite_raster.h"
#include <limits>
#include <vector>
#include <windows.h>

namespace YR::Display::RasterBins {

inline constexpr unsigned BinWidth = 16;
inline constexpr unsigned GroupHeight = 8;

struct CommandBin {
    unsigned first;
    unsigned count;
};

struct RasterWork {
    RECT bounds{};
    std::uint64_t direct{}, longRuns{};

    void Include(const SpriteRasterCommand& c, bool initializeScene)
    {
        const auto area = unsigned(c.width * c.height);
        if (Is_Terrain(c.mode) || c.voxelSlot != SpriteRasterCommand::NoVoxel ||
            c.mode == SceneRasterMode::IndexedSprite) direct += area;
        else if (c.width >= 128 && (c.mode == SceneRasterMode::LitSprite ||
            c.mode == SceneRasterMode::ShadowSprite || Is_Blend(c.mode))) longRuns += area;

        // The initial native dispatch always restores the entire target.
        if (initializeScene) return;
        if (!bounds.right) bounds = {c.x, c.y, c.x + c.width, c.y + c.height};
        else {
            bounds.left = (std::min)(bounds.left, LONG(c.x));
            bounds.top = (std::min)(bounds.top, LONG(c.y));
            bounds.right = (std::max)(bounds.right, LONG(c.x + c.width));
            bounds.bottom = (std::max)(bounds.bottom, LONG(c.y + c.height));
        }
    }

    bool Fine(const RECT& area) const
    {
        // Four workers amortize command lookup when random-access sources
        // cover the dispatch. Prefer long spans for sparse and RLE-heavy work.
        return direct > longRuns * 4 && direct >= unsigned((area.right - area.left) * (area.bottom - area.top)) / 2;
    }
};

// Validated, clipped commands only. Dedicated dispatches have no bin entries.
template<class F>
inline void VisitRows(const SpriteRasterCommand& command, unsigned across, F apply) noexcept
{
    if (command.mode == SceneRasterMode::DepthAntialiasLine || command.mode == SceneRasterMode::Chrono
        || command.Ordered_RLE()) return;
    const auto x = static_cast<unsigned>(command.x) / BinWidth;
    const auto y = static_cast<unsigned>(command.y) / GroupHeight;
    const auto right = static_cast<unsigned>(command.x + command.width - 1) / BinWidth;
    const auto bottom = static_cast<unsigned>(command.y + command.height - 1) / GroupHeight;
    for (auto row = y; row <= bottom; ++row) {
        const unsigned base = row * across;
        apply(base + x, base + right + 1);
    }
}

template<class F>
inline void Visit(const SpriteRasterCommand& command, unsigned across, F apply) noexcept
{
    VisitRows(command, across, [&](unsigned first, unsigned end) {
        for (unsigned at = first; at < end; ++at) apply(at);
    });
}

struct Grid {
    unsigned across;
    std::size_t size;

    Grid(unsigned width, unsigned height)
        : across((width + BinWidth - 1) / BinWidth),
          size(std::size_t(across) * ((height + GroupHeight - 1) / GroupHeight)) {}
};

inline constexpr auto MaxIndices = (std::numeric_limits<unsigned>::max)() / sizeof(unsigned);

// Keep the ordered dispatch callback in the fill pass. No additional command walk.
template<class Index, class Ordered>
bool Serial(Grid grid, std::span<const SpriteRasterCommand> commands,
    std::vector<CommandBin>& bins, std::vector<Index>& indices, Ordered ordered)
{
    // Only the command number narrows. Bin offsets and counts may exceed 65535.
    if (!commands.empty() && commands.size() - 1 > (std::numeric_limits<Index>::max)()) return false;
    bins.assign(grid.size, {});
    for (const auto& command : commands) {
        // Count spans with unsigned differences. A row ending at its right
        // edge cancels at the start of the next row. No sentinel is needed.
        VisitRows(command, grid.across, [&](unsigned first, unsigned end) {
            ++bins[first].count;
            if (end < grid.size) --bins[end].count;
        });
    }
    std::size_t count = 0;
    unsigned active = 0;
    for (auto& bin : bins) {
        bin.first = static_cast<unsigned>(count);
        active += bin.count;
        count += active;
        if (count > MaxIndices) return false;
        bin.count = 0;
    }
    indices.resize(count);
    for (unsigned i = 0; i < commands.size(); ++i) {
        const auto& command = commands[i];
        Visit(command, grid.across, [&](unsigned at) {
            auto& bin = bins[at];
            indices[bin.first + bin.count++] = static_cast<Index>(i);
        });
        if (!ordered(i, command)) return false;
    }
    return true;
}

} // namespace YR::Display::RasterBins
