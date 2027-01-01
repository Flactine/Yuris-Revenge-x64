// SPDX-License-Identifier: GPL-3.0-or-later
// Included in unit_hud_check.cpp after its other check fixtures.
void Check_Pointer_Input(Scene& scene, HouseClass& owner, UnitTypeClass& type, TechnoClass& unit)
{
    RunningScope running;
    PlanGrid grid(scene.tactical);
    auto& camera = scene.tactical;
    struct Restore {
        Tactical& camera;
        TechnoClass& unit;
        HouseClass& owner;
        UnitTypeClass& type;
        Rect area = TacticalRect, dimensions = TacticalDimensions, local = Map.LocalRect;
        decltype(battleCapture) capture = battleCapture;
        HouseClass* player = PlayerPtr;
        decltype(Session.Type) session = Session.Type;
        bool observer = bool(Session.MultiplayerObserver), visionary = bool(owner.IsVisionary);
        bool fog = bool(Scen->Special.IsFogOfWar), debug = bool(Debug_Map);
        bool game = GameActive, scenario = ScenarioActive, tactical = TacticalActive;
        bool invisible = type.IsInvisible;
        decltype(MainWindow) window = MainWindow;
        Coord position = unit.PositionCoord;
        bool active = unit.IsActive, limbo = unit.IsInLimbo, owned = unit.IsOwnedByPlayer;
        decltype(unit.Cloak) cloak = unit.Cloak;
        ~Restore()
        {
            camera.SelectableCount = 0;
            unit.PositionCoord = position;
            unit.IsActive = active; unit.IsInLimbo = limbo; unit.IsOwnedByPlayer = owned;
            unit.Cloak = cloak;
            TacticalRect = area; TacticalDimensions = dimensions; Map.LocalRect = local;
            battleCapture = capture;
            PlayerPtr = player; Session.Type = session; Session.MultiplayerObserver = observer;
            owner.IsVisionary = visionary; Scen->Special.IsFogOfWar = fog;
            Debug_Map = debug; GameActive = game; ScenarioActive = scenario; TacticalActive = tactical;
            type.IsInvisible = invisible; MainWindow = window;
        }
    } restore{camera, unit, owner, type};
    Require(TacticalMap == &camera && !Battlefield_Active(), "pointer input uses the offscreen native camera");
    battleCapture.Reset();
    const auto ready = battleCapture;
    TacticalRect = TacticalDimensions = Window; // Both axes have a nonzero HUD offset.
    Map.LocalRect = Rect(0, 0, 64, 64);
    PlayerPtr = &owner; Session.Type = GAME_NORMAL; Session.MultiplayerObserver = false;
    owner.IsVisionary = false; Scen->Special.IsFogOfWar = false;
    Debug_Map = false; GameActive = ScenarioActive = TacticalActive = true;
    type.IsInvisible = false;
    unit.PositionCoord = Coord(2176, 2176, 0);
    unit.IsActive = true; unit.IsInLimbo = false; unit.IsOwnedByPlayer = true;
    unit.Cloak = UNCLOAKED;
    const Point2D point(60, 40);
    const auto center = camera.Coord_To_Pixel_Absolute(unit.PositionCoord);
    const int originX = center.X - point.X, originY = center.Y - point.Y;
    camera.TacPixelX = originX; camera.TacPixelY = originY;
    const Cell at(8, 8);
    auto& tile = Map[at];
    Require(Map.In_Radar(at), "pointer input initialized terrain");
    struct Output {
        Cell cell = Cell(1, 1);
        Coord coord = Coord(256, 256, 0);
        ObjectClass* object;
        bool fog = true, shadow = true;
        explicit Output(ObjectClass* seed) : object(seed) {}
        bool Resolve(Point2D p) { return Map.Resolve_Point(p, cell, coord, object, fog, shadow); }
        bool Cleared() const {
            return !object && cell == CELL_NONE && coord == COORD_NONE && !fog && !shadow;
        }
    };
    const auto fill = [&](ObjectClass& actor) {
        camera.SelectableCount = 0;
        Require(camera.Add_To_Selectables(&actor, point), "pointer input registers a single sprite hit");
    };
    // The two entry points must agree, including the native cell fallback.
    // Counters measure the actual production requests rather than a mock picker.
    for (bool fallback : {false, true}) {
        tile.OccupierPtr = fallback ? &unit : nullptr;
        fill(unit);
        if (fallback) camera.SelectableCount = 0;
        Require(camera.Get_Selectable_Object(point) == &unit, "direct pointer hit at nonzero viewport offset");
        const auto before = Read_Pointer_Totals();
        Output out(&unit);
        Require(out.Resolve(point) && out.object == &unit && out.cell == at &&
            out.coord.As_Cell() == at && !out.fog && !out.shadow,
            "Resolve_Point agrees with sprite and cell-fallback local coordinates");
        const auto after = Read_Pointer_Totals();
        Require(after.terrain == before.terrain + 1 && after.picks == before.picks + 1,
            "pointer input performs one inverse projection and one guarded pick");
    }
    tile.OccupierPtr = nullptr;

    camera.SelectableCount = 0;
    {
        Output blank(&unit);
        const auto before = Read_Pointer_Totals();
        Require(blank.Resolve(point) && !blank.object && blank.cell == at && !blank.fog && !blank.shadow,
            "an unobscured empty tile remains a real ground order");
        const auto after = Read_Pointer_Totals();
        Require(after.picks == before.picks + 1 && after.terrain == before.terrain + 1,
            "empty tile fallback shares the original ground result");
    }
    enum Change { Keep, Pan, View, Cover, Fog, Shroud, Cloak, Ownership, LostSensor, LostPrior, Withdraw };
    struct Filter {
        Change change = Keep;
        HouseClass* owner{};
        CellClass* tile{};
        TechnoClass* subject{};
        int calls{};
        static int32_t __cdecl Pick(void* context, const YR_BEventV1* e, YR_BReplyV1* reply)
        {
            auto& self = *static_cast<Filter*>(context);
            Require(e->stage == YR_B_POINTER, "pointer input filter stage");
            ++self.calls;
            reply->value = 1;
            switch (self.change) {
            case Pan: ++TacticalMap->TacPixelX; break;
            case View: self.owner->IsVisionary = true; break;
            case Cover: battleCapture.Cover(); break;
            case Fog: self.tile->IsFogged = true; self.tile->FogFrame = 0; break;
            case Shroud: self.tile->IsMapped = false; break;
            case Cloak: self.subject->Cloak = CLOAKED; break;
            case Ownership: self.subject->IsOwnedByPlayer = false; break;
            case LostPrior:
                if (self.calls == 1) break;
                reply->value = 0;  // Reject the closer candidate.
                [[fallthrough]];
            case LostSensor: self.tile->Unsensed_By(self.owner->HeapID); break;
            default: break;
            }
            return YR_B_SET;
        }
    } filter;
    filter.owner = &owner; filter.tile = &tile; filter.subject = &unit;
    namespace B = GameExtensions::Battle;
    Require(!B::Enabled(YR_B_POINTER), "pointer input fixture owns the native filter");
    B::Connecting(true);
    const auto ticket = B::Service()->subscribe(YR_B_POINTER, 0, 19, Filter::Pick, &filter);
    B::Connecting(false);
    Require(ticket != 0, "pointer input filter subscription");
    {
        fill(unit);
        const auto before = Read_Pointer_Totals();
        Cell ground = CELL_NONE;
        Require(Resolve_Battle_Cell(point + TacticalRect.Top_Left(), ground) && ground == at,
            "placement refresh uses absolute screen coordinates");
        const auto after = Read_Pointer_Totals();
        Require(filter.calls == 0 && after.terrain == before.terrain + 1 && after.picks == before.picks,
            "refreshing the footprint does not dispatch the unrelated object picker");
    }
    for (auto change : {Keep, Pan, View, Cover, Fog, Shroud, Cloak, Ownership}) {
        battleCapture = ready;
        camera.TacPixelX = originX; owner.IsVisionary = false;
        Scen->Special.IsFogOfWar = true;
        tile.IsMapped = true; tile.IsFogged = false; tile.FogFrame = 0;
        fill(unit);
        filter.change = change; filter.calls = 0;
        Output out(&unit);
        const bool accepted = out.Resolve(point);
        Require(filter.calls == 1, "Resolve_Point invokes the pointer filter exactly once");
        Require(change == Keep ? accepted && out.object == &unit : !accepted && out.Cleared(),
            "pointer filter camera, audience, cover and new fog invalidate the entire resolved command");
        unit.IsOwnedByPlayer = true; unit.Cloak = UNCLOAKED;
    }
    B::Service()->unsubscribe(ticket);

    // Cloaked foreign actors use the real virtual sensing center. Mutations
    // here happen before any pointer extension can see the candidate.
    struct Sensor final : WalkUnit {
        Change change = Keep;
        HouseClass* viewer{};
        mutable int centers{};
        int offset{};
        mutable int inspected{};
        Change inspect = Keep;
        CellClass* sensing{};
        void Inspect() const {
            ++inspected;
            switch (inspect) {
            case Pan: ++TacticalMap->TacPixelY; break;
            case View: viewer->IsVisionary = true; break;
            case Cover: battleCapture.Cover(); break;
            case Withdraw: TacticalMap->Detach(this, true); break;
            case LostSensor: sensing->Unsensed_By(viewer->HeapID); break;
            case Ownership: const_cast<Sensor*>(this)->IsOwnedByPlayer = true; break;
            default: break;
            }
        }
        bool CanBeSelected() const override { Inspect(); return true; }
        const wchar_t* Full_Name() const override { Inspect(); return L"Live scout"; }
        Coord Center_Coord() const override {
            ++centers;
            const auto result = PositionCoord + Coord(offset,offset,0);
            switch (change) {
            case Pan: ++TacticalMap->TacPixelY; break;
            case View: viewer->IsVisionary = true; break;
            case Cover: battleCapture.Cover(); break;
            default: break;
            }
            return result;
        }
        ~Sensor() override { Class = nullptr; House = nullptr; }
    } sensor;
    HouseClass enemy(owner.Class);
    sensor.Class = &type; sensor.House = &enemy; sensor.viewer = &owner;
    sensor.PositionCoord = unit.PositionCoord;
    sensor.IsActive = sensor.IsDown = true; sensor.IsInLimbo = false;
    sensor.IsOwnedByPlayer = false; sensor.Cloak = CLOAKED; sensor.Strength = 100;
    tile.Sensed_By(owner.HeapID);
    for (auto change : {Keep, Pan, View, Cover}) {
        battleCapture = ready;
        camera.TacPixelX = originX; camera.TacPixelY = originY;
        owner.IsVisionary = false; Scen->Special.IsFogOfWar = false;
        tile.IsMapped = true; tile.IsFogged = false;
        sensor.change = change; sensor.centers = 0;
        fill(sensor);
        Output out(&unit);
        const bool accepted = out.Resolve(point);
        Require(sensor.centers == 1, "resolved sensed hit reads the virtual center once");
        Require(change == Keep ? accepted && out.object == &sensor : !accepted && out.Cleared(),
            "virtual sensing callback cannot turn a stale hit into a ground command");
    }
    tile.Unsensed_By(owner.HeapID);

    // The sprite, its base and the sensed cell need not coincide. A second
    // candidate's listener can revoke a previous best even when it rejects
    // its own candidate. Do not rerun the virtual center on either path.
    battleCapture = ready;
    sensor.change = Keep;
    sensor.offset = 256;
    auto& detection = Map[Cell(9,9)];
    filter.tile = &detection;
    B::Connecting(true);
    const auto sensorTicket = B::Service()->subscribe(YR_B_POINTER, 0, 19, Filter::Pick, &filter);
    B::Connecting(false);
    Require(sensorTicket != 0, "sensor withdrawal subscription");
    for (auto change : {Keep, LostSensor, LostPrior}) {
        detection.Sensed_By(owner.HeapID);
        filter.change = change;
        sensor.centers = filter.calls = 0;
        camera.SelectableCount = 0;
        Require(camera.Add_To_Selectables(&sensor, point + Point2D(3,0)), "off-center sensed candidate");
        if (change == LostPrior) Require(camera.Add_To_Selectables(&unit, point), "closer candidate");
        Output out(&unit);
        const bool accepted = out.Resolve(point);
        Require(sensor.centers == 1 && filter.calls == (change == LostPrior ? 2 : 1),
            "a sensor receipt is validated without repeating virtual coordinates or filters");
        Require(change == Keep ? accepted && out.object == &sensor : !accepted && out.Cleared(),
            "loss of coverage on the actual sensing cell withdraws the current or earlier hit");
        if (change == Keep) detection.Unsensed_By(owner.HeapID);
    }
    B::Service()->unsubscribe(sensorTicket);
    std::puts("PASS offset sensing cell and earlier-hit coverage withdrawal without a second center query.");

    // The real action preview and the tooltip are two distinct messages.
    // They each borrow the exact sensor result of their own winning hit.
    {
        PointerTestMouse mouse;
        mouse.point = point + TacticalRect.Top_Left();
        struct RestoreMouse {
            Mouse* old = MouseCursor;
            bool locked = UserInputLocked;
            decltype(camera.MoveSpeed) speed;
            Tactical& view;
            ~RestoreMouse() { MouseCursor = old; UserInputLocked = locked; view.MoveSpeed = speed; }
        } mouseState{MouseCursor, UserInputLocked, camera.MoveSpeed, camera};
        MouseCursor = &mouse;
        UserInputLocked = false;
        camera.MoveSpeed = 0;
        sensor.sensing = &detection;
        Require(!CurrentObject.Count() && !Map.Is_Scrolling() && Map.IsTargettingMode == SUPER_NONE,
            "unselected native cursor for command preview and tooltip");
        for (int mode = 0; mode < 3; ++mode) {
            for (auto change : {Keep, Pan, View, Cover, Ownership, LostSensor, Withdraw}) {
                battleCapture = ready;
                owner.IsVisionary = false;
                sensor.IsOwnedByPlayer = false;
                sensor.inspect = change;
                camera.TacPixelY = originY;
                detection.Sensed_By(owner.HeapID);
                fill(sensor);
                sensor.centers = sensor.inspected = 0;
                const auto before = Read_Pointer_Totals();
                if (mode == 2) {
                    const auto* tip = reinterpret_cast<const wchar_t*>(Map.DisplayClass::Help_Text(500));
                    Require(change == Keep ? tip && !std::wcscmp(tip, L"Live scout") : !tip,
                        "native tooltip discards a name withdrawn by its own virtual query");
                } else {
                    Output out(&unit);
                    BattlePointRead read;
                    ActionType action = ACTION_NO_SELL;
                    Require(read.Resolve(point, out.cell, out.coord, out.object, out.fog, out.shadow) &&
                        out.object == &sensor && out.cell == at, "receipt resolves the off-center sensor");
                    Require(!read.Action(&unit, mode == 0, action) && action == ACTION_NO_SELL,
                        "a different object must not consume an earlier sight result");
                    const bool accepted = read.Action(out.object, mode == 0, action);
                    Require(change == Keep ? accepted && action == ACTION_SELECT : !accepted && action == ACTION_NO_SELL,
                        "invalidated cursor action is discarded before dispatch, never converted to a ground action");
                }
                const auto after = Read_Pointer_Totals();
                Require(sensor.centers == 1 && sensor.inspected == 1 &&
                    after.terrain == before.terrain + 1 && after.picks == before.picks + 1,
                    "one pick, one native sensing center and one virtual action/name per message");
                if (change != LostSensor) detection.Unsensed_By(owner.HeapID);
            }
        }
        battleCapture = ready;
        sensor.inspect = Keep; sensor.IsOwnedByPlayer = false; owner.IsVisionary = false;
        camera.TacPixelY = originY;
        sensor.centers = sensor.inspected = 0;
        Require(Map.What_Action(at, &sensor, true) != ACTION_SELECT && sensor.centers == 1 && !sensor.inspected,
            "radar/direct query independently detects an unsensed actor");
        detection.Sensed_By(owner.HeapID);
        Require(Map.What_Action(at, &sensor, true) == ACTION_SELECT && sensor.centers == 2 && sensor.inspected == 1,
            "radar/direct query retains independent sight after coverage returns");
        struct Representative final : WalkUnit {
            mutable int actions{};
            bool withdraw{};
            Coord Center_Coord() const override { return PositionCoord; }
            bool Is_Weapon_Equipped() const override { return false; }
            ActionType What_Action(const ObjectClass* target, bool) const override {
                ++actions;
                if (withdraw) TacticalMap->Detach(target,true);
                return ACTION_ATTACK;
            }
            ~Representative() override { Class=nullptr; House=nullptr; }
        } selected;
        selected.Class=&type; selected.House=&owner; selected.PositionCoord=unit.PositionCoord;
        selected.IsActive=true; selected.IsInLimbo=false; selected.Strength=100;
        Require(CurrentObject.Add(&selected), "group action has one real selected representative");
        for (bool withdraw : {false,true}) {
            fill(sensor);
            selected.withdraw = withdraw;
            selected.actions = 0;
            Output out(&unit);
            BattlePointRead read;
            ActionType action = ACTION_NO_SELL;
            Require(read.Resolve(point,out.cell,out.coord,out.object,out.fog,out.shadow) && out.object == &sensor,
                "selected command resolves a valid sensor target");
            const bool accepted = read.Action(out.object,true,action);
            Require(selected.actions == 1 && (withdraw ? !accepted && action == ACTION_NO_SELL :
                accepted && action == ACTION_ATTACK), "representative cannot dispatch a withdrawn target");
        }
        CurrentObject.Delete(&selected);
        fill(sensor);
        Output out(&unit);
        BattlePointRead outer;
        Require(outer.Resolve(point, out.cell, out.coord, out.object, out.fog, out.shadow), "outer command receipt");
        {
            BattlePointRead inner;
            Require(inner.Resolve(point, out.cell, out.coord, out.object, out.fog, out.shadow), "inner command receipt");
            camera.Detach(&unit, true);
            Require(inner.Current() && outer.Current(), "unrelated detach preserves both synchronous reads");
            camera.Detach(&sensor, true);
            fill(sensor);
            Require(!inner.Current() && !outer.Current(), "detach cancels nested reads even after same-address insertion");
        }
        Require(!outer.Current(), "an interrupted outer read stays cancelled");
        detection.Unsensed_By(owner.HeapID);
    }
    std::puts("PASS action preview, release and tooltip: one sensing query, nested retirement and independent radar policy.");

    battleCapture = ready;
    camera.TacPixelX = originX; camera.TacPixelY = originY;
    owner.IsVisionary = false;
    // A fake non-null HWND only enables native shroud/fog policy; no window
    // function is called by this production input resolver.
    MainWindow = reinterpret_cast<decltype(MainWindow)>(std::uintptr_t(1));
    Scen->Special.IsFogOfWar = true;
    for (bool shroud : {false, true}) {
        tile.IsMapped = !shroud; tile.IsFogged = !shroud; tile.FogFrame = 0;
        fill(unit);
        Output out(&unit);
        Require(out.Resolve(point) && !out.object && (shroud ? out.shadow : out.fog),
            "already shrouded or refogged ground never returns the retained sprite");
    }
    tile.IsMapped = true; tile.IsFogged = false;
    Scen->Special.IsFogOfWar = false;
    // Half-open small-map black borders use the same production containment
    // as rendering, with no real swap chain or local display dependency.
    Map.LocalRect = Rect(0, 0, 1, 1);
    fill(unit);
    Output black(&unit);
    Require(!black.Resolve({0, 0}) && black.Cleared(), "small-map black border cannot issue a command");
    Map.LocalRect = Rect(0, 0, 64, 64);
    for (auto edge : {Point2D(-1, 0), Point2D(0, -1),
        Point2D(TacticalRect.Width, 0), Point2D(0, TacticalRect.Height)}) {
        Output out(&unit);
        Require(!out.Resolve(edge) && out.Cleared(), "half-open viewport exterior clears all command outputs");
    }
    for (bool cameraChange : {false, true}) {
        battleCapture = ready;
        if (cameraChange) {
            const auto started = battleCapture.Begin();
            Require(battleCapture.Complete(started, LogicalSurface), "pointer input publishes its offscreen page");
            battleCapture.Copied(LogicalSurface, VisibleSurface);
            battleCapture.ChangeCamera(false);
        } else battleCapture.ChangeViewport();
        fill(unit);
        Output out(&unit);
        Cell untouched(9, 9);
        Require(!out.Resolve(point) && out.Cleared() &&
            !Resolve_Battle_Cell(point + TacticalRect.Top_Left(), untouched) && untouched == Cell(9, 9),
            "input waiting for the new view cannot issue a command or move placement");
    }
    std::puts("PASS pointer input coordinates, single pick, cell fallback, callback retirement, shroud, fog and presentation wait.");
}

