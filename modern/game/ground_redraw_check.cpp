// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#include "ground_redraw.h"
#include "terrain_plan.h"
#include "terrain_requests.h"
#include <algorithm>
#include <cstring>
#include "ecs/battle_view.h"
#include "ecs/ground_roles.h"
#include "ecs/building_surface.h"
#include <cstdio>

namespace {
struct Box {
    int X, Y, Width, Height;
    bool operator==(const Box&) const = default;
    bool Is_Overlapping(const Box& b) const {
        return X < b.X + b.Width && X + Width > b.X &&
            Y < b.Y + b.Height && Y + Height > b.Y;
    }
};
#define CHECK_PLAN(test) do { if (!(test)) { std::fprintf(stderr, "terrain line %d: %s\n", __LINE__, #test); return false; } } while (false)

Box Intersect(const Box& a, const Box& b)
{
    const auto x = std::max(a.X, b.X), y = std::max(a.Y, b.Y);
    const auto w = std::min(a.X + a.Width, b.X + b.Width) - x;
    const auto h = std::min(a.Y + a.Height, b.Y + b.Height) - y;
    return w > 0 && h > 0 ? Box{x, y, w, h} : Box{};
}

// Match TRect's directional right/bottom expansion, including its extra pixel.
Box Union(const Box& first, const Box& second)
{
    const auto x = std::min(first.X, second.X), y = std::min(first.Y, second.Y);
    const int right = first.X + first.Width, bottom = first.Y + first.Height;
    return {x, y, (right < second.X + second.Width ? second.X + second.Width + 1 : right) - x,
        (bottom < second.Y + second.Height ? second.Y + second.Height + 1 : bottom) - y};
}

bool TerrainEdges()
{
    using Edges = YR::Display::TerrainPanEdges<Box>;
    Edges edges;
    const Box view{13, -7, 1024, 768};
    unsigned classified = 0, survivors = 0;
    for (int dy : {-31, 0, 1, 177}) {
        for (int dx : {-219, -1, 0, 18, 320}) {
            const auto pan = YR::Display::TerrainPan<Box>::Make(view, view, dx, dy);
            const auto area = [](unsigned i) {
                return Box{int(i * 167 % 1340) - 160, int(i * 19 % 1010) - 115,
                    1 + int(i % 76), 1 + int(i % 35)};
            };
            unsigned calls = 0;
            std::vector<unsigned> recorded;
            const auto through = edges.Prepare(pan.source, 4097, [] { return true; }, [&](unsigned i) {
                ++calls;
                return area(i);
            }, [&](unsigned i, bool cut) { recorded.push_back(2*i + unsigned(cut)); });
            CHECK_PLAN(calls == through && edges.source == pan.source && through <= 4097);
            classified += through;
            // The compact block must keep native order across disjoint
            // boxes and reserve exactly the edges patched after return.
            std::size_t cursor = 0;
            for (unsigned i = 0; i < through; ++i) {
                const auto b = area(i), kept = Intersect(pan.source, b);
                if (!kept.Width || !kept.Height) continue;
                CHECK_PLAN(cursor < recorded.size() && recorded[cursor] == 2*i + unsigned(kept != b));
                ++cursor;
            }
            CHECK_PLAN(cursor == recorded.size());
            survivors += unsigned(cursor);
            // A late surface read may remove the tail after preparation.
            for (unsigned end : {0u, through / 3, through}) {
                std::vector<unsigned> actual, expected;
                edges.Visit_Edges(end, [&](unsigned i) { actual.push_back(i); });
                for (unsigned i = 0; i < end; ++i) {
                    const auto b = area(i);
                    const auto kept = Intersect(pan.source, b);
                    if (kept.Width && kept.Height && kept != b) expected.push_back(i);
                }
                CHECK_PLAN(actual == expected);
            }
        }
    }
    unsigned reads = 0, checks = 0;
    const auto middle = [&](unsigned) { ++reads; return view; };
    CHECK_PLAN(!edges.Prepare(view, 30, [] { return false; }, middle) && !reads && !edges.count);
    CHECK_PLAN(edges.Prepare(view, 500, [&] { return ++checks <= 2; }, middle) == 2 * Edges::Chunk);
    CHECK_PLAN(checks == 3 && reads == 2 * Edges::Chunk && !edges.count);
    CHECK_PLAN(edges.Prepare(view, 65537, [] { return true; }, middle) == Edges::Limit && !edges.count);
    CHECK_PLAN(edges.Prepare(view, 4096, [] { return true; },
        [](unsigned) { return Box{12, 4, 2, 1}; }) == Edges::Capacity && edges.count == Edges::Capacity);
    CHECK_PLAN(edges.slot[Edges::Capacity - 1] == Edges::Capacity - 1);
    CHECK_PLAN(!edges.Prepare(Box{}, 1, [] { return true; }, middle) && !edges.count);
    std::printf("PASS %u pan boxes, %u ordered candidate commands, signed cuts, prefix edits, budget and capacity, %zu-byte scratch.\n",
        classified, survivors, sizeof(Edges));
    return true;
}

bool TerrainGeometry()
{
    using Plan = YR::Display::TerrainPlan<Box>;
    using Pan = YR::Display::TerrainPan<Box>;
    const Box view{7, 11, 37, 23}, canvas{4, 8, 45, 28};
    int samples{};
    for (int y = 1 - view.Height; y < view.Height; ++y) {
        for (int x = 1 - view.Width; x < view.Width; ++x) {
            const auto p = Pan::Make(view, canvas, x, y);
            Box moved = view;
            moved.X += x;
            moved.Y += y;
            CHECK_PLAN(p.retained == Intersect(view, moved));
            moved = canvas;
            moved.X -= x;
            moved.Y -= y;
            CHECK_PLAN(p.source == Intersect(canvas, moved));
            moved.X += 2 * x;
            moved.Y += 2 * y;
            CHECK_PLAN(p.destination == Intersect(canvas, moved));
            // Each viewport pixel belongs to one pass. The corner belongs to X.
            for (int j = 0; j < view.Height; ++j) {
                for (int i = 0; i < view.Width; ++i) {
                    const Box dot{view.X + i, view.Y + j, 1, 1};
                    const bool freshX = unsigned(i - x) >= unsigned(view.Width);
                    const bool freshY = unsigned(j - y) >= unsigned(view.Height);
                    CHECK_PLAN((Intersect(p.xStrip, dot) == dot) == freshX);
                    CHECK_PLAN((Intersect(p.yStrip, dot) == dot) == (!freshX && freshY));
                    CHECK_PLAN((Intersect(p.retained, dot) == dot) == (!freshX && !freshY));
                    ++samples;
                }
            }
        }
    }
    std::printf("PASS %d pixel classifications across all signs, offset view and unequal canvas.\n", samples);
    Plan plan;
    const Plan::Stamp original{view, canvas, 2, -10, -3, -6, 80, {5, 7}, 11, true};
    int reads{}, projects{}, budget{};
    auto prepare = [&](const auto& key, int areas, int slots, int allowed) {
        reads = projects = 0;
        budget = allowed;
        plan.Prepare(key, areas, slots, [&]{ return budget-- > 0; },
            [&](int i) { ++reads; return Box{-2 + i, 1, 12, 7}; },
            [&](int i, Plan::CellArea& area) {
                ++projects;
                area = {i, 2, i + 33, i - 12, {i, i + 7, 60, 30}};
                return true;
            }, 120, 98, {}, [](Box area) {
                struct Origin { int x, y, columns, rows; };
                return Origin{1, 2, area.Width / 60, area.Height / 15};
            });
    };
    prepare(original, 9, 3, 0);
    CHECK_PLAN(!plan.Pending() && !projects && !reads);
    prepare(original, 81, 139, 1);
    CHECK_PLAN(reads == Plan::Chunk && !projects && plan.Pan(original));
    CHECK_PLAN(plan.Background(original) && !plan.Pending() && !plan.Background(original));
    prepare(original, 3, 139, 2);
    CHECK_PLAN(reads == 3 && projects == Plan::Chunk && plan.Pan(original));
    CHECK_PLAN(plan.Background(original));
    {
        Plan::ReadScope use(&plan);
        CHECK_PLAN(Plan::Current(view) == &plan && !Plan::Current(canvas));
        CHECK_PLAN(plan.Camera(-3, -6) && !plan.Camera(-3, -5) && plan.Delta(5, -4) && !plan.Delta(5, 0));
        const Box first{-2, 1, 12, 7}, local{3, 0, 12, 4}, world{7, 11, 8, 4}, shroud{12, 11, 10, 4};
        const auto* damage = plan.Find(0, first, true);
        CHECK_PLAN(damage && damage->local == local && damage->world == world && damage->shroud == shroud);
        CHECK_PLAN(plan.Find(0, local, false) == damage);
        // Same count after replacement or a left shift is not a match.
        CHECK_PLAN(!plan.Find(0, {-1, 1, 12, 7}, true) && !plan.Find(0, first, false));
        CHECK_PLAN(!plan.Find(3, first, true) && !plan.Find(-1, first, false));
        CHECK_PLAN(plan.FindCell(0, 0, 2) && !plan.FindCell(0, 0, 3) &&
            !plan.FindCell(Plan::Chunk, Plan::Chunk, 2) && !plan.FindCell(-1, 0, 0));
        {
            Plan::ReadScope nested(&plan);
            CHECK_PLAN(!Plan::Current(view));
            prepare(original, 1, 1, 9);
            CHECK_PLAN(!reads && !projects);
        }
        CHECK_PLAN(Plan::Current(view) == &plan && plan.Find(0, local, false) == damage);
    }
    CHECK_PLAN(!Plan::Current(view));
    prepare(original, 999, 799, 999);
    CHECK_PLAN(reads == Plan::Limit && projects == Plan::Limit);
    CHECK_PLAN(!plan.FindCell(Plan::Limit, Plan::Limit, 2));
    for (int which = 0; which < 12; ++which) {
        auto late = original;
        switch (which) {
        case 0: ++late.x; break;
        case 1: --late.previousY; break;
        case 2: --late.view.Width; break;
        case 3: ++late.canvas.Y; break;
        case 4: ++late.audience.world; break;
        case 5: ++late.audience.player; break;
        case 6: late.audience.observer = true; break;
        case 7: late.audience.fullMap = true; break;
        case 8: late.audience.debug = true; break;
        case 9: late.fog = false; break;
        case 10: ++late.device; break;
        case 11: ++late.tick; break;
        }
        prepare(original, 3, 3, 9);
        CHECK_PLAN(!plan.Pan(late) && !plan.Pending());
        prepare(original, 3, 3, 9);
        CHECK_PLAN(plan.Pan(original) && !plan.Background(late) && !plan.Pending());
    }
    auto jump = original;
    jump.x = jump.previousX - view.Width;
    prepare(jump, 1, 1, 9);
    CHECK_PLAN(!plan.Pending() && !reads && !projects);
    jump.previousX = INT32_MIN;
    jump.x = INT32_MAX;
    prepare(jump, 1, 1, 9);
    CHECK_PLAN(!plan.Pending() && !reads && !projects);
    std::printf("PASS plan lifetime, budget, local/world/shroud clips, changed slots, nested paint and stamp rejection (%zu bytes).\n", sizeof(plan));
    return true;
}

bool TerrainBands()
{
    using Band = YR::ECS::TerrainBand;
    using Pass = YR::ECS::GroundPass;
    using Plan = YR::Display::TerrainPlan<Box>;
    struct Position {
        int x, y;
        bool operator==(const Position&) const = default;
    };
    std::vector<Position> native, optimized;
    std::uint64_t scanned{}, admitted{};
    int cases{}, wrapped{};
    const auto compare = [&](Pass pass, int x, int y, int columns, int rows, int w, int h) {
        // Independent native iteration including short wrap, reverse row order
        // for overlays, and the inclusive bottom edge of the radar diamond.
        const bool overlay = pass == Pass::Overlay, shadow = pass == Pass::Shadow;
        const int count = rows + (overlay ? 22 : shadow ? 20 : 17);
        const int length = columns + (shadow ? 7 : 4);
        native.clear();
        for (int i = 0; i < count; ++i) {
            const int row = overlay ? count - i - 1 : i;
            for (int j = 0; j < length; ++j) {
                const int cx = std::int16_t(x - (overlay ? 4 : 2) + row / 2 + j);
                const int cy = std::int16_t(y + (overlay ? -2 : shadow ? 3 : 0) + (row + 1) / 2 - j);
                if (cx + cy > w && cx + cy <= w + 2 * h && cx - cy < w && cy - cx < w)
                    native.push_back({cx, cy});
            }
        }
        const auto band = Band::Make(pass, x, y, columns, rows, w, h);
        const auto full = Band::Make(pass, x, y, columns, rows, w, h, false);
        CHECK_PLAN(!full.clipped && !full.begin && full.end == count &&
            full.At(0).count == length && full.At(1).count == length);
        if (w <= 0 || h <= 0 || x == INT16_MAX || y == INT16_MIN) CHECK_PLAN(!band.clipped);
        if (!band.clipped) ++wrapped;
        optimized.clear();
        const auto collect = [&](Band::Row row) {
            for (int j = 0; j < row.count; ++j) {
                const int a = std::int16_t(row.x + j), b = std::int16_t(row.y - j);
                if (band.clipped || (a + b > w && a + b <= w + 2 * h && a - b < w && b - a < w))
                    optimized.push_back({a, b});
            }
        };
        if (overlay) band.Rows<true>(collect);
        else band.Rows<false>(collect);
        CHECK_PLAN(native == optimized);
        scanned += count * length;
        admitted += native.size();
        ++cases;
        return true;
    };
    unsigned state = 0x6d2168u;
    const auto random = [&](unsigned range) {
        state = 1664525u * state + 1013904223u;
        return int((state >> 8) % range);
    };
    for (auto pass : {Pass::Tile, Pass::Shadow, Pass::Overlay}) {
        for (int w = 1; w <= 9; ++w)
            for (int x = -9; x <= w + 6; ++x)
                for (int y = -9; y <= w + 6; ++y)
                    CHECK_PLAN(compare(pass, x, y, 0, 0, w, 7));
        for (int i = 0; i < 2700; ++i) {
            const int w = random(256) + 1, h = random(256) + 1;
            const int x = random(w + h + 60) - 30, y = random(w + h + 60) - 30;
            const int columns = random(65), rows = random(145);
            CHECK_PLAN(compare(pass, x, y, columns, rows, w, h));
        }
        CHECK_PLAN(compare(pass, 96, 37, 32, 72, 128, 122));
        CHECK_PLAN(compare(pass, INT16_MAX, INT16_MIN, 13, 45, 122, 74));
        CHECK_PLAN(compare(pass, 9, 0, 5, 0, 0, 125));
        CHECK_PLAN(compare(pass, 2, 4, 0, 9, 128, 0));
    }
    // Early strips are not interchangeable with another map or another area.
    Plan plan;
    const Box view{2, 5, 1920, 1080};
    const Plan::Stamp now{view, view, 9, -9, 0, 0, 22, {1, 3}, 7, false};
    struct Origin { int x, y, columns, rows; };
    int projected{};
    plan.Prepare(now, 0, 0, [] { return true; }, [](int) { return Box{}; },
        [](int, Plan::CellArea&) { return false; }, 120, 98, {}, [&](Box area) {
            ++projected;
            return Origin{60, 74, area.Width / 60, area.Height / 15};
        });
    CHECK_PLAN(projected == 2);
    const auto* pan = plan.Pan(now);
    CHECK_PLAN(pan && plan.Background(now));
    for (auto pass : {Pass::Tile, Pass::Shadow, Pass::Overlay}) {
        const auto* a = plan.Scan(pass, pan->xStrip, 120, 98, {});
        const auto* b = plan.Scan(pass, pan->yStrip, 120, 98, {});
        CHECK_PLAN(a && b && a != b && a->clipped && b->clipped && a->end > b->end);
        CHECK_PLAN(!plan.Scan(pass, view, 120, 98, {}) && !plan.Scan(pass, pan->xStrip, 121, 98, {}) &&
            !plan.Scan(pass, pan->yStrip, 120, 99, {}));
    }
    plan.Reset();
    CHECK_PLAN(!plan.Scan(Pass::Overlay, pan->xStrip, 120, 98, {}));
    // A stationary camera still shares the three dirty passes. Only one
    // projection per nonempty area, in the existing bounded collection.
    auto still = now;
    still.previousX = still.x;
    still.previousY = still.y;
    const Box dirty[] = {{-8, -4, 150, 80}, {1930, 12, 5, 5}, {103, 75, 240, 120}};
    const Plan::Projection basis{{1, 2, 0, 4, -1, 2, 0, 5}};
    const auto project = [](Box area) {
        return Origin{area.X / 4 - 2, 122 - area.Y / 3, area.Width / 60, area.Height / 15};
    };
    projected = 0;
    plan.Prepare(still, 3, 0, [] { return true; }, [&](int i) { return dirty[i]; },
        [](int, Plan::CellArea&) { return false; }, 120, 98, basis, [&](Box area) {
            ++projected;
            return project(area);
        });
    CHECK_PLAN(projected == 2 && plan.Pan(still) && plan.Background(still));
    for (const int i : {0, 2}) {
        const auto* damage = plan.Find(i, dirty[i], true);
        CHECK_PLAN(damage && plan.Find(i, damage->local, false) == damage);
        const auto& area = damage->world;
        const auto origin = project(area);
        auto changed = basis;
        changed.rows[3] += 1;
        for (const auto pass : {Pass::Tile, Pass::Shadow, Pass::Overlay}) {
            const auto* cached = plan.Scan(pass, area, 120, 98, basis, i);
            const auto live = Band::Make(pass, origin.x, origin.y, origin.columns, origin.rows, 120, 98);
            CHECK_PLAN(cached && live.begin == cached->begin && live.end == cached->end &&
                live.clipped == cached->clipped && live.x == cached->x && live.y == cached->y);
            for (int row = live.begin; row < live.end; ++row) {
                const auto a = cached->At(row), b = live.At(row);
                CHECK_PLAN(a.x == b.x && a.y == b.y && a.count == b.count);
            }
            CHECK_PLAN(!plan.Scan(pass, area, 120, 98, changed, i) &&
                !plan.Scan(pass, area, 121, 98, basis, i) && !plan.Scan(pass, area, 120, 99, basis, i) &&
                !plan.Scan(pass, area, 120, 98, basis, 1) && !plan.Scan(pass, area, 120, 98, basis, 3) &&
                !plan.Scan(pass, area, 120, 98, basis, 2-i));
        }
        // Removing the middle area shifts the last one into its slot.
        CHECK_PLAN(!plan.Find(1, damage->local, false));
    }
    const auto firstWorld = plan.Find(0, dirty[0], true)->world;
    plan.Reset();
    CHECK_PLAN(!plan.Scan(Pass::Tile, firstWorld, 120, 98, basis, 0));
    std::puts("PASS one corner per dirty area, three ordered passes, stale ordinal, deletion, transform and map rejection.");
    std::printf("PASS %d signed scans (%d fallback), %llu of %llu ordered cells, both strips, %zu-byte plan.\n",
        cases, wrapped, static_cast<unsigned long long>(admitted), static_cast<unsigned long long>(scanned), sizeof(Plan));
    return true;
}
bool LateRequests()
{
    using Stamp = YR::Display::TerrainStamp<Box>;
    using Queue = YR::Display::TerrainRequests<Box, Stamp>;
    const Box area{37, 12, 45, 22};
    const Stamp key{area, area, 3, 2, 1, 4, 77, {8, 2}, 9, true};
    auto next = key;
    next.y += 1;
    int reads{}, sends{};
    auto stamp = [&] { ++reads; return key; };
    auto publish = [&](const Queue::Batch&) { ++sends; return true; };
    {
        Queue disabled(false, 8);
        CHECK_PLAN(!Queue::Current() && disabled.Finish(stamp, publish));
        Queue empty(true, 8);
        CHECK_PLAN(Queue::Current() == &empty && empty.Finish(stamp, publish) && !Queue::Current());
        CHECK_PLAN(!reads && !sends);
    }
    {
        Queue ready(true, 8);
        for (int i = 0; i < Queue::Limit; ++i) {
            ready.Flag(key, std::int16_t(i), std::int16_t(-i));
            ready.Register(key, {4 * i, -i, 3, 7}, i % 3 == 0);
        }
        // A full queue must still accept an arbitrary number of duplicates.
        for (int i = 0; i < 1000; ++i) ready.Register(key, {0, 0, 2, 3}, true);
        const auto consume = [&](const Queue::Batch& batch) {
            CHECK_PLAN(!Queue::Current() && batch.cells == Queue::Limit && batch.rectangles == Queue::Limit);
            // A new paint started during delivery must own a different buffer.
            Queue inner(true, 8);
            inner.Register(key, area, false);
            CHECK_PLAN(inner.Finish(stamp, publish));
            for (int i = 0; i < Queue::Limit; ++i) {
                const Box expected{4 * i, -i, 3, 7};
                CHECK_PLAN(batch.areas[i].Area == expected && batch.areas[i].IsToRefreshShroud == (i % 3 == 0));
                CHECK_PLAN(batch.tiles[i].x == i && batch.tiles[i].y == -i);
            }
            return true;
        };
        CHECK_PLAN(ready.Finish(stamp, consume));
        CHECK_PLAN(ready.Finish(stamp, publish) && sends == 1 && reads == 2);
    }
    for (int reason = 0; reason != 7; ++reason) {
        Queue queue(true, reason == 0 ? 7 : 8);
        queue.Register(key, area, true);
        if (reason == 1) queue.Flag(next, 1, 1);
        if (reason == 2) queue.Cancel();
        if (reason == 3) {
            Queue nested(true, 8);
            CHECK_PLAN(Queue::Current() == &queue && nested.Finish(stamp, publish));
        }
        if (reason == 4)
            for (int i = 0; i <= Queue::Limit; ++i) queue.Flag(key, 8, 9);
        if (reason == 5)
            for (int i = 0; i < Queue::Limit; ++i) queue.Register(key, {i * 8, -42, 5, 3}, false);
        CHECK_PLAN(!queue.Finish([&] { return reason == 6 ? next : key; }, publish));
        CHECK_PLAN(!Queue::Current() && sends == 1);
    }
    {
        Queue abort(true, 8);
        abort.Flag(key, 1, 1);
    }
    CHECK_PLAN(!Queue::Current());
    Queue missing(true, 8);
    missing.Flag(key, 5, 2);
    CHECK_PLAN(!missing.Finish(stamp, [](const Queue::Batch&) { return false; }));
    std::printf("PASS deferred terrain requests: ordered delivery, nested reset, stale camera/world, limits, failed delivery and cleanup (%zu bytes).\n",
        sizeof(Queue::Batch));
    return true;
}
#undef CHECK_PLAN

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

using Roles = YR::ECS::GroundRoles;
enum Kind : unsigned char { Unit, Building, Terrain };

template<bool Reverse>
bool CompareRoles(Roles& roles, const std::vector<Kind>& entries, bool warm)
{
    const int n = int(entries.size());
    const Kind kind = Reverse ? Terrain : Building;
    const Box clips[] = {{0,0,20,20}, {5,5,10,10}, {0,0,20,20}, {13,3,8,5}};
    auto extent = [](int slot) { return Box{slot % 16, slot % 10, 6, 6}; };
    std::vector<Draw> expected, actual;
    int seen{}, wanted{};
    Batch batch;
    for (const auto& clip : clips) {
        batch.Add(clip);
        for (int k = 0; k < n; ++k) {
            const int slot = Reverse ? n - k - 1 : k;
            if (entries[slot] == kind && extent(slot).Is_Overlapping(clip)) expected.push_back({slot, clip});
        }
    }
    for (const auto type : entries) wanted += type == kind;
    batch.Replay<Reverse>(n, [&](int i, Box& b) {
        ++seen;
        roles.Observe(i, entries[i] == Building, entries[i] == Terrain);
        b = extent(i);
        return entries[i] == kind;
    }, [&](int i, Box b) {
        actual.push_back({i,b});
    }, [&](int i) {
        if constexpr (Reverse) return roles.Terrain(i);
        else return roles.Building(i);
    });
    return actual == expected && (!warm || seen == wanted);
}

bool GroundRoleChanges()
{
    Roles roles;
    constexpr int max = YR::ECS::LayerMask::Capacity;
    if (roles.Begin(0) || roles.Begin(Roles::Minimum - 1) || roles.Begin(max + 1)) return false;
    std::vector<Kind> order(257, Unit);
    order[63] = order[128] = Building;
    order[64] = order[255] = Terrain;
    if (!roles.Begin(257) || !CompareRoles<true>(roles, order, false) ||
        !CompareRoles<false>(roles, order, true) || !CompareRoles<true>(roles, order, true)) return false;

    unsigned seed = 0x6ac07115u;
    auto next = [&] { seed = seed * 1664525u + 1013904223u; return seed >> 8; };
    for (int k = 0; k < 10000; ++k) {
        const int count = int(order.size());
        const int slot = int(next() % count);
        switch (next() % 4) {
        case 0:
            if (count < 400) {
                const int at = int(next() % (count + 1));
                roles.Insert(at, count);
                order.insert(order.begin() + at, Kind(next() % 3));
            }
            break;
        case 1:
            if (count > Roles::Minimum) {
                roles.Erase(slot, count);
                order.erase(order.begin() + slot);
            }
            break;
        case 2: {
            const int left = slot ? slot - 1 : 0;
            roles.SwapAdjacent(left);
            std::swap(order[left], order[left + 1]);
            break;
        }
        default:
            roles.Erase(slot, count);
            roles.Insert(slot, count - 1); // new class in the same ordinal
            order[slot] = Kind(next() % 3);
        }
        if (!roles.Matches(int(order.size()))) return false;
        // Do not immediately classify every insertion. A few unobserved
        // slots must survive a later mutation and stay eligible in both walks.
        if (k % 13 == 0) {
            if (!CompareRoles<false>(roles, order, false) ||
                !CompareRoles<true>(roles, order, true) || !CompareRoles<false>(roles, order, true)) return false;
        }
    }
    YR::ECS::RetireWorldViews();
    if (!roles.Begin(int(order.size())) || roles.Building(0) != 0 || roles.Terrain(0) != 0) return false;
    roles.Insert(1, 5);
    if (roles.Active() || !roles.Begin(max)) return false;
    for (int i = 0; i < max; ++i) roles.Observe(i, false, false);
    if (roles.Building(0) != max || roles.Terrain(max - 1) != -1) return false;
    roles.Erase(63, max);
    roles.Insert(64, max - 1);
    if (roles.Building(0) != 64 || roles.Terrain(max - 1) != 64) return false;
    roles.Insert(0, max);
    if (roles.Active()) return false;
    std::printf("PASS ordered building/terrain clips, 10000 ground mutations, cold insertions, world retirement and 65536 slots (%zu bytes).\n", sizeof(roles));
    return true;
}
}

int main(int argc, char** argv)
{
    if (argc == 2 && !std::strcmp(argv[1], "--terrain-edges")) return TerrainEdges() ? 0 : 1;
    if (argc == 2 && !std::strcmp(argv[1], "--terrain-requests")) return LateRequests() ? 0 : 1;
    if (argc == 2 && !std::strcmp(argv[1], "--terrain-bands")) return TerrainBands() ? 0 : 1;
    if (argc == 2 && !std::strcmp(argv[1], "--ground-roles")) return GroundRoleChanges() ? 0 : 1;
    if (argc > 2 || (argc == 2 && std::strcmp(argv[1], "--terrain-plan"))) return 2;
    if (!TerrainEdges() || !TerrainGeometry()) return 1;
    if (argc == 2) return 0;
    if (!TerrainBands() || !LateRequests() || !GroundRoleChanges()) return 1;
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
