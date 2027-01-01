// SPDX-License-Identifier: GPL-3.0-or-later
// Raster reference uses the original integer ellipse sizes and two rings.
// No native game assets or changes to the player's INI are required.
void Check_Radial(Scene& scene, HouseClass& owner, UnitTypeClass& mobile, UnitClass& unit)
{
    using namespace YR::ECS;
    RunningScope running;
    PlanGrid grid(scene.tactical);
    const bool wasHuman = owner.IsHuman;
    const auto session = Session.Type;
    Session.Type = GAME_NORMAL;
    owner.IsHuman = true;
    const auto color = RGBClass(209,82,126);
    const auto previousColor = std::exchange(owner.RemapColorRGB, color);
    const auto show = std::exchange(Options.ActionLines, true);
    const auto mode = std::exchange(Map.IsTargettingMode, SuperWeaponType(-1));
    auto* pending = std::exchange(Map.PendingObjectPtr, nullptr);
    const auto zone = std::exchange(Map.ZoneCell, Cell(6,6));
    const Coord origin = Map[Map.ZoneCell].Cell_Coord();
    const RGBClass black(0,0,0);
    {
        // Simulate the synchronous extension boundary. The owner may be
        // erased and recreated at exactly the same address during adjust().
        using Cache = BuildingIndex::RingPreview;
        std::optional<Cache> store(std::in_place);
        auto resolve = [&] { return store ? &*store : nullptr; };
        auto offer = [&](std::uint64_t key) {
            Require(key && store->collecting == key, "live enhancement query");
            store->rings.push_back({origin,3});
            return true;
        };
        const Cell at(6,6);
        int calls = 0;
        auto read = [&](std::uint64_t key) {
            ++calls;
            offer(key);
            Require(Cache::Collect(*store, 2, at, 1, resolve, offer).empty(),
                "nested callback cannot see partial rings");
            return true;
        };
        Require(Cache::Collect(*store, 2, at, 1, resolve, read).size() == 1 &&
            Cache::Collect(*store, 2, at, 1, resolve, read).size() == 1 && calls == 1,
            "stable enhancer hit avoids adjust");
        Require(Cache::Collect(*store, 3, at, 1, resolve, [&](std::uint64_t key) {
            offer(key);
            store->revision = 0; // source removed or lost power
            return true;
        }).empty() && store->rings.empty(), "source removed during enhancement");
        Require(Cache::Collect(*store, 3, at, 1, resolve, [&](std::uint64_t key) {
            offer(key);
            store.emplace();
            auto current = Cache::Collect(*store, 3, at, 1, resolve, offer);
            Require(current.size() == 1, "recreated owner builds independent result");
            return true;
        }).empty() && store->Ready(3, at, 1), "old call cannot republish same-address owner");
        Require(Cache::Collect(*store, 3, at, 2, resolve, [&](std::uint64_t key) {
            offer(key);
            return false;
        }).empty() && !store->Ready(3, at, 2), "rules withdrawn during collection");
        Require(Cache::Collect(*store, 3, at, 2, resolve, [&](std::uint64_t key) {
            offer(key);
            store.reset();
            return true;
        }).empty(), "removed owner never dereferenced");
    }
    auto paint = [&](Coord world, int radius, RGBClass tint, bool shade = true) {
        Point2D p;
        scene.tactical.Coord_To_Pixel(world, p);
        p += TacticalRect.TopLeft;
        if (!Intersect(Rect(p.X-radius,p.Y-radius/2,2*radius,radius), TacticalRect).Is_Valid()) return;
        if (shade) tint.Adjust(50, black);
        const auto ink = DSurface::Build_Hicolor_Pixel(tint);
        LogicalSurface->Draw_Ellipse(p, radius, radius/2, TacticalRect, ink);
        LogicalSurface->Draw_Ellipse(p, radius-1, radius/2-1, TacticalRect, ink);
    };
    const auto pixels = [](float radius) { return int((double(radius) + 0.5) / fastmath::sqrt(2.0) * 60); };
    const auto draw = [&] {
        RadialPulses pulses;
        Draw_Radial_Views(pulses);
    };
    Require(!CurrentObject.Count() && !owner.Buildings.Count(), "radial starts without a roster");
    mobile.RadialIndicatorRadius = 1;
    mobile.IsHasRadialIndicator = true;
    unit.PositionCoord = origin;
    unit.IsSelected = true;
    unit.Deactivated = false;
    Require(CurrentObject.Add(&unit), "selected mobile ring");
    Options.ActionLines = false;
    Check_Plan_Replay(scene, unit, [&] { paint(unit.Center_Coord(), pixels(1), color); }, draw);
    mobile.RadialIndicatorRadius = -1;
    mobile.GapGenerator = true;
    mobile.GapRadiusInCells = 1;
    Check_Plan_Replay(scene, unit, [&] { paint(unit.Center_Coord(), pixels(1), color); }, draw);
    Reset_Plan_Surface();
    unit.Deactivated = true;
    draw();
    Require(Plan_Surface_Empty(), "inactive mobile has no range overlay");
    unit.Deactivated = false;
    unit.IsSelected = false;
    CurrentObject.Delete(&unit);

    Options.ActionLines = true;
    BuildingTypeClass type("HUDBEAM"), other("HUDNOTBEAM");
    type.RadialIndicatorRadius = other.RadialIndicatorRadius = 1;
    type.IsHasRadialIndicator = true;
    type.ConcentricRadialIndicator = false;
    struct Site final : BuildingClass {
        Site(BuildingTypeClass& type, HouseClass& owner, int n, std::vector<int>& order) :
            BuildingClass(&type, &owner), id(n), order(order) {
            IsActive = IsOn = true;
            PositionCoord = Coord(Cell(7,6));
        }
        const int id;
        std::vector<int>& order;
        mutable int centers{};
        BuildingClass* withdraw{};
        bool paint{}, revoke{};
        Coord Center_Coord() const override {
            ++centers;
            if (revoke) const_cast<Site*>(this)->IsOn = false;
            return PositionCoord;
        }
        void Draw_Radial_Indicator(DWORD selected) override {
            Require(!selected, "placement calls the non-sweeping form");
            order.push_back(id);
            if (withdraw) House->Buildings.Delete(withdraw);
            if (paint) BuildingClass::Draw_Radial_Indicator(selected);
        }
    };
    std::vector<int> order;
    Site placement(type,owner,0,order), west(type,owner,1,order), east(type,owner,2,order);
    Site distant(type,owner,3,order), off(type,owner,4,order), unrelated(other,owner,5,order);
    east.PositionCoord = Coord(Cell(7,7)); // truncated sqrt(2) ties the axial site
    distant.PositionCoord = Coord(Cell(9,6));
    off.PositionCoord = origin;
    unrelated.PositionCoord = origin;
    off.IsActive = false;
    auto& list = owner.Buildings;
    for (auto* site : {&distant,&west,&unrelated,&off,&placement,&east}) Require(list.Add(site), "radial member");
    Map.PendingObjectPtr = &placement;
    const auto round = [&] {
        order.clear();
        Reset_Plan_Surface();
        draw();
        return order;
    };
    Require(round() == std::vector<int>({1,2}) && distant.centers == 1 && west.centers == 1 &&
        east.centers == 1 && !off.centers && !unrelated.centers && !placement.centers,
        "one pass in physical house order, skip unrelated slots");
    west.paint = east.paint = true;
    Check_Plan_Replay(scene, unit, [&] {
        RGBClass tint = color;
        tint.Adjust(10, black);
        paint(origin, pixels(1), tint);
        paint(west.PositionCoord, pixels(1), color);
        paint(east.PositionCoord, pixels(1), color);
    }, draw);
    west.paint = east.paint = false;
    off.IsActive = true;
    Require(round() == std::vector<int>({4}), "live active flag");
    off.IsActive = false;
    unrelated.Class = &type;
    BuildingIndex::RadarTypeChanged(owner, other, type);
    Require(round() == std::vector<int>({5}), "conversion without a roster edit");
    unrelated.Class = &other;
    BuildingIndex::RadarTypeChanged(owner, type, other);
    Require(round() == std::vector<int>({1,2}), "converted site retired from placement");
    Require(list.Replace(1, &unrelated) && round() == std::vector<int>({2}), "same-count replacement");
    Require(list.Replace(1, &west) && round() == std::vector<int>({1,2}), "slot restored");
    west.withdraw = &east;
    Require(round() == std::vector<int>({1}) && list.Count() == 5, "withdraw second winner during callback");
    west.withdraw = nullptr;
    Require(list.Add(&east) && round() == std::vector<int>({1,2}), "append on next query");
    west.IsActive = east.IsActive = false;
    Require(round().empty(), "beyond twice the range");
    distant.PositionCoord = Coord(Cell(8,6));
    Require(round() == std::vector<int>({3}), "include exactly twice the range");
    west.IsActive = east.IsActive = true;
    list.Clear();
    std::array<std::unique_ptr<Site>,11> crowd;
    for (int i = 0; i != int(crowd.size()); ++i) {
        crowd[i] = std::make_unique<Site>(type, owner, i+1, order);
        Require(list.Add(crowd[i].get()), "wide tie");
    }
    Require(round() == std::vector<int>({1,2,3,4,5,6,7,8,9,10,11}), "no inline winner cap");
    crowd.back()->PositionCoord = origin;
    Require(round() == std::vector<int>({11}), "nearer winner after inline overflow");
    Map.PendingObjectPtr = &unrelated;
    Require(round().empty(), "switch placement type");
    Map.PendingObjectPtr = &placement;
    Require(round() == std::vector<int>({11}), "restore placement type");
    list.Clear();
    Map.PendingObjectPtr = nullptr;
    Reset_Plan_Surface();
    west.revoke = true;
    west.BuildingClass::Draw_Radial_Indicator(0);
    Require(Plan_Surface_Empty(), "ring revoked inside center lookup");
    west.revoke = false;
    west.IsOn = true;
    namespace B = GameExtensions::Battle;
    struct Permission {
        BuildingClass& actor;
        int calls{};
        static int32_t __cdecl Check(void* context, const YR_BEventV1*, YR_BReplyV1* reply) {
            auto& p = *static_cast<Permission*>(context);
            ++p.calls;
            p.actor.IsOn = false;
            reply->value = 1;
            return YR_B_SET;
        }
    } policy{west};
    const bool limbo = west.IsInLimbo;
    west.IsInLimbo = false;
    B::Connecting(true);
    const auto ticket = B::Service()->subscribe(YR_B_RING, 0, 31, Permission::Check, &policy);
    B::Connecting(false);
    B::EnableSimulation(true);
    Require(ticket && B::Enabled(YR_B_RING), "ring listener");
    west.centers = 0;
    west.BuildingClass::Draw_Radial_Indicator(0);
    Require(policy.calls == 1 && !west.IsOn && !west.centers && Plan_Surface_Empty(),
        "power withdrawn during extension grant cancels ring before live coordinate access");
    B::EnableSimulation(false);
    B::Service()->unsubscribe(ticket);
    west.IsOn = true;
    west.IsInLimbo = limbo;
    std::puts("PASS enhancer re-entry, owner reuse, rules revocation and in-process ring callback.");
    std::puts("PASS placement ties, eligibility, append, replacement, conversion, removal and 11 winners.");
    // Verify both pulse directions, including the overlap of both rings.
    for (unsigned phase : {98u, 429u, 860u}) {
        const int range = phase == 429 ? 2 : 1;
        Check_Plan_Replay(scene, unit, [&] {
            if (!(phase & 0x200)) {
                auto tint = color;
                if (!(phase & 0x100)) tint.Adjust(~phase & 0xff, RGBClass(255,255,255));
                paint(origin, pixels(float(range)), tint, false);
            }
            const int size = int((pixels(float(range)) * phase) >> 10);
            if (size > 32) paint(origin, size, color, false);
        }, [&] { RadialRaster(origin).Concentric(color, range, phase * 2); });
    }
    SuperWeaponTypeClass sw("RANGECHECK");
    Map.IsTargettingMode = sw.HeapID;
    sw.Range = 1.75f;
    const Coord launch(origin.X + 2 - CELL_LEPTON_W / 2, origin.Y + 2 - CELL_LEPTON_H / 2, origin.Z);
    for (int mult : {0, 4}) {
        sw.LineMultiplier = mult;
        Check_Plan_Replay(scene, unit, [&] {
            if (!mult) {
                auto tint = color;
                tint.Adjust(10, black);
                paint(launch, pixels(1), tint);
                return;
            }
            int shade = 10, step = 10;
            for (int line = 0; line <= mult * sw.Range; ++line) {
                shade += step;
                if (shade >= 100) step = -10;
                else if (shade <= 0) step = 10;
                auto tint = color;
                tint.Adjust(shade, black);
                paint(launch, pixels(float(line) / mult), tint);
            }
        }, draw);
    }
    RadialPulses pulses;
    Reset_Plan_Surface();
    Options.ActionLines = false;
    Draw_Radial_Views(pulses);
    Require(Plan_Surface_Empty() && !pulses.super.level, "hidden super range does not consume pulse");
    Options.ActionLines = true;
    sw.LineMultiplier = 0;
    for (int i = 1; i <= 21; ++i) {
        Draw_Radial_Views(pulses);
        Require(pulses.super.level == (i <= 10 ? i*10 : i <= 20 ? 200-i*10 : 10) &&
            !pulses.placement.level, "independent and reversible phases");
    }
    Map.IsTargettingMode = SuperWeaponType(-1);
    // The four sweep rays must use the captured tick even if the caller's
    // clock changes before rasterization. Unlike the ellipse, their origin
    // is relative to the clipped tactical view.
    int sweepPass = 0;
    const int savedFrame = Frame;
    Frame = 314;
    const int r = pixels(1);
    west.PositionCoord = origin;
    Check_Plan_Replay(scene, unit, [&] {
        paint(origin, r, color);
        Point2D start;
        scene.tactical.Coord_To_Pixel(origin, start);
        const float alpha[] = {0.05f,0.2f,0.4f,1.f};
        for (int i = 0; i != 4; ++i) {
            const double theta = (314 + i) * 0.005;
            Point2D end = start + Point2D(0,-r/2);
            if (i) {
                const double rise = fastmath::tan(theta);
                const double xx = r * r, yy = (r/2)*(r/2);
                const double dx = fastmath::sqrt(1.0 / (rise*rise / yy + 1.0 / xx));
                const double dy = fastmath::sqrt((1.0 - dx*dx/xx) * yy);
                end = start + Point2D(int(-dx), int(-dy));
            }
            auto tint = color;
            LogicalSurface->Draw_Depth_Antialiased_Line(TacticalRect, start, end, tint, -500, -500,
                false, true, true, true, alpha[i]);
        }
    }, [&] {
        if (!sweepPass++) west.BuildingClass::Draw_Radial_Indicator(1);
        else {
            const RadialRaster captured(origin);
            Frame += 300;
            captured.Draw(color, 1, true);
            Frame -= 300;
        }
    });
    Frame = savedFrame;
    std::puts("PASS mobile, concentric, pulsed super range, clipped double ellipse and four sweep rays.");
    Map.ZoneCell = zone;
    Map.IsTargettingMode = mode;
    Map.PendingObjectPtr = pending;
    Options.ActionLines = show;
    owner.RemapColorRGB = previousColor;
    owner.IsHuman = wasHuman;
    Session.Type = session;
}
