// SPDX-License-Identifier: GPL-3.0-or-later
// Build only for present_queue_check --cross-tick. Exercise the production
// simulation/display boundaries without running a scenario or model logic.
#define INCLUDE_COM
#include "../../../src/mainloop.cpp"
#include "game/gpu_sprite_batch.h"
#include "game/gpu_actor_commands.h"
#include "game/terrain_plan.h"
extern Rect TacticalDimensions;
#include "display/lighting_controls.h"
#include "game/ecs/building_view.h"
#include "game/ground_view.h"
#include "game/view_cull.h"
#include "game/engine_scenario.h"
#include "game/ecs/ground_roles.h"
#include "game/ecs/mobile_projection.h"
#include "game/ecs/visible_draw.h"
#include "unit.h"
#include "bullet.h"
#include "vanim.h"
#include "particle.h"
#include "game/render_effect.h"
#include "_rect.h"
#include "building.h"
#include "cell.h"
#include "builtype.h"
#include "house.h"
#include "houstype.h"
#include "frame_observer_probe.h"
#include <string>
#include <functional>
#include <cstdio>
#include <utility>

#define TICK_CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "tick line %d: %s\n", __LINE__, #expr); return false; } } while (false)

namespace {
// Real non-Techno layouts and RTTI, with material drawing replaced by a
// receipt for the existing candidate -> RenderEffectScope handoff.
template<class Base>
struct ProjectionEffect final : Base {
    mutable unsigned centers{}, pre{}, bodies{};
    mutable Point2D underlay{}, body{};
    mutable bool ready{true};
    int delta{};
    bool withdraw{};
    ProjectionEffect() { if (this->ID<=0) this->Create_ID(); }
    Coord Center_Coord() const override {
        ++centers;
        const Coord at=this->PositionCoord+Coord(delta,0,0);
        if (withdraw) Map.Remove(this);
        return at;
    }
    void Draw_Pre_Render(const Point2D& pixel,const Rect&) const override { ++pre; underlay=pixel; }
    bool Render(Rect&,bool,bool) const override {
        ++bodies;
        ready &= YR::Display::RenderEffectScope::Project(this,this->PositionCoord+Coord(delta,0,0),body);
        return true;
    }
    bool At(unsigned pass,Point2D expected) const {
        return ready && pre==pass && bodies==pass && underlay==expected && body==expected;
    }
};

// The viewport, slot numbers and counts deliberately stay identical across
// transitions. Only the world can tell the old projections from the new.
bool CheckCameraTransitions()
{
    using namespace YR::Display;
    namespace Engine = YR::Common::Engine;
    using YR::Common::Phase;
    using YR::ECS::WorldLifetime;
    auto& sites = YR::ECS::CurrentBuildingView();
    groundView.ForgetCamera();
    sites.Invalidate();
    struct Cleanup {
        ~Cleanup() {
            YR::Display::groundView.ForgetCamera();
            YR::ECS::InvalidateBuildingView();
            YR::Common::Engine::Retire();
        }
    } cleanup;
    const ObjectCamera camera{0, 0, 128, 72};
    const auto view = [&](bool cold, int slot) -> bool {
        int bounds{}, positions{}, found{}, sampled{};
        const bool prepared = groundView.Prepare(GroundView::Minimum, camera,
            [&] { ++bounds; return Rect(0, 0, 128, 72); }, [] { return true; },
            [&](int i, int& x, int& y, int&) { ++sampled; x = y = i == slot ? 1 : 30000; return true; });
        TICK_CHECK(prepared == cold && bounds == int(cold) && (sampled > 0) == cold);
        TICK_CHECK(groundView.Next(0) == slot && groundView.Next(slot + 1) == GroundView::Minimum);
        bool stale{};
        const auto done = sites.Visit({0, 0, 128, 72}, 65,
            [&](int i, int& x, int& y) { ++positions; x = y = 1; return i == slot; },
            [&](int i, int, int, auto&) { ++found; stale |= i != slot; });
        TICK_CHECK(done == 65 && positions == (cold ? 65 : 0) && found == 1 && !stale);
        return true;
    };
    TICK_CHECK(view(true, 0));
    const auto initial = WorldLifetime();
    { Engine::Transition rejected(Phase::Loading); }
    TICK_CHECK(WorldLifetime() == initial && view(false, 0));
    {
        Engine::Transition load(Phase::Loading);
        TICK_CHECK(load.Begin(0) && WorldLifetime() != initial && view(true, 64));
        load.Commit();
    }
    TICK_CHECK(view(false, 64));
    {
        Engine::Transition interrupted(Phase::Loading);
        TICK_CHECK(interrupted.Begin(0) && view(true, 1));
    }
    TICK_CHECK(view(true, 63));
    std::puts("PASS load rejection preserves both views, load start and failure retire identical slots.");

    ReplayView replay;
    auto& target = YR::Spawn::Replay::navigation.target;
    const auto prior = std::exchange(target, Frame + 1);
    const auto beforeGap = WorldLifetime();
    replay.next_preview = timeGetTime() + 60000;
    const bool skipped = !replay.DrawThisTick() && !replay.DrawThisTick();
    target = prior;
    TICK_CHECK(skipped && replay.skipped_draw && WorldLifetime() == beforeGap);
    TICK_CHECK(replay.DrawThisTick() && !replay.skipped_draw && WorldLifetime() == beforeGap + 1 && view(true, 0));
    TICK_CHECK(replay.DrawThisTick() && WorldLifetime() == beforeGap + 1 && view(false, 0));
    target = Frame + 2;
    replay.next_preview = timeGetTime() + 60000;
    TICK_CHECK(!replay.DrawThisTick());
    replay.Change(ReplayView::Action::Pause, 128, true);
    TICK_CHECK(replay.paused && !replay.skipped_draw && target == -1 && WorldLifetime() == beforeGap + 2);
    TICK_CHECK(replay.DrawThisTick() && WorldLifetime() == beforeGap + 2 && view(true, 62));
    target = prior;
    std::puts("PASS actual replay gaps retire both views once on arrival or pause and reuse only the new world.");
    return true;
}

bool CheckBuildingCamera(const std::function<bool()>& publish)
{
    using namespace YR::Display;
    GameActive = false;
    RulesClass rules;
    Rule = &rules;
    Map.MapClass::One_Time();
    Tactical tactical;
    TacticalRect = Rect(0, 0, 128, 72);
    DrawShapeShadows = false;
    HouseTypeClass country("CAMERA");
    BuildingTypeClass type("PROBE");
    HouseClass owner(&country);
    PlayerPtr = &owner;
    BuildingClass nearSite(&type, &owner), farSite(&type, &owner);
    auto& ground = DisplayClass::Layer[LAYER_GROUND];
    TICK_CHECK(!ground.Count());
    UnitClass distant;
    struct MovingUnit final : UnitClass {
        MovingUnit() : UnitClass(nullptr, nullptr) {}
        bool Limbo() override { return true; }
        mutable unsigned pre{}, bodies{}, post{};
        mutable Point2D underlay{}, body{}, marker{};
        mutable bool ready{true};
        int delta{};
        Coord Center_Coord() const override { return PositionCoord + Coord(delta, 0, 0); }
        Coord Destination_Coord(TechnoClass*) const override { return Center_Coord(); }
        void Draw_Pre_Render(const Point2D& pixel, const Rect&) const override { ++pre; underlay = pixel; }
        bool Render(Rect&, bool, bool) const override {
            ++bodies;
            if (const auto* record = YR::ECS::visibleDrawInput) body = {record->pixelX, record->pixelY};
            else ready = false;
            return true;
        }
        void Draw_Post_Render(const Point2D& pixel, const Rect&) const override { ++post; marker = pixel; }
        bool At(unsigned pass, Point2D expected) const {
            return ready && pre == pass && bodies == pass && post == pass &&
                underlay == expected && body == expected && marker == expected;
        }
    } marked;
    struct Reset {
        UnitClass& distant;
        UnitClass& marked;
        BuildingClass& a;
        BuildingClass& b;
        ~Reset() {
            GameActive = false;
            DisplayClass::Layer[LAYER_GROUND].Clear();
            groundView.Reset();
            YR::ECS::ClearGroundRoles();
            Tactical::DirtyAreas.Clear();
            a.Layer = b.Layer = LAYER_NONE;
            distant.Layer = marked.Layer = LAYER_NONE;
            a.IsDown = b.IsDown = false;
            PlayerPtr = nullptr;
            Tactical::SelectableObjects[0] = {};
        }
    } reset{distant, marked, nearSite, farSite};
    // A live slot between two distant runs must reach Draw_Objects.
    // Neither the front nor the back of the layer implies its visibility.
    distant.Layer = marked.Layer = LAYER_GROUND;
    distant.IsVisible = false;
    marked.IsVisible = true;
    distant.PositionCoord = Coord(30000, 30000, 0);
    marked.PositionCoord = Coord(32000, 32000, 0);
    constexpr int live = GroundView::Minimum / 2;
    for (int i = 0; i <= GroundView::Minimum; ++i)
        TICK_CHECK(ground.Submit(i == live ? &marked : &distant, false));
    nearSite.PositionCoord = Coord(256, 256, 0);
    farSite.PositionCoord = Coord(41 * 256, 41 * 256, 0);
    nearSite.IsDown = farSite.IsDown = true;
    type.IsInvisibleInGame = false;
    TICK_CHECK(Buildings.Count() == 2 && nearSite.IsActive && farSite.IsActive);
    GameActive = true;

    const auto prepare = [&](const std::function<bool()>& edit = {}, bool incremental = false) -> bool {
        BattlePresentTail next;
        BattleTick tick(false, &next);
        for (int attempt = 0; !next && attempt < 64; ++attempt) {
            TICK_CHECK(publish());
            {
                YR::PerfHud::BattleDraw draw;
                BattlePresentScope scope(true);
                TICK_CHECK(scope.Local());
                tick.Submit(scope);
            }
            tick.AfterSimulation();
            tick.EndDisplay();
        }
        TICK_CHECK(next && !next.HasPreparationTime());
        {
            BattlePresentScope scope(true, &next);
            TICK_CHECK(scope.Local() && next.HasPreparationTime());
            if (edit) TICK_CHECK(Sprite_Raster_In_Flight() && edit());
            tick.BeforeScene(scope, incremental);
            TICK_CHECK(!next && !next.HasPreparationTime() && !Sprite_Raster_In_Flight() && !tactical.SelectableCount);
        }
        return true;
    };
    // Supply the two redraw states passed by Main_Battle_Loop after input.
    // This case has no retained terrain, so only an incremental camera move
    // can reach the pan source check, which must decline the missing pair.
    {
        const auto saved = TacticalDimensions;
        TacticalDimensions = TacticalRect;
        const auto before = terrainPanTotals;
        tactical.LastTacPixelX = tactical.TacPixelX;
        tactical.LastTacPixelY = tactical.TacPixelY;
        TICK_CHECK(prepare({}, true));
        tactical.TacPixelX -= 8;
        TICK_CHECK(prepare({}, false) && terrainPanTotals.requested == before.requested);
        TICK_CHECK(prepare({}, true) && terrainPanTotals.requested == before.requested + 1 &&
            terrainPanTotals.unavailable == before.unavailable + 1);
        TICK_CHECK(terrainPlan<Rect> && terrainPlan<Rect>->Preparing_Pan() &&
            terrainPlan<Rect>->Geometry().destination.X == 8);
        terrainPlan<Rect>->Reset();
        tactical.TacPixelX += 8;
        TacticalDimensions = saved;
        std::puts("PASS BattleTick::BeforeScene accepts incremental camera pan only, full redraw and stationary camera skip, unavailable retained terrain falls back.");
    }
    TICK_CHECK(prepare());
    TICK_CHECK(groundView.Next(0) == live && groundView.Next(live + 1) == ground.Count() && marked.IsVisible);
    const auto& roles = YR::ECS::groundRoles;
    TICK_CHECK(roles && roles->Matches(ground.Count()) && roles->Building(0) == ground.Count());
    TICK_CHECK(roles->Terrain(ground.Count() - 1) == -1);
    {
        struct CustomOrigin final : BuildingClass {
            using BuildingClass::BuildingClass;
            mutable int queries{};
            Coord Render_Coord() const override { ++queries; return PositionCoord + Coord(256, 0, 0); }
        } custom(&type, &owner);
        custom.PositionCoord = nearSite.PositionCoord;
        custom.IsDown = true;
        const auto oldFar = farSite.PositionCoord;
        const auto oldSun = sunLight.shadows;
        farSite.PositionCoord = Coord(20 * 256, 20 * 256, 0);
        sunLight.shadows = DrawShapeShadows = true;
        auto& sites = YR::ECS::CurrentBuildingView();
        sites.Invalidate();
        TICK_CHECK(prepare());
        int ready{}, fallback{}, samples{}, late{};
        const auto inspect = [&](bool expected) {
            bool valid = true;
            const auto count = sites.Visit({-544, -400, 672, 472}, Buildings.Count(),
                [&](int, int&, int&) { ++samples; return false; },
                [&](int i, int, int, auto& origin) {
                    if (!i) {
                        valid &= origin.ready == expected;
                        if (origin.ready) {
                            ++ready;
                            const Coord anchor = nearSite.PositionCoord - Coord(CELL_LEPTON/2, CELL_LEPTON/2, 0);
                            const auto pixel = tactical.Coord_To_Pixel_Absolute(anchor);
                            const auto cached = origin.Absolute(anchor, [&](const Coord& at) {
                                ++late; return tactical.Coord_To_Pixel_Absolute(at);
                            });
                            valid &= cached.X == pixel.X && cached.Y == pixel.Y;
                        }
                    } else {
                        valid &= !origin.ready;
                        ++fallback;
                    }
                });
            return valid && count == Buildings.Count();
        };
        // Far lies in the cache travel margin, but outside the requested
        // shadow area. The subtype must not execute its virtual origin.
        TICK_CHECK(inspect(true) && ready == 1 && fallback == 2 && !samples && !late && !custom.queries);
        DrawShapeShadows = false;
        sites.Invalidate();
        TICK_CHECK(prepare() && inspect(false) && !custom.queries);
        custom.IsDown = false;
        farSite.PositionCoord = oldFar;
        sunLight.shadows = oldSun;
        sites.Invalidate();
        std::puts("PASS real cross-tick native shadow origin; subtype, travel margin and disabled shadows stay cold.");
    }
    tactical.Draw_Objects(true);
    TICK_CHECK(!marked.IsVisible && groundView.Next(0) == ground.Count());

    // Keep both the layer and its native count stable. Only the camera
    // changes. Never draw the dummy units while they are in the viewport.
    const auto viewport = TacticalRect;
    tactical.TacPixelY = 3500;
    TICK_CHECK(prepare() && !groundView.Populated() && groundView.Contains(30000, 30000));
    tactical.TacPixelY = 2800;
    TICK_CHECK(prepare() && groundView.Next(0) == ground.Count());
    TacticalRect = Rect(0, 0, 512, 288);
    TICK_CHECK(prepare() && !groundView.Populated() && groundView.Contains(30000, 30000));
    TacticalRect = viewport;
    tactical.TacPixelY = 0;
    tactical.Draw_Objects(true);
    TICK_CHECK(groundView.Next(0) == ground.Count());
    auto& tx = tactical.PixelToCoordMatrix[0].W;
    auto& ty = tactical.PixelToCoordMatrix[1].W;
    const auto oldX = std::exchange(tx, 30000.0f);
    const auto oldY = std::exchange(ty, 30000.0f);
    TICK_CHECK(prepare() && !groundView.Populated() && groundView.Contains(30000, 30000));
    tx = oldX;
    ty = oldY;
    tactical.Draw_Objects(true);
    TICK_CHECK(groundView.Next(0) == ground.Count());
    std::puts("PASS real camera jump, viewport resize, projection change and post-preparation camera correction.");
    marked.PositionCoord = Coord(4096, 256, 0);
    TICK_CHECK(groundView.Populated() && !groundView.Contains(4096, 256));
    tactical.Draw_Objects(true);
    TICK_CHECK(groundView.Next(0) == ground.Count());
    marked.PositionCoord = Coord(256, 256, 0);
    TICK_CHECK(groundView.Populated() && groundView.Next(0) == live &&
        groundView.Next(live + 1) == ground.Count());
    std::puts("PASS early offscreen edges, retained movement margin and one-slot real teleport into the viewport.");
    {
        const auto& mobiles = YR::ECS::mobileProjection;
        const auto savedFrame = Frame;
        const auto oldFog = Scen->Special.IsFogOfWar;
        Scen->Special.IsFogOfWar = false;
        marked.IsInLimbo = false;
        marked.IsSelected = false;
        TICK_CHECK(marked.ID > 0 && prepare() && mobiles && !mobiles->Prepared());
        tactical.Draw_Objects(true);
        TICK_CHECK(marked.At(1, {0, 30}) && mobiles->Candidates() == 1 && !mobiles->Reused());
        ++Frame;
        marked.PositionCoord = Coord(512, 256, 0);
        TICK_CHECK(prepare() && mobiles->Prepared() == 1 && !mobiles->Reused() && marked.pre == 1);
        tactical.Draw_Objects(true);
        TICK_CHECK(marked.At(2, {30, 45}) && mobiles->Reused() == 1);
        const auto stats = YR::ECS::mobileProjectionTotals;
        TICK_CHECK(stats.prepared && stats.reused && !stats.reusedCached);
        TICK_CHECK(prepare() && mobiles->Prepared() == 1);
        tactical.Draw_Objects(true);
        TICK_CHECK(marked.At(3, {30, 45}) && mobiles->Reused() == 1);
        TICK_CHECK(YR::ECS::mobileProjectionTotals.reusedCached == stats.reusedCached + 1);
        TICK_CHECK(prepare() && mobiles->Prepared() == 1);
        marked.PositionCoord = Coord(256, 512, 0);
        tactical.Draw_Objects(true);
        TICK_CHECK(marked.At(4, {-30, 45}) && !mobiles->Reused());
        TICK_CHECK(prepare() && mobiles->Prepared() == 1);
        marked.delta = 256;
        tactical.Draw_Objects(true);
        TICK_CHECK(marked.At(5, {0, 60}) && !mobiles->Reused());
        // Keep the virtual center displaced for another complete handoff.
        // A stationary native anchor must reuse its actual center pixel,
        // rather than prepare PositionCoord and then project again at draw.
        const auto offsetStats = YR::ECS::mobileProjectionTotals;
        TICK_CHECK(prepare() && mobiles->Prepared() == 1);
        tactical.Draw_Objects(true);
        TICK_CHECK(marked.At(6, {0, 60}) && mobiles->Reused() == 1);
        TICK_CHECK(YR::ECS::mobileProjectionTotals.cached == offsetStats.cached + 1 &&
            YR::ECS::mobileProjectionTotals.reusedCached == offsetStats.reusedCached + 1);
        marked.delta = 0;
        TICK_CHECK(prepare() && mobiles->Prepared() == 1);
        tactical.TacPixelX += 2;
        tactical.Draw_Objects(true);
        TICK_CHECK(marked.At(7, {-32, 45}) && !mobiles->Reused());
        tactical.TacPixelX -= 2;
        marked.IsInLimbo = true;
        marked.IsVisible = false;
        marked.PositionCoord = Coord(256, 256, 0);
        Scen->Special.IsFogOfWar = oldFog;
        Frame = savedFrame;
        std::puts("PASS moving and stationary cross-tick projection reaches underlay, body and marker; move, virtual center and camera use live pixels.");
    }
    {
        ProjectionEffect<BulletClass> shot;
        ProjectionEffect<VoxelAnimClass> debris;
        ProjectionEffect<ParticleClass> particle;
        ObjectClass* effects[]{&shot,&debris,&particle};
        struct ResetEffects {
            ObjectClass** effects;
            ~ResetEffects() {
                for (int i=0;i<3;++i) {
                    Map.Remove(effects[i]);
                    effects[i]->IsInLimbo=true;
                }
                // Default material-less effect destructors do not enter play.
                GameActive=false;
            }
        } resetEffects{effects};
        TICK_CHECK(!DisplayClass::Layer[LAYER_AIR].Count());
        const auto add=[&](ObjectClass& object) {
            object.PositionCoord=Coord(256,256,0);
            object.IsInLimbo=false;
            object.Layer=LAYER_AIR;
            return DisplayClass::Layer[LAYER_AIR].Submit(&object,false);
        };
        TICK_CHECK(add(shot) && add(debris) && add(particle));
        TICK_CHECK(prepare());
        const auto& plan=YR::ECS::mobileProjection;
        tactical.Draw_Objects(true);
        TICK_CHECK(shot.At(1,{0,30}) && debris.At(1,{0,30}) && particle.At(1,{0,30}));
        TICK_CHECK(plan && plan->EffectCandidates()==3);
        const auto savedFrame=Frame;
        ++Frame;
        for (auto* object:effects) object->PositionCoord=Coord(512,256,0);
        const auto queries=shot.centers+debris.centers+particle.centers;
        TICK_CHECK(prepare() && plan->Prepared()==3);
        TICK_CHECK(shot.centers+debris.centers+particle.centers==queries);
        tactical.Draw_Objects(true);
        TICK_CHECK(shot.At(2,{30,45}) && debris.At(2,{30,45}) && particle.At(2,{30,45}) && plan->Reused()==3);
        TICK_CHECK(prepare() && plan->Prepared()==3);
        particle.delta=256; // Preserve the real center override after staging.
        tactical.Draw_Objects(true);
        TICK_CHECK(shot.At(3,{30,45}) && debris.At(3,{30,45}) && particle.At(3,{60,60}) && plan->Reused()==2);
        TICK_CHECK(prepare() && plan->Prepared()==3);
        shot.withdraw=true; // Center callback withdraws its current occurrence.
        tactical.Draw_Objects(true);
        TICK_CHECK(shot.bodies==3 && debris.At(4,{30,45}) && particle.At(4,{60,60}));
        // Remove advances displayLayerRevision. The neighbors must use
        // live centers without registering their shifted slots under the
        // previous revision. Rebuild on the first stable pass only.
        TICK_CHECK(shot.Layer==LAYER_NONE && !plan->EffectCandidates() && !plan->Reused());
        TICK_CHECK(prepare() && !plan->Prepared());
        tactical.Draw_Objects(true);
        TICK_CHECK(shot.bodies==3 && debris.At(5,{30,45}) && particle.At(5,{60,60}));
        TICK_CHECK(plan->EffectCandidates()==2 && prepare() && plan->Prepared()==2);
        tactical.Draw_Objects(true);
        TICK_CHECK(debris.At(6,{30,45}) && particle.At(6,{60,60}) && plan->Reused()==2);
        Frame=savedFrame;
        // Cleanup runs before effects; restore play after their destructors.
        std::puts("PASS real projectile/debris/particle staged centers, no early virtual calls, live override, withdrawal and ordered neighbors.");
    }
    GameActive=true;
    // The padding actor has multiple actual registrations. Opening only
    // one could hide the rest. Move it back before any rendering.
    TICK_CHECK(groundView.Populated());
    distant.PositionCoord = Coord(256, 256, 0);
    TICK_CHECK(!groundView.Active());
    distant.PositionCoord = Coord(30000, 30000, 0);
    std::puts("PASS ambiguous ground reentry invalidates the remaining real layer exclusions.");
    // Prove that the real boundary prepared the exact native range, but
    // neither a pick nor the decision to display a building was retained.
    int projected{}, candidates{};
    const auto found = YR::ECS::CurrentBuildingView().Visit({0, 0, 128, 72}, Buildings.Count(),
        [&](int, int&, int&) { ++projected; return false; },
        [&](int slot, int x, int y, auto&) { if (!slot && !x && y == 30) ++candidates; });
    TICK_CHECK(found == 2 && !projected && candidates == 1);
    type.IsInvisibleInGame = true;
    tactical.Add_Buildings_To_Selectable(TacticalRect);
    TICK_CHECK(!tactical.SelectableCount);
    type.IsInvisibleInGame = false;
    tactical.Add_Buildings_To_Selectable(TacticalRect);
    TICK_CHECK(tactical.SelectableCount == 1 && Tactical::SelectableObjects[0].Object == &nearSite);
    tactical.SelectableCount = 0;
    tactical.TacPixelY = 1200;
    candidates = 0;
    const auto jumped = YR::ECS::CurrentBuildingView().Visit({0, 1200, 128, 1272}, Buildings.Count(),
        [&](int, int&, int&) { ++projected; return false; },
        [&](int slot, int x, int y, auto&) { if (slot == 1 && !x && y == 1230) ++candidates; });
    TICK_CHECK(jumped == 2 && !projected && candidates == 1);
    tactical.Add_Buildings_To_Selectable(TacticalRect);
    TICK_CHECK(tactical.SelectableCount == 1 && Tactical::SelectableObjects[0].Object == &farSite);
    auto& view = YR::ECS::CurrentBuildingView();
    const auto changes = [&](int row) {
        int samples{}, candidate{};
        bool correct = true;
        const auto visited = view.Visit({0, 1200, 128, 1272}, Buildings.Count(),
            [&](int i, int& x, int& y) {
                correct &= i == row;
                ++samples;
                const auto* site = Buildings[i];
                view.RememberSlot(site->ID, i);
                if (!site->IsDown) return false;
                const auto point = tactical.Coord_To_Pixel_Absolute(site->PositionCoord);
                x = point.X;
                y = point.Y;
                return true;
            }, [&](int i, int x, int y, auto&) {
                ++candidate;
                const auto point = tactical.Coord_To_Pixel_Absolute(farSite.PositionCoord);
                correct &= i == 1 && x == point.X && y == point.Y;
            });
        return visited == Buildings.Count() && samples == int(row >= 0) && correct && candidate == 1;
    };
    GameActive = false;
    {
        BuildingClass queued(&type, &owner);
        TICK_CHECK(Buildings.Count() == 3 && Buildings[2] == &queued && !queued.IsDown && changes(2));
        farSite.PositionCoord = Coord(42 * 256, 42 * 256, 0);
        farSite.PositionCoord = Coord(41 * 256, 41 * 256, 0);
        TICK_CHECK(changes(1));
    }
    TICK_CHECK(Buildings.Count() == 2 && changes(-1));
    GameActive = true;
    std::puts("PASS native construction, two coordinate writes and destruction sampled only 1, 1 and 0 changed slots.");
    farSite.PositionCoord = Coord(2 * 256, 2 * 256, 0);
    tactical.SelectableCount = 0;
    tactical.Add_Buildings_To_Selectable(TacticalRect);
    TICK_CHECK(!tactical.SelectableCount);
    std::puts("PASS real early projections, live building eligibility, camera jump without reprojection and moved building.");

    // During staging an entry may still be present in the native list,
    // yet refuse a placement change. An absolute Z write still takes effect.
    tactical.TacPixelY = 0;
    const Rect pickNear(0, 0, 128, 32);
    TICK_CHECK(nearSite.IsDown && nearSite.IsInLimbo);
    tactical.Add_Buildings_To_Selectable(pickNear);
    TICK_CHECK(tactical.SelectableCount == 1 && Tactical::SelectableObjects[0].Object == &nearSite);
    tactical.SelectableCount = 0;
    nearSite.Height = 4096;
    TICK_CHECK(nearSite.PositionCoord.Z == 4096 && nearSite.IsDown &&
        tactical.Coord_To_Pixel_Absolute(nearSite.PositionCoord).Y < 0);
    tactical.Add_Buildings_To_Selectable(pickNear);
    TICK_CHECK(!tactical.SelectableCount);
    nearSite.Height = 0;
    tactical.Add_Buildings_To_Selectable(pickNear);
    TICK_CHECK(tactical.SelectableCount == 1 && Tactical::SelectableObjects[0].Object == &nearSite);
    tactical.SelectableCount = 0;
    {
        CellClass tile;
        tile.CellID = Cell(1, 1);
        tile.Ramp = 0;
        tile.Height = 4;
        auto& cell = Map.Array[1 + MAP_CELL_W];
        struct RestoreCell {
            CellClass*& slot;
            CellClass* previous;
            ~RestoreCell() { slot = previous; }
        } restore{cell, std::exchange(cell, &tile)};
        nearSite.HeightAGL = 0;
        TICK_CHECK(nearSite.PositionCoord.Z == Map.Get_Height_GL(nearSite.PositionCoord));
        tactical.Add_Buildings_To_Selectable(pickNear);
        TICK_CHECK(!tactical.SelectableCount);
        tile.Height = 0;
        nearSite.HeightAGL = 0;
        tactical.Add_Buildings_To_Selectable(pickNear);
        TICK_CHECK(tactical.SelectableCount == 1 && Tactical::SelectableObjects[0].Object == &nearSite);
        tactical.SelectableCount = 0;
        std::puts("PASS refused lift still reprojects absolute Z and ground-relative height on departure and return.");

        // Successful removal and re-entry without a new native slot.
        // Disable map occupancy only, retaining the real placement code.
        const bool footprint = type.IsFootprint;
        type.IsFootprint = false;
        nearSite.IsInLimbo = false;
        TICK_CHECK(nearSite.Mark(MARK_UP) && !nearSite.IsDown);
        tactical.Add_Buildings_To_Selectable(pickNear);
        TICK_CHECK(!tactical.SelectableCount);
        TICK_CHECK(nearSite.Mark(MARK_DOWN_FORCED) && nearSite.IsDown);
        const auto placed = tactical.Coord_To_Pixel_Absolute(nearSite.PositionCoord);
        const Rect exact(placed.X, placed.Y, 1, 1);
        tactical.Add_Buildings_To_Selectable(exact);
        TICK_CHECK(tactical.SelectableCount == 1 && Tactical::SelectableObjects[0].Object == &nearSite);
        tactical.SelectableCount = 0;
        TICK_CHECK(nearSite.Mark(MARK_UP));
        tile.Height = 4;
        TICK_CHECK(nearSite.Mark(MARK_DOWN_FORCED));
        tactical.Add_Buildings_To_Selectable(exact);
        TICK_CHECK(!tactical.SelectableCount);
        TICK_CHECK(nearSite.Mark(MARK_UP));
        tile.Height = 0;
        TICK_CHECK(nearSite.Mark(MARK_DOWN_FORCED));
        tactical.Add_Buildings_To_Selectable(exact);
        TICK_CHECK(tactical.SelectableCount == 1 && Tactical::SelectableObjects[0].Object == &nearSite);
        tactical.SelectableCount = 0;
        nearSite.IsInLimbo = true;
        nearSite.PositionCoord = Coord(256, 256, 0);
        type.IsFootprint = footprint;
        Tactical::DirtyAreas.Clear();
        std::puts("PASS native MARK_UP and forced re-entry keep the same ordinal and follow the new ground height.");
    }

    // Picking ignores invisible types, but Contains_Selectable_Buildings
    // must keep its distinct live repaint predicate and virtual origin.
    type.IsInvisibleInGame = true;
    tactical.Add_Buildings_To_Selectable(TacticalRect);
    nearSite.IsToDisplay = true;
    farSite.IsToDisplay = false;
    TICK_CHECK(!tactical.SelectableCount && !tactical.Contains_Selectable_Buildings(Rect(0, 0, 128, 14)));
    TICK_CHECK(tactical.Contains_Selectable_Buildings(Rect(0, 0, 128, 15)));
    TICK_CHECK(!tactical.Contains_Selectable_Buildings(Rect(1, 0, 128, 72)));
    nearSite.IsToDisplay = false;
    TICK_CHECK(!tactical.Contains_Selectable_Buildings(TacticalRect));
    GameActive = false;
    {
        struct OffsetSite final : BuildingClass {
            using BuildingClass::BuildingClass;
            mutable int checks{};
            Coord anchor{256, 256, 0};
            Coord Render_Coord() const override { ++checks; return anchor; }
        } custom(&type, &owner);
        custom.PositionCoord = Coord(28000, 28000, 0);
        custom.IsDown = custom.IsToDisplay = true;
        tactical.Add_Buildings_To_Selectable(TacticalRect);
        custom.checks = 0;
        TICK_CHECK(tactical.Contains_Selectable_Buildings(TacticalRect) && custom.checks == 1);
        custom.anchor = Coord(28000, 28000, 0);
        TICK_CHECK(!tactical.Contains_Selectable_Buildings(TacticalRect) && custom.checks == 2);
        custom.IsToDisplay = false;
        TICK_CHECK(!tactical.Contains_Selectable_Buildings(TacticalRect) && custom.checks == 2);
        custom.IsDown = false;
    }
    GameActive = true;
    type.IsInvisibleInGame = false;
    tactical.TacPixelY = 1200;
    std::puts("PASS redraw probe kept the half-cell inclusive edge, live flags and offscreen custom virtual origins.");

    // Role membership follows native indices even after a camera jump nukes
    // the visibility mask. Insert one building into the middle of the order,
    // then move it over a word boundary and remove it through the real map.
    tactical.LastTacPixelY = tactical.TacPixelY;
    farSite.PositionCoord = Coord(31000, 31000, 0);
    Map.Remove(&marked);
    marked.PositionCoord = Coord(32000, 32000, 0);
    TICK_CHECK(marked.Layer == LAYER_NONE && ground.Submit(&marked, true));
    marked.Layer = LAYER_GROUND;
    TICK_CHECK(ground.Submit(&farSite, true));
    farSite.Layer = LAYER_GROUND;
    const int slot = GroundView::Minimum;
    TICK_CHECK(ground[slot] == &farSite && roles->Building(0) == slot);
    farSite.LastRenderCoord = farSite.Render_Coord();
    farSite.LastRenderOffset = {tactical.TacPixelX, tactical.TacPixelY};
    farSite.LastRenderRect = {14, 11, 32, 16};
    farSite.IsToDisplay = false;
    tactical.Register_Dirty_Buildings(TacticalRect);
    TICK_CHECK(!Tactical::DirtyAreas.Count() && roles->Terrain(ground.Count() - 1) == -1);
    farSite.IsToDisplay = true;
    tactical.Register_Dirty_Buildings(TacticalRect);
    TICK_CHECK(!farSite.IsToDisplay && Tactical::DirtyAreas.Count() == 1 &&
        Tactical::DirtyAreas[0].Area == farSite.LastRenderRect);
    farSite.PositionCoord = Coord(2048, 2048, 0);
    ground.Sort();
    TICK_CHECK(ground[slot - 1] == &farSite && roles->Building(0) == slot - 1);
    Map.Remove(&farSite);
    TICK_CHECK(farSite.Layer == LAYER_NONE && roles->Building(0) == ground.Count());
    TICK_CHECK(ground.Submit(&farSite, true));
    farSite.Layer = LAYER_GROUND;
    TICK_CHECK(ground[0] == &farSite && roles->Building(0) == 0);
    Map.Remove(&farSite);
    TICK_CHECK(roles->Building(0) == ground.Count() && roles->Terrain(ground.Count() - 1) == -1);
    std::puts("PASS early role observation, live repaint flags, sorted insertion, adjacent swap across bit 256 and removal.");

    // Unsorted native append preserves every old exclusion and role bit;
    // only the newly appended slot remains unclassified until visited.
    groundView.ForgetCamera();
    const int oldCount = ground.Count();
    TICK_CHECK(groundView.Prepare(oldCount, ObjectCamera{0, 0, 128, 72},
        [] { return Rect(0, 0, 128, 72); }, [] { return true; },
        [](int i, int& x, int& y, int&) { x = y = i ? 30000 : 1; return true; }));
    TICK_CHECK(groundView.Next(0) == 0 && groundView.Next(1) == oldCount && roles->Building(0) == oldCount);
    auto revision = displayLayerRevision;
    TICK_CHECK(ground.Submit(&farSite, false));
    farSite.Layer = LAYER_GROUND;
    TICK_CHECK(displayLayerRevision == revision + 1 && groundView.Matches(oldCount + 1) &&
        groundView.Next(0) == 0 && groundView.Next(1) == oldCount &&
        roles->Matches(oldCount + 1) && roles->Building(0) == oldCount && roles->Terrain(oldCount) == oldCount);
    groundView.Exclude(oldCount);
    roles->Observe(oldCount, true, false);
    revision = displayLayerRevision;
    Map.Remove(&farSite);
    TICK_CHECK(farSite.Layer == LAYER_NONE && displayLayerRevision == revision + 1 &&
        groundView.Matches(oldCount) && groundView.Next(0) == 0 && groundView.Next(1) == oldCount &&
        roles->Matches(oldCount) && roles->Building(0) == oldCount && roles->Terrain(oldCount - 1) == -1);

    struct SortProbe final : UnitClass {
        int key{};
        LayerType target{LAYER_GROUND};
        int Sort_Y() const override { return key; }
        LayerType In_Which_Layer() const override { return target; }
    } first, equal, moving, replacement;
    auto& air = DisplayClass::Layer[LAYER_AIR];
    TICK_CHECK(!air.Count());
    struct ClearAir {
        LayerClass& layer;
        SortProbe& a; SortProbe& b; SortProbe& c; SortProbe& d;
        ~ClearAir() { layer.Clear(); a.Layer = b.Layer = c.Layer = d.Layer = LAYER_NONE; }
    } clearAir{air, first, equal, moving, replacement};
    first.key = equal.key = replacement.key = 10;
    moving.key = 5;
    revision = displayLayerRevision;
    TICK_CHECK(air.Sorted_Add(&first) && air.Sorted_Add(&equal) && air.Sorted_Add(&moving));
    first.Layer = equal.Layer = moving.Layer = LAYER_AIR;
    TICK_CHECK(displayLayerRevision == revision + 3 && air[0] == &moving && air[1] == &first && air[2] == &equal);
    revision = displayLayerRevision;
    air.Sort();
    TICK_CHECK(displayLayerRevision == revision && air[1] == &first && air[2] == &equal);
    moving.key = 20;
    air.Sort();
    TICK_CHECK(displayLayerRevision == revision + 1 && air[0] == &first && air[1] == &equal && air[2] == &moving);
    revision = displayLayerRevision;
    air.Sort();
    TICK_CHECK(displayLayerRevision == revision && air[0] == &first && air[1] == &equal);

    ForegroundSlots<1, 4> foreground;
    TICK_CHECK(foreground.Add(0) == 0);
    foreground.Finish(0, air.Count());
    int captured = air.Count();
    TICK_CHECK(foreground.Get(0, captured) && captured == 1);
    Map.Remove(&first);
    TICK_CHECK(first.Layer == LAYER_NONE && air.Sorted_Add(&replacement));
    replacement.Layer = LAYER_AIR;
    captured = air.Count();
    TICK_CHECK(captured == 3 && displayLayerRevision == revision + 2 && !foreground.Get(0, captured));

    // The same class also backs non-display queues. Their real insertion
    // and swap paths must not revoke an otherwise valid foreground capture.
    LayerClass nonDisplay;
    revision = displayLayerRevision;
    TICK_CHECK(nonDisplay.Submit(&moving, false) && nonDisplay.Sorted_Add(&equal));
    TICK_CHECK(nonDisplay[0] == &equal && nonDisplay[1] == &moving);
    moving.key = 0;
    nonDisplay.Sort();
    TICK_CHECK(nonDisplay[0] == &moving && nonDisplay[1] == &equal && displayLayerRevision == revision);

    SortProbe transferred;
    auto& top = DisplayClass::Layer[LAYER_TOP];
    TICK_CHECK(!top.Count());
    struct ClearTransfer {
        LayerClass& top;
        SortProbe& object;
        ~ClearTransfer() { if (object.Layer != LAYER_NONE) Map.Remove(&object); top.Clear(); }
    } clearTransfer{top, transferred};
    TICK_CHECK(ground.Submit(&transferred, false));
    transferred.Layer = LAYER_GROUND;
    groundView.Exclude(oldCount);
    roles->Observe(oldCount, false, false);
    transferred.target = LAYER_TOP;
    revision = displayLayerRevision;
    tactical.SelectableCount = 0;
    TICK_CHECK(prepare([&]() -> bool {
        Map.Submit(&transferred);
        TICK_CHECK(displayLayerRevision == revision + 2 && transferred.Layer == LAYER_TOP &&
            ground.Count() == oldCount && ground.ID(&transferred) == -1 &&
            top.Count() == 1 && top[0] == &transferred);
        TICK_CHECK(groundView.Matches(oldCount) && groundView.Next(0) == 0 && groundView.Next(1) == oldCount &&
            roles->Matches(oldCount) && roles->Building(0) == oldCount && roles->Terrain(oldCount - 1) == -1);
        return true;
    }));
    TICK_CHECK(top.Count() == 1 && top[0] == &transferred && !Sprite_Raster_In_Flight());
    transferred.target = LAYER_GROUND;
    revision = displayLayerRevision;
    Map.Submit(&transferred);
    TICK_CHECK(displayLayerRevision == revision + 2 && transferred.Layer == LAYER_GROUND && !top.Count() &&
        ground.Count() == oldCount + 1 && ground.ID(&transferred) == 0 && roles->Building(0) == 0);
    Map.Remove(&transferred);
    TICK_CHECK(ground.Count() == oldCount && roles->Building(0) == oldCount);
    std::puts("PASS real unsorted append/removal retained ground bits; air insertion, stable sort, swaps and same-count replacement revised only display layers.");
    std::puts("PASS in-flight Map.Submit ground-to-top migration retained ground masks/roles and returned to the sorted ground layer.");
    return true;
}
}

