// SPDX-License-Identifier: GPL-3.0-or-later
// Independent previous geometry, same RGB565 primitives as the game.
// Keep camera and frame stable during reference, then move the live camera.
void Check_Tactical_Links(Scene& scene, TechnoClass& unit)
{
    using namespace YR::ECS;
    auto& camera = scene.tactical;
    const int x = std::exchange(camera.TacPixelX, -72);
    const int y = std::exchange(camera.TacPixelY, 155);
    const auto mind = [&](LinkPosition a, LinkPosition b, unsigned phase) {
        return MindLink{a, b, {88, 42, 215}, camera.TacPixelX, camera.TacPixelY, phase};
    };
    const auto high = mind({1500, 1800, -25}, {3150, 2650, 728}, 4);
    const auto across = mind({-256, 4352, 0}, {4352, -256, 0}, 0xfffffffau);
    const auto oldMind = [&](const MindLink& link) {
        const auto& a = link.start;
        const auto& b = link.end;
        auto project = [&](Coord world) {
            Point2D pixel;
            const bool inRange = camera.Coord_To_Pixel(world, pixel);
            if (&link == &across && (world.X == a.x || world.X == b.x))
                Require(!inRange, "both crossing endpoints outside native acceptance");
            pixel.Y += Window.Y;
            return pixel;
        };
        RGBClass tint(link.color.r, link.color.g, link.color.b);
        Coord previous(a.x, a.y, a.z);
        for (auto p : {project(previous), project({b.x, b.y, b.z})})
            CompositeSurface->Fill_Rect(Intersect(Window, Rect(p.X - 2, p.Y - 2, 3, 3)),
                DSurface::Build_Hicolor_Pixel(tint));
        for (int i = 1; i <= 32; ++i) {
            Coord next((a.x * (32-i) + b.x*i) / 32, (a.y * (32-i) + b.y*i) / 32,
                (a.z * (32-i) + b.z*i) / 32);
            const double t = (i - 16) / 16.;
            next.Z += int((1. - t*t) * 512.);
            auto from = project(previous), to = project(next);
            if (Clip_Line_To_Rect(from, to, Window)) {
                auto color = tint;
                const auto phase = ((i - link.phase) * 8) & 0x1f8;
                if (phase > 0 && phase <= 248) color.Adjust(phase, RGBClass(255,255,255));
                CompositeSurface->Draw_Line(from, to, DSurface::Build_Hicolor_Pixel(color));
            }
            previous = next;
        }
    };

    int projects = 0, strokes = 0;
    across.Draw([&](LinkPosition p) { ++projects; return LinkPixel{p.x,p.y}; },
        [](LinkPixel,LinkPixel) {}, [&](LinkPixel,LinkPixel,unsigned) { ++strokes; });
    Require(projects == 33 && strokes == 32, "each control link vertex projects exactly once");

    const HubLink hubs[] = {
        {{-22,78}, {144,20}, -1, 30, 3, true, true, 61},
        {{125,60}, {9,74}, 21, 95, 2, false, true, 63},
        {{8,50}, {59,14}, 12, 5, 1, true, false, 0}
    };
    const auto oldHub = [&](const HubLink& link) {
        Point2D a(link.start.x,link.start.y), b(link.end.x,link.end.y), previous = a;
        const int h = link.height < 0 ? (std::min)(128, (std::abs(b.X-a.X)+std::abs(b.Y-a.Y))/4) : link.height;
        const double top = link.peak/100.;
        for (int i = 1; i <= 32; ++i) {
            const double t = i/32., u = t <= top ? (top-t)/top : (t-top)/(1.-top);
            const Point2D next(a.X + (b.X-a.X)*i/32, a.Y + (b.Y-a.Y)*i/32 - int(h*(1.-u*u)));
            const bool bright = link.pulse && ((i - 1 - int(link.frame/2 % 32) + 32) % 32) < 5;
            if (bright || link.baseline) for (int n = 0; n < link.thickness; ++n) {
                const Point2D offset(0,n-link.thickness/2);
                LogicalSurface->Draw_Line(Window, previous+offset, next+offset,
                    bright ? DSurface::Build_Hicolor_Pixel(200,255,225) : DSurface::Build_Hicolor_Pixel(30,120,75));
            }
            previous = next;
        }
    };
    const AirstrikeLink strikes[] = {
        {{116,74}, {22,22}, {126,251,62}, -71, true},
        {{81,8}, {82,83}, {208,0,0}, -41, false},
        {{-44,43}, {54,28}, {255,12,6}, -93, false}
    };
    const auto oldStrike = [&](const AirstrikeLink& link) {
        Point2D a(link.start.x,link.start.y), b(link.end.x,link.end.y), previous = a;
        RGBClass color(link.color.r,link.color.g,link.color.b);
        if (b.Y < a.Y) {
            const int pixel = link.tinted ? DSurface::Build_Hicolor_Pixel(color) : DSurface::Build_Hicolor_Pixel(255,0,0);
            for (int i : {1,0}) LogicalSurface->Draw_Line(b+Point2D(-2,i), b+Point2D(1,i), pixel);
            for (int i : {-1,0}) LogicalSurface->Draw_Line(b+Point2D(i,-1), b+Point2D(i,2), pixel);
        }
        const auto delta = b-a;
        for (int step = 1; step <= 4; ++step) {
            Point2D next(a.X + delta.X*step/4, a.Y + delta.Y*step/4);
            for (int i : {0,1,-1}) {
                const Point2D offset = std::abs(delta.X) > std::abs(delta.Y) ? Point2D(0,i) : Point2D(i,0);
                Point2D from(previous+offset), to(next+offset);
                CompositeSurface->Draw_Trail_Line(Window, from, to, color,
                    i ? 125 - step*25 : 255 - (step-1)*255/4, link.depth, link.depth);
            }
            previous = next;
        }
    };

    const OrderLink orders[] = {
        {{-8,24},{151,53},0x005f,0xe93a,0,14},
        {{107,95},{4,3},0xcac6,0xcac6,-1,-1},
        {{89,-35},{45,115},0xc217,0x9f3a,-1,0}
    };
    for (unsigned now = 0; now < 1024; ++now) {
        int flash = now & 1023;
        if (flash & 0x200) flash = -1;
        else if (flash & 0x100) flash = (flash ^ 255) & 255;
        Require(OrderLink::Glow(now) == flash && OrderLink::Dash(now) == ((-int(now) >> 5) & 15),
            "original psychic flash and dash cycle");
    }
    Require(OrderLink::Dash(0x80000000u) == 0 && OrderLink::Dash(0xffffffffu) == 0,
        "unsigned timer boundary");
    const auto oldOrder = [&](const OrderLink& order) {
        bool mask[] = {true,true,true,true,true,false,false,false,true,true,true,true,true,false,false,false};
        for (int n = order.shadow < 0 ? 0 : 1; n >= 0; --n) {
            Point2D start(order.start.x, order.start.y + Window.Y + n);
            Point2D end(order.end.x, order.end.y + Window.Y + n);
            for (const auto p : {start,end})
                CompositeSurface->Fill_Rect(Intersect(Window, Rect(-2,-2,3,3)+p), n ? order.shadow : order.pins);
            if (Clip_Line_To_Rect(start,end,Window)) {
                if (n || order.offset < 0) CompositeSurface->Draw_Line(start,end,n ? order.shadow : order.ink);
                else CompositeSurface->Draw_Masked_Dashed_Line(start,end,order.ink,mask,order.offset,false);
            }
        }
    };

    const auto reset = [&] {
        batch.frameActive = false;
        Clear_Batch();
        LogicalSurface->Fill(Background);
        for (int row = 0; row < Height; ++row) {
            DepthBuffer->Set(DepthBuffer->Get_Buffer_Offset({0,row}), Width, 0xffff);
            AlphaBuffer->Set(AlphaBuffer->Get_Buffer_Offset({0,row}), Width, 127);
        }
    };
    Pixels expected, actual;
    reset();
    oldMind(across);
    Read(*LogicalSurface, expected);
    Require(std::any_of(expected.begin(), expected.end(), [](unsigned p) { return (p&65535) != Background; }),
        "crossing arc paints with both endpoints outside");
    oldMind(high);
    for (const auto& hub : hubs) oldHub(hub);
    for (const auto& strike : strikes) oldStrike(strike);
    for (const auto& order : orders) oldOrder(order);
    Read(*LogicalSurface, expected);
    camera.TacPixelX += 400;
    camera.TacPixelY -= 200;
    for (bool capture : {false,true}) {
        reset();
        batch.frameActive = capture;
        localLights.Begin(unsigned(Frame));
        {
            PrimitiveBatchScope primitives(LogicalSurface);
            SubmitMindLink(across,*CompositeSurface,Window);
            SubmitMindLink(high,*CompositeSurface,Window);
            for (const auto& hub : hubs) SubmitHubLink(hub,*LogicalSurface,Window);
            for (const auto& strike : strikes) SubmitAirstrikeLink(strike,*CompositeSurface,Window);
            for (const auto& order : orders) SubmitOrderLink(order,*CompositeSurface,Window);
        }
        if (capture) {
            Require(!batch.pending.empty(), "link commands reached the raster queue");
            {
                SpriteCopyScope copy(VisibleSurface, Area, LogicalSurface, Area);
                Require(copy.Copy_Visible_Base(), "link base copy");
                copy.Commit();
            }
            Require(published.commands.size() == batch.pending.size(), "link command publication");
            scene.Render(expected,unit);
            Flush_Sprite_Batch();
        }
        Read(*LogicalSurface,actual);
        Compare(expected,actual.data(),capture ? "link replay" : "link software");
    }
    batch.frameActive = false;
    Clear_Batch();
    camera.TacPixelX = x;
    camera.TacPixelY = y;
    std::puts("PASS order pins, shadow, masked dash, 1024 timer phases and timer wrap.");
    std::puts("PASS 33 control projections, offscreen arc, hub pulses and airstrike RGB565/depth replay.");
}

