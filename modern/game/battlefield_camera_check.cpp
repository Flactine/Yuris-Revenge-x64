// SPDX-License-Identifier: GPL-3.0-or-later
#include "battlefield_camera.h"
#include <cstdio>
#include <cstdlib>

using namespace YR::Display;

static void Require(bool condition)
{
    if (!condition) std::abort();
}

int main()
{
    constexpr BattleCamera wide{168, 100, 100, 640, 480, 100, true};
    constexpr BattleView view{0,0,640,480};
    constexpr auto image = wide.Destination();
    static_assert(image.x == 0 && image.y == 12 && image.w == 100 && image.h == 75);
    static_assert(!image.Contains(0,11) && image.Contains(0,12) &&
        image.Contains(99,86) && !image.Contains(99,87));
    static_assert(view.X(168, wide) == 3 && view.Y(12, wide) == 3 &&
        view.X(267, wide) == 636 && view.Y(86, wide) == 476);
    constexpr BattleCamera tall{0, 100, 100, 480, 640, 100, true};
    static_assert(tall.Destination().x == 12 && tall.Destination().w == 75 && !tall.Native());
    static_assert(BattleCamera{0, 100, 100, 8192, 64, 100, true}.Destination().h == 1);
    BattleInputView input;
    int px = 41, py = -5;
    Require(!input.Valid() && !input.Contains(px,py));
    input.To_Render(px,py);
    Require(px == 41 && py == -5);
    input.To_Local(px,py);
    Require(px == 41 && py == -5);
    input.ready = true;
    input.tacticalX = 168;
    input.tacticalY = 32;
    input.nativeArea = {170,34,100,80};
    Require(input.Contains(170,34) && !input.Contains(169,34) && !input.Contains(170,114));
    px = 180; py = 42;
    input.To_Render(px,py);
    Require(px == 180 && py == 42);
    input.To_Local(px,py);
    Require(px == 12 && py == 10);
    input.active = true;
    input.camera = wide;
    input.view = view;
    input.tacticalY = 0;
    Require(input.Valid() && !input.Contains(168,11) && input.Contains(168,12));
    px = 168; py = 12;
    input.To_Local(px,py);
    Require(px == 3 && py == 3);
    px = 167; py = 11;
    input.To_Render(px,py);
    Require(px == 164 && py < 0); // Preserve the drag outside the letterbox.
    input.shift = 10;
    Require(input.Contains(168,12) && !input.Contains(258,12));
    px = 168; py = 12;
    input.To_Local(px,py);
    Require(px == view.X(178,wide) && py == view.Y(12,wide));
    input.radar0 = {168,12,5,5};
    Require(!input.Contains(168,12) && input.Contains(173,12));
    input.radar0 = {};
    input.grid2 = {173,12,5,5};
    Require(!input.Contains(173,12));
    input.grid2 = {};
    input.drawer = true; input.drawerLeft = 240;
    Require(!input.Contains(240,12));
    input.drawer = false;
    input.shift = 0;
    input.gapX = 20;
    Require(!input.Contains(168,12) && input.Contains(170,12));
    input.gapX = 0;
    auto changed = input;
    ++changed.originX; Require(changed != input);
    changed = input; ++changed.viewport; Require(changed != input);
    changed = input; ++changed.world; Require(changed != input);
    changed = input; ++changed.pointerGeneration; Require(changed != input);
    changed = input; ++changed.frame; Require(changed != input);
    input.view = BattleView{0,0,640,480}.Towards({80,60,320,240},75);
    px = 190; py = 35;
    const int expectedX = wide.left+input.view.X(px,wide);
    const int expectedY = input.view.Y(py,wide);
    input.To_Render(px,py);
    Require(px == expectedX && py == expectedY);
    changed = input; ++changed.view.x; Require(changed != input);
    for (int left : {0,168}) {
        for (int zoom : {50,75,100,125,200}) {
            BattleInputView scaled;
            scaled.ready = scaled.active = true;
            scaled.tacticalX = left;
            scaled.camera = BattleCamera::Make(left,801,601,zoom);
            scaled.view = {13,17,scaled.camera.width-20,scaled.camera.height-30};
            scaled.shift = 19;
            for (int x : {left-30,left,left+400,left+820}) {
                int rx=x, ry=-15;
                scaled.To_Render(rx,ry);
                Require(rx == left+scaled.view.X(x+19,scaled.camera));
                Require(ry == scaled.view.Y(-15,scaled.camera));
                rx=x; ry=600;
                scaled.To_Local(rx,ry);
                Require(rx == scaled.view.X(x+19,scaled.camera));
                Require(ry == scaled.view.Y(600,scaled.camera));
            }
            Require(scaled.Contains(left,0) && !scaled.Contains(left+782,0));
            auto revoked = scaled;
            revoked.ready = false;
            Require(!revoked.Valid() && !revoked.Contains(left,0));
        }
    }
    input.camera.screenWidth = 0;
    Require(!input.Valid() && !input.Contains(168,12));

    BattleSlide edge;
    Require(!edge.Active());
    edge.Aim(true, 1000);
    Require(edge.Advance(1000, 168) == 0);
    edge.Aim(true, 1050);
    Require(edge.Advance(1110, 168) == 84);
    edge.Aim(false, 1110);
    Require(edge.Advance(1110, 168) == 84);
    Require(edge.Advance(1220, 168) == 0 && !edge.Active());
    edge.Aim(true, 1500);
    Require(edge.Advance(2000, 336) == 336);
    edge.Aim(false, 2100);
    Require(edge.Advance(2210, 336) == 168);
    edge.Aim(true, 2210);
    Require(edge.Advance(2320, 336) == 336);

    BattleZoomRequest q;
    constexpr auto fitView = BattleCamera::Make(168, 1752, 1048, 100);
    static_assert(fitView.FitMapPercent(40, 20) == 73);
    static_assert(fitView.FitMapPercent(20, 40) == 78);
    static_assert(fitView.FitMapPercent(1, 1) == 200 && fitView.FitMapPercent(0, 1) == 0);
    static_assert(fitView.FitMapPercent(100, 80) == 29);
    static_assert(PanelReveal::Crop(160, 0, 500).radar == 80);
    static_assert(PanelReveal::Crop(160, 640, -1).radar == 0);
    static_assert(PanelReveal::Crop(160, 640, 200).grid == 0);
    static_assert(PanelReveal::Crop(160, 640, 500).grid == 240);
    static_assert(PanelReveal::Crop(160, 640, 1500).grid == 640);
    q.Queue(20, 31, -60, false);
    Require(q.target == 100 && q.wheel == -60);
    q.Queue(21, 36, -60, false);
    Require(q.target == 75 && q.wheel == 0 && q.x == 21 && q.y == 36);
    q.Coalesce(100, 1000);
    Require(q.widenAt == 1040);
    q.Queue(0, 0, -720, false);
    Require(q.target == 50);
    q.Coalesce(100, 1020);
    q.Coalesce(100, 1045);
    Require(q.widenAt == 1040);
    q.Coalesce(50, 1046);
    Require(!q.widenAt);
    q.Queue(0, 0, 1440, false);
    Require(q.target == 200);
    q.Queue(10, 10, 0, true);
    Require(q.target == 100 && !q.wheel);
    const int minimum = BattleCamera::Make(0, 3588, 2128, 100).MinimumZoom(252);
    Require(minimum == 75 && BattleCamera::Make(0, 1752, 1048, 100).MinimumZoom(168) == 50);
    Require(BattleCamera::Make(0, 4952, 2848, 100).MinimumZoom(168) == 100);
    q.Queue(0, 0, -240, false, minimum);
    Require(q.target == 75);
    q.Queue(0, 0, -180, false, minimum);
    q.Coalesce(75, 2000);
    Require(!q.widenAt && !q.wheel);
    q.Queue(0, 0, 120, false, minimum);
    Require(q.target == 100);
    q.Queue(0, 0, 480, false, minimum);
    q.Queue(0, 0, 60, false, minimum);
    q.Queue(0, 0, -120, false, minimum);
    Require(q.target == 175 && !q.wheel);
    for (int sidebar : {168, 252, 336}) {
        for (int left : {0, sidebar}) {
            for (int w : {800, 1365, 1920, 2560, 3840}) {
                int height = (w * 9 / 16) - 32;
                for (int zoom = 50; zoom <= 200; zoom += 25) {
                    auto c = BattleCamera::Make(left, w - sidebar, height, zoom);
                    Require(c.Contains(left, 0) && c.Contains(left + c.screenWidth - 1, height - 1));
                    Require(!c.Contains(left - 1, 0) && !c.Contains(left + c.screenWidth, 0));
                    Require(!c.Contains(left, height) && !c.Contains(left, -1));
                    Require(c.Pitch() >= c.width && c.Pitch() >= c.screenWidth);
                    Require(c.Rows() >= c.height + c.Bar && c.Rows() >= height + c.Bar);
                    Require(c.X(left - 1) < 0 && c.Y(-1) < 0);
                    for (int i = 0; i < c.screenWidth; ++i)
                        Require(c.X(left + i) == int((i + 0.5) * c.width / c.screenWidth));
                    for (int next = 50; next <= 200; next += 25) {
                        auto n = BattleCamera::Make(left, w - sidebar, height, next);
                        for (int x : {left, left + 19, left + c.screenWidth / 2, left + c.screenWidth - 1}) {
                            int origin = c.CenterX(1200, x, n) - n.width / 2;
                            Require(origin + n.X(x) == 1200 + c.X(x));
                            Require(n.CenterX(origin, x, c) == 1200 + c.width / 2);
                        }
                        for (int y : {0, 23, height / 2, height - 1})
                            Require(c.CenterY(-100, y, n) - n.height / 2 + n.Y(y) == -100 + c.Y(y));
                    }
                }
            }
        }
    }
    Require(BattleCamera::Make(0, 1752, 1048, 50).Fits(168));
    const auto plane = BattleCamera::Make(168, 1752, 1048, 50);
    const BattleView full{0, 0, plane.width, plane.height};
    const BattleView detail{581, 395, 876, 524};
    int prior = full.width;
    for (int ms = 0; ms <= BattleView::Duration; ++ms) {
        const auto v = full.Towards(detail, ms);
        const auto reverse = detail.Towards(full, BattleView::Duration - ms);
        Require(v.x == reverse.x && v.y == reverse.y && v.width == reverse.width && v.height == reverse.height);
        Require(v.width <= prior && v.width >= detail.width && v.height >= detail.height);
        Require(v.x >= 0 && v.x + v.width <= full.width && v.y >= 0 && v.y + v.height <= full.height);
        Require(v.X(plane.left + 317, plane) == v.x + int(317.5 * v.width / plane.screenWidth));
        Require(v.Y(801, plane) == v.y + int(801.5 * v.height / plane.screenHeight));
        prior = v.width;
    }
    Require(prior == detail.width);
    Require(full.Towards(detail, 0, 0).width == detail.width);
    Require(full.Towards(detail, 250, 500).width == full.Towards(detail, 75).width);
    Require(full.Towards(detail, 500, 500).height == detail.height);
    Require(!BattleCamera::Make(0, 3672, 2128, 50).Fits(168));
    std::puts("Battle camera: numeric input snapshots, bar, sidebar, anchor, texture centers and allocation bounds passed.");
}
