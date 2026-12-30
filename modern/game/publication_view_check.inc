// SPDX-License-Identifier: GPL-3.0-or-later
#include "ecs/publication_view.h"

static int CheckPublicationView()
{
    using namespace YR::ECS;
    using Mode = YR::Display::SceneRasterMode;
    PublicationView copy{{50, 21, 90, 30}, 3, 8};
    ShapeRect out{};
    CHECK(copy.Place({50, 21, 90, 30}, out) && out.x == 3 && out.y == 8);
    CHECK(copy.Place({136, 49, 4, 2}, out) && out.x == 89 && out.y == 36);
    CHECK(!copy.Place({137, 49, 4, 2}, out) && !copy.Place({50, 20, 1, 1}, out));
    CHECK(!copy.Place({49, 21, 2, 1}, out) && !copy.Place({50, 50, 1, 2}, out));
    CHECK(!copy.Place({}, out) && out.x == 89 && out.y == 36);
    copy = {{INT_MIN, 2, 10, 10}, INT_MAX, 0};
    CHECK(!copy.Place({INT_MAX, 2, 1, 1}, out) && !copy.Place({INT_MIN + 1, 2, 1, 1}, out));
    CHECK(!PublicationView::Contains({0, 0, -1, 1}, {0, 0, 1, 1}));

    PublicationOrder order{true};
    CHECK(!order.StartsForeground(true, Mode::TerrainDepth) && order.lightsPending);
    CHECK(!order.StartsForeground(false, Mode::Voxel) && order.StartsForeground(true, Mode::GlyphMask));
    order.CloseWorld(7); // reused prefix, world draws, wake and two lights
    CHECK(!order.lightsPending && !order.StartsForeground(true, Mode::HudImage));
    order.CloseWorld(11);
    CHECK(order.worldEnd == 7);
    PublicationOrder onlyWorld{false};
    onlyWorld.CloseWorld(5);
    CHECK(onlyWorld.worldEnd == 5);

    PublicationPlanes rings{true, true, false};
    rings.Observe(true, false);
    CHECK(!rings.CopyDepth() && rings.CopyAlpha());
    rings.Observe(true, true);
    CHECK(!rings.CopyDepth() && rings.CopyAlpha());
    rings.Observe(false, true);
    CHECK(rings.CopyDepth() && rings.CopyAlpha());
    PublicationPlanes shroud{true, false, true};
    shroud.Observe(false, false);
    shroud.Observe(true, true);
    CHECK(shroud.CopyDepth() && !shroud.CopyAlpha());
    return 0;
}
