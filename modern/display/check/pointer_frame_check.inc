// SPDX-License-Identifier: GPL-3.0-or-later
void Check_Pointer_Frame(Scene& scene, HouseClass& owner, UnitTypeClass& type, TechnoClass& unit)
{
    RunningScope running;
    PlanGrid grid(scene.tactical);
    auto& camera = scene.tactical;
    struct Probe final : WalkUnit {
        ~Probe() override { Class = nullptr; House = nullptr; }
    } a, b;
    struct Restore {
        Tactical& camera;
        Rect area = TacticalRect, dimensions = TacticalDimensions, local = Map.LocalRect;
        decltype(battleCapture) capture = battleCapture;
        HouseClass* player = PlayerPtr;
        bool fog = bool(Scen->Special.IsFogOfWar), voice = bool(AllowVoice), debug = bool(Debug_Map);
        bool game = GameActive, scenario = ScenarioActive, tactical = TacticalActive;
        Point2D start = camera.RubberBandStart, end = camera.RubberBandEnd;
        ~Restore() {
            // Discard both staging and confirmed loans before restoring a
            // pre-fixture capture. Later checks may publish manual hits.
            camera.Retire_Viewport_Input(true);
            TacticalRect = area; TacticalDimensions = dimensions; Map.LocalRect = local;
            PlayerPtr = player; Scen->Special.IsFogOfWar = fog; AllowVoice = voice; Debug_Map = debug;
            GameActive = game; ScenarioActive = scenario; TacticalActive = tactical;
            camera.RubberBandStart = start; camera.RubberBandEnd = end;
            battleCapture = capture;
        }
    } restore{camera};
    (void)unit;
    Require(TacticalMap == &camera && !Battlefield_Active(), "pointer frame fixture uses the native offscreen view");
    camera.Retire_Viewport_Input(true);
    battleCapture.Reset();
    TacticalRect = TacticalDimensions = Window;
    Map.LocalRect = Rect(0,0,64,64);
    PlayerPtr = &owner; Scen->Special.IsFogOfWar = false; Debug_Map = false;
    GameActive = ScenarioActive = TacticalActive = true;
    for (auto* actor : {&a, &b}) {
        actor->Class = &type; actor->House = &owner;
        actor->IsActive = actor->IsDown = actor->IsOwnedByPlayer = true;
        actor->IsInLimbo = false; actor->Cloak = UNCLOAKED;
    }
    a.PositionCoord = Coord(2176,2176,0);
    b.PositionCoord = Coord(2432,2432,0);
    const Point2D local(60,40);
    const auto absolute = local + TacticalRect.Top_Left();
    const auto center = camera.Coord_To_Pixel_Absolute(a.PositionCoord);
    const int x = center.X-local.X, y = center.Y-local.Y;
    camera.TacPixelX = x; camera.TacPixelY = y;
    static std::vector<ObjectClass*> visits;
    const auto inspect = [&](ObjectClass* expected, Cell expectedCell, bool blocked = false) {
        if (blocked) Require(!camera.Selectable_Count(), "no half-built or invalidated pointer table is readable");
        else if (expected) Require(camera.Selectable_Count() == 1, "confirmed pointer frame is a complete single-entry table");
        Require(camera.Selectable_Object(0) == expected && !camera.Selectable_Object(1),
            "indexed pointer access reads only the confirmed table");
        Require(camera.Get_Selectable_Object(local) == expected, "pointer picking reads the confirmed table and origin");
        Cell cell(1,1);
        Coord coord(256,256,0);
        ObjectClass* object = &a;
        bool fog = true, shadow = true;
        const bool resolved = Map.Resolve_Point(local,cell,coord,object,fog,shadow);
        if (blocked) Require(!resolved && !object && cell == CELL_NONE && coord == COORD_NONE && !fog && !shadow,
            "unpresented or invalidated pointer input cannot become a ground order");
        else Require(resolved && object == expected && cell == expectedCell && coord.As_Cell() == expectedCell && !fog && !shadow,
            "resolved object and terrain share the last presented camera origin");
        Cell terrain = CELL_NONE;
        const bool ground = Resolve_Battle_Cell(absolute,terrain);
        Require(blocked ? !ground : ground && terrain == expectedCell,
            "absolute terrain-only input follows the same confirmed camera");
        camera.RubberBandStart = local-Point2D(1,1); camera.RubberBandEnd = local+Point2D(1,1);
        Require(bool(camera.Rubber_Band_Contains_Selectable()) == bool(expected),
            "rubber-band membership cannot read a staged actor or live origin");
        visits.clear();
        camera.Select_These(Rect(local-Point2D(1,1),3,3), [](ObjectClass* actor) { visits.push_back(actor); });
        Require(expected ? visits.size() == 1 && visits.front() == expected : visits.empty(),
            "box callbacks use the same complete confirmed pointer table");
        visits.clear();
    };
    const auto copy = [&](BattleCapture::Stamp stamp) {
        Require(battleCapture.Complete(stamp,LogicalSurface), "complete the exact staged pointer image");
        battleCapture.Copied(LogicalSurface,VisibleSurface);
    };
    const auto stage = [&](ObjectClass& actor, int originY) {
        camera.TacPixelX = x; camera.TacPixelY = originY;
        const auto stamp = battleCapture.Begin();
        { PointerFrame paint(stamp); Require(camera.Add_To_Selectables(&actor,local), "stage one frame-owned actor"); }
        return stamp;
    };

    const auto first = battleCapture.Begin();
    // The window can reenter input between the root Begin and the first
    // foreground draw. No untagged ground fallback is usable in this gap.
    inspect(nullptr,CELL_NONE,true);
    {
        PointerFrame paint(first);
        Require(camera.Add_To_Selectables(&a,local), "stage the initial offscreen pointer frame");
        inspect(nullptr,CELL_NONE,true);
    }
    copy(first);
    inspect(nullptr,CELL_NONE,true);
    const auto firstOutput = battleCapture.Output();
    battleCapture.Presented(firstOutput,true);
    inspect(&a,Cell(8,8));

    camera.TacPixelY = y+30;
    const auto second = battleCapture.Begin();
    {
        PointerFrame paint(second);
        Require(camera.Add_To_Selectables(&b,local), "stage a new actor at the same screen pixel");
        inspect(&a,Cell(8,8));
    }
    inspect(&a,Cell(8,8));
    copy(second);
    inspect(&a,Cell(8,8));
    battleCapture.Presented(firstOutput,true);
    inspect(&a,Cell(8,8));
    battleCapture.Presented(battleCapture.Output(),true);
    inspect(&b,Cell(9,9));

    // A hotkey may invoke extension selection rules. Acknowledging a newer
    // frame inside one of those rules must not return even an old prefix.
    {
        const auto pair = battleCapture.Begin();
        {
            PointerFrame paint(pair);
            Require(camera.Add_To_Selectables(&b,local) && camera.Add_To_Selectables(&a,local),
                "prepare a pair of visible units in draw order");
        }
        copy(pair);
        battleCapture.Presented(battleCapture.Output(),true);
        static unsigned calls;
        const auto inspectHotkey = [&](int mode) {
            calls = 0;
            auto* list = Collect_Visible([](TechnoClass* item, int policy) {
                ++calls;
                if (policy == 1) battleCapture.Presented(battleCapture.Output(),true);
                if (policy == 2) TacticalMap->Detach(item,true);
                return true;
            },mode);
            const bool ok = mode ? !list->Count() && calls == 1 :
                list->Count() == 2 && calls == 2 && (*list)[0] == &b && (*list)[1] == &a;
            delete list;
            Require(ok, "a visible hotkey commits one complete frame or discards its interrupted prefix");
        };
        inspectHotkey(0);
        const auto next = stage(b,y+30);
        copy(next);
        inspectHotkey(0);
        inspectHotkey(1);
        inspect(&b,Cell(9,9));
        inspectHotkey(2);
        inspect(nullptr,Cell(9,9));
        const auto restored = stage(b,y+30);
        copy(restored);
        battleCapture.Presented(battleCapture.Output(),true);
        inspect(&b,Cell(9,9));
        std::puts("PASS visible-unit command: native order, unconfirmed pixels, mid-filter flip and detach.");
    }

    // An abandoned producer and an old queued acknowledgment cannot publish
    // any entries when a later revision takes ownership of the same pages.
    const auto cancelled = stage(a,y);
    const auto cancelledOutput = battleCapture.Output();
    inspect(&b,Cell(9,9));
    const auto successor = stage(a,y);
    Require(!battleCapture.Complete(cancelled,LogicalSurface), "abandoned pointer revision cannot complete after its successor");
    copy(successor);
    battleCapture.Presented(cancelledOutput,true);
    inspect(&b,Cell(9,9));
    battleCapture.Presented(battleCapture.Output(),true);
    inspect(&a,Cell(8,8));

    camera.TacPixelY = y+30;
    const auto detached = battleCapture.Begin();
    {
        PointerFrame paint(detached);
        Require(camera.Add_To_Selectables(&b,local), "stage an actor that departs before publication");
        camera.Detach(&b,true);
        inspect(&a,Cell(8,8));
    }
    copy(detached);
    battleCapture.Presented(battleCapture.Output(),true);
    inspect(nullptr,Cell(9,9));

    battleCapture.Cover();
    inspect(nullptr,CELL_NONE,true);
    const auto resumed = stage(a,y);
    copy(resumed);
    battleCapture.Presented(battleCapture.Output(),true);
    inspect(&a,Cell(8,8));
    Check_Pointer_Gesture(camera, absolute);
    YR::ECS::RetireWorldViews();
    inspect(nullptr,CELL_NONE,true);
    std::puts("PASS presented pointer frames: atomic table and camera, pending/copy/old ticket, abandoned producer, staged detach, cover and world retirement.");
}
