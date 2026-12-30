// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/blit_view.h"

static int CheckBlitView()
{
    using namespace YR::ECS;
    // Different window origins, cropped by a physical surface on each end.
    BlitRegion copy{{0, 0, 12, 8}, {1, -1, 11, 9}};
    CHECK(copy.ClipCopy({-2, 2, 12, 8}, {0, 0, 12, 8}, {4, 1, 11, 9}, {0, 0, 14, 10}));
    CHECK(copy.dest.x == 2 && copy.dest.y == 1 && copy.dest.width == 7 && copy.dest.height == 5);
    CHECK(copy.source.x == 3 && copy.source.y == 0 && copy.source.width == 7 && copy.source.height == 5);
    BlitRegion edge{{INT_MIN, 0, 4, 3}, {1, 1, 4, 3}};
    CHECK(!edge.ClipEqual({0, 0, 8, 8}, {0, 0, 8, 8}));
    BlitRegion rle{{-1, 1, 8, 9}, {0, -2, 8, 9}};
    CHECK(rle.ClipEqual({4, 6, 7, 8}, {1, 2, 6, 7}));
    CHECK(rle.dest.x == 0 && rle.dest.y == 3 && rle.source.x == 1 && rle.source.y == 0);
    CHECK(rle.dest.width == 5 && rle.dest.height == 5);

    const RleView view{{4, 9, 5, 5}, -1, -2, 6};
    CHECK(view.LeadSkip() == 0 && view.LocalAccess(true).width == 8);
    CHECK(!view.NeedsFullAccess(false, true, 12) && view.NeedsFullAccess(false, true, 11));
    CHECK(!view.NeedsFullAccess(false, false, 9) && view.NeedsFullAccess(true, false, 12));
    CHECK(view.DepthFits(-1, 1, 5, 6, true) && !view.DepthFits(-1, 1, 5, 6, false));
    CHECK(!view.DepthFits(-1, 0, 5, 6, true) && !view.DepthFits(1, 1, 5, 6, true));
    SharedRleInput shared{};
    CHECK(view.SharedInput(16, 16, 32, true, false, 0, 0, shared));
    CHECK(shared.capacity == 512 && shared.prefix == 96 && shared.area.height == 3);
    CHECK(view.SharedInput(16, 16, 32, true, true, 2, 8, shared));
    CHECK(shared.area.height == 9 && shared.prefix == 288);
    CHECK(!view.SharedInput(16, 16, 32, true, true, 0, 8, shared));
    CHECK(!view.SharedInput(16, 16, 32, true, true, 1, 17, shared));
    CHECK(!view.SharedInput(16, 16, 36, true, false, 0, 0, shared));
    CHECK(WarpPhase(1, 0) == 1 && WarpPhase(1, 1) == 2);

    const BlitGradient upright{3, 1, 3, 1, false};
    // Same visible rows. The RLE image extends below the window, unlike
    // the already-clipped copy. With depth art the lower edge is unrounded.
    auto linear = upright.Begin(100, 0, 3, -50, false);
    auto encoded = upright.Begin(100, 0, 5, -50, false);
    const auto plane = upright.Begin(100, 0, 5, -50, true);
    CHECK(linear.z == 48 && linear.fraction == 0);
    CHECK(encoded.z == 44 && encoded.fraction == 1 && plane.z == 46 && plane.fraction == 0);
    encoded.Advance();
    CHECK(encoded.z == 44 && encoded.fraction == 2);
    encoded.Advance();
    CHECK(encoded.z == 45 && encoded.fraction == 0);
    const BlitGradient slope{3, 2, 3, -1, true};
    auto row = slope.Begin(0, 1, 4, -5, false);
    CHECK(row.z == 65529);
    row.Advance();
    row.Advance();
    CHECK(row.z == 65528 && row.fraction == 1);
    CHECK(slope.Begin(5, 2, 9, -7, false).z == -3);
    return 0;
}
