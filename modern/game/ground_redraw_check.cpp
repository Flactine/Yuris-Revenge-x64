// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "ground_redraw.h"
#include "ecs/battle_view.h"
#include "ecs/building_surface.h"
#include <cstdio>

namespace {
struct Box {
    int X, Y, Width, Height;
    bool Is_Overlapping(const Box& b) const {
        return X < b.X + b.Width && X + Width > b.X &&
            Y < b.Y + b.Height && Y + Height > b.Y;
    }
};
struct Draw {
    int slot;
    Box clip;
    bool operator==(const Draw& other) const {
        return slot == other.slot && clip.X == other.clip.X && clip.Y == other.clip.Y &&
            clip.Width == other.clip.Width && clip.Height == other.clip.Height;
    }
};
using Batch = YR::Display::GroundRedraw<Box>;

template<bool Reverse>
bool Compare(Batch& batch, const std::vector<Box>& bounds, const std::vector<Box>& clips)
{
    std::vector<Draw> expected, actual;
    const int size = static_cast<int>(bounds.size());
    for (const auto& clip : clips) {
        batch.Add(clip);
        for (int i = 0; i < size; ++i) {
            const int slot = Reverse ? size - 1 - i : i;
            if (slot % 5 != 3 && bounds[slot].Is_Overlapping(clip))
                expected.push_back({slot, clip});
        }
    }
    int visits = 0;
    batch.Replay<Reverse>(size, [&](int slot, Box& box) {
        ++visits;
        box = bounds[slot];
        return slot % 5 != 3;
    }, [&](int slot, Box clip) {
        actual.push_back({slot, clip});
        clip.Width = 0; // Real Render takes a mutable local clip.
    });
    return visits == (clips.empty() ? 0 : size) && expected == actual && !batch.Active();
}
}

int main()
{
    using YR::ECS::BuildingSurface;
    static_assert(!BuildingSurface::Capture(false, true, true).Making());
    static_assert(BuildingSurface::Capture(false, false, true).Making());
    static_assert(BuildingSurface::Capture(true, true, true).Making());
    static_assert(!BuildingSurface::Capture(true, false, false).Shifted());
    static_assert(BuildingSurface::Capture(true, true, true).Shifted());
    constexpr auto open = BuildingSurface::Capture(false, true, true, true);
    static_assert(open.Gate() && !open.Bib() && open.Valid(true) && !open.Valid(false));
    static_assert(!BuildingSurface{6}.Valid(true) && !BuildingSurface{8}.Valid(true) && !BuildingSurface{1}.Valid(false));
    YR::ECS::GroundAudience ground;
    YR::ECS::BattleView eye{1, 4};
    const auto repaint = [&](bool fog = true) {
        return ground.Begin(eye, fog) && !ground.Begin(eye, fog);
    };
    if (!repaint()) return 5;
    eye.fullMap = true;
    if (!repaint()) return 6;
    eye.fullMap = false;
    if (!repaint()) return 7;
    eye.observer = true;
    if (!repaint()) return 8;
    ++eye.player;
    if (!repaint()) return 9;
    ++eye.world;
    if (!repaint() || !repaint(false)) return 10;
    ground.Invalidate();
    if (!repaint(false)) return 11;
    eye.debug = true;
    if (!repaint(false)) return 12;

    // Compare the short-circuit decision to the original branching, including
    // the first pan and a camera coordinate change smaller than one pixel.
    for (unsigned mask = 0; mask < 128; ++mask) {
        const bool full = mask & 1, dirty = mask & 2, requested = mask & 4;
        const bool first = mask & 8, moved = mask & 16, pixels = mask & 32, building = mask & 64;
        bool expected = full;
        if (!expected) {
            bool pan = true;
            if (first) expected = building;
            else if (building) expected = true;
            else if (!dirty) {
                if (requested) expected = true;
                else pan = moved;
            }
            if (!expected && pan) expected = requested || dirty || pixels;
        }
        const bool actual = full || YR::Display::Ground_Needs_Redraw(dirty || requested, first, moved, pixels) || building;
        if (expected != actual) return 4;
    }
    Batch batch;
    std::vector<Box> objects{{0,0,10,10}, {-5,-5,30,30}, {10,0,10,10}, {0,0,10,10}, {1,1,0,0}};
    const std::vector<Box> regions{{0,0,10,10}, {0,0,10,10}, {-10,-10,11,11}, {10,0,5,10}, {-30,-30,60,60}};
    if (!Compare<false>(batch, objects, regions) || !Compare<true>(batch, objects, regions)) return 1;
    // New scene, changed viewport and object order, no old candidates.
    objects = {{200,40,20,20}, {-40,12,4,4}};
    if (!Compare<true>(batch, objects, {{200,40,10,10}}) || !Compare<false>(batch, objects, {}) ||
        !Compare<false>(batch, {}, regions)) return 2;
    std::vector<Box> cells;
    for (int i = 0; i < 2000; ++i) objects.push_back({i*37%6000-3000, i*61%3200-1600, 130, 98});
    for (int i = 0; i < 800; ++i) cells.push_back({i*21%1920, i*13%1080, 60, 30});
    if (!Compare<true>(batch, objects, cells) || !Compare<false>(batch, objects, cells)) return 3;
    std::puts("Ground redraw matches per-clip traversal in both orders with one layer scan per pass.");
}
