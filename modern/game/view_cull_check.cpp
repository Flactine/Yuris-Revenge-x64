// SPDX-License-Identifier: GPL-3.0-or-later
#include "view_cull.h"
#include "ground_view.h"
#include "ares_layer.h"
#include "ecs/visible_draw.h"
#include "ecs/foreground_view.h"
#include "ecs/progress_view.h"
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

static int CheckForeground()
{
    using namespace YR::ECS;
    static_assert(std::is_trivially_copyable_v<ForegroundSubject>);
    struct Owner { int HeapID; } a{20}, b{31};
    struct Site { Owner* House; int ID; bool IsVisible, IsInLimbo; } site{&a, 42, true, false};
    BattleView viewer{WorldLifetime(), 3};
    const auto subject = ForegroundSubject::Capture(viewer, 7, site);
    CHECK(subject.Current(viewer, 7, site));
    CHECK(!subject.Current(viewer, 8, site)); // layer replaced during callback
    CHECK(!subject.Current(BattleView{viewer.world, 4}, 7, site));
    CHECK(!subject.Current(BattleView{viewer.world, 3, true}, 7, site));
    site.House = &b;
    CHECK(!subject.Current(viewer, 7, site));
    site.House = nullptr;
    CHECK(!subject.Current(viewer, 7, site));
    site.House = &a;
    ++site.ID;
    CHECK(!subject.Current(viewer, 7, site));
    --site.ID;
    site.IsVisible = false;
    CHECK(!subject.Current(viewer, 7, site));
    site.IsVisible = site.IsInLimbo = true;
    CHECK(!subject.Current(viewer, 7, site));
    site.IsInLimbo = false;
    CHECK(HiddenBuilding(true, true, viewer));
    CHECK(!HiddenBuilding(false, true, viewer) && !HiddenBuilding(true, false, viewer));
    auto replay = viewer;
    replay.fullMap = true;
    CHECK(!HiddenBuilding(true, true, replay) && !subject.Current(replay, 7, site));
    auto debug = viewer;
    debug.debug = true;
    CHECK(!HiddenBuilding(true, true, debug) && !subject.Current(debug, 7, site));

    CHECK(SelectBuildingTip(true, true, false, false, false, false) == BuildingTip::None);
    CHECK(SelectBuildingTip(true, true, false, false, false, true) == BuildingTip::Allied);
    CHECK(SelectBuildingTip(true, true, false, false, true, true) == BuildingTip::Intel);
    CHECK(SelectBuildingTip(true, true, false, true, false, false) == BuildingTip::Intel);
    CHECK(SelectBuildingTip(false, true, false, true, true, true) == BuildingTip::None);
    CHECK(SelectBuildingTip(true, false, false, true, true, true) == BuildingTip::None);
    CHECK(SelectBuildingTip(true, true, true, true, true, true) == BuildingTip::None);
    int y = 160;
    CHECK(BuildingTipY(y, 30, 3, 2) && y == 123);
    CHECK(BuildingTipY(y, 30, 1, -2) && y == 130);
    CHECK(!BuildingTipY(y, 30, INT_MAX, INT_MAX) && y == 130);
    CHECK(!BuildingTipY(y, 30, INT_MIN, INT_MIN) && y == 130);
    RetireWorldViews();
    viewer.world = WorldLifetime();
    CHECK(!subject.Current(viewer, 7, site));
    return 0;
}

