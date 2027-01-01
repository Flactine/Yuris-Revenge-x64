// SPDX-License-Identifier: GPL-3.0-or-later
void Check_Pointer_Bounds(Scene& scene, HouseClass& owner, UnitTypeClass& type, TechnoClass& unit)
{
    using Bands = YR::ECS::PointerBands;
    using Mask = Bands::Mask;
    static_assert(Mask::Range(0,0) == 0 && Mask::Range(0,1984) == 0x7fffffffu);
    static_assert(Mask::Range(63,2047) == 0xffffffffu && Mask::Range(0,2048) == 0xffffffffu);
    static_assert(Mask::Range(2047,2) == 0x80000001u && Mask::Range(unsigned(-2),4) == 0x80000001u);
    YR::Display::PointerHitList<int> capped(nullptr);
    int cap = INT_MAX;
    Require(!capped.Add(cap,nullptr,{}) && cap == INT_MAX && capped.full, "saturated table cannot publish a prefix");
    capped.Reset(0);
    Require(!capped.full, "a new frame may recover from a saturated table");
    RunningScope running;
    PlanGrid map(scene.tactical);
    auto& camera = scene.tactical;
    struct Restore {
        Tactical& camera;
        Rect area = TacticalRect, dimensions = TacticalDimensions;
        Point2D start = camera.RubberBandStart, end = camera.RubberBandEnd;
        HouseClass* player = PlayerPtr;
        bool fog = bool(Scen->Special.IsFogOfWar), voice = bool(AllowVoice);
        ~Restore() {
            camera.SelectableCount = 0;
            camera.RubberBandStart = start; camera.RubberBandEnd = end;
            TacticalRect = area; TacticalDimensions = dimensions;
            PlayerPtr = player; Scen->Special.IsFogOfWar = fog; AllowVoice = voice;
        }
    } restore{camera};
    Require(TacticalMap == &camera, "bounds fixture owns the primary camera");
    TacticalRect = TacticalDimensions = Rect(7, 11, 4300, 4300);
    PlayerPtr = &owner;
    Scen->Special.IsFogOfWar = false;
    struct Probe final : WalkUnit {
        ~Probe() override { Class = nullptr; House = nullptr; }
    } a, b, padding;
    for (auto* actor : {&a, &b, &padding}) {
        actor->Class = &type; actor->House = &owner;
        actor->IsActive = actor->IsDown = actor->IsOwnedByPlayer = true;
        actor->IsInLimbo = false; actor->Cloak = UNCLOAKED;
        actor->PositionCoord = unit.PositionCoord;
    }
    const Point2D at(96, 96), distant(350, 350);
    const auto add = [&](ObjectClass* actor, Point2D pixel) {
        Require(camera.Add_To_Selectables(actor, pixel), "bounds fixture publishes a native selectable");
    };
    const auto prefix = [&]() {
        // An empty segment and two cold segments exercise index advancement
        // without borrowing either an object or an extra object collection.
        for (int i = 0; i < 32; ++i) add(nullptr, distant);
        for (int i = 0; i < 64; ++i) add(&padding, distant);
    };
    for (int origin : {-2145, -161, -97, -96, -33, 31, 1951}) {
        camera.TacPixelX = origin; camera.TacPixelY = -origin - 192;
        for (auto offset : {Point2D(14,0), Point2D(-14,0), Point2D(15,0), Point2D(-15,0),
            Point2D(0,19), Point2D(0,-19), Point2D(0,20), Point2D(0,-20),
            Point2D(14,2), Point2D(-14,-2), Point2D(14,3), Point2D(-14,-3)}) {
            camera.SelectableCount = 0;
            prefix();
            add(&a, at + offset);
            const auto before = Read_Pointer_Totals();
            auto* hit = camera.Get_Selectable_Object(at);
            const auto after = Read_Pointer_Totals();
            const unsigned distance = unsigned(offset.X * offset.X + offset.Y * offset.Y / 2);
            Require(hit == (distance < 200 ? &a : nullptr),
                "signed absolute bands preserve the native truncated ellipse and strict 200 boundary");
            Require(YR::ECS::SimulationConfigured() ? after.skipped > before.skipped : after.skipped == before.skipped,
                "ECS skips cold whole segments while the native path retains its traversal");
        }
    }
    camera.TacPixelX = camera.TacPixelY = -96;
    camera.SelectableCount = 0;
    prefix();
    add(&a, at + Point2D(14,0));
    for (int i = 0; i < 31; ++i) add(&padding, distant);
    add(&b, at - Point2D(14,0));
    Require(camera.Get_Selectable_Object(at) == &a,
        "equal-distance candidates in different segments retain first-arrival priority");

    // Repeat a few real objects across the native 500-entry boundary. Native
    // callback ordinals, rather than distinct object count, define box order.
    camera.SelectableCount = 0;
    std::vector<ObjectClass*> expected;
    expected.reserve(544);
    for (int i = 0; i < 544; ++i) {
        ObjectClass* actor = i % 3 == 0 ? static_cast<ObjectClass*>(&a) :
            i % 3 == 1 ? static_cast<ObjectClass*>(&b) : static_cast<ObjectClass*>(&padding);
        const bool inside = i % 32 == 31 || i == 500 || i == 543;
        add(actor, inside ? at : distant);
        if (inside) expected.push_back(actor);
    }
    Require(camera.SelectableCount == 544 && camera.Get_Selectable_Object(at) == expected.front(),
        "segments beyond the inline 500 entries remain pickable in native order");
    camera.RubberBandStart = at - Point2D(1,1);
    camera.RubberBandEnd = at + Point2D(1,1);
    Require(camera.Rubber_Band_Contains_Selectable(), "multi-segment rubber band sees an overflow candidate");
    static std::vector<ObjectClass*> visited;
    visited.clear();
    camera.Select_These(Rect(at - Point2D(1,1), 3, 3), [](ObjectClass* object) { visited.push_back(object); });
    Require(visited == expected, "whole-segment filtering preserves every box callback ordinal");
    camera.RubberBandStart = {200,200}; camera.RubberBandEnd = {202,202};
    Require(!camera.Rubber_Band_Contains_Selectable(), "an empty band cannot inherit an occupied segment");
    visited.clear();
    camera.Select_These(Rect(200,200,3,3), [](ObjectClass* object) { visited.push_back(object); });
    Require(visited.empty(), "an empty box produces no callbacks");

    camera.SelectableCount = 0;
    prefix();
    for (int i = 96; i < 512; ++i) add(&padding, distant);
    add(&b, at);
    Require(camera.Get_Selectable_Object(at) == &b, "first object after 512 is a real pointer target");
    camera.Detach(&b, true);
    Require(!camera.Get_Selectable_Object(at), "detached overflow candidate is absent from retained segment bounds");
    camera.RubberBandStart = at - Point2D(1,1); camera.RubberBandEnd = at + Point2D(1,1);
    Require(!camera.Rubber_Band_Contains_Selectable(), "detached overflow target is absent from rubber band");
    camera.SelectableCount = 0;
    // Reuse the first block in a different 64-pixel band and cycle. A stale
    // empty/cold mask from the previous list must not suppress this birth.
    add(&a, at + Point2D(2048,2048));
    Require(camera.Get_Selectable_Object(at + Point2D(2048,2048)) == &a,
        "resetting the count rebuilds a new target across a complete band cycle");
    camera.RubberBandStart = at + Point2D(2047,2047);
    camera.RubberBandEnd = at + Point2D(2049,2049);
    Require(camera.Rubber_Band_Contains_Selectable(), "reset segment participates in the next rubber band");
    visited.clear();
    camera.Select_These(Rect(camera.RubberBandStart,3,3), [](ObjectClass* object) { visited.push_back(object); });
    Require(visited.size() == 1 && visited.front() == &a, "reset segment participates in the next box");
    visited.clear();
    camera.SelectableCount = 0;
    for (int i = 0; i < Bands::limit; ++i) add(&padding, distant);
    add(&a, at);
    Require(camera.Selectable_Count() == Bands::limit + 1 && camera.Get_Selectable_Object(at) == &a,
        "the last unindexed group beyond 8192 entries is fully searchable");
    camera.Select_These(Rect(159,95,2047,3), [](ObjectClass* object) { visited.push_back(object); });
    Require(visited.empty(), "a wide unaligned box still applies exact coordinate tests");
    add(&a,Point2D(2159,96));
    camera.Select_These(Rect(159,95,2047,3), [](ObjectClass* object) { visited.push_back(object); });
    Require(visited.size() == 1 && visited.front() == &a, "a wide unaligned box sees its far edge");
    visited.clear();
    camera.Detach(&a,true);
    Require(!camera.Get_Selectable_Object(at) && !camera.Selectable_Object(Bands::limit + 1),
        "detach invalidates repeated instances in the unindexed tail");
    std::puts("PASS pointer segment bands: signed origins, ellipse edges, ties, empty runs, overflow, stable box order, detach and reset.");
}
