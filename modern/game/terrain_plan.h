// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "ecs/battle_view.h"
#include "ecs/terrain_band.h"
#include <initializer_list>
#include <cstdint>
#include <cstddef>
#include <memory>

namespace YR::Display {

// Only pixel geometry. Source/destination are relative to the backing canvas;
// retained and exposed regions are in the tactical viewport. The vertical
// move excludes the corner already covered by the horizontal move.
template<class Box>
struct TerrainPan {
    Box source, destination, retained, xStrip, yStrip;

    // Called for partial pans only. A full repaint has no retained copy.
    static TerrainPan Make(const Box& view, const Box& canvas, int dx, int dy) noexcept
    {
        const int left = dx > 0 ? dx : 0, right = dx < 0 ? -dx : 0;
        const int top = dy > 0 ? dy : 0, bottom = dy < 0 ? -dy : 0;
        const int w = canvas.Width - left - right, h = canvas.Height - top - bottom;
        const int columns = view.Width - left - right;
        const Box none(0, 0, 0, 0);
        return {
            {canvas.X + right, canvas.Y + bottom, w, h},
            {canvas.X + left, canvas.Y + top, w, h},
            {view.X + left, view.Y + top, columns, view.Height - top - bottom},
            dx ? Box(view.X + (right ? columns : 0), view.Y, left + right, view.Height) : none,
            dy ? Box(view.X + left, view.Y + (bottom ? view.Height - bottom : 0), columns, top + bottom) : none
        };
    }
};

// Display-thread totals only. In particular, a staged result can be
// superseded or shortened before selection. Count actual row inserts apart
// from staged work; neither counter implies the window was presented.
struct TerrainPanTotals {
    std::uint64_t requested{}, unavailable{}, noTime{}, prepared{}, selections{}, reused{};
    std::uint64_t tiles{}, usedTiles{}, rows{}, usedRows{};
    std::uint64_t recorded{}, accepted{}, moved{};
};
inline thread_local TerrainPanTotals terrainPanTotals;

// A compact replacement for the beginning of the live pan selection walk.
// The optional recorder sees only potential survivors. Exact coverage
// and final cut offsets are resolved after the previous frame returns.
template<class Box>
struct TerrainPanEdges {
    static constexpr unsigned Capacity = 256, Chunk = 128, Limit = 16384;
    static_assert(Limit <= 65536u);
    Box source{0, 0, 0, 0};
    unsigned count{};
    std::uint16_t slot[Capacity];

    template<class More, class Bounds>
    unsigned Prepare(const Box& from, std::size_t available, More more, Bounds bounds) noexcept
    {
        return Prepare(from, available, more, bounds, [](unsigned, bool) {});
    }

    template<class More, class Bounds, class Retain>
    unsigned Prepare(const Box& from, std::size_t available, More more, Bounds bounds, Retain retain) noexcept
    {
        source = from;
        count = 0;
        if (from.Width <= 0 || from.Height <= 0) return 0;
        const auto right = std::int64_t(from.X) + from.Width;
        const auto bottom = std::int64_t(from.Y) + from.Height;
        const auto limit = available < Limit ? unsigned(available) : Limit;
        unsigned i = 0;
        for (; i < limit; ++i) {
            if (i % Chunk == 0 && !more()) break;
            const Box area = bounds(i);
            const auto x = std::int64_t(area.X) + area.Width;
            const auto y = std::int64_t(area.Y) + area.Height;
            // Both wholly retained and wholly discarded commands need
            // no clipping. The final color move still decides their fate.
            if (area.X >= from.X && area.Y >= from.Y && x <= right && y <= bottom) {
                retain(i, false);
                continue;
            }
            if (x <= from.X || y <= from.Y || area.X >= right || area.Y >= bottom) continue;
            retain(i, true);
            slot[count++] = static_cast<std::uint16_t>(i);
            if (count == Capacity) return i + 1;
        }
        return i;
    }

