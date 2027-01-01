// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the real producer and the same embedded raster shaders as the game.
void Reset_Plan_Surface()
{
    batch.frameActive = false;
    Clear_Batch();
    LogicalSurface->Fill(Background);
    for (int y = 0; y < Height; ++y) {
        DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({0,y}), Width, 0xffff);
        AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({0,y}), Width, 127);
    }
}

bool Plan_Surface_Empty()
{
    Pixels image;
    Read(*LogicalSurface, image);
    return std::all_of(image.begin(), image.end(), [](unsigned p) { return (p & 65535) == Background; });
}

template<class Reference, class Draw>
void Check_Plan_Replay(Scene& scene, TechnoClass& unit, Reference&& reference, Draw&& draw)
{
    Pixels expected, actual;
    Reset_Plan_Surface();
    reference();
    Read(*LogicalSurface, expected);
    Require(!Plan_Surface_Empty(), "plan reference paints");
    for (bool capture : {false, true}) {
        Reset_Plan_Surface();
        batch.frameActive = capture;
        localLights.Begin(unsigned(Frame));
        {
            PrimitiveBatchScope primitives(LogicalSurface);
            draw();
        }
        if (capture) {
            Require(!batch.pending.empty(), "plan commands reached the raster queue");
            {
                SpriteCopyScope copy(VisibleSurface, Area, LogicalSurface, Area);
                Require(copy.Copy_Visible_Base(), "plan base copy");
                copy.Commit();
            }
            Require(published.commands.size() == batch.pending.size(), "plan command publication");
            scene.Render(expected, unit);
            Flush_Sprite_Batch();
        }
        Read(*LogicalSurface, actual);
        Compare(expected, actual.data(), capture ? "plan replay" : "plan software");
    }
    batch.frameActive = false;
    Clear_Batch();
}

struct PlanGrid {
    Tactical& camera;
    int x = std::exchange(camera.TacPixelX, -72);
    int y = std::exchange(camera.TacPixelY, 134);
    Rect saved = std::exchange(Map.PlayRect, Rect(0,0,8,12));
    CellClass tiles[36];
    CellClass* old[36]{};
    static constexpr int Base = 6 + 6*MAP_CELL_W;

    explicit PlanGrid(Tactical& view) : camera(view)
    {
        for (int i = 0; i != 36; ++i) {
            auto& tile = tiles[i];
            tile.CellID = Cell(6 + i%6, 6 + i/6);
            tile.Height = tile.Ramp = 0;
            tile.IsUnderBridge = tile.IsFogged = false;
            tile.IsVisible = tile.IsMapped = true;
            tile.FogFrame = 0;
            old[i] = std::exchange(Map.Array[Base + i%6 + (i/6)*MAP_CELL_W], &tile);
        }
    }
    ~PlanGrid()
    {
        for (int i = 0; i != 36; ++i) Map.Array[Base + i%6 + (i/6)*MAP_CELL_W] = old[i];
        Map.PlayRect = saved;
        camera.TacPixelX = x;
        camera.TacPixelY = y;
    }
};

#include "placement_grid_check.inc"

