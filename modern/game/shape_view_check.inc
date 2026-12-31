// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/shape_view.h"

static int CheckShapeView()
{
    using namespace YR::ECS;
    // An unloaded reference is not a frame table. The binding must sample
    // fresh values even for another image at the same address and index.
    struct File {
        int Flags, Width, Height, Count;
        struct Entry { int Left, Top, Width, Height, Offset, Flags; } Frames[2];
    } file{0, 61, 34, 2, {{0, 0, 4, 6, 0, 1}, {-3, 6, 9, 5, 76, 3}}};
    ShapeSample sample{};
    CHECK(ShapeSample::Read(file, 1, sample));
    CHECK(sample.compressed && sample.offset == 76 && sample.geometry.image.x == -3 &&
        sample.geometry.image.y == 6 && sample.geometry.image.width == 9 &&
        sample.geometry.image.height == 5 && sample.geometry.canvasWidth == 61 &&
        sample.geometry.canvasHeight == 34);
    file.Flags = -1;
    CHECK(!ShapeSample::Read(file, 1, sample));
    file.Flags = 0;
    file.Count = -1;
    CHECK(!ShapeSample::Read(file, 0, sample));
    file.Count = 2;
    CHECK(!ShapeSample::Read(file, 2, sample) && !ShapeSample::Read(file, -1, sample));
    file.Frames[1] = {10, 4, 6, 3, 102, 1};
    CHECK(sample.compressed && sample.geometry.image.x == -3 && sample.offset == 76);
    CHECK(ShapeSample::Read(file, 1, sample) && !sample.compressed &&
        sample.offset == 102 && sample.geometry.image.x == 10 && sample.geometry.image.width == 6);
    CHECK(ShapeSample::Read(file, 0, sample) && !sample.offset && sample.geometry.image.height == 6);
    const ShapeFrame native{{-1, 3, 7, 5}, 11, 9};
    ShapeFrame scaled{};
    CHECK(native.Scaled(1500, scaled));
    CHECK(scaled.image.x == -2 && scaled.image.y == 5 && scaled.image.width == 11 && scaled.image.height == 8);
    CHECK(scaled.canvasWidth == 17 && scaled.canvasHeight == 14);
    const ShapeView view{{20, 30, 8, 6}, 7, 1, true, true};
    const auto precise = view.Place(scaled, scaled);
    CHECK(precise.x == -3 && precise.y == -1);
    const auto mask = view.ShroudArea(precise);
    CHECK(mask.x == 20 && mask.y == 30 && mask.width == 8 && mask.height == 6);
    const auto legacy = view.Place(scaled, native);
    CHECK(legacy.x == 0 && legacy.y == 2);
    const auto fallback = view.Place(native, native);
    CHECK(fallback.x == 1 && fallback.y == 0);
    const auto edge = view.ShroudArea({7, 5, 11, 9});
    CHECK(edge.x == 27 && edge.y == 35 && edge.width == 1 && edge.height == 1);
    auto absolute = view;
    absolute.centered = false;
    CHECK(absolute.Place(scaled, scaled).x == 5 && absolute.Place(scaled, scaled).y == 6);
    absolute.y = INT_MAX;
    CHECK(absolute.Place(scaled, scaled).height == 0);
    const ShapeFrame large{{0, 0, 2048, 2048}, 2048, 2048};
    CHECK(large.Scaled(1000, scaled) && !large.Scaled(1001, scaled));
    CHECK(scaled.image.width == 2048 && scaled.image.height == 2048);
    CHECK(!native.Scaled(8001, scaled) && !native.Scaled(0, scaled));
    CHECK(native.Scaled(1, scaled) && scaled.image.width == 1 && scaled.canvasHeight == 1);

    // Depth coordinates are relative to the original canvas, independent
    // of SHAPE_CENTER and of the clipped screen origin.
    const ShapeFrame color{{1, 2, 8, 5}, 10, 6};
    ShapeCommand base{};
    base.destination = {3, 4, 8, 5};
    base.source = {0, 0, 8, 5};
    auto cmd = base;
    const ShapeRect plane{2, 1, 6, 4};
    CHECK(cmd.BindDepth(color, plane, 4, 2));
    CHECK(cmd.depthX == 2 && cmd.depthY == 2);
    CHECK(cmd.source.width == 4 && cmd.source.height == 2);
    CHECK(cmd.destination.width == 4 && cmd.destination.height == 2);
    cmd = base;
    CHECK(cmd.BindDepth(color, plane, 1, 1));
    CHECK(cmd.depthX == -1 && cmd.depthY == 1 && cmd.source.x == 1);
    CHECK(cmd.source.width == 6 && cmd.source.height == 3 && cmd.destination.x == 3);
    cmd = base;
    CHECK(!cmd.BindDepth(color, plane, 1, 0));
    CHECK(!cmd.BindDepth(color, plane, 8, 1));
    CHECK(!cmd.BindDepth(color, plane, 2, 4));
    CHECK(!cmd.BindDepth(color, {}, 2, 0));
    CHECK(cmd.source.x == 0 && cmd.destination.width == 8 && cmd.source.height == 5);
    CHECK(cmd.BindDepth(color, plane, -6, 2) && cmd.source.width == 0);
    return 0;
}
