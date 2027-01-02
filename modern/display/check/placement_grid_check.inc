// SPDX-License-Identifier: GPL-3.0-or-later
// Load a real SHPReference through DisplayClass before the tactical viewport
// exists. Never overwrite an installed theater or an existing fixture.
void Setup_Placement_Map()
{
    namespace fs = std::filesystem;
    const auto base = fs::current_path();
    const auto dir = base / ("test-place-" + std::to_string(GetCurrentProcessId()) + "-" +
        std::to_string(GetTickCount()));
    Require(fs::create_directory(dir), "isolated PLACE fixture directory");
    const auto file = dir / "PLACE.SHP";
    const Shapes shapes(true);
    auto* out = _wfopen(file.c_str(), L"wb");
    Require(out != nullptr, "open PLACE fixture");
    const auto written = std::fwrite(&shapes, 1, sizeof(shapes), out);
    const int closed = std::fclose(out);
    Require(written == sizeof(shapes) && closed == 0, "write PLACE fixture");
    fs::current_path(dir);
    CCToolTip tips(nullptr);
    auto* oldTips = std::exchange(ToolTips, &tips);
    const auto rect = std::exchange(VisibleRect, Rect(0,0,800,600));
    Map.DisplayClass::One_Time();
    VisibleRect = rect;
    ToolTips = oldTips;
    auto* ref = const_cast<SHPStruct*>(static_cast<const SHPStruct*>(FileSystem::LoadFile("PLACE.SHP", false)));
    if (ref) ref->Load();
    fs::current_path(base);
    fs::remove(file);
    fs::remove(dir);
    Require(ref && ref->Get_Count() == shapes.file.Count && ref->GetData(), "placement frame table and pixels");
}