// Use live navigation targets and an actual bridge cell. Destinations may
// change synchronously while the engine queries their virtual coordinates.
void Check_Order_Endpoints(Tactical& camera, HouseClass& owner, UnitTypeClass& kind, BuildingTypeClass& site)
{
    struct Mover final : WalkUnit {
        mutable int turrets{};
        bool cancelAttack{};
        Coord Turret_Coord(int) const override
        {
            ++turrets;
            if (cancelAttack) const_cast<Mover*>(this)->TarCom = nullptr;
            return PositionCoord;
        }
        ~Mover() override { House = nullptr; Class = nullptr; }
    } actor;
    struct Goal final : WalkUnit {
        Mover* actor{};
        mutable int reads{};
        enum Mode { Stable, Revoke, Route, Transfer } mode{};
        HouseClass* recipient{};
        Coord Center_Coord() const override
        {
            ++reads;
            if (mode == Revoke) actor->NavCom = nullptr;
            if (mode == Route) actor->RouteQueue.Clear();
            if (mode == Transfer) actor->House = recipient;
            return PositionCoord;
        }
        ~Goal() override { House = nullptr; Class = nullptr; }
    } nav, waypoint;
    struct Objective final : BuildingClass {
        using BuildingClass::BuildingClass;
        mutable int reads{};
        Coord Target_Coord() const override { ++reads; return Coord(1920,1664,110); }
    } objective(&site,&owner);
    HouseClass enemy(owner.Class);
    const int x = std::exchange(camera.TacPixelX, -72);
    const int y = std::exchange(camera.TacPixelY, 134);
    const auto saved = std::exchange(Map.PlayRect, Rect(0,0,8,12));
    const auto remap = std::exchange(owner.RemapColorRGB,RGBClass(10,214,241));
    CellClass plain, bridge;
    plain.CellID = Cell(6,6);
    bridge.CellID = Cell(7,6);
    plain.Height = bridge.Height = 0;
    plain.Ramp = bridge.Ramp = 0;
    plain.IsUnderBridge = false;
    bridge.IsUnderBridge = true;
    auto& first = Map.Array[6+6*MAP_CELL_W];
    auto& second = Map.Array[7+6*MAP_CELL_W];
    auto* one = std::exchange(first,&plain);
    auto* two = std::exchange(second,&bridge);

    actor.House = nav.House = waypoint.House = &owner;
    actor.Class = nav.Class = waypoint.Class = &kind;
    nav.actor = waypoint.actor = &actor;
    nav.recipient = &enemy;
    actor.ObjectClass::Set_Coord({1500,1800,0});
    nav.ObjectClass::Set_Coord({1664,1664,0});
    waypoint.ObjectClass::Set_Coord({1920,1664,0});
    Require(Map.In_Radar(bridge.CellID) && &Map[waypoint.PositionCoord] == &bridge, "navigation bridge cell");
    actor.NavCom = &nav;
    const auto painted = [](Coord p) {
        Point2D at;
        TacticalMap->Coord_To_Pixel(p,at);
        at.Y += Window.Y;
        Require(at.X >= 2 && at.X < Width && at.Y >= 2 && at.Y < Height, "order pin inside surface");
        Pixels image;
        Read(*LogicalSurface,image);
        return (image[(at.Y-1)*Width + at.X-1]&65535) != Background;
    };
    const auto empty = [] {
        Pixels image;
        Read(*LogicalSurface,image);
        return std::all_of(image.begin(),image.end(),[](unsigned pixel){ return (pixel&65535) == Background; });
    };
    LogicalSurface->Fill(Background);
    const auto savedTimer = TechnoClass::ActionLineTimer;
    TechnoClass::ActionLineTimer = 0;
    actor.Draw_Action_Line(false,0);
    Require(!nav.reads && empty(), "expired timer skips endpoint queries");
    actor.Draw_Action_Line(true,0);
    Require(nav.reads == 1 && painted(nav.PositionCoord), "forced navigation uses the order destination");
    LogicalSurface->Fill(Background);
    Require(actor.RouteQueue.Add(&nav) && actor.RouteQueue.Add(&waypoint), "two navigation waypoints");
    const Coord deck(1920,1664,BRIDGE_LEPTON_HEIGHT);
    actor.Draw_Action_Line(true,1);
    Require(nav.reads == 1 && waypoint.reads == 1 && painted(deck) && !painted(waypoint.PositionCoord),
        "last waypoint on bridge for dashed order");
    LogicalSurface->Fill(Background);
    actor.FUN_004DC340();
    Require(waypoint.reads == 2 && painted(deck), "detector shares bridge destination without action timer");
    LogicalSurface->Fill(Background);
    waypoint.mode = Goal::Route;
    actor.Draw_Action_Line(true,0);
    Require(!actor.RouteQueue.Count() && empty(), "route cancelled inside waypoint query");
    nav.mode = Goal::Revoke;
    actor.FUN_004DC340();
    Require(!actor.NavCom && empty(), "detected destination revoked before projection");
    actor.NavCom = &nav;
    nav.mode = Goal::Transfer;
    actor.Draw_Action_Line(true,0);
    Require(actor.House == &enemy && empty(), "capture cancels previous command display");
    actor.House = &owner;
    nav.mode = Goal::Stable;
    actor.TarCom = &objective;
    TechnoClass::ActionLineTimer = 1;
    actor.Draw_Action_Line(false,1);
    Require(actor.turrets == 1 && objective.reads == 1 && painted({1920,1664,110}),
        "attack target overrides movement and bridge elevation");
    LogicalSurface->Fill(Background);
    actor.cancelAttack = true;
    actor.FUN_004DC340();
    Require(!actor.TarCom && actor.turrets == 2 && objective.reads == 1 && empty(),
        "attack cancelled by turret callback does not fall through to navigation");
    actor.NavCom = nullptr;
    TechnoClass::ActionLineTimer = savedTimer;
    first = one;
    second = two;
    Map.PlayRect = saved;
    owner.RemapColorRGB = remap;
    camera.TacPixelX = x;
    camera.TacPixelY = y;
    std::puts("PASS order timer, detected intent, bridge route, attack precedence and cancelled endpoints.");
}
