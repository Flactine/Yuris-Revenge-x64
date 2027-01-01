// SPDX-License-Identifier: GPL-3.0-or-later
#include "view_cull.h"
#include "ground_view.h"
#include "render_walk.h"
#include "ares_layer.h"
#include "ecs/visible_draw.h"
#include "ecs/mobile_projection.h"
#include "ecs/tactical_markers.h"
#include "ecs/vehicle_shape.h"
#include "ecs/foreground_view.h"
#include "ecs/progress_view.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace YR::Display;
#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "Failed at line %d: %s\n", __LINE__, #condition); return 1; } } while (false)

static int CheckEarlyGroundView()
{
    struct Area { int X, Y, Width, Height; };
    GroundView view;
    constexpr ObjectCamera camera{0, 0, 100, 100};
    int cameras{}, probes{}, budget = 1, stop = 66;
    auto bounds = [&] { ++cameras; return Area{0, 0, 100, 100}; };
    auto more = [&] { return budget-- > 0; };
    auto sample = [&](int i, int& x, int& y, int&) {
        ++probes;
        x = -4096;
        y = 15;
        return i < stop;
    };
    CHECK(!view.Prepare(255, camera, bounds, more, sample) && !view.Prepare(65537, camera, bounds, more, sample));
    CHECK(!cameras && !probes && budget == 1);
    CHECK(view.Prepare(257, camera, bounds, more, sample) && probes == 64 && view.Next(0) == 64);
    CHECK(!view.Prepare(257, camera, bounds, more, sample) && cameras == 1 && budget == -1);
    view.SwapAdjacent(63);
    CHECK(view.Next(0) == 63 && view.Next(64) == 65);
    view.Erase(63, 257);
    CHECK(view.Next(0) == 64);
    view.Insert(1, 256);
    CHECK(view.Next(0) == 1 && view.Next(2) == 65);
    // A teleport inside must make the very next native draw inspect the slot.
    view.Move(-4096, 15, 50, 15);
    CHECK(!view.Active() && !view.Prepare(257, camera, bounds, more, sample));
    probes = 0;
    budget = 8;
    CHECK(view.Prepare(257, camera, bounds, more, sample) && probes == 68 && view.Next(0) == 66 && view.Next(256) == 256);
    CHECK(!view.Begin(257, 2, 3, 100, 100) && view.Next(0) == 66);
    // A nested pass can have the same count but a completely different
    // mask. The outer pass must resume without exclusions from that view.
    {
        GroundView::DrawScope outer(view);
        CHECK(view.Populated());
        {
            GroundView::DrawScope inner(view);
            CHECK(!view.Active() && !view.Prepare(257, camera, bounds, more, sample));
            CHECK(view.Begin(257, -5000, 0, 100, 100));
            view.Exclude(66);
            CHECK(view.Next(66) == 67);
        }
        CHECK(!view.Active() && view.Next(66) == 66);
        CHECK(!view.Prepare(257, camera, bounds, more, sample));
    }
    // One live object separates two long offscreen runs. The slot at
    // the inclusive left boundary must remain live and be sampled once.
    probes = 0;
    budget = 5;
    int visits[257]{};
    CHECK(view.Prepare(257, camera, bounds, more, [&](int i, int& x, int& y, int&) {
        ++probes;
        ++visits[i];
        x = i == 8 ? -2048 : -2049;
        y = 25;
        return true;
    }));
    CHECK(probes == 257 && !budget && view.Next(0) == 8 && view.Next(9) == 257);
    for (int n : visits) CHECK(n == 1);
    view.SwapAdjacent(8);
    CHECK(view.Next(0) == 9 && view.Next(10) == 257);
    view.Insert(64, 257);
    CHECK(view.Next(10) == 64 && view.Next(65) == 258);
    view.Erase(64, 258);
    CHECK(view.Next(10) == 257);
    // A world switch can leave the same slot count. Two ineligible
    // objects bound the live middle. Neither the middle nor any edge
    // beyond this tick's actual budget may be inspected.
    YR::ECS::RetireWorldViews();
    budget = 1;
    probes = 0;
    CHECK(view.Prepare(257, camera, bounds, more, [&](int i, int& x, int& y, int&) {
        ++probes;
        x = 5000;
        y = 0;
        return i != 3;
    }));
    CHECK(probes == 64 && budget == -1 && view.Next(0) == 3 && view.Next(196) == 196 && view.Next(197) == 257);
    view.Reset();
    probes = 0;
    budget = 8;
    CHECK(view.Prepare(257, camera, bounds, more, [&](int i, int& x, int& y, int&) {
        ++probes;
        x = i == 256 ? 4000 : -4096;
        y = 15;
        return i != 0 && i != 192;
    }));
    CHECK(probes == 66 && view.Next(0) == 0 && view.Next(1) == 1 && view.Next(192) == 192 && view.Next(193) == 257);
    view.Move(4000, 15, 20, 20);
    CHECK(!view.Active() && view.Next(193) == 193);
    YR::ECS::RetireWorldViews();
    CHECK(view.Begin(257, 0, 0, 100, 100) && !view.Populated());
    view.Reset();
    stop = 257;
    budget = 5;
    CHECK(view.Prepare(257, camera, bounds, more, sample) && view.Next(0) == 257);
    CHECK(view.Begin(257, 3000, 0, 100, 100) && view.Next(0) == 0);
    std::puts("PASS both ground edges, untouched middle, shared budget, teleport, reorder, nested camera and retirement.");
    return 0;
}