void Check_Placement_Grid(Scene& scene, HouseClass& owner, TechnoClass& unit)
{
    using namespace YR::ECS;
    RunningScope running;
    PlanGrid map(scene.tactical);
    auto& camera = map.camera;
    const Cell origin(8,8);
    const int y = std::exchange(camera.TacPixelY, 195);
    const auto session = std::exchange(Session.Type, GAME_NORMAL);
    const bool human = std::exchange(owner.IsHuman, true);
    const bool active = std::exchange(GameActive, true);
    const int init = std::exchange(ScenarioInit, 1);
    const bool proximity = std::exchange(Map.ProximityCheck, true);
    BuildingTypeClass type("HUDGRID");
    CCINIClass art;
    art.Put_String("HUDGRID", "Foundation", "Custom");
    art.Put_String("HUDGRID", "Foundation.X", "2");
    art.Put_String("HUDGRID", "Foundation.Y", "2");
    art.Put_String("HUDGRID", "Foundation.0", "0,0");
    art.Put_String("HUDGRID", "Foundation.1", "0,1");
    art.Put_String("HUDGRID", "Foundation.2", "1,0");
    type.Read_Foundation(art, "HUDGRID", "HUDGRID");
    Require(type.CustomFoundation != nullptr, "read sparse cursor from art");
    const auto* pending = std::exchange(Map.PendingObject, &type);
    const auto* copy = std::exchange(Map.CurrentBuildingTypeCopy, &type);
    const auto* list = type.Occupy_List(true);
    const Shapes reference(true);
    const auto* shapes = reinterpret_cast<const ShapeSet*>(&reference.file);
    const auto pixel = [&](Cell at) {
        Point2D result;
        camera.Coord_To_Pixel(Coord(at.X * CELL_LEPTON_W, at.Y * CELL_LEPTON_H, 0), result);
        return result;
    };
    // Check the whole-cell shortcut at both sides of the viewport and on
    // the far edge of the addressable grid. Also exercise negative camera X.
    for (int x : {0, 1, 7, 8, 511}) for (int row : {0, 8, 511}) {
        const auto expected = pixel(Cell(x, row));
        const auto actual = PlacementGridView{{camera.TacPixelX,camera.TacPixelY},30,15}.Ground(x,row);
        Require(expected.X == actual.x && expected.Y == actual.y, "whole-cell projection");
    }
    const auto paint = [&](Cell at, int frame, bool zero, bool wall) {
        const auto& cell = Map[at];
        const int lift = 15 * cell.Height;
        const auto flags = ShapeFlags_Type(SHAPE_WIN_REL | SHAPE_CENTER |
            (zero ? SHAPE_ZERO_ALPHA : SHAPE_NONZERO_ALPHA) | (wall ? SHAPE_TRANSLUCENT75 : 0));
        Draw_Shape(*LogicalSurface, *NormalDrawer, shapes, frame, pixel(at) + Point2D(0,-1-lift),
            Window, flags, nullptr, -2 - lift - (!wall && cell.Ramp ? 10 : 0));
    };
    const auto marker = [&](auto&& draw) {
        SpriteLockScope lock(LogicalSurface);
        Require(LogicalSurface->Lock() != nullptr, "lock placement pass");
        SidebarPanelScope markers(SidebarPanelScope::TacticalMarker);
        draw();
        LogicalSurface->Unlock();
    };
    const auto alpha = [] {
        for (int i = 0; i != Height; ++i)
            AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({0,i}), Width/2, 0);
    };
    const Cell east(9,8), south(8,9);
    auto& entry = Map[origin];
    for (auto& tile : map.tiles) {
        tile.IsCursorHere = true;
        tile.Passability = PASSABLE_LAND;
    }
    // A mouse-held preview is local art. A hidden neighbor, water-only
    // legality or a missing product for remap must not suppress it.
    {
        BuildingTypeClass yard("HUDYARD");
        yard.BuildupData = shapes;
        yard.Speed = SPEED_FLOAT;
        YR_PreviewV1 style{};
        style.frame = -1;
        style.remap = 1;
        style.alpha = 50;
        const auto oldFog = Scen->Special.IsFogOfWar;
        Scen->Special.IsFogOfWar = true;
        Map[east].IsFogged = true;
        Map[south].IsMapped = false;
        Point2D anchor;
        Require(camera.Coord_To_Pixel(entry.Center_Coord(), anchor), "yard cursor in viewport");
        for (auto land : {LAND_WATER, LAND_CLEAR}) {
            const auto saved = entry.Land;
            entry.Land = land;
            Check_Plan_Replay(scene, unit, [&] {
                Draw_Shape(*LogicalSurface, *NormalDrawer, shapes, shapes->Get_Count()/2-1, anchor, Window,
                    ShapeFlags_Type(SHAPE_WIN_REL|SHAPE_CENTER|SHAPE_NONZERO_ALPHA|SHAPE_TRANSLUCENT50));
            }, [&] { marker([&] { Draw_Cursor_Image(camera, yard, origin, style); }); });
            entry.Land = saved;
        }
        Reset_Plan_Surface();
        Draw_Cursor_Image(camera, yard, Cell(-1,8), style);
        Require(Plan_Surface_Empty(), "invalid cursor origin is clipped");
        Map[east].IsFogged = false;
        Map[south].IsMapped = true;
        Scen->Special.IsFogOfWar = oldFog;
        yard.BuildupData = nullptr;
    }
    Map[east].Height = 1;
    Map[south].IsFoundationCopyHere = true;
    entry.Ramp = 2;
    Cell start(-1,-1);
    for (const bool legal : {false, true}) {
        Map.ProximityCheck = legal;
        Check_Plan_Replay(scene, unit, [&] {
            alpha();
            for (bool zero : {false, true}) {
                paint(origin, legal ? 0 : 4, zero, false);
                paint(east, legal ? 0 : 2, zero, false);
                paint(south, 1, zero, false);
            }
        }, [&] {
            alpha();
            marker([&] {
                for (bool zero : {false, true})
                    Require(Draw_Placement_Footprint(camera, type, list, origin, zero, start) == legal &&
                        start == Cell(0,0), "sparse cursor validity, corner, and pass");
            });
        });
    }
    Reset_Plan_Surface();
    Require(!Draw_Placement_Footprint(camera, type, nullptr, origin, false, start) && Plan_Surface_Empty(),
        "missing sparse list");
    const Cell missing[]{Cell(1,0), Cell(0,1), REFRESH_EOL};
    Require(!Draw_Placement_Footprint(camera, type, missing, Cell(11,11), false, start), "missing map cells");
    type.Clear_Foundation();
    type.IsGate = true;
    // A gate followed by a non-gate copy cannot share its negative offset.
    const Cell single[]{Cell(0,0), REFRESH_EOL};
    entry.Ramp = 0;
    Map[south].IsFoundationCopyHere = false;
    for (auto& cell : map.tiles) cell.IsCursorHere = false;
    Require(!Draw_Placement_Footprint(camera, type, single, origin, false, start) && start == Cell(-1,-1),
        "gate cursor starts one cell earlier");
    type.IsGate = false;
    entry.IsFoundationCopyHere = true;
    Map[Cell(7,7)].IsFoundationCopyHere = true;
    Check_Plan_Replay(scene, unit, [&] { paint(origin, 1, false, false); }, [&] {
        marker([&] { Draw_Placement_Footprint(camera, type, single, origin, false, start); });
        Require(start == Cell(0,0), "copy resets previous gate offset");
    });
    entry.IsFoundationCopyHere = false;
    Map[Cell(7,7)].IsFoundationCopyHere = false;
    OverlayTypeClass wall("HUDWALL");
    wall.HeapID = OverlayType(4);
    type.ToOverlay = &wall;
    type.ThreatRange = 2 * CELL_LEPTON_W;
    BuildingClass preview(&type, &owner), end(&type, &owner);
    auto* prior = std::exchange(Map.PendingObjectPtr, &preview);
    for (const int kind : {0,1,2}) {
        type.IsLaserFencePost = kind == 0;
        type.IsFirestormWall = kind == 1;
        const auto connect = [&](bool zero) {
            if (kind == 0) camera.Draw_Fence_Placement(zero, origin);
            else if (kind == 1) camera.Draw_Firestorm_Wall_Placement(zero, origin);
            else camera.Draw_Wall_Placement(zero, origin);
        };
        auto endpoint = [&](Cell at, bool set) {
            auto& tile = Map[at];
            tile.OccupierPtr = kind != 2 && set ? &end : nullptr;
            tile.Overlay = kind == 2 && set ? wall.HeapID : OVERLAY_NONE;
            tile.Owner = owner.HeapID;
        };
        const Cell ends[]{Cell(8,6), Cell(10,8), Cell(8,10), Cell(6,8)};
        for (auto at : ends) endpoint(at, true);
        Check_Plan_Replay(scene, unit, [&] {
            alpha();
            for (bool zero : {false, true}) for (Cell at : {Cell(8,7), east, south, Cell(7,8)})
                paint(at, 0, zero, true);
        }, [&] {
            alpha();
            marker([&] { connect(false); connect(true); });
        });
        Reset_Plan_Surface();
        type.ThreatRange = CELL_LEPTON_W;
        connect(false);
        Require(Plan_Surface_Empty(), "range ends before the anchor");
        type.ThreatRange = 2 * CELL_LEPTON_W;
        for (auto at : ends) endpoint(at, false);
        const Cell anchor(11,8);
        endpoint(anchor, true);
        type.ThreatRange = 3 * CELL_LEPTON_W;
        Map[ends[1]].Height = 2;
        Check_Plan_Replay(scene, unit, [&] {
            paint(east, 0, false, true);
            paint(ends[1], 0, false, true);
        }, [&] { marker([&] { connect(false); }); });
        Reset_Plan_Surface();
        auto*& middle = Map.Array[10 + 8*MAP_CELL_W];
        auto* original = std::exchange(middle, nullptr);
        connect(false);
        middle = original;
        Require(Plan_Surface_Empty(), "missing terrain breaks the lane before its anchor");
        Map[ends[1]].Height = 0;
        endpoint(anchor, false);
        type.ThreatRange = 2 * CELL_LEPTON_W;
        endpoint(east, true);
        connect(false);
        Require(Plan_Surface_Empty(), "adjacent anchor adds no tile");
        endpoint(east, false);
        endpoint(ends[1], true);
        if (kind == 0) Map[east].Ramp = 1;
        if (kind == 1) type.IsFirestormWall = false;
        if (kind == 2) Map[ends[1]].Owner = HousesType(int(owner.HeapID) + 1);
        connect(false);
        Require(Plan_Surface_Empty(), "ramp, wrong wall type, or wrong owner");
        Map[east].Ramp = 0;
        endpoint(ends[1], false);
    }
    Map.PendingObjectPtr = nullptr;
    camera.Draw_Fence_Placement(false, origin);
    camera.Draw_Firestorm_Wall_Placement(false, origin);
    camera.Draw_Wall_Placement(false, origin);
    Require(Plan_Surface_Empty(), "cancelled placement has no extension");
    Map.PendingObjectPtr = prior;
    Map.PendingObject = pending;
    Map.CurrentBuildingTypeCopy = copy;
    Map.ProximityCheck = proximity;
    Session.Type = session;
    owner.IsHuman = human;
    ScenarioInit = init;
    GameActive = active;
    camera.TacPixelY = y;
    std::puts("PASS PLACE.SHP sparse, ramp, copy, gate, both alpha passes, four axes and all three auto-extensions.");
}

