// SPDX-License-Identifier: GPL-3.0-or-later
#include "view_cull.h"
#include "ground_view.h"
#include "ares_layer.h"
#include "ecs/visible_draw.h"
#include <algorithm>
#include <cstdio>
#include <vector>

using namespace YR::Display;
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #condition); return 1; } } while (false)

static int CheckGroundView()
{
    GroundView view;
    CHECK(!view.Begin(255, 0, 0, 1000, 1000) && !view.Active());
    CHECK(view.Begin(257, 0, 0, 1000, 1000));
    CHECK(!view.Contains(-2049, 10) && view.Contains(-2048, 10));
    CHECK(view.Contains(100, 3047) && !view.Contains(100, 3048));
    view.Exclude(0);
    view.Exclude(64);
    CHECK(!view.Begin(257, 2048, -2048, 1000, 1000));
    CHECK(view.Next(0) == 1 && view.Next(64) == 65);
    view.Move(-2049, 0, 3048, 0);
    CHECK(view.Active());
    view.Move(3048, 0, 400, 200);
    CHECK(!view.Active() && view.Next(0) == 0);
    CHECK(view.Begin(257, 0, 0, 1000, 1000));
    view.Exclude(0);
    CHECK(view.Begin(257, 2049, 0, 1000, 1000) && view.Next(0) == 0);
    CHECK(!view.Begin(257, 2049, 0, 999, 1000));
    CHECK(view.Begin(256, 2049, 0, 999, 1000));
    view.Exclude(0);
    YR::ECS::RetireWorldViews();
    CHECK(view.Begin(256, 2049, 0, 999, 1000) && !view.Populated() && view.Next(0) == 0);
    view.Reset();
    CHECK(!view.Active());

    // Exercise the same swaps as the live, partially ordered ground layer.
    struct Item { int key; int Sort_Y() const { return key; } };
    Item data[257];
    Item* order[257];
    view.Begin(256, 0, 0, 100, 100);
    for (int i = 0; i < 256; ++i) {
        order[i] = &data[i];
        data[i].key = i ? i : 999;
        if (i) view.Exclude(i);
    }
    AresLayer::Reorder(order, 256, [&](int i) { view.SwapAdjacent(i); });
    CHECK(view.Next(0) == 255 && order[255] == &data[0]);
    data[256].key = 63;
    const int slot = AresLayer::Insert(order, 256, &data[256]);
    view.Insert(slot, 256);
    CHECK(slot == 63 && view.Next(0) == slot && view.Next(slot + 1) == 256);
    view.Erase(63, 257);
    CHECK(view.Next(0) == 255);
    view.Erase(-1, 256);
    CHECK(!view.Active());

    // Differential test against an explicit slot vector, including insert
    // and delete at word boundaries and same-size replacements.
    std::vector<unsigned char> oracle(512, 1);
    view.Begin(512, 0, 0, 1024, 768);
    for (int i = 0; i < 512; ++i) view.Exclude(i);
    CHECK(view.Next(0) == 512);
    unsigned seed = 123;
    auto random = [&]() { return seed = seed * 1664525u + 1013904223u; };
    for (int step = 0; step < 10000; ++step) {
        int n = int(oracle.size());
        int i = int((random() >> 8) % n);
        switch (step % 5) {
        case 0:
            if (step % 10 == 0) i = n;
            view.Insert(i, n);
            oracle.insert(oracle.begin() + i, 0);
            break;
        case 1:
            view.Erase(i, n);
            oracle.erase(oracle.begin() + i);
            break;
        case 2:
            if (i == n - 1) --i;
            view.SwapAdjacent(i);
            std::swap(oracle[i], oracle[i + 1]);
            break;
        default:
            view.Exclude(i);
            oracle[i] = 1;
        }
        n = int(oracle.size());
        CHECK(view.Matches(n));
        int next = n;
        for (int j = n - 1; j >= 0; --j) {
            if (!oracle[j]) next = j;
            CHECK(view.Next(j) == next);
        }
    }
    CHECK(view.Begin(65536, 0, 0, 1024, 768));
    view.Exclude(65535);
    CHECK(view.Next(65535) == 65536);
    view.Insert(0, 65536);
    CHECK(!view.Active() && !view.Begin(65537, 0, 0, 1024, 768));
    std::puts("Ground view movement, order and 10000 slot changes passed");
    return 0;
}

