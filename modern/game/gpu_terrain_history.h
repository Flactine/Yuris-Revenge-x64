// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "abuffer.h"
#include "zbuffer.h"
#include "game/gpu_shroud.h"

namespace YR::Display {

// The background is the prefix of the existing draw stream at the successful
// TileSurface -> CompositeSurface copy. Never keep a second frame of commands.
struct TerrainHistory {
    const Surface* tile{};
    const Surface* composite{};
    const ZBuffer* depth{};
    const ABuffer* alpha{};
    RasterBufferAddress firstZ{}, firstA{};
    unsigned scroll{};
    Rect view{0, 0, 0, 0};
    std::size_t rows{}, bytes{}, tables{}, lookups{};
    // Limit additional live work independently of the initial viewport size.
    static constexpr std::size_t MaxRows = 1u << 18;
    static constexpr std::size_t MaxExtraCommands = 1024;
    std::size_t initialCommands{};
    std::size_t forwarded{}, publishedPrefix{};

    void Changed_From(std::size_t first)
    {
        if (forwarded > first) forwarded = first;
        if (publishedPrefix > first) publishedPrefix = first;
    }
    std::uint64_t id{};

    TerrainStreamPrefix Prefix() const
    {
        if (!tile) return {};
        return {id, unsigned(rows), unsigned(bytes), unsigned(tables)};
    }

    template<class Pending>
    bool Mapped(const Pending& pending) const
    {
        // The tile capture already verified both pointers. Other blitters
        // may use an unrelated ring position even when their bounds fit.
        const auto& command = pending.command;
        if (Is_Terrain(command.mode)) return true;
        if (!pending.destPixels || !pending.alpha || !pending.depth || pending.voxel || Is_Warp(command.mode))
            return false;
        const auto maps = [&](const auto& buffer, RasterBufferAddress first, const unsigned short* data, int pitch) {
            const auto& b = buffer.Get_Bounds();
            return pitch == b.Width && command.x <= pitch - command.width &&
                reinterpret_cast<RasterBufferAddress>(data) == buffer.Wrap_Overflow(first +
                    (std::size_t(command.y - b.Y) * pitch + command.x) * sizeof(unsigned short));
        };
        return maps(*depth, firstZ, pending.depth, pending.depthStride) &&
            maps(*alpha, firstA, pending.alpha, pending.alphaStride);
    }

    bool Matches(const Surface* currentTile, const Surface* currentComposite, const Rect& viewport) const
    {
        return tile && tile == currentTile && composite == currentComposite && view == viewport &&
            depth && depth == DepthBuffer && alpha && alpha == AlphaBuffer &&
            scroll == depth->Get_Scroll() && firstZ == DepthBuffer->Get_Buffer_Offset({0, 0}) &&
            firstA == Shroud_Offset(*AlphaBuffer, {0, 0}, 1, 1, true);
    }

    template<class Stream>
    void Save(const Stream& stream, const Surface* source, const Surface* dest, const Rect& area)
    {
        // Appended rows and retired spans still count towards the hard
        // storage limits. Shared rows can grow the live queue independently.
        // Tiny edits need not trigger an expensive redraw every 129 updates.
        if (!id) initialCommands = stream.pending.size();
        if (stream.pending.size() > (1u << 18) || stream.rows.size() > MaxRows || stream.bytes.size() > (1u << 21) ||
            stream.tables.size() > (1u << 22) || stream.lookups.size() > 512 ||
            stream.pending.size() > initialCommands + MaxExtraCommands) {
            tile = nullptr;
            return;
        }
        tile = source;
        composite = dest;
        if (!id) {
            // All tactical captures run on the game thread. A reset gets a
            // fresh identity even when the same vectors and surfaces survive.
            static std::uint64_t next = 0;
            if (++next == 0) ++next;
            id = next;
        }
        depth = DepthBuffer;
        alpha = AlphaBuffer;
        scroll = depth->Get_Scroll();
        firstZ = DepthBuffer->Get_Buffer_Offset({0, 0});
        firstA = Shroud_Offset(*AlphaBuffer, {0, 0}, 1, 1, true);
        view = area;
        rows = stream.rows.size();
        bytes = stream.bytes.size();
        tables = stream.tables.size();
        lookups = stream.lookups.size();
    }
};

} // namespace YR::Display