static int CheckObjectCamera()
{
    struct Area { int X, Y, Width, Height; };
    GroundView view;
    constexpr int count = 257;
    int cameras{}, samples{}, queries{};
    bool busy = true;
    const auto more = [&] { ++queries; return busy; };
    const auto sample = [&](int i, int& x, int& y, int&) {
        ++samples;
        x = i & 1 ? -5001 : -5000;
        y = 100;
        return true;
    };
    // A trivial identity projection isolates the lifetime of the input from
    // the padded spatial rectangle. The game-linked fixture uses the matrix.
    ObjectCamera camera{0, 0, 800, 400};
    const auto bounds = [&] {
        ++cameras;
        return Area{camera.x, camera.y, camera.width, camera.height};
    };
    const auto prepare = [&] { return view.Prepare(count, camera, bounds, more, sample); };
    const auto draw = [&] {
        const auto r = view.Resolve(camera, bounds);
        return view.Begin(count, r.X, r.Y, r.Width, r.Height);
    };
    CHECK(prepare() && view.Next(0) == count && samples == count && cameras == 1);
    const int first = queries;
    CHECK(!draw() && !prepare() && cameras == 1 && queries == first);
    camera.x = 35;
    camera.y = -10;
    CHECK(!prepare() && !draw() && cameras == 2 && samples == count);
    // A remote jump with an unchanged layer size used to miss preparation.
    camera.x = -5200;
    CHECK(prepare() && !view.Populated() && !draw() && cameras == 3 && samples == count + 2);
    // Change dimensions independently. Shrinking the wide area forces
    // a new mask even though it is contained in the previous query.
    camera.width = 5000;
    CHECK(prepare() && !draw() && cameras == 4);
    camera.width = 400;
    CHECK(prepare() && !draw() && cameras == 5);
    camera.height = 4800;
    CHECK(prepare() && !draw() && cameras == 6);
    camera.height = 200;
    CHECK(prepare() && !draw() && cameras == 7);
    // A late input after the old job finished must not reuse the old key.
    busy = false;
    camera.x = 9000;
    CHECK(!prepare() && cameras == 7 && draw() && cameras == 8 && !view.Populated());
    busy = true;
    view.Reset();
    CHECK(prepare() && cameras == 8 && view.Next(0) == count);
    camera.x = -5200;
    CHECK(draw() && !view.Populated() && cameras == 9);
    YR::ECS::RetireWorldViews();
    CHECK(prepare() && !draw() && cameras == 10);
    camera.rows[3] = 16.0f;
    CHECK(!prepare() && !draw() && cameras == 11);
    camera.rows[5] = 3.5f;
    CHECK(!prepare() && !draw() && cameras == 12);
    view.ForgetCamera();
    CHECK(draw() && cameras == 13);
    std::puts("PASS exact camera reuse, small pan, same-count jump, width/height zoom, late movement and world retirement.");
    return 0;
}

static int CheckGroundMargin()
{
    GroundView view;
    constexpr int count = 257;
    auto fresh = [&] {
        view.Reset();
        view.Begin(count, 0, 0, 128, 72);
        view.Exclude(0);
    };
    // An entrant exactly on the half-open boundary remains invisible.
    // Moving the camera even one unit across that boundary must recheck it.
    for (const auto [x, y, sx, sy] : {std::array{-1, 1, -1, 0}, std::array{128, 1, 1, 0},
            std::array{1, -1, 0, -1}, std::array{1, 72, 0, 1}}) {
        fresh();
        view.Move(9000, 9000, x, y);
        CHECK(view.Active() && !view.Contains(x, y) && view.Next(0) == 1);
        CHECK(!view.Begin(count, 0, 0, 128, 72));
        CHECK(view.Begin(count, sx, sy, 128, 72) && view.Next(0) == 0);
        fresh();
        view.Move(-9000, -9000, x, y);
        view.Move(x, y, x - sx, y - sy);
        CHECK(!view.Active() && !view.Next(0));
    }
    fresh();
    view.Move(-9000, -9000, -1, -256);
    CHECK(view.Contains(-1, 0) && !view.Contains(0, -256));
    view.Move(-1, -256, 140, -2);
    CHECK(view.Contains(0, -2) && !view.Contains(140, 0));
    CHECK(!view.Begin(count, -1, -2, 128, 72));
    view.Move(140, -2, -1, -2);
    CHECK(!view.Active());

    // A slot is skippable only if the current object is outside both the
    // retained rectangle and the exact live viewport. Vary camera, movement
    // order and jumps without updating any ordinal hint or actor reference.
    struct Position { int x, y; };
    std::array<Position, count> positions{};
    unsigned state = 93814;
    const auto random = [&] { state = state * 1664525u + 1013904223u; return int(state >> 8); };
    int x{}, y{};
    constexpr int width = 1280, height = 720;
    for (auto& p : positions) p = {random() % 16000 - 8000, random() % 16000 - 8000};
    for (int step = 0; step < 16384; ++step) {
        if (!(step % 269)) YR::ECS::RetireWorldViews();
        if (!(step % 73)) {
            x = random() % 8000 - 4000;
            y = random() % 8000 - 4000;
        } else {
            x += random() % 43 - 21;
            y += random() % 43 - 21;
        }
        view.Begin(count, x, y, width, height);
        for (int n = 0; n < 3; ++n) {
            const int slot = random() % count;
            auto& p = positions[slot];
            const Position next{random() % 16000 - 8000, random() % 16000 - 8000};
            view.Move(p.x, p.y, next.x, next.y, slot + 1,
                [=](int i, int n) { return i == slot && n == count; });
            p = next;
        }
        view.Begin(count, x, y, width, height);
        CHECK(view.Contains(x, y) && view.Contains(x + width - 1, y + height - 1));
        for (int i = 0; i < count; ++i) {
            const auto p = positions[i];
            if (view.Next(i) != i) {
                CHECK(!view.Contains(p.x, p.y));
                CHECK(p.x < x || p.x >= x + width || p.y < y || p.y >= y + height);
            } else if (!view.Contains(p.x, p.y)) view.Exclude(i, i + 1);
        }
    }
    std::puts("PASS shrinkable ground margin, four edges, corner, exact viewport and 16384 movement/camera batches.");
    return 0;
}