static int CheckVisibleDraw()
{
    using namespace YR::ECS;
    struct Index {
        std::uint64_t sequence{11};
        int live{5};
        std::uint64_t RegistrationSequence() const { return sequence; }
        int Count() const { return live; }
    } index;
    struct Coord { int X, Y, Z; };
    VisibleDrawInput input{9, 11, 17, 3, 100, 200, 300, 101, 201, 301,
        8, 9, 20, 30, 640, 480, 7, true};
    CHECK(input.Position(Coord{100, 200, 300}, true));
    CHECK(!input.Position(Coord{100, 200, 301}, true)); // altitude only
    CHECK(!input.Position(Coord{100, 200, 300}, false)); // bridge transition
    CHECK(input.Center(Coord{101, 201, 301}));
    CHECK(!input.Center(Coord{102, 201, 301})); // render attachment offset
    CHECK(input.Camera(20, 30, 640, 480, 7));
    CHECK(!input.Camera(21, 30, 640, 480, 7));
    CHECK(!input.Camera(20, 30, 641, 480, 7));
    CHECK(!input.Camera(20, 30, 640, 480, 8)); // same-count layer replacement
    VisibleDrawFrame<2> frame;
    CHECK(!frame.Get(0) && frame.Begin() && !frame.Begin());
    CHECK(!frame.Get(0));
    CHECK(frame.Publish(0, input, index) && frame.Get(0)->pixelX == 8);
    CHECK(!frame.Publish(-1, input, index) && !frame.Publish(2, input, index));
    const auto* captured = frame.Get(0);
    CHECK(captured->Identity(index, 17, 3));
    CHECK(!captured->Identity(index, 18, 3) && !captured->Identity(index, 17, 4));
    CHECK(!captured->Identity(Index{12, 5}, 17, 3)); // same-count replacement
    CHECK(!captured->Identity(Index{11, 4}, 17, 3)); // removal only
    RetireWorldViews();
    CHECK(!captured->Identity(index, 17, 3) && !frame.Get(0));
    CHECK(!frame.Publish(1, input, index));
    frame.End();
    CHECK(!frame.Get(0) && frame.Begin() && !frame.Get(0));
    input.registration = 0;
    CHECK(!frame.Publish(0, input, index));
    frame.End();
    {
        VisibleDrawScope outer(&input);
        CHECK(visibleDrawInput == &input);
        { VisibleDrawScope inner(nullptr); CHECK(!visibleDrawInput); }
        CHECK(visibleDrawInput == &input);
    }
    CHECK(!visibleDrawInput);
    {
        VisibleDrawFrameScope disabled(false);
        CHECK(!disabled.active);
        VisibleDrawFrameScope outer(true);
        CHECK(outer.active);
        VisibleDrawFrameScope nested(true);
        CHECK(!nested.active);
    }
    return 0;
}

int main()
{
    CHECK(CheckGroundView() == 0);
    CHECK(CheckVisibleDraw() == 0);
    // Transparent canvas margins are not part of the clipped frame.
    CHECK(!FrameInView(-12, 0, 12, 30, 64, 48));
    CHECK(!FrameInView(0, -30, 12, 30, 64, 48));
    CHECK(!FrameInView(64, 47, 12, 30, 64, 48));
    CHECK(!FrameInView(0, 48, 12, 30, 64, 48));
    CHECK(FrameInView(63, 47, 12, 30, 64, 48));
    CHECK(FrameInView(-11, -29, 12, 30, 64, 48));
    CHECK(FrameInView(-90, -60, 256, 128, 64, 48));

    ForegroundSlots<3, 3> slots;
    CHECK(slots.Add(4) == 0);
    CHECK(slots.Add(17) == 1);
    slots.Finish(0, 1000);
    slots.Finish(1, 5);
    slots.Add(13);
    slots.Finish(2, 20);
    CHECK(slots.Ordinal(0, 1) == 1 && slots.Ordinal(2, 0) == 2);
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
