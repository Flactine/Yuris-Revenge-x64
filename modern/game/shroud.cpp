// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors

#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_rect.h"
#include "abuffer.h"
#include "cell.h"
#include "filesystem.h"
#include "scenario.h"
#include "shroud_blit.h"

#if defined(YR_X64_DX11)
#include "_map.h"
#include "alphashp.h"
#include "globals.h"
#include "inline.h"
#include "msanim.h"
#include "tactical.h"
#include "game/gpu_shroud.h"

// Same area traversal and painter order as Tactical::Draw_Shroud. This replaces
// that pass only for captured lights: its Draw_All tail would expose a writable
// raw alpha pointer and force every preceding fog stamp onto the CPU.
void YR::Display::Capture_Lit_Shroud(Tactical& tactical, Raster::ShroudMaskTarget& target,
    const Rect& clip, const Point2D* cell)
{
    const Point2D camera(tactical.TacPixelX, tactical.TacPixelY);
    if (!cell && MainWindow) {
        Coord lepton(tactical.Pixel_To_Lepton(clip.Top_Left() + camera - TacticalRect.Top_Left()), 0);
        if (lepton.Y < 0) lepton.Y = 0;
        if (lepton.X < 0) lepton.X = 0;
        Cell base = Map[lepton].Fetch_CellID();
        base.X -= 2;
        const int rows = clip.Height / (ISO_TILE_PIXEL_H / 2) + 17;
        const int columns = clip.Width / ISO_TILE_PIXEL_W + 4;
        for (int row = 0; row < rows; ++row) {
            Cell current = base + Cell(row / 2, (row + 1) / 2);
            for (int i = 0; i < columns; ++i, current += Cell(1, -1)) {
                if (!Map.In_Radar(current)) continue;
                Point2D pixel;
                tactical.Coord_To_Pixel(Coord_Whole(Coord(current)), pixel);
                pixel.X -= ISO_TILE_PIXEL_W / 2;
                const Rect tile(pixel.X, TacticalRect.Y + pixel.Y, ISO_TILE_PIXEL_W, ISO_TILE_PIXEL_H);
                const auto area = Intersect(TacticalRect, Intersect(tile, clip));
                if (area.Is_Valid()) Map[current].Draw_Shroud_And_Fog(pixel + TacticalRect.Top_Left(), area);
            }
        }
    }

    // Draw_In_Area uses screen X and a diamond mask. Draw_All addresses the
    // alpha ring relative to the tactical origin. Keep their different X bases.
    const Point2D origin(cell ? 0 : TacticalRect.X, TacticalRect.Y);
    const auto& bounds = AlphaBuffer->Get_Bounds();
    if (cell && bounds.X && cell->X > bounds.Width - ISO_TILE_PIXEL_W && clip.X > bounds.Width - clip.Width) {
        AlphaShapeClass::Draw_In_Area(*cell, clip);
        return;
    }
    auto limit = Intersect(clip, Rect(origin, bounds.Width, bounds.Height));
    if (cell) limit = Intersect(limit, Rect(*cell, ISO_TILE_PIXEL_W, ISO_TILE_PIXEL_H));
    if (!limit.Is_Valid()) return;
    for (int i = 0; i < AlphaShapes.Count(); ++i) {
        const auto& light = *AlphaShapes[i];
        const auto* shape = light.ImageData;
        if (light.IsToDelete || light.LightFrame < 0 || !shape) continue;
        const auto rect = light.DrawRect - camera + TacticalRect.Top_Left();
        const auto visible = Intersect(rect, limit);
        if (!visible.Is_Valid()) continue;
        const auto frame = shape->GetFrameBounds(light.LightFrame) + rect.Top_Left();
        // Draw_All clamps the leading edge to DrawRect even when a frame
        // starts at a negative offset. Its trailing edge is the clip boundary.
        const Rect extent(visible.Top_Left(), limit.X + limit.Width - visible.X,
            limit.Y + limit.Height - visible.Y);
        const auto area = Intersect(frame, cell ? visible : extent);
        if (!area.Is_Valid()) continue;
        const auto* pixels = shape->GetPixels(light.LightFrame);
        if (!pixels) continue;
        target.Stamp({area - origin, area.Top_Left() - frame.Top_Left(), frame.Width,
            {pixels, static_cast<std::size_t>(frame.Width) * frame.Height}, Raster::ShroudAsset::Shroud,
            light.LightFrame, cell ? Raster::ShroudOp::TileLight : Raster::ShroudOp::Light,
            cell ? Point2D(area.Top_Left() - *cell) : Point2D(0, 0)});
    }
}
#endif

void CellClass::Draw_Shroud_Or_Fog_Shape(const Point2D& point, const Rect& clip, int frameIndex)
{
    if (!AlphaBuffer || !Scen) {
        return;
    }

    // The opaque unexplored layer is independent of the translucent
    // FOG.SHP darkening pass in CellClass::Draw_Shroud_And_Fog.
    static const auto* shape = static_cast<const SHPStruct*>(FileSystem::LoadFile("SHROUD.SHP", false));
    if (shape) {
        Raster::DrawShroudFrame(*AlphaBuffer, *shape, frameIndex, point, clip, TacticalRect.Y,
            Raster::ShroudAsset::Shroud);
    }
}
