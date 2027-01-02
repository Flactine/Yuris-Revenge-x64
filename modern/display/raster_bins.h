// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_sprite_raster.h"
#include <bit>
#include <limits>
#include <type_traits>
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

// Exact half-open bounds, shared by the resident layout check and bin
// construction. Validated D3D11 extents are at most 16384 pixels per side.
// Dedicated dispatches have the unique empty footprint.
struct Footprint {
    std::uint16_t left, top, right, bottom;
    bool operator==(const Footprint& other) const noexcept
    {
        return std::bit_cast<std::uint64_t>(*this) == std::bit_cast<std::uint64_t>(other);
    }

    // Physical bounds, including commands handled outside the raster lists.
    // The inputs are validated, non-empty, half-open screen coordinates.
    static Footprint Rectangle(unsigned x, unsigned y, unsigned right, unsigned bottom) noexcept
    {
        return {std::uint16_t(x / BinWidth), std::uint16_t(y / GroupHeight),
            std::uint16_t((right - 1) / BinWidth + 1),
            std::uint16_t((bottom - 1) / GroupHeight + 1)};
    }
    static Footprint Of(const SpriteRasterCommand& command) noexcept
    {
        if (command.mode == SceneRasterMode::DepthAntialiasLine || command.mode == SceneRasterMode::Chrono
            || command.Ordered_RLE()) return {};
        return Rectangle(command.x, command.y, command.x + command.width, command.y + command.height);
    }
};
static_assert(sizeof(Footprint) == 8);

template<class F>
inline void VisitRows(Footprint bounds, unsigned across, F apply) noexcept
{
    for (unsigned row = bounds.top; row < bounds.bottom; ++row) {
        const unsigned base = row * across;
        apply(base + bounds.left, base + bounds.right);
    }
}

template<class F>
inline void Visit(Footprint bounds, unsigned across, F apply) noexcept
{
    VisitRows(bounds, across, [&](unsigned first, unsigned end) {
        for (unsigned at = first; at < end; ++at) apply(at);
    });
}

template<class F>
inline void Visit(const SpriteRasterCommand& command, unsigned across, F apply) noexcept
{
    Visit(Footprint::Of(command), across, apply);
}

struct Grid {
    unsigned across;
    std::size_t size;

    Grid(unsigned width, unsigned height)
        : across((width + BinWidth - 1) / BinWidth),
          size(std::size_t(across) * ((height + GroupHeight - 1) / GroupHeight)) {}
};

inline constexpr auto MaxIndices = (std::numeric_limits<unsigned>::max)() / sizeof(unsigned);

// Serial and detached layouts share the scatter order and overflow checks.
// Detached input contains only the validated half-open integer footprints.
template<class Index, class Source, class Ordered, class Cancel>
bool BuildLayout(Grid grid, std::span<const Source> commands,
    std::vector<CommandBin>& bins, std::vector<Index>& indices, Ordered ordered,
    Footprint* record, Cancel cancelled)
{
    const auto footprint = [](const Source& item) {
        if constexpr (std::is_same_v<Source, Footprint>) return item;
        else return Footprint::Of(item);
    };
    // Only the command number narrows. Bin offsets and counts may exceed 65535.
    if (!commands.empty() && commands.size() - 1 > (std::numeric_limits<Index>::max)()) return false;
    bins.assign(grid.size, {});
    auto* next = record;
    for (unsigned i = 0; i < commands.size(); ++i) {
        if (!(i & 255u) && cancelled()) return false;
        // Count spans with unsigned differences. A row ending at its right
        // edge cancels at the start of the next row. No sentinel is needed.
        const auto bounds = footprint(commands[i]);
        if (next) *next++ = bounds;
        VisitRows(bounds, grid.across, [&](unsigned first, unsigned end) {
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
    if (cancelled()) return false;
    indices.resize(count);
    for (unsigned i = 0; i < commands.size(); ++i) {
        if (!(i & 255u) && cancelled()) return false;
        const auto& command = commands[i];
        Visit(record ? record[i] : footprint(command), grid.across, [&](unsigned at) {
            auto& bin = bins[at];
            indices[bin.first + bin.count++] = static_cast<Index>(i);
        });
        if (!ordered(i, command)) return false;
    }
    return true;
}

// Keep the ordered dispatch callback in the fill pass. No additional command walk.
template<class Index, class Ordered>
bool Serial(Grid grid, std::span<const SpriteRasterCommand> commands,
    std::vector<CommandBin>& bins, std::vector<Index>& indices, Ordered ordered,
    Footprint* record = nullptr)
{
    return BuildLayout(grid, commands, bins, indices, ordered, record, [] { return false; });
}

} // namespace YR::Display::RasterBins