void Check_Placement(Scene& scene, HouseClass& owner, UnitTypeClass& type, TechnoClass& unit)
{
    using namespace YR::ECS;
    RunningScope running;
    PlanGrid map(scene.tactical);
    const bool human = owner.IsHuman;
    const int frame = Frame;
    const auto session = Session.Type;
    Session.Type = GAME_NORMAL;
    owner.IsHuman = true;
    const Cell at(6,6);
    Require(TacticalMap == &map.camera && Map.In_Radar(at) && Map.In_Radar(Cell(11,11)), "placement grid");
    struct Site final : BuildingTypeClass {
        Site() : BuildingTypeClass("TESTHUB") { Size = BSizeType(0); }
        const Cell* list{};
        mutable int queries{};
        const Cell* Occupy_List(bool placement) const override {
            Require(placement, "placement footprint requested");
            ++queries;
            return list;
        }
    } site;
    const Cell sparse[] = {Cell(0,0), Cell(1,0), Cell(0,1), REFRESH_EOL};
    site.list = sparse;
    map.tiles[7].IsMapped = false;
    auto drawGhost = [&](bool allowed) {
        site.queries = 0;
        Draw_Hub_Ghost(site, at, allowed);
        Require(site.queries == 1, "one occupied-list request per ghost");
    };
    auto oldGhost = [&](bool allowed) {
        const int color = allowed ? DSurface::Build_Hicolor_Pixel(50,245,125) : DSurface::Build_Hicolor_Pixel(245,50,40);
        for (auto* p = site.list; *p != REFRESH_EOL; ++p) {
            Point2D c;
            if (!map.camera.Coord_To_Pixel(Map[at + *p].Center_Coord(), c)) continue;
            Point2D n(c.X,c.Y-14), e(c.X+28,c.Y), s(c.X,c.Y+14), w(c.X-28,c.Y);
            LogicalSurface->Draw_Line(Window,n,e,color);
            LogicalSurface->Draw_Line(Window,e,s,color);
            LogicalSurface->Draw_Line(Window,s,w,color);
            LogicalSurface->Draw_Line(Window,w,n,color);
        }
    };
    Check_Plan_Replay(scene, unit, [&]{ oldGhost(true); }, [&]{ drawGhost(true); });
    for (bool ghost : {false, true}) {
        YR_UnitSpawnDisplayV1 style{};
        style.ghost = ghost;
        style.offset_x = 3;
        style.offset_y = -7;
        // Offscreen fixtures have no font service. Check that this affects
        // only the label, not the progress geometry or its optional ghost.
        Check_Plan_Replay(scene, unit, [&] {
            if (ghost) oldGhost(true);
            Point2D center;
            map.camera.Coord_To_Pixel(map.tiles[0].Center_Coord(), center);
            const int x = center.X + 3, y = center.Y - 7;
            const int color = DSurface::Build_Hicolor_Pixel(50,245,125);
            LogicalSurface->Fill_Rect(Window, Rect(x-21,y-24,42,6), 0);
            LogicalSurface->Draw_Rect(Window, Rect(x-21,y-24,42,6), color);
            LogicalSurface->Fill_Rect(Window, Rect(x-20,y-23,20,4), color);
        }, [&] {
            site.queries = 0;
            Draw_Hub_Status(site, at, true, 75, 150, style);
            Require(site.queries == 1, "progress and ghost use one footprint sample");
        });
    }
    Reset_Plan_Surface();
    map.tiles[6].IsMapped = false;
    drawGhost(false);
    Require(Plan_Surface_Empty(), "no partial preview under shroud");
    map.tiles[6].IsMapped = map.tiles[7].IsMapped = true;
    map.tiles[6].IsFogged = true;
    Scen->Special.IsFogOfWar = true;
    Require(Map.Is_Fogged(map.tiles[6].Center_Coord()), "fogged foundation tile");
    drawGhost(true);
    Require(Plan_Surface_Empty(), "no footprint under fog");
    map.tiles[6].IsFogged = false;
    Scen->Special.IsFogOfWar = false;
    const Cell withoutOrigin[] = {Cell(1,0), REFRESH_EOL};
    site.list = withoutOrigin;
    map.tiles[0].IsMapped = false;
    Draw_Hub_Ghost(site, at, true);
    Require(Plan_Surface_Empty(), "hidden origin outside foundation");
    map.tiles[0].IsMapped = true;
    Cell large[37];
    for (int i = 0; i < 36; ++i) large[i] = Cell(5 - i%6, 5 - i/6);
    large[36] = REFRESH_EOL;
    site.list = large;
    map.tiles[0].IsMapped = true;
    map.tiles[1].IsMapped = false;
    drawGhost(false);
    Require(Plan_Surface_Empty(), "hidden suffix suppresses prefix");
    map.tiles[1].IsMapped = true;
    Check_Plan_Replay(scene, unit, [&]{ oldGhost(false); }, [&]{ drawGhost(false); });

    for (const int w : {1,2}) for (const int h : {1,3}) {
        int samples = 0, drawn = 0;
        PlacementCorners{6,6,w,h}.Draw(30,14,10, [&](int x, int y, LinkPixel& p) {
            ++samples;
            p = {x, y};
            return true;
        }, [&](auto, auto, auto){ ++drawn; });
        Require(samples == (w == 1 ? 1 : 2) * (h == 1 ? 1 : 2) && drawn == 4, "distinct corner projections");
    }
    const auto ramp = PlacementSprite::Tile({8,11}, 15, 3, false, 8);
    Require(ramp.frame == 5 && ramp.depth == -17 && ramp.at.y == -5 &&
        PlacementSprite::Tile({},0,0,false,3).frame == 2 && PlacementSprite::Tile({},0,5,true,2).frame == 0 &&
        PlacementSprite::Buildup(true, 18) == 8 && !PlacementSprite::Buildup(false, 18),
        "deployment sprite ramp, height, blocked and art fallback");
    Require(DeploymentTail::Margin(1u,4u,~0u) == 2 && DeploymentTail{{},0,~0u,0,0}.Remaining(1u) == 8,
        "deployment timers cross unsigned wrap");
    HouseClass other(owner.Class);
    const auto oldKind = type.DeploysInto;
    type.DeploysInto = nullptr;
    WalkUnit actor;
    actor.Class = &type;
    actor.House = &owner;
    actor.Strength = 100;
    actor.IsInLimbo = false;
    actor.IsActive = true;
    const auto schedule = [&] {
        actor.AutoDeployOwner = owner.Fetch_ID();
        actor.AutoDeployCell = PlanGrid::Base + 1;
        actor.AutoDeployDeadline = unsigned(Frame);
        Draw_Tactical_Markers(map.camera, true, true, nullptr);
        actor.AutoDeployCell = 0;
    };
    const auto corners = [&]{ Draw_Deploy_Corners(map.camera); };
    const auto previous = [&](int left) {
        const int white = DSurface::Build_Hicolor_Pixel(216*left/10,255*left/10,255*left/10);
        const int cyan = DSurface::Build_Hicolor_Pixel(38*left/10,223*left/10,255*left/10);
        for (int u : {-1,1}) for (int v : {-1,1}) {
            Point2D p;
            Require(map.camera.Coord_To_Pixel(map.tiles[0].Center_Coord(),p), "corner tile");
            p.X += (u-v)*(ISO_TILE_PIXEL_W/4+8);
            p.Y += (u+v)*(ISO_TILE_PIXEL_H/4+4);
            Point2D a(p.X-u*10,p.Y-u*5), b(p.X+v*10,p.Y-v*5);
            LogicalSurface->Draw_Line(Window,p,a,cyan);
            LogicalSurface->Draw_Line(Window,p,b,cyan);
            --p.Y; --a.Y; --b.Y;
            LogicalSurface->Draw_Line(Window,p,a,white);
            LogicalSurface->Draw_Line(Window,p,b,white);
        }
    };
    schedule();
    Check_Plan_Replay(scene, unit, [&]{ previous(10); }, corners);
    Frame += 9;
    Check_Plan_Replay(scene, unit, [&]{ previous(1); }, corners);
    ++Frame;
    Reset_Plan_Surface();
    corners();
    Require(Plan_Surface_Empty(), "cancelled marker expires after ten ticks");
    schedule();
    actor.House = &other;
    corners();
    actor.House = &owner;
    corners();
    Require(Plan_Surface_Empty(), "capture retracts a marker in the same tick");
    schedule();
    PlayerPtr = &other;
    corners();
    PlayerPtr = &owner;
    corners();
    Require(Plan_Surface_Empty(), "no tail across viewer switch");
    schedule();
    RetireWorldViews();
    corners();
    Require(Plan_Surface_Empty(), "no tail across world retirement");
    GameExtensions::Units::ClearDeployMarkers();
    actor.IsInLimbo = true;
    actor.House = nullptr;
    actor.Class = nullptr;
    type.DeploysInto = oldKind;
    Frame = frame;
    Session.Type = session;
    owner.IsHuman = human;
    std::puts("PASS sparse and 36-cell foundations, visibility, deployment corners, cancellation and audience.");
}

