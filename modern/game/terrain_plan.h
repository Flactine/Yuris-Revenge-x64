// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "ecs/battle_view.h"
#include "ecs/terrain_band.h"
#include <initializer_list>
#include <cstdint>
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

    template<class More, class Dirty, class Project>
    void Prepare(const Stamp& next, int areas, int slots, More more, Dirty dirtyArea, Project project) noexcept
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
        // Keep an ordinal prefix. Later registration can append, replace,
        // merge or erase even when the final count happens to be unchanged.
        while (damageCount < areas && damageCount < Limit) {
            if (damageCount && damageCount % Chunk == 0 && !more()) return;
            const Box original = dirtyArea(damageCount);
            const Box local = Shift(original, v, int(dx), int(dy));
            damage[damageCount++] = {original, local, World(local, v), Shroud(local, v, pan.retained)};
        }
        while (cellCount < slots && cellCount < Limit) {
            if (cellCount % Chunk == 0 && !more()) return;
            if (!project(cellCount, cells[cellCount])) return;
            ++cellCount;
        }
    }

    // Only the two panning strips are shared by all these passes. Keep
    // their compact row spans beside the pan. Never capture a map pointer.
    template<class Project>
    void PrepareBands(int width, int height, Project project) noexcept
    {
        if (stage != Stage::Prepared || reading) return;
        mapWidth = width;
        mapHeight = height;
        for (int i = 0; i < 2; ++i) {
            const auto& area = i ? pan.yStrip : pan.xStrip;
            if (area.Width <= 0 || area.Height <= 0) continue;
            const auto origin = project(area);
            using Pass = ECS::GroundPass;
            for (const auto pass : {Pass::Tile, Pass::Shadow, Pass::Overlay})
                bands[i][int(pass)] = ECS::TerrainBand::Make(pass, origin.x, origin.y,
                    origin.columns, origin.rows, width, height);
        }
        haveBands = true;
    }

    const ECS::TerrainBand* Strip(ECS::GroundPass pass, const Box& area, int width, int height) const noexcept
    {
        if (!haveBands || width != mapWidth || height != mapHeight || area.Width <= 0 || area.Height <= 0)
            return nullptr;
        if (area == pan.xStrip) return &bands[0][int(pass)];
        if (area == pan.yStrip) return &bands[1][int(pass)];
        return nullptr;
    }

    bool Pending() const noexcept { return stage != Stage::Empty; }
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
    ECS::TerrainBand bands[2][3];
    int mapWidth{}, mapHeight{};
    bool haveBands{};
    inline static thread_local const TerrainPlan* reading{};
    inline static thread_local unsigned depth{};
};

// Lazily owned by the game thread only when cross-tick preparation runs.
template<class Box> inline thread_local std::unique_ptr<TerrainPlan<Box>> terrainPlan;
} // namespace YR::Display
