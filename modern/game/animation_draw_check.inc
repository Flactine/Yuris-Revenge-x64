// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/animation_draw.h"

static int CheckAnimationDraw()
{
    using namespace YR::ECS;
    const AnimationDraw input{{4, 8, 160, 90}, 3, 71, 12, 10, 722, 0x4256};
    std::vector<AnimationCommand> list;
    const auto paint = [&](const AnimationCommand& cmd) { list.push_back(cmd); };

    input.ExtraShadow(4, 7, 20, paint);
    input.Body(false, 4, -7, 20, paint);
    // Deployment can supply a separate ground position and floor height.
    auto ground = input;
    ground.x = 21;
    ground.y = 90;
    ground.CastShadow(16, 6, paint);
    CHECK(list.size() == 3);
    CHECK(list[0].layer == AnimationLayer::ExtraShadow && list[0].frame == 3);
    CHECK(list[0].x == 12 && list[0].y == 21 && list[0].depth == -16);
    CHECK(list[0].brightness == 1000 && list[0].tint == 0);
    const auto& body = list[1];
    CHECK(body.layer == AnimationLayer::Upright && body.frame == 3 && body.flags == 71);
    CHECK(body.clip.x == 4 && body.clip.y == 8 && body.clip.width == 160 && body.clip.height == 90);
    CHECK(body.x == 12 && body.y == 14 && body.depth == -25);
    CHECK(body.brightness == 722 && body.tint == 0x4256);
    CHECK(list[2].layer == AnimationLayer::CastShadow && list[2].frame == 11);
    CHECK(list[2].x == 21 && list[2].y == 90 && list[2].depth == -8);
    CHECK(list[2].brightness == 1000 && list[2].tint == 0);
    list.clear();
    input.Body(true, 4, -7, 20, paint);
    CHECK(list.size() == 1 && list[0].layer == AnimationLayer::Flat && list[0].depth == -26);
    list.clear();

    input.Tiles(3, false, 4, -7, 20, paint);
    CHECK(list.size() == 5);
    for (int i = 0; i < 5; ++i) {
        CHECK(list[i].layer == AnimationLayer::Tile && list[i].y == 13 - 3 * i);
        CHECK(list[i].depth == -73 - 4 * i && list[i].x == 12);
        CHECK(list[i].brightness == 722 && list[i].tint == 0x4256);
    }
    list.clear();
    input.Tiles(6, true, -5, 4, 1, paint);
    CHECK(list.size() == 3 && list[0].y == 5 && list[2].y == -7 && list[2].depth == -70);
    list.clear();
    input.Tiles(0, false, 0, 0, 0, paint);
    input.Tiles(-1, true, 0, 0, 0, paint);
    input.Body(false, INT_MAX, 0, 0, paint);
    CHECK(list.empty());
    ground.y = -1;
    ground.Tiles(1, true, 0, 0, 0, paint);
    CHECK(list.size() == 1 && list[0].y == -1);
    return 0;
}