// A complete mouse-frame table with a tiny synthetic cursor. Use the real
// guard and attack-move frame numbers without needing a theater MIX.
struct PlanSymbols {
    SHPFile file{};
    SHPFrame extra[1023]{};
    unsigned char data[4][8]{};

    PlanSymbols() {
        const Shapes sample(true);
        file.Count = 1024;
        file.Width = sample.file.Width;
        file.Height = sample.file.Height;
        std::memcpy(data, sample.data[0], sizeof(data));
        for (int i = 0; i < file.Count; ++i) {
            auto& frame = i ? extra[i-1] : file.Frames[0];
            frame = sample.file.Frames[0];
            frame.Offset = int(reinterpret_cast<char*>(data) - reinterpret_cast<char*>(&file));
        }
    }
};

void Check_Planning_Paths(Scene& scene, HouseClass& owner, UnitTypeClass& type, TechnoClass& unit)
{
    namespace B = GameExtensions::Battle;
    using namespace YR::ECS;
    RunningScope running;
    PlanGrid map(scene.tactical);
    PlanSymbols symbols;
    const auto oldShape = std::exchange(MouseClass::MouseShapes, reinterpret_cast<const ShapeSet*>(&symbols.file));
    const bool human = owner.IsHuman, right = Options.IsSidebarOnRight;
    const auto session = Session.Type;
    const Rect screen = std::exchange(VisibleRect, Rect(0,0,Width+168,Height+32));
    const auto rgb = std::exchange(owner.RemapColorRGB, RGBClass(17,213,239));
    Options.IsSidebarOnRight = true;
    Session.Type = GAME_NORMAL;
    owner.IsHuman = true;
    Require(unsigned(FUN_00731CD0()) < symbols.file.Count && unsigned(FUN_00731CE0()) < symbols.file.Count,
        "native planning frames fit test cursor table");
    const bool enabled = SimulationConfigured();
    HouseClass enemy(owner.Class);
    enemy.IsHuman = enemy.IsPlayerControl = false;
    enemy.RemapColorRGB = RGBClass(253,56,45);
    struct Probe final : WalkUnit {
        mutable int origins{}, orders{}, advances{};
        bool attack{}, mega{};
        mutable bool quit{}, retire{}, clearNav{}, eraseToken{};
        std::unique_ptr<Probe>* withdraw{};
        int after{};
        void Withdraw(int step) const {
            if (step == after && withdraw) withdraw->reset();
        }
        Coord action{1920,1408,0}, advance{1300,1550,0};

        void Bind(UnitTypeClass& kind, HouseClass& owner)
        {
            Class = &kind;
            House = &owner;
            Strength = 100;
            IsActive = true;
            IsInLimbo = IsSelected = false;
            CurrentMission = MISSION_GUARD;
            MissionQueue = MISSION_NONE;
            ObjectClass::Set_Coord({1408,1920,0});
        }
        MissionType Get_Mission() const override { return CurrentMission; }
        Coord As_Coord() const override
        {
            ++origins;
            if (quit) const_cast<Probe*>(this)->IsSelected = false;
            if (retire) RetireWorldViews();
            if (eraseToken) delete PlanningToken;
            return PositionCoord;
        }
        Coord GetAttackCoordinates() const override
        {
            ++orders;
            if (clearNav) const_cast<Probe*>(this)->NavCom = nullptr;
            return action;
        }
        bool HaveMegaMission() const override { const bool result = mega; Withdraw(1); return result; }
        bool HaveAttackMoveTarget() const override { const bool result = attack; Withdraw(2); return result; }
        int GetMegaMission() const override {
            const int result = mega ? MISSION_ATTACK_MOVE : MISSION_MOVE;
            Withdraw(3);
            return result;
        }
        Coord GetAttackMoveCoords() override { ++advances; return advance; }
        ~Probe() override {
            delete PlanningToken;
            IsInLimbo = true;
            Class = nullptr;
            House = nullptr;
        }
    };
    const auto crew = std::make_unique<Probe[]>(72);
    for (int i = 0; i < 72; ++i) crew[i].Bind(type, owner);
    auto& a = crew[1];
    auto& b = crew[66];
    auto& goal = crew[36];
    auto& next = crew[38];
    goal.ObjectClass::Set_Coord({1792,1536,0});
    next.ObjectClass::Set_Coord({1536,1664,0});
    auto& heads = PlanningNodeClass::Unknown2;
    auto& graph = PlanningNodeClass::Unknown1;
    Require(!graph.Count() && !B::Enabled(YR_B_UI_OPTION), "clean plan fixture");
    const auto draw = [&] {
        Reset_Plan_Surface();
        Draw_Planning_Overlay(288);
    };
    draw();
    auto before = planningTotals;
    draw();
    const auto idle = planningTotals.visits - before.visits;
    Require(!a.origins && !b.origins && !crew[71].origins && Plan_Surface_Empty() &&
        (enabled ? idle == 0 : idle == unsigned(Technos.Count())), "idle planning avoids all coordinate queries");
    std::printf("PASS %llu / %d idle planning slots visited, zero origin samples.\n",
        static_cast<unsigned long long>(idle), Technos.Count());

    unsigned clock{};
    int leadCount{};
    std::array<PlanningNodeClass*,8> leadOrder{};
    auto compare = [&] {
        Check_Plan_Replay(scene, unit, [&] {
            // A legacy strip reads the system clock per line. Take the
            // reference within one dash interval, never sleep for a phase.
            for (int attempt = 0;; ++attempt) {
                clock = timeGetTime();
                Planning_Redraw();
                Planning_Draw_All();
                Planning_Draw_Remembered();
                const auto end = timeGetTime();
                if (end - clock < 32 && OrderLink::Dash(clock) == OrderLink::Dash(end)) break;
                Require(attempt < 5, "obtain a stable native dash phase");
                Reset_Plan_Surface();
            }
            leadCount = heads.Count();
            Require(leadCount <= int(leadOrder.size()), "fixture lead capacity");
            for (int i = 0; i < leadCount; ++i) leadOrder[i] = heads[i];
        }, [&] {
            const auto start = planningTotals;
            Draw_Planning_Focus(Draw_Planning_Overlay(clock));
            Require(planningTotals.samples == start.samples + 1 && planningTotals.fallbacks == start.fallbacks &&
                planningTotals.invalidated == start.invalidated, "one stable sample for both planning layers");
            Require(heads.Count() == leadCount, "native visible waypoint count");
            for (int i = 0; i < leadCount; ++i) Require(heads[i] == leadOrder[i], "native hit-test order");
        });
    };
    a.IsSelected = true;
    a.CurrentMission = MISSION_MOVE;
    before = planningTotals;
    draw();
    Require(a.origins == 1 && a.orders == 1 && !b.origins && !Plan_Surface_Empty() &&
        (!enabled || planningTotals.visits == before.visits + 1), "select wakes one native planning slot");
    compare();
    a.mega = a.attack = true;
    compare();
    Require(a.advances > 0, "attack move renders second leg");
    a.mega = a.attack = false;
    a.IsInLimbo = true;
    compare();
    a.IsInLimbo = false;
    a.CurrentMission = MISSION_GUARD_AREA;
    draw();
    Require(Plan_Surface_Empty(), "idle area guard has no route");
    a.NavCom = &goal;
    compare();
    a.clearNav = true;
    draw();
    Require(!a.NavCom && Plan_Surface_Empty(), "revoked navigation cancels a prepared line");
    a.clearNav = false;
    a.CurrentMission = MISSION_MOVE;
    a.quit = true;
    draw();
    Require(!a.IsSelected && Plan_Surface_Empty(), "selection revoked in coordinate getter");
    a.quit = false;
    a.CurrentMission = MISSION_GUARD;
    draw();
    std::puts("PASS selected move, attack move, limbo, area guard, navigation and selection invalidation.");

    auto add = [&](Probe& actor, Probe& destination, int id, PlanningNodeClass* node = nullptr) {
        if (!actor.PlanningToken) Planning_New_Token(&actor);
        EventClass event;
        event.Type = EventClass::MEGAMISSION;
        event.ID = owner.HeapID;
        event.Frame = id;
        event.Data.MegaMission.Mission = MISSION_MOVE;
        event.Data.MegaMission.Target = TargetClass(&destination);
        if (!node) {
            node = new PlanningNodeClass(id);
            FUN_00638DC0(node);
        }
        node->Add_Member(&actor, &event);
        return node;
    };
    auto* first = add(a, goal, 711);
    before = planningTotals;
    draw();
    Require(planningTotals.paths == before.paths + 1 && heads.Count() == 1 && heads[0] == first &&
        (!enabled || planningTotals.visits == before.visits + 1), "first token wakes deselected unit");
    auto* last = add(a, next, 712);
    add(b, next, 712, last);
    Require(last->Branch_Count() && last->Get_Count() == 2 && graph.Count() == 2, "shared multi-owner waypoint");
    b.ObjectClass::Set_Coord({1920,1408,0});
    a.CurrentMission = MISSION_MOVE;
    compare();
    Require(leadCount == 2, "both shared waypoint boxes interactive");
    {
        auto& camera = scene.tactical;
        const auto prior = battleCapture;
        camera.Retire_Viewport_Input(true);
        battleCapture.Reset();
        DAT_00AC4CCC = first;
        const auto project = [&]() {
            const auto source = battleCapture.Begin();
            {
                PointerFrame frame(source);
                draw();
            }
            Require(battleCapture.Complete(source, CompositeSurface), "complete the planning outline source");
            battleCapture.Copied(CompositeSurface,VisibleSurface);
        };
        const auto initial = first->Lead_Pixel();
        project();
        Require(!Planning_Node_At(initial), "an unpresented planning node cannot receive input");
        battleCapture.Presented(battleCapture.Output(),true);
        Require(Planning_Node_At(initial - Point2D(8,8)) == first &&
            Planning_Node_At(initial + Point2D(7,7)) == first &&
            !Planning_Node_At(initial + Point2D(8,0)), "confirmed planning outline has native half-open edges");

        const int oldX = camera.TacPixelX;
        camera.TacPixelX += 21;
        const auto second = first->Lead_Pixel();
        project();
        const auto saved = goal.PositionCoord;
        goal.ObjectClass::Set_Coord(saved + Coord(256,0,0));
        const auto reads = goal.origins;
        Require(Planning_Node_At(initial) == first && !Planning_Node_At(second),
            "a new pan and a moving target do not move the previous visible node early");
        battleCapture.Presented(battleCapture.Output(),true);
        Require(!Planning_Node_At(initial) && Planning_Node_At(second) == first && reads == goal.origins,
            "confirmed node selects its displayed coordinates without a live target query");
        a.House = &enemy;
        Require(!Planning_Node_At(second), "a planning leader that changed house withdraws its displayed input");
        a.House = &owner;
        {
            PlanningNodeClass ephemeral(983);
            FUN_00638DC0(&ephemeral);
            Require(Planning_Node_At(second) == first, "appending a graph slot preserves older ordinals");
        }
        Require(!Planning_Node_At(second), "compaction revokes previous graph indices");
        goal.ObjectClass::Set_Coord(saved);
        camera.TacPixelX = oldX;
        camera.Retire_Viewport_Input(true);
        battleCapture = prior;
        std::puts("PASS presented planning heads: half-open edges, pending pan, moving target, no re-projection, owner and graph retirement.");
    }
    DAT_00AC4CCC = first;
    DAT_00AC4BF0 = first;
    compare();
    const auto permission = Draw_Planning_Overlay(288);
    Reset_Plan_Surface();
    goal.origins = 0;
    Draw_Planning_Focus(permission);
    Require(goal.origins == 1 && !Plan_Surface_Empty(), "same hover and highlight project once");
    Reset_Plan_Surface();
    PlayerPtr = &enemy;
    Draw_Planning_Focus(permission);
    PlayerPtr = &owner;
    Require(Plan_Surface_Empty(), "old focus rejected after tactical view change");
    DAT_00AC4BF0 = last;
    compare();
    DAT_00AC4CCC = DAT_00AC4BF0 = nullptr;
    a.CurrentMission = MISSION_WAIT;
    a.PlanningToken->Popped = first->Get_Event(0);
    compare();
    a.CurrentMission = MISSION_GUARD;
    first->LoopBranch.Set_Event(last->Get_Event(0));
    first->LoopBranch.Set_Count(1);
    first->PlanningMembers[0]->Set_Active(true);
    Require(first->Is_Loop_Alone(), "single loop leg");
    compare();
    first->PlanningMembers[0]->Set_Active(false);
    first->LoopBranch.Clear_Count();
    delete b.PlanningToken;
    a.eraseToken = true;
    before = planningTotals;
    draw();
    Require(!a.PlanningToken && !graph.Count() && !heads.Count() && Plan_Surface_Empty() &&
        planningTotals.invalidated == before.invalidated + 1, "token deleted in coordinate getter cancels partial graph");
    a.eraseToken = false;
    draw();
    Require(Plan_Surface_Empty(), "cancelled paths stay gone");
    std::puts("PASS shared branches, loop, popped order, two-pass paint order, hover list and token withdrawal.");

    // The first owner is deliberately late in the native Technos array.
    // Render 16 incoming legs in Technos order, then withdraw two owners.
    PlanningNodeClass* shared = nullptr;
    for (int i = 0; i < 16; ++i) {
        const int offset = (11 + 7*i) % 16;
        auto& actor = crew[2 + offset];
        actor.ObjectClass::Set_Coord({1390 + 9*offset, 1800 - 5*offset, 0});
        shared = add(actor, goal, 788, shared);
    }
    before = planningTotals;
    goal.origins = 0;
    draw();
    Require(goal.origins == 1 && planningTotals.sharedEnds == before.sharedEnds + 16 &&
        planningTotals.memberBuilds == before.memberBuilds + 1 && planningTotals.memberHits == before.memberHits + 15,
        "one group index and one target projection per shared node");
    compare();
    delete crew[13].PlanningToken;
    delete crew[5].PlanningToken;
    goal.ObjectClass::Set_Coord({1772,1564,0});
    before = planningTotals;
    goal.origins = 0;
    draw();
    Require(goal.origins == 1 && planningTotals.sharedEnds == before.sharedEnds + 14 &&
        planningTotals.memberBuilds == before.memberBuilds + 1 && planningTotals.memberHits == before.memberHits + 13,
        "lead removal, ordinal shift and moving destination");
    compare();
    for (int i = 2; i < 18; ++i) delete crew[i].PlanningToken;
    draw();
    Require(!heads.Count() && !graph.Count() && Plan_Surface_Empty(), "shared route clean withdrawal");
    auto hints = std::make_unique<PlanMemberSlots>();
    hints->Reset();
    hints->Offer(1, 99, 4);
    hints->Offer(2, 99 + 2048, 7);
    hints->Offer(1, 99, 8);
    Require(hints->Lookup(1, 99) == 4 && hints->Lookup(2, 99 + 2048) == -1, "collision preserves first owner");
    hints->Reset();
    Require(hints->Lookup(1, 99) == -1, "no member hints between samples");
    for (int when : {1,2,3,4}) {
        auto victim = std::make_unique<Probe>();
        victim->Bind(type, owner);
        victim->CurrentMission = MISSION_MOVE;
        victim->IsSelected = victim->mega = true;
        victim->attack = when == 4;
        victim->withdraw = &victim;
        victim->after = (std::min)(3, when);
        before = planningTotals;
        draw();
        Require(!victim && Plan_Surface_Empty() && planningTotals.invalidated == before.invalidated + 1,
            "withdrawn during mission query stops all further native actor access");
    }
    std::puts("PASS 16 ordered incoming routes, shifted members, shared destination and mission callback withdrawal.");

    struct Permission {
        int calls{};
        bool grantFirst{}, grantSecond{};
        HouseClass* viewer{};
        static int32_t __cdecl Check(void* context, const YR_BEventV1* event, YR_BReplyV1* reply) {
            auto& self = *static_cast<Permission*>(context);
            Require(event->kind == YR_B_UI_PLAN_PATHS && self.calls < 2, "separate outline and fill policy");
            reply->value = !self.calls++ ? self.grantFirst : self.grantSecond;
            if (self.viewer && self.calls == 2) PlayerPtr = self.viewer;
            return YR_B_SET;
        }
    } policy;
    b.House = &enemy;
    b.CurrentMission = MISSION_MOVE;
    b.IsSelected = true;
    draw();
    Require(Plan_Surface_Empty(), "enemy route hidden without local permission");
    B::Connecting(true);
    const auto ticket = B::Service()->subscribe(YR_B_UI_OPTION, 0, 31, Permission::Check, &policy);
    B::Connecting(false);
    B::EnableSimulation(true);
    Require(ticket && B::Enabled(YR_B_UI_OPTION), "planning listener");
    for (const bool firstGrant : {false,true}) {
        b.origins = 0;
        policy = {0,firstGrant,!firstGrant};
        draw();
        Require(policy.calls == 2 && b.origins == 1 && !Plan_Surface_Empty(), "permissions resampled independently");
    }
    policy = {0,false,true,&enemy};
    draw();
    Require(policy.calls == 2 && PlayerPtr == &enemy && Plan_Surface_Empty(), "second grant cannot leak into another view");
    PlayerPtr = &owner;
    B::EnableSimulation(false);
    B::Service()->unsubscribe(ticket);
    b.House = &owner;
    b.IsSelected = false;
    a.IsSelected = true;
    a.CurrentMission = MISSION_MOVE;
    a.retire = true;
    draw();
    Require(Plan_Surface_Empty() && !heads.Count(), "world retired in actor projection");
    a.retire = false;
    draw();
    Require(!Plan_Surface_Empty(), "new world repopulates route candidates");
    Draw_Tactical_Markers(map.camera, false, false, nullptr);
    Require(!tacticalMarkers || !tacticalMarkers->Routing(), "leaving planning retires mask maintenance");
    MouseClass::MouseShapes = oldShape;
    VisibleRect = screen;
    Options.IsSidebarOnRight = right;
    Session.Type = session;
    owner.IsHuman = human;
    owner.RemapColorRGB = rgb;
    std::puts("PASS independent route permissions, viewer and world changes, planning exit.");
}

