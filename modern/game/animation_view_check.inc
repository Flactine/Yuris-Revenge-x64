// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/animation_view.h"

static int CheckAnimationView()
{
    using namespace YR::ECS;
    const AnimationOffset attached{10, -3};
    CHECK(attached.CanReach(-5, 8, 2, 4, 5, 9, 12, 80, 40));
    CHECK(!attached.CanReach(-6, 8, 2, 4, 5, 9, 12, 80, 40));
    CHECK(!attached.CanReach(-5, 7, 2, 4, 5, 9, 12, 80, 40));
    int x = 50, y = 30;
    CHECK(attached.Apply(x, y) && x == 60 && y == 27);
    x = INT_MAX;
    CHECK(!attached.Apply(x, y) && x == INT_MAX && y == 27);

    const AnimationOffset origin{80, 100}, fallback{-7, 11};
    AnimationBracketView view;
    view.x = 100;
    view.y = 160;
    const auto check = [&](int dx, int dy, bool shield = false, int offset = 0) {
        const auto shift = view.Resolve(origin, fallback, shield, offset);
        return shift.x == dx && shift.y == dy;
    };
    CHECK(!view.ReadShield() && check(-7, 11));
    view.rules.x = {true, false, 2, 4};
    view.rules.y = {true, false, -1, 5};
    view.delta = -3;
    CHECK(check(40, 28));
    view.infantry = true;
    CHECK(check(32, 29));
    CHECK(check(32, 24, true, -2));
    view.delta = 6;
    CHECK(check(32, 6, true, -2)); // shield can shift an unmoved Y
    view.rules.x.invert = view.rules.y.invert = true;
    CHECK(check(16, 38, true, -2));
    CHECK(check(16, 39, true, 4));

    view.building = true;
    view.infantry = false;
    view.width = 2;
    view.height = 3;
    view.zHeight = -1;
    view.fixX = -6;
    view.fixY = -12;
    CHECK(check(49, 13));
    view.width = 257;
    CHECK(!view.MoveX() && view.ReadShield() && check(-7, 13));
    view.height = 0;
    CHECK(!view.ReadShield() && check(-7, 11, true, 9));
    view.zHeight = 0;
    CHECK(view.ReadShield() && check(-7, 17, true, 9));
    view.width = 2;
    view.height = 3;
    view.rules.y.invert = false;
    view.rules.x.invert = false;
    CHECK(check(169, 13));
    view.x = 10000;
    CHECK(check(-7, 13));
    view.x = 100;
    view.y = 10000;
    CHECK(check(169, 11));
    view.y = 160;
    view.rules.y.enabled = false;
    CHECK(check(169, 11, true, -4));

    // The attachment adjusts the image independently of the bracket origin.
    x = origin.x;
    y = origin.y;
    CHECK(attached.Apply(x, y));
    const auto shift = view.Resolve(origin, fallback, false, 0);
    CHECK(x + shift.x == 259 && y + shift.y == 108);
    return 0;
}
