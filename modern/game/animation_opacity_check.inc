// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/animation_opacity.h"

static int CheckAnimationOpacity()
{
    using YR::ECS::AnimationOpacity;
    AnimationOpacity input;
    CHECK(!input.Evaluate().skip && input.Evaluate().percent == 0);
    input.underTemporal = true;
    CHECK(input.Evaluate().temporalPercent == 50);
    input.doubleThick = true;
    input.translucencyLevel = 99;
    CHECK(!input.Evaluate().skip && input.Evaluate().temporalPercent == 75);
    input.detailEnabled = true;
    CHECK(input.Evaluate().skip);

    input = {};
    input.detailEnabled = true;
    input.translucent = true;
    input.end = 100;
    CHECK(input.Evaluate().percent == 0);
    input.stage = 20;
    CHECK(input.Evaluate().percent == 0);
    input.stage = 21;
    CHECK(input.Evaluate().percent == 25);
    input.stage = 40;
    CHECK(input.Evaluate().percent == 25);
    input.stage = 41;
    CHECK(input.Evaluate().percent == 50);
    input.stage = 60;
    CHECK(input.Evaluate().percent == 50);
    input.stage = 61;
    CHECK(input.Evaluate().percent == 75);
    input.drawCount = 2;
    input.fixedTranslucency = 50;
    CHECK(input.Evaluate().percent == 75);
    input.underTemporal = true;
    CHECK(input.Evaluate().temporalPercent == 50 && input.Evaluate().percent == 75);
    // Map each contribution separately; max/last-wins would lose this pair.
    input.stage = 21;
    CHECK(input.Evaluate().temporalPercent == 50 && input.Evaluate().percent == 25);
    input.doubleThick = true;
    CHECK(input.Evaluate().temporalPercent == 75 && input.Evaluate().percent == 25);
    input.translucencyLevel = 14;
    CHECK(!input.Evaluate().skip);
    input.translucencyLevel = 15;
    CHECK(input.Evaluate().skip);
    input.translucencyLevel = 0;
    input.end = 3;
    input.stage = 1;
    CHECK(input.Evaluate().percent == 25);
    input.stage = 2;
    CHECK(input.Evaluate().percent == 75);
    input.end = 0;
    input.stage = 0;
    CHECK(input.Evaluate().percent == 0);
    input.stage = 1;
    CHECK(input.Evaluate().percent == 75);
    input.end = -100;
    input.stage = -59;
    CHECK(input.Evaluate().percent == 75);

    input.translucent = false;
    CHECK(input.Evaluate().percent == 25);
    input.drawCount = 3;
    CHECK(input.Evaluate().percent == 50);
    input.drawCount = 4;
    CHECK(input.Evaluate().percent == 75);
    input.drawCount = 1;
    CHECK(input.Evaluate().percent == 0);
    input.drawCount = -1;
    CHECK(input.Evaluate().percent == 0);
    input.translucencyLevel = 15;
    CHECK(input.Evaluate().skip);
    input.drawCount = 0;
    CHECK(input.Evaluate().skip);
    input.translucencyLevel = 14;
    CHECK(!input.Evaluate().skip && input.Evaluate().percent == 50);
    input.fixedTranslucency = 25;
    CHECK(input.Evaluate().percent == 25);
    input.fixedTranslucency = 75;
    CHECK(input.Evaluate().percent == 75);
    input.fixedTranslucency = 1;
    CHECK(input.Evaluate().percent == 0);

    input.fixedTranslucency = 0;
    input.translucencyLevel = 0;
    CHECK(input.Evaluate().percent == 0);
    input.translucencyLevel = -1;
    CHECK(input.Evaluate().percent == 25);
    input.translucencyLevel = 5;
    CHECK(input.Evaluate().percent == 25);
    input.translucencyLevel = 6;
    CHECK(input.Evaluate().percent == 50);
    input.translucencyLevel = 10;
    CHECK(input.Evaluate().percent == 50);
    input.translucencyLevel = 11;
    CHECK(input.Evaluate().percent == 50);
    input.translucencyLevel = 15;
    CHECK(!input.Evaluate().skip && input.Evaluate().percent == 50);
    input.translucencyLevel = 16;
    CHECK(input.Evaluate().skip);
    input.fixedTranslucency = -1;
    CHECK(input.Evaluate().skip);
    return 0;
}