static int CheckActorCapture()
{
    using namespace YR::ECS;
    int aircraft = 0, replacement = 0;
    struct Index {
        struct Entry { const int* Data; std::uint64_t Registration; } entry;
        std::uint64_t serial;
        int count;
        mutable int probes{};
        std::uint64_t RegistrationSequence() const { return serial; }
        int Count() const { return count; }
        const Entry* Find_Index(int id) const { ++probes; return id == 42 && count ? &entry : nullptr; }
    } index{{&aircraft, 8}, 10, 1};
    const ActorIdentity key{6, 8, 20, 1};
    CHECK(key.Matches(6, 8, 20, 1));
    CHECK(!key.Matches(7, 8, 20, 1) && !key.Matches(6, 9, 20, 1) &&
        !key.Matches(6, 8, 21, 1) && !key.Matches(6, 8, 20, 2));
    CHECK(key.Registered(index, 42, &aircraft, 10, 1) && !index.probes);
    ++index.serial; // Unrelated replacement, this lease still matches.
    CHECK(key.Registered(index, 42, &aircraft, 10, 1) && index.probes == 1);
    index.entry.Data = &replacement;
    CHECK(!key.Registered(index, 42, &aircraft, 10, 1));
    index.entry = {&aircraft, ++index.serial}; // Same ID and address, new registration.
    CHECK(!key.Registered(index, 42, &aircraft, 10, 1));
    index.count = 0;
    CHECK(!key.Registered(index, 42, &aircraft, index.serial, 1));

    const ActorFrame frame{{WorldLifetime(), 2}, 6, 20, 10, 80, 640, 480};
    ActorSources sources;
    CHECK(!activeActorDraw);
    {
        ActorPassScope scope(&frame, ActorPass::Body);
        const auto* original = activeActorDraw;
        scope.Set(ActorPass::Shadow);
        CHECK(activeActorDraw->source == &frame && activeActorDraw->pass == ActorPass::Shadow);
        scope.Set(ActorPass::Body);
        {
            ActorPassScope nested(ActorPass::Payload);
            CHECK(activeActorDraw->source == &frame && activeActorDraw->pass == ActorPass::Payload);
            sources.Include(*activeActorDraw->source);
            ActorPassScope suppressed(nullptr, ActorPass::Status);
            CHECK(!activeActorDraw);
        }
        CHECK(activeActorDraw == original && activeActorDraw->pass == ActorPass::Body);
        sources.Include(*activeActorDraw->source);
    }
    CHECK(!activeActorDraw && !sources.mixed);
    ActorLayers actors;
    actors.Append(ActorPass::Shadow, 1, 2, 1);
    actors.Append(ActorPass::Body, 3, 4, 2);
    const auto canSeal = [&](ActorLayers copy) {
        copy.Bind(sources, 7);
        return copy.CanDetach(frame.view.world, 7, 1, 5, 8, 2, 2);
    };
    CHECK(canSeal(actors));
    auto overlap = actors;
    overlap.Append(ActorPass::Body, 3, 4, 2);
    CHECK(!canSeal(overlap));
    auto expired = actors;
    expired.Append(ActorPass::Body, 4, 5, 1);
    CHECK(!canSeal(expired));
    auto effects = actors;
    effects.Append(ActorPass::PostEffect, 5, 6, 2);
    effects.Append(ActorPass::BattleCanvas, 6, 7, 2);
    effects.Append(ActorPass::PostEffect, 7, 8, 2);
    CHECK(canSeal(effects));
    auto late = actors;
    late.Append(ActorPass::BattleCanvas, 5, 6, 2);
    late.Append(ActorPass::Projectile, 6, 7, 2);
    CHECK(!canSeal(late));
    auto early = actors;
    early.Append(ActorPass::PostEffect, 4, 5, 2);
    CHECK(!canSeal(early));
    actors.Append(ActorPass::Status, 6, 8, 2);
    CHECK(canSeal(actors));
    actors.Bind(sources, 7);
    CHECK(!canSeal(actors)); // Binding a second revision needs a fresh publication.
    auto moved = frame;
    ++moved.cameraX;
    sources.Include(moved);
    CHECK(sources.mixed);
    // An ordinal is reused for a later native traversal, never its identity.
    VisibleDrawFrame<1> slots;
    CHECK(slots.Begin(frame.view));
    auto* first = slots.Publish(0, {42, 3}, index, frame.view);
    CHECK(first);
    first->actor = key;
    slots.End();
    CHECK(slots.Begin(frame.view) && !slots.Get(0, frame.view));
    const auto* fresh = slots.Publish(0, {42, 3}, index, frame.view);
    CHECK(fresh && !fresh->actor.registration);
    slots.End();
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
    VisibleDrawInput input{17, 3, 100, 200, 300, 101, 201, 301,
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
    BattleView viewer{WorldLifetime(), 2};
    CHECK(!frame.Get(0, viewer) && frame.Begin(viewer) && !frame.Begin(viewer));
    CHECK(!frame.Get(0, viewer));
    CHECK(frame.Publish(0, input, index, viewer) && frame.Get(0, viewer)->pixelX == 8);
    CHECK(!frame.Publish(-1, input, index, viewer) && !frame.Publish(2, input, index, viewer));
    const auto* captured = frame.Get(0, viewer);
    auto other = viewer;
    other.player = 3;
    CHECK(!frame.Get(0, other) && !frame.Publish(1, input, index, other));
    other = viewer;
    other.observer = true;
    CHECK(!frame.Get(0, other));
    other = viewer;
    other.fullMap = true;
    CHECK(!frame.Get(0, other));
    other = viewer;
    other.debug = true;
    CHECK(!frame.Get(0, other) && frame.Get(0, viewer) == captured);
    CHECK(captured->Identity(index, 17, 3));
    CHECK(!captured->Identity(index, 18, 3) && !captured->Identity(index, 17, 4));
    CHECK(!captured->Identity(Index{12, 5}, 17, 3)); // same-count replacement
    CHECK(!captured->Identity(Index{11, 4}, 17, 3)); // removal only
    CHECK(!captured->Identity(Index{11, 0}, 17, 3)); // cleared tracker
    CHECK(!captured->Identity(Index{16, 5}, 17, 3)); // clear and rebuild, same live count
    RetireWorldViews();
    CHECK(!captured->Identity(index, 17, 3) && !frame.Get(0, viewer));
    CHECK(!frame.Publish(1, input, index, viewer));
    frame.End();
    CHECK(!frame.Begin(viewer));
    viewer.world = WorldLifetime();
    CHECK(!frame.Get(0, viewer) && frame.Begin(viewer) && !frame.Get(0, viewer));
    input.id = 0;
    CHECK(!frame.Publish(0, input, index, viewer));
    input.id = -1;
    CHECK(!frame.Publish(0, input, index, viewer));
    frame.End();
    // Projection reuse never certifies a registered entity. A native layer
    // object with a positive ID can cache the same pure coordinate result
    // even when the tracker is empty; its current values still have to match.
    input.id = 17;
    const Index empty{0, 0};
    CHECK(frame.Begin(viewer) && frame.Publish(0, input, empty, viewer));
    captured = frame.Get(0, viewer);
    CHECK(captured && captured->Identity(empty, 17, 3));
    CHECK(!captured->Identity(Index{1, 1}, 17, 3));
    CHECK(!captured->Identity(empty, 18, 3) && !captured->Identity(empty, 17, 4));
    auto* record = frame.Get(0, viewer);
    CHECK(record && !record->render.ready);
    const Coord position{100, 200, 300}, center{101, 201, 301}, origin{-28, 72, 300};
    CHECK(record->Matches(empty, 17, 3, position, true, viewer, 20, 30, 640, 480, 7));
    CHECK(!record->Matches(empty, 17, 3, position, false, viewer, 20, 30, 640, 480, 7));
    CHECK(!record->Matches(empty, 17, 3, center, true, viewer, 20, 30, 640, 480, 7));
    CHECK(!record->Matches(empty, 17, 3, position, true, other, 20, 30, 640, 480, 7));
    CHECK(!record->Matches(empty, 17, 3, position, true, viewer, 21, 30, 640, 480, 7));
    CHECK(!record->Matches(empty, 17, 3, position, true, viewer, 20, 30, 640, 480, 8));
    CHECK(!record->Matches(empty, 18, 3, position, true, viewer, 20, 30, 640, 480, 7));
    struct Pixel { int X, Y; } pixel{};
    int calls = 0;
    const auto project = [&](Coord at, Pixel& point) {
        ++calls;
        point = {at.X - 20, at.Y - at.Z - 30};
        return at.X >= -360;
    };
    {
        VisibleDrawScope outer(record);
        CHECK(visibleDrawInput == record);
        CHECK(record->ProjectAnchor(center, pixel, project));
        CHECK(!calls && pixel.X == 8 && pixel.Y == 9);
        CHECK(record->ProjectAnchor(origin, pixel, project));
        CHECK(calls == 1 && pixel.X == -48 && pixel.Y == -258);
        pixel.X += 10; // caller's local clip adjustment cannot alter the stored point
        { VisibleDrawScope inner(nullptr); CHECK(!visibleDrawInput); }
        CHECK(visibleDrawInput == record);
    }
    CHECK(!visibleDrawInput);
    {
        VisibleDrawScope foreground(frame.Get(0, viewer));
        CHECK(visibleDrawInput->ProjectAnchor(center, pixel, project));
        CHECK(pixel.X == 8 && pixel.Y == 9);
        CHECK(visibleDrawInput->ProjectAnchor(origin, pixel, project));
        CHECK(calls == 1 && pixel.X == -48 && pixel.Y == -258);
        CHECK(record->ProjectAnchor(Coord{-28, 72, 301}, pixel, project));
        CHECK(calls == 2 && pixel.Y == -259);
        const Coord outside{-500, 60, 1};
        CHECK(!record->ProjectAnchor(outside, pixel, project));
        pixel = {};
        CHECK(!record->ProjectAnchor(outside, pixel, project));
        CHECK(calls == 3 && pixel.X == -520 && pixel.Y == 29);
    }
    frame.End();
    CHECK(frame.Begin(viewer) && frame.Publish(0, input, empty, viewer));
    CHECK(!frame.Get(0, viewer)->render.ready);
    frame.End();
    CHECK(!visibleDrawInput);
    {
        VisibleDrawFrameScope disabled(false, viewer);
        CHECK(!disabled.active);
        VisibleDrawFrameScope outer(true, viewer);
        CHECK(outer.active);
        VisibleDrawFrameScope nested(true, viewer);
        CHECK(!nested.active);
    }
    return 0;
}

static int CheckProgressView()
{
    using namespace YR::ECS;
    using Art = ProgressArt;
    const ProgressAccess fog{false, false}, hover{false, true}, clear{true, false};
    CHECK(!fog.Timers() && !fog.Factory() && !hover.Timers() && hover.Factory());
    CHECK(clear.Timers() && clear.Factory());

    const BattleView viewer{WorldLifetime(), 7};
    ProgressView view(viewer);
    struct Pip {
        Art slot;
        int frame, x, y;
        bool operator==(const Pip&) const = default;
    };
    std::vector<Pip> actual;
    auto paint = [&](Art slot, int frame, int x, int y) { actual.push_back({slot, frame, x, y}); };
    view.Bar(Art::Extra0, false, 40, 80, 2, 1, -4, 3, 2, 5);
    view.Bar(Art::Extra1, true, 40, 80, 2, 1, -4, 2, 1, 6);
    view.Bar(Art::Extra2, true, 40, 80, 2, 1, -4, 1, 1, 7);
    view.Clock(32, 64, 42);
    view.Bar(Art::Factory, true, 40, 80, 2, 1, -4, 2, 1, 3, 0);
    view.Bar(Art::Factory, true, 40, 80, 2, 1, -4, 2, 1, 3, 1);
    view.Clock(0, 0, 1); // cannot overwrite an earlier lane
    auto other = viewer;
    other.player = 4;
    CHECK(!view.Draw(other, true, paint));
    other = viewer;
    other.observer = true;
    CHECK(!view.Draw(other, true, paint));
    other = viewer;
    other.fullMap = true;
    CHECK(!view.Draw(other, true, paint) && actual.empty());
    const auto sealed = view;
    CHECK(sealed.Draw(viewer, true, paint));
    const std::vector<Pip> expected{
        {Art::Extra0,5,38,50}, {Art::Extra0,5,40,50}, {Art::Empty,0,42,50},
        {Art::Extra1,6,59,81}, {Art::Empty,0,55,83}, {Art::Extra2,7,55,83},
        {Art::Clock,42,32,16}, {Art::Factory,3,59,81}, {Art::Empty,0,55,83},
        {Art::Factory,3,65,84}, {Art::Empty,0,61,86}};
    CHECK(actual == expected);
    actual.clear();
    ProgressView fallback(viewer);
    fallback.Bar(Art::Factory, true, 0, 0, 0, INT32_MAX, 0, 2, 0, 1);
    fallback.Bar(Art::Factory, true, 0, 0, 0, 0, 0, 2, 3, 1);
    CHECK(fallback.Empty());
    fallback.Bar(Art::Factory, true, 0, 0, 0, 0, 0, 2, 1, -1);
    CHECK(fallback.Draw(viewer, false, paint) && actual.empty());
    CHECK(fallback.Draw(viewer, true, paint) && actual.size() == 1);
    CHECK((actual.front() == Pip{Art::Empty,0,14,5}));
    RetireWorldViews();
    other = viewer;
    other.world = WorldLifetime();
    CHECK(!sealed.Draw(other, true, paint) && actual.size() == 1);
    return 0;
}

#include "selection_view_check.inc"
#include "health_view_check.inc"
#include "pip_view_check.inc"
#include "animation_view_check.inc"
#include "animation_opacity_check.inc"
#include "animation_draw_check.inc"
#include "shape_view_check.inc"
#include "blit_view_check.inc"
#include "sprite_view_check.inc"
#include "publication_view_check.inc"

int main()
{
    CHECK(CheckSelectionView() == 0);
    CHECK(CheckHealthView() == 0);
    CHECK(CheckPipView() == 0);
    CHECK(CheckAnimationView() == 0);
    CHECK(CheckAnimationOpacity() == 0);
    CHECK(CheckAnimationDraw() == 0);
    CHECK(CheckShapeView() == 0);
    CHECK(CheckBlitView() == 0);
    CHECK(CheckSpriteView() == 0);
    CHECK(CheckPublicationView() == 0);
    CHECK(CheckGroundView() == 0);
    CHECK(CheckForeground() == 0);
    CHECK(CheckActorCapture() == 0);
    CHECK(CheckVisibleDraw() == 0);
    CHECK(CheckProgressView() == 0);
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