// Exercise the same owner, submission and cross-tick handoff as a local
// frame without starting a scenario or executing any simulation commands.
bool Check_Battle_Record_Turn(YR::Display::BattlePresentTail& next, const std::function<bool()>& draw)
{
    using namespace YR::Display;
    BattleTick tick(false, &next);
    {
        BattlePresentScope scope(true, &next);
        TICK_CHECK(scope.Local() && next.HasPreparationTime());
        tick.BeforeScene(scope, true);
        TICK_CHECK(next.HasPreparationTime());
        YR::PerfHud::BattleDraw interval;
        TICK_CHECK(draw());
        tick.Submit(scope);
        TICK_CHECK(!next);
    }
    tick.AfterSimulation();
    FrameTimer = 0;
    tick.BeforeWait(YR::Timing::LocalFrame{});
    tick.EndDisplay();
    TICK_CHECK(bool(next) == Sprite_Raster_In_Flight());
    return true;
}

bool Check_Battle_Record_Admission(YR::Display::BattlePresentTail& previous,
    const YR::Display::BattlePresentScope& scope, bool skip)
{
    BattleTick tick(false, &previous);
    TICK_CHECK(tick.OwnsDisplay() && previous.HasPreparationTime());
    tick.BeforeScene(scope, false);
    TICK_CHECK(previous.HasPreparationTime());
    if (skip) {
        // Model a draw skipped on focus loss after granting the producer.
        const auto focus = GameInFocus;
        GameInFocus = false;
        tick.Submit(scope);
        GameInFocus = focus;
        TICK_CHECK(!previous && !YR::Display::Sprite_Raster_In_Flight());
    }
    return true;
}