// Reference draws individual, non-overlapping diamonds on flat ground. It
// derives the four exposed edges from the original occupancy, never from
// the packed cells or the renderer under test.
void Check_Placement_Range(Scene& scene, HouseClass& owner, TechnoClass& unit)
{
    using GameExtensions::BuildRange::DisplayLayer;
    using GridCoverage = GameExtensions::BuildRange::Coverage;
    using namespace YR::ECS;
    RunningScope running;
    PlanGrid map(scene.tactical);
    auto& camera = map.camera;
    camera.TacPixelY = 195;
    GameExtensions::RuleViews::PlacementGrid grid{};
    grid.fill = 1;
    grid.opacity = 43;
    const RGBClass ink[] = {RGBClass(0,215,119), RGBClass(238,184,13), RGBClass(255,37,58)};
    for (int c = 0; c < 3; ++c) {
        grid.colors[c][0] = ink[c].Get_Red();
        grid.colors[c][1] = ink[c].Get_Green();
        grid.colors[c][2] = ink[c].Get_Blue();
        grid.styles[c+1] = c;
    }
    const auto audience = Placement_Audience();
    GridCoverage bounds;
    bounds.w = bounds.h = 4;
    bounds.cells.assign(16, {1,0});
    DisplayLayer layer;
    layer.w = layer.h = 4;
    layer.x = layer.y = 6;
    layer.owner = owner.HeapID;
    layer.audience = audience;
    layer.tiles = {0,1,2,0, 1,1,1,3, 3,1,2,0, 0,1,0,2};
    bounds.cells[15].deny = 1;
    layer.Outline(bounds);
    Require(layer.visible.size() == 10 && layer.boundaries == 5 && !layer.tiles[15],
        "legal cross, occupied, blocked and vetoed range tiles");
    const RangeTile last(511,511,3,15);
    Require(last.X() == 511 && last.Y() == 511 && last.State() == 3 && last.Sides() == 15,
        "far map corner, status and all four sides survive packing");
    int col = -4, interior = 0;
    for (const auto tile : layer.visible) {
        Require(tile.X()-tile.Y() >= col, "range keeps ascending projected columns");
        col = tile.X()-tile.Y();
        if (tile.X() == 1 && tile.Y() == 1) {
            Require(tile.Sides() == 0, "interior legal cell has no dashed outline");
            ++interior;
        }
    }
    Require(interior == 1, "interior not dropped");
    auto paint = [&] { Draw_Range_Cells(camera, *LogicalSurface, Window, layer, grid); };
    auto old = [&] {
        using Pair = std::pair<Point2D,Point2D>;
        std::vector<Pair> sides;
        const auto legal = [&](int x, int y) {
            return unsigned(x) < 4 && unsigned(y) < 4 && layer.tiles[x + 4*y] == GridCoverage::Legal;
        };
        for (int y = 0; y != 4; ++y) for (int x = 0; x != 4; ++x) {
            const auto state = layer.tiles[x + 4*y];
            if (!state) continue;
            const auto& tile = Map[Cell(6+x,6+y)];
            if (tile.Is_Shrouded() || Map.Is_Fogged(tile.Center_Coord())) continue;
            Point2D c;
            camera.Coord_To_Pixel(tile.Center_Coord(),c);
            if (c.X < -30 || c.X > Window.Width+30 || c.Y < -15 || c.Y > Window.Height+15) continue;
            const int color = grid.styles[state];
            if (unsigned(color) < 3) for (int j = -15; j < 15; ++j) {
                const int dx = 30 - std::abs(2*j + 1);
                const auto span = Intersect(Window, Rect(Window.X + c.X - dx, Window.Y + c.Y + j, 2*dx, 1));
                if (span.Is_Valid()) LogicalSurface->Fill_Rect_Trans(span,ink[color],grid.opacity);
            }
            if (state != GridCoverage::Legal) continue;
            const Point2D n(c.X,c.Y-15), e(c.X+30,c.Y), s(c.X,c.Y+15), w(c.X-30,c.Y);
            if (!legal(x-1,y)) sides.emplace_back(w,n);
            if (!legal(x,y-1)) sides.emplace_back(n,e);
            if (!legal(x+1,y)) sides.emplace_back(e,s);
            if (!legal(x,y+1)) sides.emplace_back(s,w);
        }
        for (const auto& [a,b] : sides) {
            const auto d = b-a;
            const auto dash = [&](int t) { return a + Point2D(d.X*t/6,d.Y*t/6); };
            for (int i = 0; i < 6; i += 2)
                LogicalSurface->Draw_Line(Window, dash(i), dash(i+1), DSurface::Build_Hicolor_Pixel(255,255,255));
        }
    };
    Check_Plan_Replay(scene, unit, old, paint);
    grid.styles[GridCoverage::Blocked] = -1;
    grid.styles[GridCoverage::Occupied] = 99;
    camera.TacPixelX += 16;
    Check_Plan_Replay(scene, unit, old, paint);
    grid.styles[GridCoverage::Blocked] = 1;
    grid.styles[GridCoverage::Occupied] = 2;
    Reset_Plan_Surface();
    for (auto& tile : map.tiles) tile.IsMapped = false;
    paint();
    Require(Plan_Surface_Empty(), "shroud hides cached legal and invalid cells");
    for (auto& tile : map.tiles) tile.IsMapped = tile.IsFogged = true;
    Scen->Special.IsFogOfWar = true;
    paint();
    Require(Plan_Surface_Empty(), "fog setting revokes old layer");
    layer.audience = Placement_Audience();
    paint();
    Require(Plan_Surface_Empty(), "fog reapplied without waiting for next classification");
    for (auto& tile : map.tiles) tile.IsFogged = false;
    Check_Plan_Replay(scene, unit, old, paint);
    Reset_Plan_Surface();
    layer.audience.view.fullMap = !layer.audience.view.fullMap;
    paint();
    Require(Plan_Surface_Empty(), "full map permission cannot cross a replay scope");
    layer.audience = Placement_Audience();
    ++layer.owner;
    paint();
    Require(Plan_Surface_Empty(), "stale range owner");
    layer.owner = owner.HeapID;
    RetireWorldViews();
    paint();
    Require(Plan_Surface_Empty(), "retired world cannot submit coverage");
    Scen->Special.IsFogOfWar = audience.fog;

    RangeSweep scratch;
    unsigned fills = 0, dashes = 0;
    auto fill = [&](int, const RangeSpan& span) {
        Require(span.color == 1 && span.left < span.end, "live span only");
        ++fills;
    };
    auto stroke = [&](LinkPixel, LinkPixel) { ++dashes; };
    scratch.Begin(192,100,15,1);
    scratch.Add({60,40},0,15,fill);
    scratch.Begin(128,80,15,1);
    scratch.Add({50,40},1,1,fill);
    scratch.Finish(fill,stroke);
    Require(fills == 30 && dashes == 3, "abandoned frame cannot tint another viewport");
    std::puts("PASS coverage scanlines, exposed sides, scroll, shroud, fog, audience and abandoned frame.");
}
