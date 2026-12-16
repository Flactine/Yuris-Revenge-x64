// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
// Include at file scope before the fixture's anonymous namespace.
#include "wave.h"
#include "zbuffer.h"
#include "_surface.h"
#include "_rect.h"
#include "game/animation_tick.h"
#include <float.h>

namespace YR::Tests {
struct WaveBounds {
    static void Run(void (*check)(bool, const char *))
    {
        check(!YR::Game::Walk_Frame_Due(0, 0) && !YR::Game::Walk_Frame_Due(123, 0),
            "Phobos F04 zero WalkRate disables walk ticks without division");
        bool same = true;
        for (int rate : {1, 2, 5, -1, -3})
            for (int frame = 0; frame < 100; ++frame)
                same &= YR::Game::Walk_Frame_Due(frame, rate) == (frame % rate == 0);
        check(same, "Phobos F04 nonzero walk periods retain their frame schedule");
        WaveClass wave;
        wave.Type = WAVE_SONIC;
        wave.WaveShape.Count = 6;
        _clearfp();
        wave.Draw_NonMagnetic(Coord(1000, 1000, 0), Coord(1000, 1000, 700));
        check(wave.WaveShape.Count == 0 && wave.WaveShape.Vertices == &wave.ActiveWave.StartMiddle &&
            (_statusfp() & (_SW_ZERODIVIDE | _SW_INVALID)) == 0,
            "Phobos F04 vertically aligned wave endpoints suppress geometry before division");
        _clearfp();
        wave.Draw_NonMagnetic(Coord(1000, 1000, 0), Coord(1000, 1000, 0));
        check(wave.WaveShape.Count == 0 && (_statusfp() & (_SW_ZERODIVIDE | _SW_INVALID)) == 0,
            "Phobos F04 coincident wave endpoints leave no stale polygon");

        // Collapsed side vertices leave two middle points. Rotating the
        // contour puts one of the two descents across the closing edge.
        Point2D folded[] = {{8, 9}, {0, 0}, {0, 0}, {8, 14}, {0, 0}, {0, 0}};
        wave.WaveShape.Count = 6;
        wave.WaveShape.Vertices = folded;
        PolygonRasterStruct spans;
        Rasterize_Polygon(wave.WaveShape, spans);
        check(!spans.Points && !spans.Count,
            "Phobos D345 folded sonic polygon skips allocation and both edge walks");
        delete[] spans.Points;
        Point2D storage[24];
        storage[0] = storage[13] = Point2D(-1, -1);
        spans.Points = storage;
        spans.Count = 13;
        Rasterize_Polygon(wave.WaveShape, spans);
        check(!spans.Count && spans.Points == storage &&
            storage[0] == Point2D(-1, -1) && storage[13] == Point2D(-1, -1),
            "Phobos D345 folded polygon leaves borrowed scanlines and guard intact");

        auto *savedSurface = LogicalSurface;
        auto *savedDepth = DepthBuffer;
        const auto savedRect = TacticalRect;
        const int colors[] = { DSurface::RedRight, DSurface::RedLeft, DSurface::GreenRight,
            DSurface::GreenLeft, DSurface::BlueRight, DSurface::BlueLeft };
        DSurface::RedRight = 11; DSurface::RedLeft = 3;
        DSurface::GreenRight = 5; DSurface::GreenLeft = 2;
        DSurface::BlueRight = 0; DSurface::BlueLeft = 3;
        std::unique_ptr<DSurface> surface(DSurface::Create_Memory_Surface(16,16));
        std::unique_ptr<DSurface> reference(DSurface::Create_Memory_Surface(16,16));
        ZBuffer depth(Rect(0,0,16,16));
        ZBuffer linear(Rect(0,0,16,32));
        TacticalRect = Rect(0,0,16,16);
        wave.StartCoord = Coord(0,0,0);
        wave.WaveStartMiddle = Point2D(0,0);
        wave.WaveEC = 44;
        // The same six vertices cover the full surface. Only the shorter
        // Z ring reaches its seam during the scan.
        Point2D outline[] = {{0, 0}, {8, 0}, {16, 0}, {16, 16}, {8, 16}, {0, 16}};
        wave.WaveShape.Vertices = outline;
        const auto color = [](int x, int y) { return 0x39e7 + y * 32 + x; };
        for (auto direction : {FACING_S, FACING_N}) {
            for (int y = 0; y < 16; ++y)
                for (int x = 0; x < 16; ++x) {
                    reference->Put_Pixel(Point2D(x,y), color(x,y));
                    surface->Put_Pixel(Point2D(x,y), color(x,y));
                }
            wave.Direction = direction;
            LogicalSurface = reference.get(); DepthBuffer = &linear;
            linear.Fill(0xffff);
            wave.Draw_Sonic(Point2D(0,0), Rect(0,0,16,16));
            LogicalSurface = surface.get(); DepthBuffer = &depth;
            depth.Fill(0xffff);
            wave.Draw_Sonic(Point2D(0,0), Rect(0,0,16,16));
            bool margin = true, interior = false, identical = true;
            for (int y = 0; y < 16; ++y)
                for (int x = 0; x < 16; ++x) {
                    auto value = surface->Get_Pixel(Point2D(x,y));
                    identical &= value == reference->Get_Pixel(Point2D(x,y));
                    if (x < 3 || x > 12 || y < 3 || y > 12) margin &= value == color(x,y);
                    else interior |= value != color(x,y);
                }
            check(identical, direction == FACING_S ?
                "Phobos D344 top-down sonic pixels match across Z ring layouts" :
                "Phobos D344 bottom-up sonic pixels match across Z ring layouts");
            check(margin && interior, direction == FACING_S ?
                "Phobos F04 top-down wrapping sonic raster preserves its three-pixel sampling margin" :
                "Phobos F04 bottom-up wrapping sonic raster preserves its three-pixel sampling margin");
        }
        LogicalSurface = savedSurface; DepthBuffer = savedDepth; TacticalRect = savedRect;
        DSurface::RedRight = colors[0]; DSurface::RedLeft = colors[1];
        DSurface::GreenRight = colors[2]; DSurface::GreenLeft = colors[3];
        DSurface::BlueRight = colors[4]; DSurface::BlueLeft = colors[5];
    }
};
}
