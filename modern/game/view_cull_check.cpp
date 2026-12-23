// SPDX-License-Identifier: GPL-3.0-or-later
#include "view_cull.h"
#include <algorithm>
#include <cstdio>
#include <vector>

using namespace YR::Display;
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #condition); return 1; } } while (false)

int main()
{
    // Transparent canvas margins are not part of the clipped frame.
    CHECK(!FrameInView(-12, 0, 12, 30, 64, 48));
    CHECK(!FrameInView(0, -30, 12, 30, 64, 48));
    CHECK(!FrameInView(64, 47, 12, 30, 64, 48));
    CHECK(!FrameInView(0, 48, 12, 30, 64, 48));
    CHECK(FrameInView(63, 47, 12, 30, 64, 48));
    CHECK(FrameInView(-11, -29, 12, 30, 64, 48));
    CHECK(FrameInView(-90, -60, 256, 128, 64, 48));

    ForegroundSlots<3, 3> slots;
    slots.Add(4);
    slots.Add(17);
    slots.Finish(0, 1000);
    slots.Finish(1, 5);
    slots.Add(13);
    slots.Finish(2, 20);
    int count = 1000;
    auto* indices = slots.Get(0, count);
    CHECK(indices && count == 2 && indices[0] == 4 && indices[1] == 17);
    count = 5;
    CHECK(slots.Get(1, count) && count == 0);
    count = 20;
    indices = slots.Get(2, count);
    CHECK(indices && count == 1 && indices[0] == 13);
    count = 21;
    CHECK(!slots.Get(2, count) && count == 21);
    ++displayLayerRevision;
    count = 20;
    CHECK(!slots.Get(2, count) && count == 20);
    ForegroundSlots<1, 1> overflow;
    overflow.Add(1);
    overflow.Add(2);
    overflow.Finish(0, 20);
    CHECK(!overflow.Get(0, count) && count == 20);

    {
        ShroudCullScope world(ShroudCullScope::world, true);
        CHECK(ShroudCullScope::world && !ShroudCullScope::sprite);
        ShroudCullScope sprite(ShroudCullScope::sprite, true);
        {
            ShroudCullScope nested(ShroudCullScope::sprite, false);
            CHECK(!ShroudCullScope::sprite);
        }
        CHECK(ShroudCullScope::sprite);
    }
    CHECK(!ShroudCullScope::world && !ShroudCullScope::sprite);

    // Compare the cached test with direct logical pixels for every possible
    // anchor, including rows split at the ring end and partial edge tiles.
    constexpr unsigned w = 41, h = 35, size = w * h;
    std::vector<unsigned short> alpha(size);
    unsigned tested = 0;
    for (unsigned anchor = 0; anchor < size; ++anchor) {
        for (unsigned y = 0; y < h; y += BlackTile::Size) {
            for (unsigned x = 0; x < w; x += BlackTile::Size) {
                const unsigned width = std::min(w - x, unsigned(BlackTile::Size));
                const unsigned height = std::min(h - y, unsigned(BlackTile::Size));
                BlackTile tile;
                auto black = [&] { return tile.Test(alpha.data(), size, w, anchor, x, y, width, height); };
                CHECK(black());
                for (unsigned point : {0u, width * height - 1, anchor % (width * height)}) {
                    auto& pixel = alpha[(anchor + (y + point / width) * w + x + point % width) % size];
                    pixel = 1;
                    tile.Invalidate();
                    CHECK(!black() && !black());
                    pixel = 0;
                    tile.Invalidate();
                    CHECK(black());
                    ++tested;
                }
                auto& outside = alpha[(anchor + y * w + (x ? x - 1 : width)) % size];
                outside = 127;
                tile.Invalidate();
                CHECK(black());
                outside = 0;
            }
        }
    }
    std::printf("Foreground, viewport and %u ring changes passed\n", tested);
}
