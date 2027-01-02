// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "motion_coverage.h"
#include <algorithm>

namespace YR::Display {
// Sparse index over a *single* step. Only the moved draws are sorted.
// Native terrain, stationary actors and their depth order stay in the
// existing GPU bins. Subsequent samples reuse the layout and upload XY only.
class MotionBins {
    using Grid = RasterBins::Grid;
    using Box = RasterBins::Footprint;
    struct Range { MotionRun run; unsigned pose, phases; Box box; };
    std::vector<Range> runs;
    std::vector<std::uint16_t> table;
    std::vector<unsigned> used;
    std::vector<SceneMove::Offset> ends;
public:
    static constexpr unsigned MaxTiles = 4096, MaxReferences = 32768, MaxActors = 2048;
    // References count ranges, not draws. Also cap expanded work for one
    // hot bin (e.g. a truckload of status pips) and for the whole dispatch.
    static constexpr unsigned MaxDrawsPerTile = 512, MaxDrawVisits = 131072;
    static_assert(RasterBins::BinWidth == 16 && RasterBins::GroupHeight == 8);
    struct Entry { unsigned x, y, first, end; };
    std::vector<Entry> entries;
    std::vector<SceneMove::Offset> offsets;
    unsigned tiles{}, actors{}, held{};
    MotionBarriers barriers;
    static_assert(sizeof(Entry) == 16 && sizeof(SceneMove::Offset) == 8);

    bool Build(unsigned width, unsigned height, SceneMotion frame)
    {
        const auto& view = frame.source;
        if (!frame || frame.moves.size() > MaxActors || view.right > width || view.bottom > height ||
            width > 16384 || height > 16384) return false;
        const Grid grid(width, height);
        // Release only the old pages, even after an interrupted build. Keep
        // the high-water mark through changes in resolution.
        for (const auto i : used) table[i] = 0;
        used.clear();
        if (table.size() < grid.size) table.resize(grid.size);
        entries.clear();
        runs.clear();
        ends.clear();
        actors = tiles = held = 0;
        // Visit without allocating inside the noexcept bin callback.
        used.reserve(MaxTiles);
        entries.reserve(MaxTiles);
        unsigned refs = 0, visits = 0, checks = 0;
        for (const auto& pose : frame.moves) {
            const auto& a = pose.world;
            const auto& b = pose.foreground;
            if (a.first >= a.end || a.end > view.worldEnd || a.end - a.first > 16 ||
                ((b.first || b.end) && (b.first < view.worldEnd || b.first >= b.end ||
                    b.end > view.hudBegin || b.end - b.first > 64)) ||
                pose.left < 0 || pose.top < 0 || pose.left >= pose.right || pose.top >= pose.bottom ||
                unsigned(pose.right) > width || unsigned(pose.bottom) > height ||
                pose.x < -64 || pose.x > 64 || pose.y < -32 || pose.y > 32) return false;
            const int l = pose.left + (std::min)(0, pose.x), t = pose.top + (std::min)(0, pose.y);
            const int r = pose.right + (std::max)(0, pose.x), d = pose.bottom + (std::max)(0, pose.y);
            if (l < int(view.left) || t < int(view.top) || r > int(view.right) || d > int(view.bottom))
                return false;
            const auto box = Box::Rectangle(l,t,r,d);
            const auto count = b.end ? 2u : 1u;
            const unsigned touches = (box.right - box.left) * (box.bottom - box.top);
            // Reject the entire swept actor, including its late foreground.
            // Its original draws remain in the immutable native bin lists.
            if (touches > MaxTiles) return false;
            if (!barriers.Empty()) {
                if ((checks += MotionBarriers::Work(box)) > MaxReferences) return false;
                if (barriers.Touches(box)) {
                    ++held;
                    continue;
                }
            }
            const unsigned draws = a.end - a.first + (b.end - b.first);
            if ((refs += count * touches) > MaxReferences ||
                (visits += draws * touches) > MaxDrawVisits) return false;
            const auto id = unsigned(ends.size());
            ends.push_back({pose.x, pose.y});
            runs.push_back({a, id, pose.phases, box});
            if (b.end) runs.push_back({b, id, 0, box});
            bool full = false;
            RasterBins::Visit(box, grid.across, [&](unsigned cell) noexcept {
                if (full) return;
                auto& key = table[cell];
                if (!key) {
                    if (used.size() == MaxTiles) { full = true; return; }
                    used.push_back(cell);
                    key = std::uint16_t(used.size());
                    entries.push_back({(cell % grid.across) * 16, (cell / grid.across) * 8});
                }
                auto& page = entries[key - 1];
                page.end += count;
                // Reuse the future start offset as a counter until the
                // exclusive scan below. No extra screen-sized array.
                if ((page.first += draws) > MaxDrawsPerTile) full = true;
            });
            if (full) return false;
        }

        tiles = unsigned(entries.size());
        entries.resize(tiles + refs);
        unsigned cursor = tiles;
        for (unsigned i = 0; i < tiles; ++i) {
            auto& cell = entries[i];
            cell.first = cursor;
            cursor += cell.end;
            cell.end = cell.first;
        }
        std::sort(runs.begin(), runs.end(), [](const Range& a, const Range& b) {
            return a.run.first < b.run.first;
        });
        unsigned previous{};
        for (const auto& run : runs) {
            if (previous > run.run.first) return false;
            previous = run.run.end;
            RasterBins::Visit(run.box, grid.across, [&](unsigned at) noexcept {
                auto& cell = entries[table[at] - 1];
                entries[cell.end++] = {run.run.first, run.run.end, run.pose, run.phases};
            });
        }
        offsets.assign(ends.size(), {});
        return cursor == entries.size();
    }

    bool Move(float fraction) noexcept
    {
        bool changed{};
        actors = 0;
        for (std::size_t i = 0; i < ends.size(); ++i) {
            const auto point = SceneMove::Offset::Interpolate(ends[i].x, ends[i].y, fraction);
            actors += point.x || point.y;
            changed |= point != offsets[i];
            offsets[i] = point;
        }
        return changed;
    }
};
} // namespace YR::Display