// Take member pointers through a derived class, then exercise the registered
// map itself. No mouse capture, fabricated HWND or alternate Display instance.
void Check_Pointer_Box(Scene& scene, TechnoClass& unit)
{
    struct Access : DisplayClass {
        static auto Press() { return &Access::Mouse_Left_Press; }
        static auto Held() { return &Access::Mouse_Left_Held; }
        static auto Active() { return &Access::IsRubberBand; }
        static auto Pending() { return &Access::IsTentative; }
    };
    RunningScope running;
    auto& camera = scene.tactical;
    auto& active = Map.*Access::Active();
    auto& pending = Map.*Access::Pending();
    const auto capture = battleCapture;
    const auto game = std::exchange(GameActive, true), scenario = std::exchange(ScenarioActive, true);
    const auto tactical = std::exchange(TacticalActive, true);
    const auto redraw = camera.IsToRedraw;
    const auto target = std::exchange(Map.IsTargettingMode, SUPER_NONE);
    const auto mouse = std::exchange(MouseCursor, nullptr);
    const auto oldActive = std::exchange(active, false), oldPending = std::exchange(pending, false);
    const auto oldStart = camera.RubberBandStart, oldEnd = camera.RubberBandEnd;
    const auto oldVoice = AllowVoice;
    camera.End_Rubber_Band();
    battleCapture.Reset();
    const auto hold = [&](Point2D point) { (Map.*Access::Held())(point); };
    (Map.*Access::Press())(Point2D(0, 0));
    hold({4,0});
    Require(pending && !active, "four physical pixels still belong to a tentative press");
    hold({47,29});
    Require(active && !pending && camera.RubberBandStart == Point2D(0,0) &&
        camera.RubberBandEnd == Point2D(47,29), "native top-left is a real drag origin");
    const int color = NormalDrawer->Convert_Pixel(15);
    Check_Plan_Replay(scene, unit, [&]() {
        LogicalSurface->Draw_Rect(Window, Rect(0,0,48,30), color);
    }, [&]() { camera.Draw_Rubber_Band(); });
    const auto ready = battleCapture;
    battleCapture.ChangeViewport();
    hold({72,58});
    Reset_Plan_Surface();
    camera.Draw_Rubber_Band();
    Require(Plan_Surface_Empty() && camera.RubberBandEnd == Point2D(47,29),
        "unpresented viewport cannot extend or paint the previous drag");
    battleCapture = ready;
    hold({-20,Window.Height+12});
    Require(camera.RubberBandEnd == Point2D(0,Window.Height-1), "outside drag clamps in local pixels");
    hold({47,29});
    camera.SelectableCount = 0;
    Require(camera.Add_To_Selectables(&unit, {47,29}) && camera.Add_To_Selectables(&unit, {48,29}) &&
        camera.Rubber_Band_Contains_Selectable(), "inclusive drag rectangle finds its edge target");
    static int hits;
    hits = 0;
    camera.Select_Rubber_Band([](ObjectClass*) { ++hits; });
    Require(hits == 1 && camera.RubberBandEnd == Point2D(0,0), "box release includes exactly the visible edge");
    camera.SelectableCount = 0;
    camera.RubberBandStart = {63,41}; camera.RubberBandEnd = {10,5};
    Check_Plan_Replay(scene, unit, [&]() {
        LogicalSurface->Draw_Rect(Window, Rect(10,5,54,37), color);
    }, [&]() { camera.Draw_Rubber_Band(); });
    camera.RubberBandStart = oldStart; camera.RubberBandEnd = oldEnd;
    camera.IsToRedraw = redraw;
    active = oldActive; pending = oldPending;
    GameActive = game; ScenarioActive = scenario; TacticalActive = tactical;
    MouseCursor = mouse; Map.IsTargettingMode = target; AllowVoice = oldVoice;
    battleCapture = capture;
    std::puts("PASS physical drag threshold, top-left, pending view, clipping, inclusive release and RGB565 outline replay.");
}
