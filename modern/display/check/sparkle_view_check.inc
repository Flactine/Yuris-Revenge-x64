// SPDX-License-Identifier: GPL-3.0-or-later
// Real map cells, CRT visual RNG, visual lifetime and CPU/GPU pixel ordering.
void Check_Sparkles(Scene& scene, TechnoClass& unit)
{
    using YR::Display::Draw_Terrain_Sparkles;
    using namespace YR::ECS;
    unsigned emitted = 0, chunks = 0;
    auto checkRun = [&](const SparklePoint* points, unsigned count) {
        ++chunks;
        for (unsigned i = 0; i < count; ++i, ++emitted)
            Require(points[i].x == int(emitted) && points[i].color == emitted, "sparkle order");
    };
    SparkleRun run;
    for (int i = 0; i < 149; ++i) run.Emit({i, 0, static_cast<unsigned short>(i)}, checkRun);
    run.Finish(checkRun);
    run.Finish(checkRun);
    Require(emitted == 149 && chunks == 3, "sparkle run has no emitter cap");

    RunningScope running;
    OverlayTypeClass overlay("HUDORE");
    overlay.IsTiberium = true;
    TiberiumClass ore("HUDGOLD");
    ore.Variety = 1;
    ore.Overlay = &overlay;
    ore.CreditValue = 80;
    PlanGrid map(scene.tactical);
    for (auto& tile : map.tiles) {
        tile.ITType = ISOTILE_NONE;
        tile.Land = LAND_CLEAR;
        tile.Overlay = OVERLAY_NONE;
        tile.IsBridgeSurface = false;
        tile.OccupierPtr = nullptr;
        Require(!tile.PixelFX, "sparkle starts idle");
    }
    struct Probe final : BSurface {
        mutable unsigned locks{}, unlocks{};
        bool deny{};
        explicit Probe(int bpp) : BSurface(Area.Width, Area.Height, bpp) {}
        void* Lock(Point2D at = Point2D(0,0)) const override {
            ++locks;
            return deny ? nullptr : BSurface::Lock(at);
        }
        bool Unlock() const override { ++unlocks; return BSurface::Unlock(); }
    } cpu(2), wrong(1);
    Reset_Plan_Surface();
    auto tick = [&](Surface& target, const Rect& clip, unsigned time) {
        Draw_Terrain_Sparkles(map.camera, target, Window, clip, time);
    };
    tick(cpu, Window, 99);
    Require(!cpu.locks && !cpu.unlocks, "empty viewport skips sparkle lock");
    for (int i : {0, 1, 2, 6, 7, 8, 12, 13}) map.tiles[i].Land = LAND_WATER;
    map.tiles[6].Land = LAND_CLEAR;
    map.tiles[6].Overlay = overlay.HeapID;
    map.tiles[6].OverlayData = 1;
    map.tiles[2].IsVisible = false;
    map.tiles[7].IsMapped = false;
    map.tiles[8].OccupierPtr = &unit;
    map.tiles[12].IsBridgeSurface = true;
    map.tiles[13].PixelFX = new PixelFXClass(1);
    map.tiles[13].PixelFX->Phase = 0x2000;
    Require(map.tiles[6].Tiberium_Value() == 160 && map.tiles[7].Is_Shrouded(), "ore and shroud gates");
    tick(wrong, Window, 10);
    Require(!wrong.locks && !map.tiles[0].PixelFX, "skip non RGB565");
    // Top to bottom and then left to right. This is the native rand() order.
    std::srand(3128);
    PixelFXClass first(0), gold(1), second(0), renewed(0);
    const auto next = std::rand();
    std::srand(3128);
    tick(cpu, Rect(0,0,0,0), 0);
    Require(std::rand() == next && !cpu.locks, "visual RNG count and empty clip");
    const auto same = [&](int index, const PixelFXClass& expected) {
        const auto* fx = map.tiles[index].PixelFX;
        Require(fx && fx->Rate == expected.Rate && fx->Life == expected.Life &&
            !fx->Phase && fx->OffsetX == expected.OffsetX && fx->OffsetY == expected.OffsetY &&
            fx->ColorA[0] == expected.ColorA[0], "sparkle RNG order and ore bank");
    };
    same(0, first); same(6, gold); same(1, second); same(13, renewed);
    for (int i : {2, 7, 8, 12}) Require(!map.tiles[i].PixelFX, "skip unavailable water");
    auto& water = *map.tiles[0].PixelFX;
    auto& mineral = *map.tiles[6].PixelFX;
    auto& delayed = *map.tiles[1].PixelFX;
    auto& raised = *map.tiles[13].PixelFX;
    map.tiles[13].Height = 2;
    Require(!map.tiles[13].Is_Shrouded(), "raised sparkle visible");
    auto setup = [&] {
        for (auto* fx : {&water, &mineral, &delayed, &raised}) {
            fx->Set_Offset(0, 0);
            fx->Rate = 8;
            fx->Phase = 0;
            fx->Life = 0;
        }
        mineral.Set_Offset(30,-15); // overlap first emitter, gold must win
        delayed.Life = 1667;
        raised.Set_Offset(3, 4);
    };
    setup();
    tick(cpu, Rect(0,0,0,0), 5000);
    Require(!cpu.locks && !water.Phase && !mineral.Phase && delayed.Life == 667, "expire off-clip, clamp at 1 s");
    setup();
    tick(cpu, Window, 17);
    Require(cpu.locks == 1 && cpu.unlocks == 1 && !cpu.Is_Locked() && water.Phase == 136 &&
        mineral.Phase == 136 && raised.Phase == 136 && delayed.Life == 1650, "one lazy software lock");
    cpu.deny = true;
    tick(cpu, Window, 17);
    Require(cpu.locks == 2 && cpu.unlocks == 1 && !cpu.Is_Locked(), "one attempt and no unmatched unlock");
    const auto center = [&](int i) {
        const auto rect = map.tiles[i].Cell_Render_Rect(false);
        auto* fx = map.tiles[i].PixelFX;
        return Point2D(rect.X + rect.Width / 2 + fx->OffsetX, rect.Y + rect.Height / 2 + fx->OffsetY);
    };
    const auto at = center(0);
    Require(at == center(6) && at != center(13) && Window.Is_Point_Within(at), "sparkle anchors");
    for (const auto& clip : {Window, Rect(at.X, at.Y, 1, 1)}) {
        Check_Plan_Replay(scene, unit, [&] {
            setup();
            for (int i : {0, 6, 1, 13}) {
                auto* fx = map.tiles[i].PixelFX;
                const auto pixel = center(i);
                if (fx->Expire(17) && clip.Is_Point_Within(pixel)) {
                    fx->Update(17);
                    LogicalSurface->Put_Pixel(pixel, DSurface::Build_Hicolor_Pixel(
                        fx->Current[0], fx->Current[1], fx->Current[2]));
                }
            }
        }, [&] {
            setup();
            tick(*LogicalSurface, clip, 17);
            Require(water.Phase == 136 && mineral.Phase == 136 && delayed.Life == 1650 &&
                raised.Phase == (clip.Is_Point_Within(center(13)) ? 136 : 0), "exactly once per visible emitter");
        });
    }
    setup();
    ore.CreditValue = 0;
    tick(*LogicalSurface, Window, 17);
    Require(!mineral.Phase && water.Phase == 136, "zero-value ore rechecked");
    water.Set_Offset(-at.X-1, 0);
    tick(*LogicalSurface, Rect(-10,-10,Width+20,Height+20), 17);
    Require(water.Phase == 136, "intersect clip with physical target");
    map.tiles[8].OccupierPtr = nullptr;
}