bool Check_Battle_Boundaries(const std::function<bool()>& publish, const std::function<bool()>& readback,
    const std::function<bool()>& record)
{
    using namespace YR::Display;
    static ScenarioClass scenario;
    Scen = &scenario;
    struct Reset {
        int oldFrame{Frame};
        int oldUnlock{DAT_00B07784};
        ~Reset() {
            Frame = oldFrame;
            DAT_00B07784 = oldUnlock;
            GameActive = ScenarioActive = TacticalActive = false;
            Scen = nullptr;
        }
    } reset;
    GameActive = ScenarioActive = TacticalActive = GameInFocus = true;
    Session.Type = GAME_SKIRMISH;
    Session.Play = Session.Record = false;
    Options.GameSpeed = 2;
    SpecialDialog = SDLG_NONE;
    auto& module = GameExtensions::GameModule();
    TICK_CHECK(!module.HasFrameObservers());
    TICK_CHECK(record());
    wchar_t executable[MAX_PATH]{};
    const DWORD length = GetModuleFileNameW(nullptr, executable, MAX_PATH);
    TICK_CHECK(length && length < MAX_PATH);
    std::wstring library(executable, length);
    library.resize(library.rfind(L'\\') + 1);
    library += L"frame_observer_probe.dll";
    struct Observation {
        const std::function<bool()>& read;
        unsigned calls{};
        bool ready{};
    } observation{readback};
    if (const auto* error = module.Load(library.c_str())) {
        std::fprintf(stderr, "load observer: %s\n", error);
        return false;
    }
    struct Unload {
        GameExtensions::Module& module;
        ~Unload() { module.Stop(); }
    } unload{module};
    const auto* observer = static_cast<const FrameObserverProbe*>(
        module.FindService(FrameObserverProbe::Name, 1, sizeof(FrameObserverProbe)));
    TICK_CHECK(observer && module.HasFrameObservers());
    observer->bind([](void* user, std::uint32_t frame) {
        auto& entry = *static_cast<Observation*>(user);
        ++entry.calls;
        entry.ready = frame == 17 && !Sprite_Raster_In_Flight() && entry.read();
    }, &observation);

    Frame = 17;
    auto savedLayouts = std::move(SpriteDetail::actorCommands);
    const auto capture = SpriteDetail::ProducerCapture::Read(false);
    enum class Case { Observer, Late, Held, Dialog, Nested, Timer, Deadline, Unlock, Outcome, End };
    for (const auto path : {Case::Observer, Case::Late, Case::Held, Case::Dialog, Case::Nested, Case::Timer,
            Case::Deadline, Case::Unlock, Case::Outcome, Case::End}) {
        BattlePresentTail next;
        BattleTick tick(false, path == Case::Nested ? nullptr : &next);
        TICK_CHECK(tick.OwnsDisplay());
        // Timestamp draws must not be mistaken for a pending raster.
        for (int attempt = 0; !Sprite_Raster_In_Flight() && attempt < 64; ++attempt) {
            TICK_CHECK(publish());
            YR::PerfHud::BattleDraw draw;
            BattlePresentScope scope(true);
            TICK_CHECK(scope.Local());
            tick.Submit(scope);
        }
        TICK_CHECK(Sprite_Raster_In_Flight() && !next);
        scenario.HoldCount = path == Case::Held;
        if (path == Case::Dialog) SpecialDialog = SDLG_ABORT;
        tick.AfterSimulation();
        scenario.HoldCount = 0;
        SpecialDialog = SDLG_NONE;
        if (path == Case::Observer) {
            TICK_CHECK(observation.calls == 1 && observation.ready && !next);
            observer->bind(nullptr, nullptr);
            module.Stop();
            TICK_CHECK(!module.HasFrameObservers() && !module.FindService(FrameObserverProbe::Name, 1, sizeof(FrameObserverProbe)));
            std::puts("PASS offline after_logic DLL saw returned planes and current pixels; next tick may overlap after unload.");
        }
        const bool active = path != Case::Observer && path != Case::Dialog && path != Case::Nested && path != Case::Held;
        TICK_CHECK(Sprite_Raster_In_Flight() == active);
        FrameTimer = path == Case::Timer ? 600 : 0;
        YR::Timing::LocalFrame pacing{};
        if (path == Case::Deadline) {
            pacing.mode = YR::Timing::PacingMode::Deadline;
            pacing.due = INT64_MAX;
        }
        // The queue or the main callback can end a game after simulation.
        // A future unlock must not suppress handoff a frame too early.
        PlayerAborts = path == Case::Outcome;
        DAT_00B07784 = path == Case::Unlock ? Frame : Frame + 1;
        const auto start = markerCommandTotals;
        const auto rows = actorCommandTotals.rows;
        tick.BeforeWait(pacing);
        const bool paced = capture.device && (path == Case::Timer || path == Case::Deadline);
        TICK_CHECK(markerCommandTotals.paced == start.paced + unsigned(paced) &&
            markerCommandTotals.prepared == start.prepared + unsigned(paced));
        if (paced) {
            // Start cold under the original timer. The next deadline uses
            // those relative requests before any subsequent camera input.
            const bool ready = path == Case::Deadline;
            TICK_CHECK(!Sprite_Raster_In_Flight() && capture.Current());
            TICK_CHECK(markerCommandTotals.recorded == start.recorded + (ready ? 6 : 0) &&
                actorCommandTotals.rows == rows + (ready ? 5 : 0));
            SpriteFrameScope frame(true);
            TICK_CHECK(frame && collectingActorCommands);
            auto& layouts = *SpriteDetail::actorCommands;
            YR::ECS::SpriteView draw{};
            draw.width = draw.indexStride = 2;
            draw.height = 1;
            draw.mode = SceneRasterMode::IndexedSprite;
            const auto strip = layouts.Tail(capture, {7, true, true}, draw);
            TICK_CHECK(strip.size() == (ready ? 6u : 0u));
            draw.height = 5;
            const auto* shape = layouts.Shape(capture, draw);
            TICK_CHECK(bool(shape) == ready);
            if (ready) {
                const YR::ECS::MarkerRun run{7, true, true};
                TICK_CHECK(strip.back().x == run.X(6) && strip.back().y == run.Y(6));
                TICK_CHECK(shape->ready == 5 && shape->rows[4].rleOffset == 8);
            }
        }
        DAT_00B07784 = 0;
        FrameTimer = 0;
        TICK_CHECK(Sprite_Raster_In_Flight() == (path == Case::Late || path == Case::End));
        PlayerAborts = path == Case::End;
        tick.EndDisplay();
        PlayerAborts = false;
        TICK_CHECK(bool(next) == (path == Case::Late));
        TICK_CHECK(Sprite_Raster_In_Flight() == bool(next));
        next.Finish();
        TICK_CHECK(!Sprite_Raster_In_Flight());
    }
    TICK_CHECK(!collectingActorCommands);
    SpriteDetail::actorCommands = std::move(savedLayouts);
    std::puts(capture.device ? "PASS original timer and deadline advanced a cold strip and shape before the next camera." :
        "PASS no independent actor preparation on the fallback device at either pacing barrier.");
    std::puts("PASS BattleTick real submission, hold, dialog, nested loop, original delay, deadline, unlock and early/late match exit.");
    const auto savedRule = Rule;
    const bool result = CheckBuildingCamera(publish);
    Rule = savedRule;
    return result && CheckCameraTransitions();
}