    template<class Visit>
    void Visit_Edges(std::size_t through, Visit visit) const
    {
        for (unsigned i = 0; i < count && slot[i] < through; ++i) visit(slot[i]);
    }
};

template<class Box>
struct TerrainStamp {
    Box view, canvas;
    int previousX, previousY, x, y, tick;
    ECS::BattleView audience;
    std::uint64_t device;
    bool fog;
    bool operator==(const TerrainStamp&) const noexcept = default;
};

// The producer is the game thread, even while the preceding raster runs.
// No surface, cell or visibility decision crosses the ownership boundary.
template<class Box>
class TerrainPlan {
public:
    using Stamp = TerrainStamp<Box>;
    struct CellArea {
        int x, y;                 // Native cell ID, never an address.
        int maskX, maskY;         // Z and shroud use the projected cell centre.
        Box tile;                 // The other passes use Coord_Whole instead.
    };
    // All three passes start at the same projected corner but have different
    // footprints. Capture their numeric row spans in the producer, never any
    // cells, fog decisions, artwork, surfaces or references to the dirty list.
    struct Projection {
        float rows[8]{};
        bool operator==(const Projection&) const noexcept = default;
    };
    struct Scans {
        ECS::TerrainBand pass[3];
        template<class Origin>
        void Build(const Origin& origin, int width, int height) noexcept
        {
            using P = ECS::GroundPass;
            for (const auto p : {P::Tile, P::Shadow, P::Overlay})
                pass[int(p)] = ECS::TerrainBand::Make(p, origin.x, origin.y,
                    origin.columns, origin.rows, width, height);
        }
    };
    struct Damage {
        Box original, local, world, shroud;
    };
    static constexpr int Limit = 128, Chunk = 32;

    // These operations are shared by early preparation and live fallback.
    static Box Shift(Box area, const Box& view, int dx, int dy) noexcept
    {
        area.X += dx;
        area.Y += dy;
        return Intersect(Box(0, 0, view.Width, view.Height), area);
    }
    static Box World(Box local, const Box& view) noexcept
    {
        // Ground passes already have an absolute X. The shroud uses local X.
        local.Y += view.Y;
        return Intersect(view, local);
    }
    static Box Shroud(Box local, const Box& view, const Box& retained) noexcept
    {
        local.X += view.X;
        local.Y += view.Y;
        return Intersect(local, retained);
    }

    template<class More, class Dirty, class Project, class Origin>
    void Prepare(const Stamp& next, int areas, int slots, More more, Dirty dirtyArea, Project project,
        int width, int height, Projection transform, Origin origin) noexcept
    {
        if (Reading()) return;
        Reset();
        const auto dx = std::int64_t(next.previousX) - next.x;
        const auto dy = std::int64_t(next.previousY) - next.y;
        const auto& v = next.view;
        if (dx <= -v.Width || dx >= v.Width || dy <= -v.Height || dy >= v.Height ||
            (!dx && !dy && !areas && !slots) || !more()) return;
        stamp = next;
        pan = TerrainPan<Box>::Make(v, next.canvas, int(dx), int(dy));
        stage = Stage::Prepared;
        mapWidth = width;
        mapHeight = height;
        projection = transform;
        // Keep an ordinal prefix. Later registration can append, replace,
        // merge or erase even when the final count happens to be unchanged.
        while (damageCount < areas && damageCount < Limit) {
            if (damageCount && damageCount % Chunk == 0 && !more()) return;
            const Box original = dirtyArea(damageCount);
            const Box local = Shift(original, v, int(dx), int(dy));
            const auto world = World(local, v);
            damage[damageCount] = {original, local, world, Shroud(local, v, pan.retained)};
            if (world.Width > 0 && world.Height > 0)
                scans[damageCount].Build(origin(world), width, height);
            ++damageCount;
        }
        while (cellCount < slots && cellCount < Limit) {
            if (cellCount % Chunk == 0 && !more()) return;
            if (!project(cellCount, cells[cellCount])) return;
            ++cellCount;
        }
        if (!(dx || dy) || !more()) return;
        for (int i = 0; i < 2; ++i) {
            const auto& area = i ? pan.yStrip : pan.xStrip;
            if (area.Width > 0 && area.Height > 0) bands[i].Build(origin(area), width, height);
        }
        haveBands = true;
    }