static int CheckTacticalMarkers()
{
    using Index = YR::ECS::TacticalMarkers;
    YR::ECS::MarkerDemand demand{{YR::ECS::WorldLifetime(), 3}, false, true};
    Index roles;
    constexpr int n = 257;
    CHECK(!roles.Begin(Index::Minimum - 1, demand) && !roles.Begin(65537, demand));
    CHECK(roles.Begin(n, demand));
    for (int i = 0; i < n; ++i) roles.Idle(i, i + 1);
    CHECK(roles.Begin(n, demand) && roles.Next(0) == n);
    int reads{};
    roles.Wake(65, n, [&](int i) { ++reads; return i == 64; });
    CHECK(reads == 1 && roles.Next(0) == 64 && roles.Next(65) == n);
    roles.Append(n);
    CHECK(roles.Next(65) == n && roles.Matches(n + 1, demand));
    roles.Erase(2, n + 1);
    CHECK(roles.Next(0) == 63 && roles.Next(64) == n - 1);
    roles.Wake(65, n, [&](int i) { ++reads; return i == 63; });
    CHECK(reads == 3 && !roles.Active()); // shifted hint, no index scan
    CHECK(roles.Begin(n, demand) && roles.Next(0) == 0);
    roles.Idle(4, 5);
    roles.Idle(90, 5 + 2048);
    roles.Wake(5, n, [&](int i) { ++reads; return i == 4; });
    CHECK(!roles.Active() && reads == 5);
    CHECK(roles.Begin(n, demand));
    roles.Idle(0, 100);
    roles.Idle(1, -1);
    CHECK(roles.Next(0) == 1);
    demand.psychic = true;
    CHECK(roles.Begin(n, demand) && roles.Next(0) == 0);
    roles.Idle(0, 100);
    demand.controlsSelf = false;
    CHECK(roles.Begin(n, demand) && !roles.Next(0));
    roles.Idle(0, 100);
    ++demand.viewer.player;
    CHECK(roles.Begin(n, demand) && !roles.Next(0));
    roles.Idle(0, 100);
    YR::ECS::RetireWorldViews();
    roles.Wake(100, n, [&](int) { ++reads; return true; });
    CHECK(reads == 5 && !roles.Active() && !roles.Begin(n, demand));
    demand.viewer.world = YR::ECS::WorldLifetime();
    CHECK(roles.Begin(65536, demand));
    roles.Idle(65535, 100);
    CHECK(roles.Next(65535) == 65536);
    roles.Wake(100, 65536, [](int i) { return i == 65535; });
    CHECK(roles.Next(65535) == 65535);
    roles.Append(65536);
    CHECK(!roles.Active());

    // Compare sparse visits with native order through a mixed stream of
    // admissions, withdrawals, births, shifted hints and roster changes.
    std::vector<unsigned> ids(n);
    std::vector<bool> needed(n);
    unsigned id = 0, state = 304793;
    for (auto& value : ids) value = ++id;
    const auto roll = [&] { state = state * 1664525u + 1013904223u; return state >> 8; };
    for (unsigned step = 0; step < 8192; ++step) {
        const int count = int(ids.size());
        const int slot = int(roll() % count);
        if (!(step % 5) && count > 192) {
            ids.erase(ids.begin() + slot);
            needed.erase(needed.begin() + slot);
            roles.Erase(slot, count);
        } else if (!(step % 3) && count < 320) {
            ids.push_back(++id);
            needed.push_back(false);
            roles.Append(count);
        } else {
            needed[slot] = !needed[slot];
            if (needed[slot]) roles.Wake(int(ids[slot]), count, [&](int i) { return ids[i] == ids[slot]; });
        }
        CHECK(roles.Begin(int(ids.size()), demand));
        int next = roles.Next(0);
        for (int i = 0; i < int(ids.size()); ++i) {
            if (needed[i]) CHECK(next == i);
            if (next != i) continue;
            if (!needed[i]) roles.Idle(i, int(ids[i]));
            next = roles.Next(i + 1);
        }
        CHECK(next == int(ids.size()));
    }
    std::puts("PASS tactical marker order, 8192 roster edits, wake collisions, policy, viewer, world and capacity.");
    return 0;
}

static int CheckGroundReentry()
{
    struct Area { int X, Y, Width, Height; };
    GroundView view;
    constexpr int count = 257;
    int reads{}, matches{};
    const auto outside = [&](int i, int& x, int& y, int& id) {
        ++reads;
        x = y = 9000;
        id = i + 1;
        return true;
    };
    const auto prepare = [&] {
        return view.Prepare(count, ObjectCamera{0, 0, 128, 72}, [] { return Area{0, 0, 128, 72}; },
            [] { return true; }, outside);
    };
    const auto verify = [&](int slot, int size) { ++matches; return slot == 64 && size == count; };
    CHECK(prepare() && reads == count && view.Next(0) == count);
    view.Move(9000, 9000, 128, 71, 65, verify);
    CHECK(!matches && view.Next(0) == count && !view.Contains(128, 71));
    view.Move(128, 71, 127, 71, 65, verify);
    CHECK(matches == 1 && view.Next(0) == 64 && view.Next(65) == count);
    CHECK(!prepare() && reads == count);
    view.Move(127, 71, 9000, 9000, 65, verify);
    view.Exclude(64, 65);
    view.Move(9000, 9000, 0, 0, 65, verify);
    CHECK(matches == 2 && view.Next(0) == 64 && view.Next(65) == count);

    // Same count, but the earlier hint now belongs to a different object.
    view.Reset();
    CHECK(prepare());
    view.SwapAdjacent(63);
    view.Move(9000, 9000, 0, 0, 65, [&](int i, int n) {
        ++matches;
        return i == 63 && n == count;
    });
    CHECK(matches == 3 && !view.Active());
    CHECK(prepare());
    view.Insert(3, count);
    view.Move(9000, 9000, 0, 0, 65, verify);
    CHECK(matches == 4 && !view.Active());
    CHECK(prepare());
    view.Erase(64, count);
    view.Insert(64, count - 1);
    view.Move(9000, 9000, 0, 0, 65, verify);
    CHECK(matches == 4 && !view.Active()); // a fresh unclassified slot

    // A duplicate occurrence, a bucket collision, unknown keys and an old
    // map must all fail closed before even asking the owner for a slot.
    for (int other : {65, 65 + 2048}) {
        CHECK(view.Begin(count, 0, 0, 128, 72));
        view.Exclude(64, 65);
        view.Exclude(65, other);
        view.Move(9000, 9000, 0, 0, 65, verify);
        CHECK(matches == 4 && !view.Active());
    }
    CHECK(prepare());
    view.Move(9000, 9000, 0, 0, 0, verify);
    CHECK(matches == 4 && !view.Active());
    CHECK(prepare());
    YR::ECS::RetireWorldViews();
    view.Move(9000, 9000, 0, 0, 65, verify);
    CHECK(matches == 4 && !view.Active());
    CHECK(prepare());
    view.Move(9000, 9000, 0, 0, 65, verify);
    CHECK(matches == 5 && view.Next(0) == 64 && view.Next(65) == count);
    std::puts("PASS keyed ground reentry, unchanged neighbors, slot drift, duplicates, collisions and retirement.");
    return 0;
}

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
    CHECK(view.Active() && !view.Contains(400, 200) && view.Next(0) == 1);
    view.Move(400, 200, 2048, -2048);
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

