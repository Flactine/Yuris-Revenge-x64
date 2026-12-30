// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "coord.h"

namespace YR::ECS {
// Preserve the original integer stride. The source is sampled and the
// destination is excluded. Heights can change even within the same tile.
struct ProjectilePath {
    template<class Lookup, class Blocks>
    static auto First(const Coord& source, const Coord& target, Lookup lookup, Blocks blocks)
        -> decltype(lookup(source.As_Cell())) {
        const Cell from = source.As_Cell(), to = target.As_Cell();
        const int dx = from.X > to.X ? from.X - to.X : to.X - from.X;
        const int dy = from.Y > to.Y ? from.Y - to.Y : to.Y - from.Y;
        const int steps = dx > dy ? dx : dy;
        auto* start = lookup(from);
        auto* end = lookup(to);
        if (!steps) return nullptr;
        const Coord delta = target - source;
        const Coord step(delta.X / steps,delta.Y / steps,delta.Z / steps);
        auto* previous = start;
        for (int i = 0; i < steps; ++i) {
            const Coord point = source + step * i;
            // Use the real lookup even at i=0: sparse maps share InvalidCell.
            auto* tile = lookup(point.As_Cell());
            if (blocks(start,end,previous,tile,point.Z)) return tile;
            previous = tile;
        }
        return nullptr;
    }
};
}
