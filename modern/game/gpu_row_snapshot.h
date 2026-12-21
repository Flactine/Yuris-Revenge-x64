// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../display/dx11_sprite_raster.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace YR::Display {

// Published by the game thread. Keep the existing replay copy, including
// absolute row offsets, but never extend the proof into the separate HUD.
inline void PublishSpriteRows(std::vector<SpriteRasterRow>& out, std::span<const SpriteRasterRow> rows,
    TerrainStreamPrefix prior, TerrainStreamPrefix& next)
{
    std::size_t keep = prior.rows;
    const bool track = next.id && rows.size() > next.rows && rows.size_bytes() <= UINT32_MAX &&
        (rows.size() - next.rows) * sizeof(SpriteRasterRow) >= 4096;
    if (track && prior.rowSnapshotId && prior.id == next.id && prior.rows == next.rows) {
        const auto end = (std::min)({rows.size(), out.size(), std::size_t(prior.snapshotRows)});
        // Check at most one mismatching block. Every earlier block replaces
        // both a replay copy and (on a matching device) a GPU upload.
        while (keep < end) {
            const auto block = (std::min)(std::size_t{1024}, end - keep);
            if (std::memcmp(out.data() + keep, rows.data() + keep, block * sizeof(SpriteRasterRow))) break;
            keep += block;
        }
        if (keep > prior.rows) {
            next.previousRowSnapshotId = prior.rowSnapshotId;
            next.matchingRows = static_cast<unsigned>(keep);
        }
    }
    out.resize(keep);
    out.insert(out.end(), rows.begin() + keep, rows.end());
    if (track) {
        static std::uint64_t serial = 0;
        if (keep == rows.size() && keep == prior.snapshotRows) next.rowSnapshotId = prior.rowSnapshotId;
        else {
            if (++serial == 0) ++serial;
            next.rowSnapshotId = serial;
        }
        next.snapshotRows = static_cast<unsigned>(rows.size());
    }
}

} // namespace YR::Display
