// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../display/dx11_sprite_raster.h"
#include "../display/scene_color.h"
#include <cstring>
#include <vector>

namespace YR::Display {

// Single game-thread producer, before sidebar packets are appended. Keep
// the replay copy as the witness, never a palette pointer or a hash.
inline void PublishSpriteTables(std::vector<unsigned>& out, SceneColors888& high,
    std::span<const unsigned> values, const SceneColors888& source,
    const TerrainStreamPrefix& prior, TerrainStreamPrefix& next, bool enabled)
{
    const auto end = values.size();
    const auto bytes = (end - next.tables) * sizeof(unsigned);
    const bool track = enabled && next.id && end <= UINT32_MAX && bytes >= 16384 && bytes <= 1024 * 1024;
    const bool indexed = source.Matches(values);
    const bool same = track && prior.tableSnapshotId && prior.id == next.id && prior.tables == next.tables &&
        prior.snapshotTables == end && out.size() >= end &&
        !std::memcmp(out.data() + next.tables, values.data() + next.tables, bytes) &&
        (!indexed || (high.Matches(out) && high.SameForeground(source, next.tables)));
    const auto keep = same ? end : std::size_t(prior.tables);
    out.resize(keep);
    if (keep < end) out.insert(out.end(), values.begin() + keep, values.end());
    if (indexed) high.Publish(out, source, keep);
    else high.Reset();

    next.tableSnapshotId = 0;
    next.snapshotTables = 0;
    if (!track) return;
    static std::uint64_t serial{};
    if (!same && ++serial == 0) ++serial;
    next.tableSnapshotId = same ? prior.tableSnapshotId : serial;
    next.snapshotTables = static_cast<unsigned>(end);
}

} // namespace YR::Display