void Check_Navigation(Scene& scene, HouseClass& owner, UnitClass& unit)
{
    using namespace YR::ECS;
    RunningScope running;
    PlanGrid grid(scene.tactical);
    auto& camera = grid.camera;
    auto* table = const_cast<unsigned short*>(static_cast<const unsigned short*>(MouseDrawer->Get_Translate_Table()));
    unsigned short saved[8];
    std::memcpy(saved, table + 1, sizeof(saved));
    const int paths = WaypointPaths.Count();
    const auto previous = owner.SelectedPath;
    const int maximum = std::exchange(Rule->MaxWaypointPathLength, 32);
    const auto slot = owner.New_Waypoint_Path();
    Require(slot == PATH_FIRST && !owner.Paths[slot], "first free path index");
    owner.SelectedPath = slot;
    const Coord a = grid.tiles[0].Center_Coord();
    const Coord b = grid.tiles[1].Center_Coord();
    const Coord c = grid.tiles[6].Center_Coord();
    PathType found{};
    char number = -1;
    Reset_Plan_Surface();
    camera.Draw_Waypoints(false);
    camera.Draw_Waypoints(true);
    Require(owner.Can_Add_Waypoint_To_Path() && !owner.Waypoint_At(a.As_Cell()) &&
        !owner.Select_Waypoint(a) && owner.Can_Place_Waypoint(a.As_Cell()) &&
        !owner.Fetch_Waypoint_Data(nullptr,found,number) && owner.New_Waypoint_Path() == slot &&
        WaypointPaths.Count() == paths && !owner.Paths[slot] && Plan_Surface_Empty() &&
        !std::memcmp(saved, table + 1, sizeof(saved)), "empty path queries cannot register or repaint anything");
    unit.Set_Waypoint_Path(slot, 0);
    Require(unit.CurrentPath == PATH_NONE, "invalid path cleared before use");
    unit.CurrentPath = slot;
    unit.Advance_Waypoint_Path();
    Require(unit.CurrentPath == PATH_NONE, "missing route ends normally");
    owner.Place_Waypoint(a);
    owner.Place_Waypoint(b);
    owner.Place_Waypoint(c);
    auto* route = owner.Paths[slot];
    Require(route && route->Waypoint_Count() == 3 && WaypointPaths.Count() == paths + 1 &&
        owner.Fetch_Waypoint_Data(owner.Waypoint_At(b.As_Cell()), found, number) &&
        found == slot && number == 1 && owner.New_Waypoint_Path() == PathType(1), "one owned route on first write");
    unit.Set_Waypoint_Path(slot, 1);
    Require(unit.CurrentPath == slot && unit.NextWaypoint == 1 && unit.WaypointTargetCell == b.As_Cell(),
        "route command resolves a live target");
    unit.Set_Waypoint_Path(PATH_NONE, 0);
    int projections = 0, emitted = 0;
    WaypointStep::Walk(1500, 62, [&](int i){
        ++projections;
        return WaypointPin{{i,i+5}, i != 62};
    }, [&](const WaypointStep& step) {
        Require(step.number == emitted++ && step.connected && step.next.x == (step.number == 1499 ? 62 : step.number+1),
            "loop keeps the original vertex");
    });
    Require(projections == 1500 && emitted == 1500, "one projection per waypoint including long loops");
    bool pattern[] = {true,true,true,true,true,false,false,false,true,true,true,true,true,false,false,false};
    const auto zero = [] {
        for (int y = 0; y < Height; ++y)
            AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({0,y}), Width, 0);
    };
    PlanSymbols symbols;
    const auto art = std::exchange(MouseClass::MouseShapes, reinterpret_cast<const ShapeSet*>(&symbols.file));
    const int previousAnim = std::exchange(camera.WaypointAnimCounter, 0);
    RGBClass colors[8];
    for (int i = 0; i != 8; ++i) {
        colors[i] = WaypointPalette[i];
        WaypointPalette[i] = RGBClass(128+i,64+i,255-i);
    }
    const int frame = Map.Get_Mouse_Start_Frame(MouseType(60));
    Require(frame >= 0 && frame < symbols.file.Count, "stock waypoint art");
    grid.tiles[1].IsMapped = false;
    auto checkPath = [&](bool shroud) {
        Check_Plan_Replay(scene, unit, [&] {
            if (shroud) zero();
            Map.Update_Waypoint_Color(slot);
            int phase = (0x7fffffff - Frame) % TICKS_PER_SECOND;
            for (int i = 0; i != route->Waypoint_Count(); ++i) {
                auto* wp = route->Get_Waypoint(i);
                Point2D point;
                const bool painted = camera.Coord_To_Pixel(wp->Location, point) && Map.Is_Shrouded(wp->Location) == shroud;
                point.Y += Window.Y;
                if (painted)
                    Draw_Shape(*LogicalSurface, *MouseDrawer, MouseClass::MouseShapes, frame,
                        point - Point2D(0, Window.Y+1), Window, ShapeFlags_Type(SHAPE_CENTER | SHAPE_WIN_REL));
                auto* next = route->Get_Next_Waypoint(wp);
                if (!next) continue;
                Point2D to;
                camera.Coord_To_Pixel(next->Location, to);
                to.Y += Window.Y;
                auto clip = Window;
                if (Clip_Line_To_Rect(point, to, clip)) {
                    if (owner.SelectedPath == slot)
                        phase = LogicalSurface->Draw_Masked_Dashed_Line(point, to, MouseDrawer->Convert_Pixel(3), pattern, phase, shroud);
                    else LogicalSurface->Draw_Masked_Line(point, to, MouseDrawer->Convert_Pixel(3), shroud);
                }
            }
            std::memcpy(table + 1, saved, sizeof(saved));
        }, [&] {
            if (shroud) zero();
            camera.Draw_Waypoints(shroud);
            Require(!std::memcmp(saved, table + 1, sizeof(saved)) && WaypointPaths.Count() == paths + 1,
                "waypoint drawing restores the palette and does not create routes");
        });
    };
    checkPath(false);
    Require(owner.Select_Waypoint(b) && !owner.Can_Add_Waypoint_To_Path(), "select loop entry");
    checkPath(true);
    owner.SelectedPath = PATH_NONE;
    checkPath(false);
    grid.tiles[1].IsMapped = true;
    for (int i = 0; i != 8; ++i) WaypointPalette[i] = colors[i];
    camera.WaypointAnimCounter = previousAnim;
    MouseClass::MouseShapes = art;
    route->Clear();
    owner.Paths[slot] = nullptr;
    delete route;
    owner.SelectedPath = previous;
    Rule->MaxWaypointPathLength = maximum;
    Require(WaypointPaths.Count() == paths, "release only the real path");
    std::puts("PASS empty path queries, first order, missing routes, 1500 vertices, loop, palette and shroud.");

    struct RallySite final : BuildingClass {
        using BuildingClass::BuildingClass;
        mutable int origins{};
        bool withdraw{};
        Coord Center_Coord() const override
        {
            ++origins;
            if (withdraw) const_cast<RallySite*>(this)->ArchiveTarget = nullptr;
            return Coord(1280,1920,0);
        }
    };
    struct RallyTarget final : WalkUnit {
        RallySite* withdraw{};
        mutable int reads{};
        Coord Center_Coord() const override
        {
            ++reads;
            if (withdraw) withdraw->ArchiveTarget = nullptr;
            return Coord(1920,1664,0);
        }
    } dest;
    BuildingTypeClass factory("RALLY");
    factory.ToBuild = RTTI_UNITTYPE;
    RallySite site(&factory, &owner);
    site.IsSelected = true;
    site.IsActive = true;
    site.CurrentMission = MISSION_GUARD;
    site.ArchiveTarget = &dest;
    const auto tint = std::exchange(owner.RemapColorRGB, RGBClass(182,70,50));
    Require(CurrentObject.Count() == 0 && CurrentObject.Add(&site), "selected rally site");
    const auto checkRally = [&](bool shroud) {
        Check_Plan_Replay(scene, unit, [&] {
            if (shroud) zero();
            Point2D start, end;
            camera.Coord_To_Pixel(site.Center_Coord(), start);
            Coord coord = dest.Center_Coord();
            coord.Z = Map.Get_Height_GL(coord);
            if (Map[coord].IsUnderBridge) coord.Z += BRIDGE_LEPTON_HEIGHT;
            camera.Coord_To_Pixel(coord,end);
            start += Point2D(Window.X,Window.Y+2);
            end += Point2D(Window.X,Window.Y+2);
            const int ink = DSurface::Build_Hicolor_Pixel(owner.RemapColorRGB);
            const int shadow = DSurface::Build_Hicolor_Pixel(0,0,0);
            const int phase = (0x7fffffff-Frame) % TICKS_PER_SECOND;
            for (int i = 0; i < 3; ++i) {
                auto clip = Window;
                if (Clip_Line_To_Rect(start,end,clip))
                    LogicalSurface->Draw_Masked_Dashed_Line(start,end,i ? ink : shadow,pattern,phase,shroud);
                --start.Y; --end.Y;
            }
        }, [&] {
            if (shroud) zero();
            dest.reads = site.origins = 0;
            camera.Draw_Rally_Points(shroud);
            Require(site.origins == 1 && dest.reads == 1, "rally endpoint sampled once");
        });
    };
    checkRally(false);
    grid.tiles[1].IsUnderBridge = true;
    checkRally(true);
    grid.tiles[1].IsUnderBridge = false;
    Reset_Plan_Surface();
    dest.reads = site.origins = 0;
    site.CurrentMission = MISSION_DECONSTRUCTION;
    camera.Draw_Rally_Points(false);
    Require(!site.origins && !dest.reads && Plan_Surface_Empty(), "deconstruction hides rally");
    site.CurrentMission = MISSION_GUARD;
    site.withdraw = true;
    camera.Draw_Rally_Points(false);
    Require(site.origins == 1 && !dest.reads && Plan_Surface_Empty(), "site revoked target during origin query");
    site.withdraw = false;
    site.ArchiveTarget = &dest;
    dest.withdraw = &site;
    camera.Draw_Rally_Points(false);
    Require(!site.ArchiveTarget && dest.reads == 1 && Plan_Surface_Empty(), "destination revoked rally during projection");
    site.IsSelected = false;
    CurrentObject.Delete(&site);
    owner.RemapColorRGB = tint;
    std::puts("PASS clipped ground and bridge rallies, both alpha phases, deconstruction and endpoint revocation.");
}
