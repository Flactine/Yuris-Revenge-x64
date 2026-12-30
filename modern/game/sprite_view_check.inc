// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/sprite_view.h"

static int CheckSpriteView()
{
    using YR::ECS::SpritePlane;
    using YR::ECS::SpriteView;
    using Mode = SpriteView::Mode;
    SpriteView view{};
    view.x = 2;
    view.y = 3;
    view.width = 4;
    view.height = 3;
    view.pitch = 16;
    view.paletteSize = 256;
    view.mode = Mode::IndexedSprite;
    view.indexStride = 7;
    view.depthWrite = true;
    CHECK(view.Fits(8, 6, false) && view.NeedsShade());
    CHECK(!view.Fits(8, 6, true) && !view.Fits(8, 5, false));
    const auto indices = view.Plane(false, false);
    CHECK(indices.kind == SpritePlane::Kind::Indices && indices.stride == 7 && indices.bytes == 12);
    unsigned offset{};
    std::size_t words{};
    CHECK(indices.Reserve(3, offset, words) && offset == 12 && words == 6);
    CHECK(!indices.Reserve(UINT_MAX / 4, offset, words) && offset == 12 && words == 6);
    view.leadSkip = 1;
    CHECK(!view.Fits(8, 6, false));
    view.leadSkip = 0;
    view.mode = Mode::Blend50;
    CHECK(!view.Fits(8, 6, false));
    view.depthWrite = false;
    view.unlitBlend = true;
    CHECK(view.Fits(8, 6, false) && !view.NeedsShade());
    view.paletteSize = 255;
    CHECK(!view.Fits(8, 6, false));
    view.unlitBlend = false;
    view.mode = Mode::ShadowSprite;
    CHECK(view.Fits(8, 6, false) && !view.NeedsShade());

    view.mode = Mode::LitSprite;
    view.paletteSize = 256;
    view.indexStride = 0;
    view.zStride = 3;
    CHECK(!view.Fits(8, 6, true));
    view.zStride = 4;
    CHECK(view.Fits(8, 6, true));
    const auto plane = view.Plane(false, true);
    CHECK(plane.kind == SpritePlane::Kind::Depth && plane.stride == 4 && plane.bytes == 12);
    CHECK(view.Plane(true, true).kind == SpritePlane::Kind::None);
    CHECK(view.Plane(false, false).kind == SpritePlane::Kind::None);
    CHECK(!view.HitsWrite(-2, 2, 1) && view.HitsWrite(-1, 2, 1));
    CHECK(!view.HitsWrite(8, 8, 1) && view.HitsWrite(15, 2, 1));
    CHECK(view.HitsWrite(23, 2, 1) && !view.HitsWrite(24, 2, 1));

    view.mode = Mode::Warp25Unlit;
    view.warpOffset = 3;
    CHECK(view.WarpPhase(0) == 3 && view.WarpPhase(1) == 0 && !view.NeedsShade());
    CHECK(!view.Fits(8, 6, false) && view.Fits(8, 7, false));
    view.pitch = 18;
    CHECK(!view.Fits(8, 7, false));
    view.pitch = 16;
    view.warpOffset = 0;
    CHECK(view.Fits(8, 6, false));
    view.warpOffset = 4;
    CHECK(!view.Fits(8, 6, false));
    view.mode = Mode::Warp50;
    view.warpOffset = 1;
    CHECK(view.NeedsShade() && view.Fits(8, 6, false));
    view.depthWrite = true;
    CHECK(!view.Fits(8, 6, false));
    view.mode = Mode::Terrain;
    CHECK(!view.Fits(8, 6, false));
    return 0;
}
