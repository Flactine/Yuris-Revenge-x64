// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "game/terrain_plan.h"
#include "game/terrain_requests.h"
#include "game/ecs/parallel.h"
#include "_map.h"
#include "_tactica.h"
#include "display.h"
#include "game/battle_view.h"
#include "display/render_pass.h"
#include "_rect.h"
#include "cell.h"
#include "geometry.h"
#include "inline.h"
#include "scenario.h"
#include "tactical.h"
#include <new>

extern Rect TacticalDimensions;

namespace YR::Display {
using TerrainWork = TerrainPlan<Rect>;
using TerrainInbox = TerrainRequests<Rect, TerrainWork::Stamp>;

inline TerrainWork::Stamp Terrain_Stamp(const Tactical& map) noexcept
{
    return {TacticalRect, TacticalDimensions, map.LastTacPixelX, map.LastTacPixelY,
        map.TacPixelX, map.TacPixelY, Frame, CurrentBattleView(),
        RenderDevicePublication::Read().generation, Scen && Scen->Special.IsFogOfWar};
}

// Late cells are resolved once after the old batch has been consumed.
// Re-registering the merged rectangles could merge them a second time
// in a different order. Copy only the surviving entries to the empty list.
inline bool Publish_Terrain_Requests(Tactical& map, const TerrainInbox::Batch& batch)
{
    auto& dirty = map.DirtyAreas;
    if (dirty.Count() || map.CellRedrawCount) return false;
    static_assert(TerrainInbox::Limit < sizeof(map.CellRedraw) / sizeof(map.CellRedraw[0]));
    if (batch.rectangles > dirty.Length() && !dirty.Resize(batch.rectangles)) return false;
    for (int i = 0; i < batch.cells; ++i) {
        const auto id = batch.tiles[i];
        if (unsigned(id.x) >= MAP_CELL_W || unsigned(id.y) >= MAP_CELL_H) return false;
        const int index = id.x + id.y * MAP_CELL_H;
        auto* live = index < Map.Array.Length() ? Map.Array[index] : nullptr;
        if (!live || live->Fetch_CellID() != Cell(id.x, id.y)) return false;
        map.CellRedraw[i] = live;
    }
    map.CellRedrawCount = batch.cells;
    for (int i = 0; i < batch.rectangles; ++i) {
        const auto& entry = batch.areas[i];
        if (!dirty.Add(DirtyAreaStruct(entry.Area, entry.IsToRefreshShroud))) return false;
    }
    return true;
}

// Keep the native centre and whole-cell projections distinct. Truncation
// around the map origin can put them in different pixels.
inline Point2D Mask_Origin(Tactical& map, Cell id)
{
    Point2D at;
    map.Coord_To_Pixel(Coord(id), at);
    return TacticalRect.TopLeft + (at - Point2D(ISO_TILE_PIXEL_W / 2, ISO_TILE_PIXEL_H / 2));
}

inline Rect Tile_Area(Tactical& map, Cell id)
{
    Point2D at;
    map.Coord_To_Pixel(Coord_Whole(Coord(id)), at);
    return {at.X - ISO_TILE_PIXEL_W / 2, at.Y + TacticalRect.Y, ISO_TILE_PIXEL_W, ISO_TILE_PIXEL_H};
}

inline TerrainWork::Projection Terrain_Projection(const Tactical& map) noexcept
{
    const auto& x = map.PixelToCoordMatrix[0];
    const auto& y = map.PixelToCoordMatrix[1];
    return {{x.X, x.Y, x.Z, x.W, y.X, y.Y, y.Z, y.W}};
}

struct TerrainOrigin {
    int x, y, columns, rows;
};

// Pixel_To_Lepton applies the same matrix and truncation as Draw_Tiles.
// Perform the signed Cell conversion before any pass-specific padding.
inline TerrainOrigin Terrain_Origin(Tactical& map, const Rect& area) noexcept
{
    const auto at = map.Pixel_To_Lepton(area.Top_Left() + Point2D(map.TacPixelX, map.TacPixelY) - TacticalRect.Top_Left());
    const Cell origin(at.X / CELL_LEPTON_W, at.Y / CELL_LEPTON_H);
    return {origin.X, origin.Y, area.Width / ISO_TILE_PIXEL_W, area.Height / (ISO_TILE_PIXEL_H / 2)};
}

// One visit, no native references. Whole is the projected vertex before
// applying the half-tile X bias, height, viewport Y or any artwork offsets.
struct TerrainSample {
    Cell id;
    Point2D whole;
    bool projected;