static int CheckForegroundHandoff()
{
    // Keep both complete earlier layers and a partially filled final layer.
    ForegroundSlots<3, 4> slots;
    CHECK(slots.Add(1) == 0 && slots.Add(7) == 1);
    slots.Finish(0, 8);
    slots.Finish(1, 3);
    CHECK(slots.Add(0) == 2 && slots.Add(2) == 3 && slots.Add(3) == -1);
    slots.Finish(2, 6);
    int count = 8, cursor = 0;
    CHECK(!slots.Get(0, count) && count == 8);
    CHECK(slots.Recover(0, 0, 8, cursor) == -1 && !cursor);
    CHECK(slots.Recover(0, 1, 8, cursor) == 0 && slots.Recover(0, 7, 8, cursor) == 1);
    cursor = 0;
    CHECK(slots.Recover(1, 0, 3, cursor) == -1 && !cursor);
    CHECK(slots.Recover(2, 0, 5, cursor) == -1 && !cursor);
    CHECK(slots.Recover(2, 0, 6, cursor) == 2 && slots.Recover(2, 1, 6, cursor) == -1);
    CHECK(slots.Recover(2, 2, 6, cursor) == 3 && slots.Recover(2, 3, 6, cursor) == -1);
    ++displayLayerRevision;
    cursor = 0;
    CHECK(slots.Recover(0, 1, 8, cursor) == -1 && !cursor);

    YR::ECS::UnprojectedMarkers markers;
    markers.Remember(0, 1, 0, 5);
    CHECK(!markers.Take(0, 1));
    for (int i = 0; i < 25; ++i) markers.Remember(i / 9, i % 9, 41 + i, i % 4);
    for (int i = 0; i < 25; ++i) {
        CHECK(!markers.Take(i / 9 + 1, i % 9));
        const auto* marker = markers.Take(i / 9, i % 9);
        CHECK(marker && marker->registration == 41u + i && marker->owner == i % 4);
        CHECK(!markers.Take(i / 9, i % 9));
    }
    CHECK(!markers.Missing());
    CHECK(slots.StoredBefore(0) == 0 && slots.StoredBefore(1) == 2 &&
        slots.StoredBefore(2) == 2 && slots.StoredBefore(3) == 4);
    YR::ECS::VisibleDrawRecord records[4]{};
    records[0].actor = {1, 87, 1, 10};
    records[2].actor = {1, 93, 1, 2};
    YR::ECS::ReorderedMarkers retired;
    int fetched = 0;
    CHECK(retired.Prepare(2, slots.StoredBefore(2), slots.StoredBefore(3), markers, [&](int i) {
        ++fetched;
        return records + i;
    }));
    CHECK(fetched == 2 && retired.Contains(93, 2) && !retired.Contains(93, 4));
    CHECK(!retired.Contains(87, 10) && !retired.Contains(0, -1) && !retired.Contains(7, 2));
    CHECK(!retired.Contains(41, 0) && !retired.Contains(58, 1) && retired.Contains(59, 2));
    std::puts("PASS overflow prefix, reordered owners, empty layers, ordered local and extended marker identities.");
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

static int CheckVehicleFrame()
{
    using Frame = YR::ECS::VehicleShapeFrame;
    struct Art {
        int StartStandFrame = 53, StartWalkFrame = 6, StartFiringFrame = 85, StartDeathFrame = 130;
        int StandingFrames = 2, DeathFrameRate = 3, DeathFrames = 4;
        char FiringFrames = 5, WalkFrames = 4;
    } art;
    int count = 0;
    // Exercise the original x64 draw branches without a live locomotor.
    for (const int walk : {-1, 0, 1, 5})
    for (const int stand : {0, 3})
    for (int row = 0; row < 8; ++row)
    for (const int delay : {-1, 0, 1, 6, 21})
    for (const bool cycle : {false, true})
    for (const int firing : {0, 1, 5})
    for (const int death : {-1, 0, 2, 5, 9, 25})
    for (const int walked : {0, 1, 7, 31}) {
        art.WalkFrames = char(walk);
        art.StandingFrames = stand;
        art.FiringFrames = char(firing);
        const auto frame = Frame::Read(art, row, delay, cycle, death, walked);
        int expected = row;
        if (delay >= 0 && firing > 0) expected = 85 + firing * row + std::min(delay / 2, firing - 1);
        else if (!cycle) {
            if (death >= 0) expected = 130 + std::min(death / 3, 3);
            else expected = stand ? 53 + row * stand : 6 + row * int(art.WalkFrames);
        } else if (art.WalkFrames <= 0) expected = 53 + row * stand;
        else expected = 6 + row * int(art.WalkFrames) + walked % art.WalkFrames;
        CHECK(frame.Number() == expected);
        CHECK(frame.ForReplacement(8) == (unsigned(expected) < 8u ? expected : 0));
        CHECK(frame.ForReplacement(expected) == 0);
        CHECK(frame.ForReplacement(expected + 1) == (expected < 0 ? 0 : expected));
        ++count;
    }
    art = Art{};
    const auto detached = Frame::Read(art, 3, -1, true, -1, 7);
    art.StartWalkFrame = 1;
    art.WalkFrames = 0;
    CHECK(detached.Number() == 21 && detached.ForReplacement(21) == 0);
    art.DeathFrameRate = 0;
    CHECK(Frame::Read(art, 0, -1, false, 2, 0).Number() == 132);
    std::printf("PASS %d SHP vehicle poses, borrowed art bounds and detached sequence values.\n", count);
    return 0;
}

static int CheckMobileProjection()
{
    using namespace YR::ECS;
    using Plan = MobileProjection;
    struct Coord { int X, Y, Z; };
    struct Pixel { int X, Y; } pixel{};
    Plan plan;
    Plan::Key key{{WorldLifetime(), 1}, 4, 6, 7, 1, 0, 0, 640, 480};
    const auto slot = [](int n) { return Plan::Slot{2, n, n + 1, 3}; };
    int reads{}, projects{}, live{}, z{}, budget = 1;
    const auto read = [&](Plan::Slot s, Plan::Origin& p) {
        ++reads;
        p = {s.index, 0, z};
        return s.index != 3; // removed from the layer
    };
    const auto project = [&](Plan::Origin p) {
        ++projects;
        return Plan::Point{p.x - key.x, -p.z, p.z < 100};
    };
    const auto more = [&] { return budget-- > 0; };
    const auto fallback = [&] { ++live; pixel = {0, 0}; return true; };
    plan.Prepare(key, more, read, project);
    {
        Plan::Draw first(&plan, key);
        CHECK(first.Active() && !plan.Prepared());
        for (int i = 0; i < int(Plan::Limit) + 5; ++i) {
            const auto native = [&]() { pixel = {i, 0}; return true; };
            CHECK(plan.Center(key, slot(i), Coord{i, 0, 0}, Coord{i, 0, 0}, pixel, native));
        }
        CHECK(plan.Candidates() == Plan::Limit);
        Plan::Draw nested(&plan, key);
        CHECK(!nested.Active());
        plan.Prepare(key, more, read, project);
        CHECK(plan.Candidates() == Plan::Limit && !reads);
    }
    ++key.tick;
    budget = 1;
    plan.Prepare(key, more, read, project);
    CHECK(reads == Plan::Batch && !projects && plan.Prepared() == Plan::Batch - 1);
    {
        Plan::Draw second(&plan, key);
        CHECK(second.Active());
        CHECK(plan.Center(key, slot(4), Coord{4, 0, 0}, Coord{4, 0, 0}, pixel, fallback) && !live && pixel.X == 4);
        CHECK(plan.Center(key, slot(3), Coord{3, 0, 0}, Coord{3, 0, 0}, pixel, fallback) && live == 1);
        CHECK(plan.Center(key, slot(20), Coord{20, 0, 0}, Coord{20, 0, 0}, pixel, fallback) && live == 2);
        auto collision = slot(4);
        collision.id += Plan::Limit;
        CHECK(plan.Center(key, collision, Coord{4, 0, 0}, Coord{4, 0, 0}, pixel, fallback) && live == 3);
        CHECK(plan.Reused() == 1);
    }
    CHECK(mobileProjectionTotals.reusedCached == 1);
    ++key.tick;
    z = 128;
    budget = 1;
    plan.Prepare(key, more, read, project);
    CHECK(projects == 3 && plan.Prepared() == 3);
    {
        Plan::Draw third(&plan, key);
        CHECK(third.Active());
        // The later collision displaced the first slot. A rejected center
        // still writes its native coordinates and is not a visible hint.
        CHECK(plan.Center(key, slot(4), Coord{4, 0, z}, Coord{4, 0, z}, pixel, fallback) && live == 4);
        CHECK(!plan.Center(key, slot(20), Coord{20, 0, z}, Coord{20, 0, z}, pixel, fallback) && live == 4);
        CHECK(pixel.X == 20 && pixel.Y == -128 && plan.Candidates() == 1);
        auto different = key;
        ++different.order;
        CHECK(plan.Center(different, slot(20), Coord{20, 0, z}, Coord{20, 0, z}, pixel, fallback) && live == 5);
    }
    CHECK(mobileProjectionTotals.reused == 2 && mobileProjectionTotals.reusedCached == 1);
    const auto before = reads;
    ++key.viewport;
    budget = 1;
    plan.Prepare(key, more, read, project);
    CHECK(reads == before && !plan.Prepared());
    {
        Plan::Draw owner(&plan, key);
        CHECK(owner.Active() && plan.Center(key, slot(1), Coord{1, 0, z}, Coord{1, 0, z}, pixel, fallback));
    }
    plan.Prepare(key, more, read, project); // no budget
    Plan::Draw expired(&plan, key);
    CHECK(!expired.Active() && !plan.Prepared() && reads == before);
    budget = 1;
    plan.Prepare(key, more, read, project);
    RetireWorldViews();
    Plan::Draw retired(&plan, key);
    CHECK(!retired.Active());
    {
        // A displaced virtual center and its native position have distinct
        // lifetimes. Reuse pixels only when the current virtual center agrees.
        Plan offset;
        auto k = key;
        k.viewer.world = WorldLifetime();
        int projected = 0, fallbackCalls = 0;
        Coord anchor{4, 0, 0}, center{20, 0, 0};
        const auto ready = [] { return true; };
        const auto sample = [&](Plan::Slot, Plan::Origin& p) {
            p = {anchor.X, anchor.Y, anchor.Z};
            return true;
        };
        const auto preparePoint = [&](Plan::Origin p) {
            ++projected;
            return Plan::Point{p.x - k.x, -p.z, true};
        };
        const auto drawPoint = [&] {
            ++fallbackCalls;
            pixel = {center.X - k.x, -center.Z};
            return true;
        };
        offset.Prepare(k, ready, sample, preparePoint);
        {
            Plan::Draw draw(&offset, k);
            CHECK(draw.Active() && offset.Center(k, slot(4), anchor, center, pixel, drawPoint));
        }
        ++k.tick;
        offset.Prepare(k, ready, sample, preparePoint);
        {
            Plan::Draw draw(&offset, k);
            CHECK(draw.Active() && offset.Center(k, slot(4), anchor, center, pixel, drawPoint));
            CHECK(offset.Reused() == 1 && projected == 0 && fallbackCalls == 1 && pixel.X == 20);
        }
        ++k.tick;
        offset.Prepare(k, ready, sample, preparePoint);
        center.X = 21; // a callback changes the offset after preparation
        {
            Plan::Draw draw(&offset, k);
            CHECK(offset.Center(k, slot(4), anchor, center, pixel, drawPoint));
            CHECK(!offset.Reused() && projected == 0 && fallbackCalls == 2 && pixel.X == 21);
        }
        ++k.tick;
        ++anchor.Z; // same X/Y, but the raw position's altitude changed
        center.Z = anchor.Z;
        offset.Prepare(k, ready, sample, preparePoint);
        {
            Plan::Draw draw(&offset, k);
            CHECK(offset.Center(k, slot(4), anchor, center, pixel, drawPoint));
            CHECK(!offset.Reused() && projected == 1 && fallbackCalls == 3 && pixel.Y == -1);
        }
        ++k.tick;
        ++k.x;
        offset.Prepare(k, ready, sample, preparePoint);
        {
            Plan::Draw draw(&offset, k);
            CHECK(offset.Center(k, slot(4), anchor, center, pixel, drawPoint));
            CHECK(offset.Reused() == 1 && projected == 2 && fallbackCalls == 3 && pixel.X == 20);
        }
    }
    {
        Plan effects;
        auto k=key;
        k.viewer.world=WorldLifetime();
        int unitReads{}, effectReads{}, fallbackCalls{}, projections{};
        const auto ready=[] { return true; };
        const auto unitSlot=[](int i) { return Plan::Slot{2,i,i+1,3}; };
        // Deliberately alias unit IDs: effect points must not evict units.
        const auto effectSlot=[](int i) { return Plan::Slot{3,i,i+1,70+i%3}; };
        const auto sample=[&](Plan::Slot s,Plan::Origin& p) {
            (s.layer==2 ? unitReads : effectReads)++;
            p={s.index,0,0};
            return true;
        };
        const auto preparePoint=[&](Plan::Origin p) {
            ++projections;
            return Plan::Point{p.x-k.x,-p.z,p.z<100};
        };
        const auto fill=[&](bool effect,int i) {
            const auto native=[&] { ++fallbackCalls; pixel={i-k.x,0}; return true; };
            return effects.Center(k,effect ? effectSlot(i) : unitSlot(i),Coord{i,0,0},Coord{i,0,0},pixel,native,effect);
        };
        effects.Prepare(k,ready,sample,preparePoint);
        {
            Plan::Draw draw(&effects,k);
            // Effects arrive first in native order but retain a separate cap.
            for (unsigned i=0;i<Plan::EffectLimit+3;++i) CHECK(fill(true,int(i)));
            for (unsigned i=0;i<Plan::Limit;++i) CHECK(fill(false,int(i)));
            CHECK(effects.Candidates()==Plan::Limit && effects.EffectCandidates()==Plan::EffectLimit);
        }
        ++k.tick;
        int budget=1;
        effects.Prepare(k,[&] { return budget-->0; },sample,preparePoint);
        CHECK(unitReads==Plan::Batch && !effectReads && effects.Prepared()==Plan::Batch);
        {
            Plan::Draw draw(&effects,k);
            const int before=fallbackCalls;
            CHECK(fill(false,0) && fallbackCalls==before);
            CHECK(fill(true,0) && fallbackCalls==before+1);
            for (int i=1;i<3;++i) CHECK(fill(true,i));
        }
        ++k.tick;
        unitReads=effectReads=0;
        const auto unitBefore=mobileProjectionTotals;
        const auto effectBefore=effectProjectionTotals;
        effects.Prepare(k,ready,sample,preparePoint);
        CHECK(unitReads==1 && effectReads==3 && effects.Prepared()==4 && !projections);
        {
            Plan::Draw draw(&effects,k);
            const int before=fallbackCalls;
            CHECK(fill(false,0) && fallbackCalls==before);
            for (int i=0;i<3;++i) CHECK(fill(true,i));
            CHECK(fallbackCalls==before && effects.Reused()==4);
            auto replaced=effectSlot(0);
            replaced.id+=Plan::EffectLimit;
            CHECK(effects.Center(k,replaced,Coord{},Coord{},pixel,[&] { ++fallbackCalls; return true; },true));
            CHECK(fallbackCalls==before+1); // same native ordinal, new identity
            CHECK(effects.Center(k,effectSlot(1),Coord{1,0,1},Coord{1,0,1},pixel,
                [&] { ++fallbackCalls; pixel={1,-1}; return true; },true));
            CHECK(fallbackCalls==before+2 && pixel.Y==-1); // moved after preparation
        }
        CHECK(mobileProjectionTotals.sampled==unitBefore.sampled+1 &&
            mobileProjectionTotals.prepared==unitBefore.prepared+1 &&
            mobileProjectionTotals.cached==unitBefore.cached+1 &&
            mobileProjectionTotals.reused==unitBefore.reused+1 &&
            mobileProjectionTotals.reusedCached==unitBefore.reusedCached+1);
        CHECK(effectProjectionTotals.sampled==effectBefore.sampled+3 &&
            effectProjectionTotals.prepared==effectBefore.prepared+3 &&
            effectProjectionTotals.cached==effectBefore.cached+3 &&
            effectProjectionTotals.reused==effectBefore.reused+3 &&
            effectProjectionTotals.reusedCached==effectBefore.reusedCached+3);
        ++k.tick;
        ++k.x;
        effects.Prepare(k,ready,sample,preparePoint);
        CHECK(projections>0);
        {
            Plan::Draw draw(&effects,k);
            const int before=fallbackCalls;
            CHECK(fill(true,2) && fallbackCalls==before && pixel.X==2-k.x);
            auto changed=k;
            ++changed.order;
            CHECK(effects.Center(changed,effectSlot(2),Coord{2,0,0},Coord{2,0,0},pixel,
                [&] { ++fallbackCalls; return true; },true) && fallbackCalls==before+1);
        }
        effects.Retire();
        CHECK(!effects.Candidates() && !effects.EffectCandidates());
        effects.Prepare(k,ready,sample,preparePoint);
        {
            Plan::Draw draw(&effects,k);
            CHECK(fill(true,0));
        }
        ++k.tick;
        effects.Prepare(k,ready,[](Plan::Slot,Plan::Origin& p) { p={0,0,128}; return true; },preparePoint);
        {
            Plan::Draw draw(&effects,k);
            const auto before=fallbackCalls;
            CHECK(!effects.Center(k,effectSlot(0),Coord{0,0,128},Coord{0,0,128},pixel,
                [&] { ++fallbackCalls; return true; },true));
            CHECK(fallbackCalls==before && pixel.Y==-128 && !effects.EffectCandidates());
        }
    }
    std::puts("PASS unit-first preparation, separate effect capacity/hash, three kinds, budget, motion, camera, replacement and retirement.");
    std::puts("PASS mobile slots, caps, budget, stationary hits, altitude, collisions, rejection, nesting and retirement.");
    std::puts("PASS displaced center reuse, changed offset, altitude and camera reprojection.");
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
        auto outside = input;
        outside.pixelX = -421;
        outside.centerRejected = true;
        auto* rejected = frame.Publish(1, outside, empty, viewer);
        CHECK(rejected && !rejected->ProjectAnchor(center, pixel, project));
        CHECK(!calls && pixel.X == -421 && pixel.Y == 9);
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
    auto prefix = [&](Art art, int frame, int x, int y, MarkerRun run) {
        if (art == Art::Clock || run.empty != (art == Art::Empty)) return -1;
        const int n = run.count - 1;
        for (int i = 0; i < n; ++i) paint(art, frame, x + run.X(i), y + run.Y(i));
        return n;
    };
    ProgressView lanes(viewer);
    lanes.Bar(Art::Extra0, false, 50, 60, 0, 0, 0, 11, 5, 0);
    lanes.Bar(Art::Extra1, true, 50, 60, 0, 0, 0, 7, 2, 5);
    lanes.Clock(32, 64, 42);
    lanes.Bar(Art::Factory, true, 30, 60, 0, 0, 0, 10, 5, 2);
    lanes.Bar(Art::Factory, true, 30, 60, 0, 0, 0, 10, 3, -1, 1);
    for (bool background : {false, true}) {
        actual.clear();
        CHECK(lanes.Draw(viewer, background, paint));
        const auto full = actual;
        actual.clear();
        CHECK(lanes.Draw(viewer, background, paint, prefix) && actual == full);
    }
    actual.clear();
    CHECK(!lanes.Draw(other, true, paint, prefix) && actual.empty());
    std::puts("PASS progress strips preserve partial fills, both production lanes, missing art, clock and visibility.");
    RetireWorldViews();
    other = viewer;
    other.world = WorldLifetime();
    CHECK(!sealed.Draw(other, true, paint, prefix) && actual.empty());
    return 0;
}

static int CheckRenderWalk()
{
    using Walk = RenderWalk<4>;
    // Stable token addresses stand in for objects; no game headers or
    // dereference of a retired object is needed by the walk.
    struct Layers {
        std::array<int, 160> tokens{};
        std::array<std::vector<const void*>, 4> rows;
        const void* Object(int id) const { return &tokens[id]; }
        void Insert(int layer, int slot, int id)
        {
            auto& row = rows[layer];
            const int before = int(row.size());
            row.insert(row.begin() + slot, Object(id));
            Walk::Insert(layer, slot, before, Object(id));
        }
        void Erase(int layer, int slot)
        {
            auto& row = rows[layer];
            const int before = int(row.size());
            const auto* object = row[slot];
            row.erase(row.begin() + slot);
            Walk::Erase(layer, slot, before, object);
        }
        void Swap(int layer, int slot)
        {
            auto& row = rows[layer];
            std::swap(row[slot], row[slot + 1]);
            Walk::SwapAdjacent(layer, slot, int(row.size()));
        }
        int Take(Walk& walk, int layer) const
        {
            const int slot = walk.Take(int(rows[layer].size()));
            return slot < 0 ? -1 : int(static_cast<const int*>(rows[layer][slot]) - tokens.data());
        }
    };
    {
        Layers list;
        list.rows[0] = {list.Object(0), list.Object(1), list.Object(2)};
        Walk walk;
        walk.Begin(0);
        CHECK(list.Take(walk, 0) == 0 && walk.Live());
        list.Erase(0, 0);
        CHECK(!walk.Live() && walk.Valid());
        CHECK(list.Take(walk, 0) == 1 && walk.Live());
        list.Insert(0, 0, 3);
        list.Insert(0, int(list.rows[0].size()), 4);
        CHECK(walk.Live() && list.Take(walk, 0) == 2);
        CHECK(list.Take(walk, 0) == -1 && walk.Valid());
    }
    {
        Layers list;
        list.rows[0] = {list.Object(0), list.Object(1), list.Object(2), list.Object(3)};
        Walk walk;
        walk.Begin(0);
        CHECK(list.Take(walk, 0) == 0 && list.Take(walk, 0) == 1);
        list.Erase(0, 0); // Deleting an earlier slot must not retire current 1.
        CHECK(walk.Live() && list.Take(walk, 0) == 2);
        list.Swap(0, 1); // Unvisited 3 crosses current 2 towards the prefix.
        CHECK(walk.Live() && list.Take(walk, 0) == 3);
        list.Swap(0, 0); // Reorder only visited entries; neither is replayed.
        CHECK(list.Take(walk, 0) == -1);
    }
    {
        Layers list;
        for (int i = 0; i < 130; ++i) list.rows[0].push_back(list.Object(i));
        Walk walk;
        walk.Begin(0);
        for (int i = 0; i < 64; ++i) CHECK(list.Take(walk, 0) == i);
        list.Erase(0, 63);
        CHECK(!walk.Live());
        list.Insert(0, 63, 150);
        list.Swap(0, 63); // Old 64 moves across the 63/64 word boundary.
        for (int i = 64; i < 130; ++i) CHECK(list.Take(walk, 0) == i);
        CHECK(list.Take(walk, 0) == -1 && walk.Valid());
    }
    {
        Layers list;
        list.rows[0] = {list.Object(0), list.Object(1), list.Object(2)};
        list.rows[1] = {list.Object(3)};
        Walk walk;
        walk.Begin(0);
        CHECK(list.Take(walk, 0) == 0);
        { Walk::Move move(list.Object(1)); list.Erase(0, 1); list.Insert(1, 1, 1); }
        { Walk::Move move(list.Object(0)); list.Erase(0, 0); list.Insert(1, 2, 0); }
        CHECK(!walk.Live() && list.Take(walk, 0) == 2 && list.Take(walk, 0) == -1);
        list.Insert(1, 0, 4); // A real birth in a future layer is deferred too.
        walk.Begin(1);
        CHECK(list.Take(walk, 1) == 3 && list.Take(walk, 1) == 1);
        CHECK(list.Take(walk, 1) == -1 && walk.Valid());
    }
    {
        Layers list;
        list.rows[0] = {list.Object(0), list.Object(2)};
        list.rows[1] = {list.Object(1), list.Object(3)};
        Walk walk;
        walk.Begin(0);
        CHECK(list.Take(walk, 0) == 0);
        { Walk::Move move(list.Object(1)); list.Erase(1, 0); list.Insert(0, 1, 1); }
        CHECK(list.Take(walk, 0) == 1 && list.Take(walk, 0) == 2);
        CHECK(list.Take(walk, 0) == -1);
        walk.Begin(1);
        { Walk::Move move(list.Object(3)); list.Erase(1, 0); list.Insert(0, 0, 3); }
        CHECK(list.Take(walk, 1) == -1 && walk.Valid()); // Past layer waits.
    }
    {
        Layers list;
        list.rows[0] = {list.Object(0), list.Object(1), list.Object(2)};
        Walk outer;
        outer.Begin(0);
        CHECK(list.Take(outer, 0) == 0);
        {
            Walk inner;
            inner.Begin(0);
            CHECK(list.Take(inner, 0) == 0);
            list.Erase(0, 0);
            list.Insert(0, 0, 3);
            CHECK(!inner.Live() && !outer.Live());
            CHECK(list.Take(inner, 0) == 1 && list.Take(inner, 0) == 2);
            CHECK(list.Take(inner, 0) == -1);
        }
        CHECK(list.Take(outer, 0) == 1 && list.Take(outer, 0) == 2);
        CHECK(list.Take(outer, 0) == -1 && outer.Valid());
        {
            Walk inner;
            inner.Begin(0);
            CHECK(list.Take(inner, 0) == 3);
            Walk::Invalidate();
            CHECK(!inner.Valid() && !outer.Valid() && !inner.Live() && !outer.Live());
            CHECK(list.Take(inner, 0) == -1);
        }
        CHECK(list.Take(outer, 0) == -1);
    }
    // Invalidating a nested chain must not poison the next independent pass.
    {
        Walk walk;
        walk.Begin(0);
        CHECK(walk.Valid() && walk.Take(1) == 0 && walk.Live() && walk.Take(1) == -1);
    }
    {
        // An inner camera retires the world while outer rows still exist.
        Walk outer;
        outer.Begin(0);
        CHECK(outer.Take(2) == 0);
        {
            Walk inner;
            inner.Begin(1);
            CHECK(inner.Take(3) == 0);
            YR::ECS::RetireWorldViews();
            CHECK(!inner.Valid() && !outer.Valid() && !outer.Live() && !inner.Live());
        }
        CHECK(outer.Take(2) == -1);
    }
    {
        // Neither the ordinary pass nor a birth before the cursor
        // needs a mask, even beyond the ground cache's address range.
        Walk walk;
        constexpr int large = YR::ECS::LayerMask::Capacity + 1;
        int object{};
        walk.Begin(0);
        CHECK(walk.Take(large) == 0);
        Walk::Insert(0, 0, large, &object);
        CHECK(walk.Take(large + 1) == 2 && walk.Valid());
        Walk::Insert(0, 15, large + 1, &object);
        CHECK(!walk.Valid() && !walk.Live() && walk.Take(large + 2) == -1);
    }
    {
        // A padded-camera skip may land on a deferred birth, followed
        // by another excluded span. Only the first original live row wins.
        Walk walk;
        int object{};
        walk.Begin(0);
        CHECK(walk.Take(129) == 0);
        Walk::Insert(0, 64, 129, &object);
        const auto cull = [](int i) { return i < 64 ? 64 : (i == 65 ? 128 : i); };
        CHECK(walk.Take(130, cull) == 128 && walk.Take(130, cull) == 129);
        CHECK(walk.Take(130) == -1 && walk.Valid());
    }
    {
        Layers list;
        list.rows[0] = {list.Object(0), list.Object(1), list.Object(2)};
        list.rows[1] = {list.Object(3)};
        Walk native(true);
        native.Begin(0);
        CHECK(list.Take(native, 0) == 0);
        list.Insert(0, 0, 4);
        CHECK(native.Deferred(0, 0) && !native.Deferred(0, 1));
        list.Swap(0, 0);
        CHECK(!native.Deferred(0, 0) && native.Deferred(0, 1));
        CHECK(list.Take(native, 0) == 1);
        { Walk::Move move(list.Object(0)); list.Erase(0, 0); list.Insert(1, 0, 0); }
        CHECK(native.Live() && !native.Deferred(1, 0) && native.Deferred(0, 0));
        { Walk::Move move(list.Object(1)); list.Erase(0, 1); list.Insert(1, 1, 1); }
        CHECK(!native.Live() && native.Deferred(1, 1));
        CHECK(list.Take(native, 0) == 2 && list.Take(native, 0) == -1);
        native.Begin(1);
        { Walk::Move move(list.Object(3)); list.Erase(1, 2); list.Insert(0, 1, 3); }
        CHECK(native.Deferred(0, 1) && list.Take(native, 1) == -1 && native.Valid());
        native.Foreground();
        native.Begin(0);
        CHECK(list.Take(native, 0) == 2 && list.Take(native, 0) == -1);
        native.Begin(1);
        CHECK(list.Take(native, 1) == 0 && list.Take(native, 1) == -1);
    }
    {
        // Two invisible slots precede the first compact marker. An edit
        // moves a pending marker in front of that prefix, then deletes an
        // earlier slot. Only the two remaining original markers may run.
        Layers list;
        list.rows[0] = {list.Object(0), list.Object(1), list.Object(2), list.Object(3), list.Object(4)};
        Walk walk;
        walk.Foreground();
        walk.Begin(0);
        walk.Visit(2);
        { Walk::Move move(list.Object(4)); list.Erase(0, 4); list.Insert(0, 0, 4); }
        list.Erase(0, 1);
        CHECK(walk.Live() && list.Take(walk, 0) == 4);
        list.Insert(0, 1, 5);
        CHECK(list.Take(walk, 0) == 3 && list.Take(walk, 0) == -1);
    }
    // Independent oracle: scan only these test tokens for the first
    // unconsumed member. Exercise multiple edits between consecutive draws.
    unsigned seed = 41;
    auto pick = [&](int limit) { seed = 1664525u * seed + 1013904223u; return int((seed >> 5) % limit); };
    for (int trial = 0; trial < 128; ++trial) {
        Layers list;
        std::array<bool, 160> pending{};
        int birth = 130;
        for (int i = 0; i < birth; ++i) {
            list.rows[i < 110 ? 0 : 1].push_back(list.Object(i));
            pending[i] = true;
        }
        Walk walk((trial & 1) != 0);
        for (int layer = 0; layer != 2; ++layer) {
            walk.Begin(layer);
            const auto& row = list.rows[layer];
            auto id = [&](const void* token) { return int(static_cast<const int*>(token) - list.tokens.data()); };
            for (int step = 0;; ++step) {
                CHECK(step <= 130);
                const auto first = std::find_if(row.begin(), row.end(), [&](auto* ptr) { return pending[id(ptr)]; });
                const int next = first == row.end() ? -1 : id(*first);
                CHECK(list.Take(walk, layer) == next && walk.Valid());
                if (next < 0) break;
                pending[next] = false;
                for (int edit = 0; edit < 3; ++edit) {
                    const int from = pick(2);
                    const int size = int(list.rows[from].size());
                    if (!size) continue;
                    const int i = pick(size);
                    const auto* token = list.rows[from][i];
                    const int which = id(token);
                    switch (pick(6)) {
                    case 0:
                        if (birth < 160) list.Insert(from, i, birth++);
                        break;
                    case 1:
                        list.Erase(from, i);
                        pending[which] = false;
                        break;
                    case 2: case 3: {
                        Walk::Move move(token);
                        list.Erase(from, i);
                        const int to = pick(2);
                        if (to < layer) pending[which] = false;
                        list.Insert(to, pick(int(list.rows[to].size()) + 1), which);
                        break;
                    }
                    default:
                        if (size > 1) list.Swap(from, i ? i - 1 : 0);
                        break;
                    }
                }
            }
        }
    }
    std::puts("PASS 128 deterministic multi-edit comparisons against original display membership.");
    std::puts("PASS render walk erase, deferred insert, reorder, word boundary, cross-layer move, nesting and invalidation.");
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

int main(int argc, char** argv)
{
    if (argc == 2 && !std::strcmp(argv[1], "--health-view")) return CheckHealthView();
    if (argc == 2 && !std::strcmp(argv[1], "--marker-views")) {
        CHECK(CheckHealthView() == 0);
        return CheckProgressView();
    }
    if (argc == 2 && !std::strcmp(argv[1], "--shape-view")) {
        CHECK(CheckShapeView() == 0);
        std::puts("PASS SHP frame table, replacement, anchoring, scaled clipping and depth plane.");
        return 0;
    }
    if (argc == 2 && !std::strcmp(argv[1], "--vehicle-frame")) return CheckVehicleFrame();
    if (argc == 2 && !std::strcmp(argv[1], "--mobile-view")) return CheckMobileProjection();
    if (argc == 2 && !std::strcmp(argv[1], "--tactical-markers")) return CheckTacticalMarkers();
    if (argc == 2 && !std::strcmp(argv[1], "--foreground")) {
        CHECK(CheckRenderWalk() == 0);
        CHECK(CheckForeground() == 0);
        CHECK(CheckActorCapture() == 0);
        CHECK(CheckVisibleDraw() == 0);
        return CheckForegroundHandoff();
    }
    if (argc == 2 && !std::strcmp(argv[1], "--ground-view")) {
        CHECK(CheckGroundView() == 0);
        CHECK(CheckGroundReentry() == 0);
        CHECK(CheckEarlyGroundView() == 0);
        CHECK(CheckObjectCamera() == 0);
        return CheckGroundMargin();
    }
    if (argc != 1) return 2;
    CHECK(CheckVehicleFrame() == 0);
    CHECK(CheckMobileProjection() == 0);
    CHECK(CheckTacticalMarkers() == 0);
    CHECK(CheckRenderWalk() == 0);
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
    CHECK(CheckGroundReentry() == 0);
    CHECK(CheckEarlyGroundView() == 0);
    CHECK(CheckObjectCamera() == 0);
    CHECK(CheckGroundMargin() == 0);
    CHECK(CheckForegroundHandoff() == 0);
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