    // The caller supplies the original ordinal only after checking the live
    // local rectangle. A deletion or merge can move the next region into it.
    const ECS::TerrainBand* Scan(ECS::GroundPass pass, const Box& area, int width, int height,
        const Projection& current, int ordinal = -1) const noexcept
    {
        if (width != mapWidth || height != mapHeight || projection != current ||
            area.Width <= 0 || area.Height <= 0)
            return nullptr;
        if (ordinal >= 0)
            return ordinal < damageCount && damage[ordinal].world == area ? &scans[ordinal].pass[int(pass)] : nullptr;
        if (!haveBands) return nullptr;
        if (area == pan.xStrip) return &bands[0].pass[int(pass)];
        if (area == pan.yStrip) return &bands[1].pass[int(pass)];
        return nullptr;
    }

    bool Pending() const noexcept { return stage != Stage::Empty; }
    bool Preparing_Pan() const noexcept { return stage == Stage::Prepared && haveBands && !Reading(); }
    void Reset() noexcept { stage = Stage::Empty; damageCount = cellCount = 0; haveBands = false; }

    // First authorize the pan *after* the retained terrain has been checked.
    // Only its matching background may open a read scope, once.
    const TerrainPan<Box>* Pan(const Stamp& now) noexcept
    {
        if (stage != Stage::Prepared || now != stamp) {
            Reset();
            return nullptr;
        }
        stage = Stage::Moved;
        return &pan;
    }
    bool Background(const Stamp& now) noexcept
    {
        const bool ok = stage == Stage::Moved && now == stamp;
        stage = Stage::Empty;
        return ok;
    }
    const TerrainPan<Box>& Geometry() const noexcept { return pan; }

    const Damage* Find(int i, const Box& area, bool beforeShift) const noexcept
    {
        if (unsigned(i) >= unsigned(damageCount)) return nullptr;
        const auto& entry = damage[i];
        return (beforeShift ? entry.original : entry.local) == area ? &entry : nullptr;
    }
    const CellArea* FindCell(int i, int x, int y) const noexcept
    {
        if (unsigned(i) >= unsigned(cellCount)) return nullptr;
        const auto& cell = cells[i];
        return cell.x == x && cell.y == y ? &cell : nullptr;
    }

    // The engine passes mutable dirty lists through several callbacks. A
    // nested paint must never borrow or replace the outer paint's scratch.
    class ReadScope {
        const TerrainPlan* saved;
    public:
        explicit ReadScope(const TerrainPlan* plan) noexcept : saved(reading) { reading = depth++ ? nullptr : plan; }
        ~ReadScope() { --depth; reading = saved; }
        ReadScope(const ReadScope&) = delete;
        ReadScope& operator=(const ReadScope&) = delete;
    };
    static bool Reading() noexcept { return depth != 0; }
    static const TerrainPlan* Current(const Box& view) noexcept
    {
        return reading && reading->stamp.view == view ? reading : nullptr;
    }
    bool Camera(int x, int y) const noexcept { return x == stamp.x && y == stamp.y; }
    bool Delta(int dx, int dy) const noexcept
    {
        return dx == stamp.previousX - stamp.x && dy == stamp.previousY - stamp.y;
    }

private:
    enum class Stage { Empty, Prepared, Moved } stage{Stage::Empty};
    Stamp stamp;
    TerrainPan<Box> pan;
    int damageCount{}, cellCount{};
    Damage damage[Limit];
    CellArea cells[Limit];
    Scans bands[2], scans[Limit];
    int mapWidth{}, mapHeight{};
    Projection projection{};
    bool haveBands{};
    inline static thread_local const TerrainPlan* reading{};
    inline static thread_local unsigned depth{};
};

// Lazily owned by the game thread only when cross-tick preparation runs.
template<class Box> inline thread_local std::unique_ptr<TerrainPlan<Box>> terrainPlan;
} // namespace YR::Display