    static TerrainSample At(const Tactical& map, Cell cell, ECS::TerrainBand::Point point) noexcept
    {
        static_assert(ISO_TILE_PIXEL_W == 60 && ISO_TILE_PIXEL_H == 30);
        return {cell, {point.x - map.TacPixelX, point.y - map.TacPixelY}, true};
    }
    const Point2D* Bounds(const Tactical& map, const CellClass& tile) const noexcept
    {
        // A placeholder or a different tactical map must use its own origin.
        return projected && TacticalMap == &map && tile.Fetch_CellID() == id ? &whole : nullptr;
    }
    Point2D Draw(Tactical& map) const
    {
        Point2D point = whole;
        if (!projected) map.Coord_To_Pixel(Coord_Whole(Coord(id)), point);
        point.X -= ISO_TILE_PIXEL_W / 2;
        return point;
    }
};

template<ECS::GroundPass Pass, class Visit>
void Walk_Terrain(Tactical& map, const Rect& area, Visit visit, int damage = -1)
{
    const int width = Map.PlayRect.Width, height = Map.PlayRect.Height;
    const auto* work = TerrainWork::Current(TacticalRect);
    const auto* early = work && work->Camera(map.TacPixelX, map.TacPixelY)
        ? work->Scan(Pass, area, width, height, Terrain_Projection(map), damage) : nullptr;
    const auto live = [&] {
        const auto origin = Terrain_Origin(map, area);
        return ECS::TerrainBand::Make(Pass, origin.x, origin.y, origin.columns, origin.rows,
            width, height, ECS::SimulationConfigured());
    };
    const auto band = early ? *early : live();
    band.template Rows<Pass == ECS::GroundPass::Overlay>([&](const ECS::TerrainBand::Row& row) {
        Cell cell(row.x, row.y);
        if (band.clipped) {
            const auto start = row.Origin();
            for (int i = 0; i < row.count; ++i, ++cell.X, --cell.Y)
                visit(TerrainSample::At(map, cell, start.Column(i)));
        } else {
            for (int i = 0; i < row.count; ++i, ++cell.X, --cell.Y)
                if (Map.In_Radar(cell)) visit(TerrainSample{cell, {0, 0}, false});
        }
    });
}

// The mask-capture and CPU light paths share the same signed scan and
// effective pixel clip. Only their alpha-shape tails differ.
inline void Draw_Shroud_Cells(Tactical& map, const Rect& area)
{
    if (!MainWindow) return;
    Walk_Terrain<ECS::GroundPass::Tile>(map, area, [&](const TerrainSample& site) {
        const auto pixel = site.Draw(map);
        const Rect rect(pixel.X, TacticalRect.Y + pixel.Y, ISO_TILE_PIXEL_W, ISO_TILE_PIXEL_H);
        const Rect clip = Intersect(TacticalRect, Intersect(rect, area));
        if (clip.Is_Valid()) Map[site.id].Draw_Shroud_And_Fog(pixel + TacticalRect.Top_Left(), clip);
    });
}

template<class More>
void Prepare_Terrain(Tactical& map, More more) noexcept
{
    auto& plan = terrainPlan<Rect>;
    if (TerrainWork::Reading()) return;
    if (plan) plan->Reset();
    if (!more() || (map.TacPixelX == map.LastTacPixelX &&
        map.TacPixelY == map.LastTacPixelY && !map.CellRedrawCount && !map.DirtyAreas.Count())) return;
    if (!plan) plan.reset(new(std::nothrow) TerrainWork);
    if (!plan) return;
    plan->Prepare(Terrain_Stamp(map), map.DirtyAreas.Count(), map.CellRedrawCount, more,
        [&](int i) { return map.DirtyAreas[i].Area; },
        [&](int i, TerrainWork::CellArea& out) {
            const auto* cell = map.CellRedraw[i];
            if (!cell) return false;
            const auto id = cell->Fetch_CellID();
            const auto at = Mask_Origin(map, id);
            out = {id.X, id.Y, at.X, at.Y, Tile_Area(map, id)};
            return true;
        }, Map.PlayRect.Width, Map.PlayRect.Height, Terrain_Projection(map),
        [&](const Rect& area) { return Terrain_Origin(map, area); });
}

} // namespace YR::Display
