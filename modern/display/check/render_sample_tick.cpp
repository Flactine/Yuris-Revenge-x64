// SPDX-License-Identifier: GPL-3.0-or-later
// Link the actual local wait and its admission checks. Never run gameplay.
#define INCLUDE_COM
#include "../../../src/mainloop.cpp"
#include "game/engine_scenario.h"
#include "game/ecs/visible_draw.h"
#include "game/ground_view.h"
#include "game/ecs/ground_roles.h"
#include "game/view_cull.h"
#include "unit.h"
#include "unittype.h"
#include "house.h"
#include "houstype.h"
#include "_rect.h"
#include "tactical.h"
#include "_tactica.h"
#include <cstdio>
#include <functional>

#define SAMPLE_CHECK(x) do { if (!(x)) { std::fprintf(stderr, "sample loop line %d: %s\n", __LINE__, #x); return false; } } while (false)

// Reuse the process-level scenario. Its constructor initializes shared
// map resources and assumes the normal single scenario owner.
static ScenarioClass& SampleScenario()
{
    static ScenarioClass scenario;
    return scenario;
}

bool Check_Local_Sample_Wait(const std::function<bool()>& issue, const std::function<void()>& move)
{
    using namespace YR;
    const auto oldFrame = Frame;
    Scen = &SampleScenario();
    GameActive = ScenarioActive = TacticalActive = GameInFocus = true;
    Session.Type = GAME_SKIRMISH;
    Session.Play = Session.Record = false;
    Options.GameSpeed = 6;
    SpecialDialog = SDLG_NONE;
    auto& clock = Local_Battle_Wait();
    const auto pacing = clock.Begin(Common::Scenario().generation, unsigned(Frame), 6);
    SAMPLE_CHECK(pacing.mode == Timing::PacingMode::Deadline);
    LocalRenderWindow sample;
    {
        Display::BattlePresentScope scope(true);
        SAMPLE_CHECK(scope.Local());
        sample.Begin(pacing);
        SAMPLE_CHECK(sample.ticket && sample.interval && issue());
        scope.Present();
    }
    SAMPLE_CHECK(!sample.Current(pacing));
    ++Frame;
    SAMPLE_CHECK(sample.Current(pacing) && Display::Battle_Samples_Ready(sample.ticket));
    Session.Record = true;
    SAMPLE_CHECK(!sample.Current(pacing));
    Session.Record = false;
    Session.Play = true;
    SAMPLE_CHECK(!sample.Current(pacing));
    Session.Play = false;
    Session.Type = GAME_IPX;
    SAMPLE_CHECK(!sample.Current(pacing));
    Session.Type = GAME_SKIRMISH;
    GameInFocus = false;
    SAMPLE_CHECK(!sample.Current(pacing));
    GameInFocus = true;
    Scen->IsGamePaused = true;
    SAMPLE_CHECK(!sample.Current(pacing));
    Scen->IsGamePaused = false;
    Options.GameSpeed = 1;
    SAMPLE_CHECK(!sample.Current(pacing));
    Options.GameSpeed = 6;
    auto wrong = pacing;
    ++wrong.generation;
    SAMPLE_CHECK(!sample.Current(wrong));
    move();
    Timing::PacingSample measured{pacing};
    SAMPLE_CHECK(sample.Wait(measured));
    SAMPLE_CHECK(measured.before < pacing.due && measured.wake >= pacing.due && measured.waits >= 2);
    SAMPLE_CHECK(Frame == oldFrame + 1 && sample.Current(pacing));
    std::printf("PASS render clock: real local timer waits=%u, one external tick, replay, network, focus, pause, speed and generation gates.\n", measured.waits);
    clock.Reset();
    Frame = oldFrame;
    GameActive = ScenarioActive = TacticalActive = false;
    Scen = nullptr;
    return true;
}

bool Check_Actor_Samples()
{
    using namespace YR;
    using ECS::RenderMotion;
    SAMPLE_CHECK(ECS::SimulationConfigured());
    const auto originalFrame = Frame;
    Scen = &SampleScenario();
    RulesClass rules;
    auto* savedRule = Rule;
    Rule = &rules;
    GameActive = false;
    struct Retire {
        int old;
        RulesClass* saved;
        ~Retire() {
            Common::Engine::Retire();
            Scen = nullptr;
            Rule = saved;
            Frame = old;
        }
    } retire{originalFrame, savedRule};
    Common::Engine::Transition start(Common::Phase::Loading);
    SAMPLE_CHECK(start.Begin(GAME_SKIRMISH));
    start.Commit();
    Session.Type = GAME_SKIRMISH;
    Scen->Special.IsFogOfWar = false;
    Map.MapClass::One_Time();
    Tactical tactical;
    TacticalRect = Rect(0, 0, 128, 72);
    HouseTypeClass country("MOTION");
    HouseClass owner(&country);
    PlayerPtr = &owner;
    UnitTypeClass type("MOTIONTEST");
    struct Moving final : UnitClass {
        mutable unsigned calls{};
        mutable std::uint16_t token{}, status{}, shadow{};
        bool draw{true};
        bool Limbo() override { return true; }
        Coord Center_Coord() const override { return PositionCoord; }
        Coord Destination_Coord(TechnoClass*) const override { return PositionCoord; }
        void Draw_Pre_Render(const Point2D&, const Rect&) const override {
            token = ECS::activeActorDraw ? ECS::activeActorDraw->motion : 0;
        }
        bool Render(Rect&, bool, bool) const override {
            ++calls;
            ECS::ActorPassScope cast(ECS::ActorPass::Shadow);
            shadow = ECS::activeActorDraw ? ECS::activeActorDraw->motion : 0;
            return draw;
        }
        void Draw_Post_Render(const Point2D&, const Rect&) const override {
            status = ECS::activeActorDraw ? ECS::activeActorDraw->motion : 0;
        }
    } actor;
    auto& ground = DisplayClass::Layer[LAYER_GROUND];
    struct Cleanup {
        UnitClass& subject;
        ~Cleanup() {
            GameActive = false;
            DisplayClass::Layer[LAYER_GROUND].Clear();
            Display::groundView.Reset();
            ECS::ClearGroundRoles();
            Tactical::DirtyAreas.Clear();
            subject.Layer = LAYER_NONE;
            subject.House = nullptr;
            subject.Class = nullptr;
            subject.IsInLimbo = true;
            PlayerPtr = nullptr;
        }
    } cleanup{actor};
    actor.Class = &type;
    actor.House = &owner;
    actor.Layer = LAYER_GROUND;
    actor.IsInLimbo = actor.IsSelected = actor.IsDown = false;
    actor.Strength = 100;
    actor.PositionCoord = Coord(256, 256, 0);
    SAMPLE_CHECK(!ground.Count() && ground.Submit(&actor, false));
    GameActive = true;
    const auto view = Display::CurrentBattleView();
    const auto generation = Common::Scenario().generation;
    auto motion = std::make_unique<RenderMotion>();
    auto& m = *motion;
    const auto arm = [&](unsigned ticket) -> bool {
        actor.PositionCoord = Coord(256, 256, 0);
        SAMPLE_CHECK(m.Begin(ticket, generation, Frame, view));
        tactical.Draw_Objects(true);
        return true;
    };
    unsigned validations{};
    const auto seal = [&](unsigned ticket) {
        ++Frame;
        m.Seal(ticket, generation, Frame, view, [&](auto& item) {
            ++validations;
            return Display::MotionEndpoint(item, generation);
        });
    };
    SAMPLE_CHECK(arm(1) && actor.calls == 1 && m.Counts().tracked == 1);
    SAMPLE_CHECK(actor.token && actor.shadow == actor.token && actor.status == actor.token);
    actor.Set_Coord(Coord(258, 256, 0));
    actor.Set_Coord(Coord(260, 258, 0));
    actor.Set_Height(8);
    seal(1);
    SAMPLE_CHECK(!RenderMotion::active && m.Size(1) == 1 && !m.At(2, 0) && !m.At(1, 1) && validations == 1);
    const auto point = m.At(1, 0)->segment.At(.5f);
    SAMPLE_CHECK(point.x == 258.f && point.y == 257.f && point.z == 4.f);
    actor.Set_Coord(Coord(999, 999, 0));
    m.Sample(1, .25f);
    m.Sample(1, .5f);
    SAMPLE_CHECK(m.At(1, 0)->segment.to.x == 260 && m.Counts().maxOffset == 4.f &&
        m.Counts().samples == 2 && validations == 1);
    m.End(1);
    SAMPLE_CHECK(!m.Size(1) && !m.Begin(1, generation, Frame, view));
    SAMPLE_CHECK(arm(2));
    actor.Set_Coord(Coord(2000, 256, 0));
    actor.Set_Coord(Coord(258, 256, 0));
    seal(2);
    SAMPLE_CHECK(!m.Size(2) && validations == 1 && m.Counts().discontinuous == 1);
    SAMPLE_CHECK(arm(3));
    actor.Set_Coord(Coord(258, 256, 0));
    actor.IsInTransport = true;
    seal(3);
    SAMPLE_CHECK(!m.Size(3) && validations == 2);
    actor.IsInTransport = false;
    SAMPLE_CHECK(arm(4));
    actor.Set_Coord(Coord(260, 256, 0));
    const auto old = Common::Reference(actor);
    TargetTracker.Remove_Index(actor.ID);
    TargetTracker.Add_Index(actor.ID, &actor);
    SAMPLE_CHECK(Common::Reference(actor).registration != old.registration);
    seal(4);
    SAMPLE_CHECK(!m.Size(4) && validations == 3);
    SAMPLE_CHECK(arm(5));
    actor.Set_Coord(Coord(260, 256, 0));
    actor.Strength = 0;
    seal(5);
    SAMPLE_CHECK(!m.Size(5) && validations == 4);
    actor.Strength = 100;
    const auto tracked = m.Counts().tracked;
    actor.draw = false;
    SAMPLE_CHECK(arm(6));
    seal(6);
    actor.draw = true;
    actor.House = nullptr;
    SAMPLE_CHECK(arm(7));
    seal(7);
    actor.House = &owner;
    SAMPLE_CHECK(m.Counts().tracked == tracked && !m.Size(7) && validations == 4);
    SAMPLE_CHECK(arm(8));
    actor.Set_Coord(Coord(260, 256, 0));
    m.Remove(actor.ID);
    actor.Set_Coord(Coord(261, 256, 0));
    seal(8);
    SAMPLE_CHECK(!m.Size(8) && validations == 4);
    SAMPLE_CHECK(arm(9));
    actor.Set_Coord(Coord(260, 256, 0));
    auto other = view;
    ++other.world;
    m.Seal(9, generation, ++Frame, other, [](const auto&) { return true; });
    SAMPLE_CHECK(!m.Size(9));
    SAMPLE_CHECK(arm(10));
    seal(10);
    SAMPLE_CHECK(!m.Size(10) && validations == 4 && m.Counts().ready == 1);
    // The native candidate and its actual PositionCoord setter must feed
    // the same admitted runs. A script, another mover or a transient height
    // change cannot borrow this permission, even for the same final point.
    const Display::MotionPublication stamp{5,99,6,12,0,0,128,72};
    const auto issue = [&](unsigned ticket) {
        SAMPLE_CHECK(arm(ticket) && actor.token && actor.token == actor.shadow && actor.token == actor.status);
        std::uint64_t source{};
        struct Bounds { int x, y, width, height; };
        const auto draw = [&](std::uint16_t token, ECS::ActorPass pass, unsigned ordinal, int y) {
            m.Queue(token, source);
            m.Emit(source, token, pass, ordinal, ordinal+1, Bounds{45,y,18,8}, true,
                pass != ECS::ActorPass::Status, 3);
        };
        draw(actor.shadow, ECS::ActorPass::Shadow, 2, 36);
        draw(actor.token, ECS::ActorPass::Body, 3, 28);
        draw(actor.status, ECS::ActorPass::Status, 9, 22);
        m.Publish(source, stamp, true);
        m.Uploaded(stamp);
        return true;
    };
    const Coord finish(320,304,0);
    SAMPLE_CHECK(issue(11));
    const auto from = tactical.Coord_To_Pixel_Absolute(actor.Position);
    const auto to = tactical.Coord_To_Pixel_Absolute(finish);
    {
        RenderMotion::Movement native(&actor);
        actor.PositionCoord = Coord(288,272,0);
        { RenderMotion::Movement nested(&owner); }
        actor.PositionCoord = finish;
    }
    seal(11);
    const auto frame = m.Scene(11);
    SAMPLE_CHECK(frame && frame.source == stamp && frame.moves.size() == 1 && !m.Scene(10));
    const auto pose = frame.moves.front();
    SAMPLE_CHECK(pose.x == to.X - from.X && pose.y == to.Y - from.Y && pose.x && pose.y &&
        pose.world.first == 2 && pose.world.end == 4 && pose.foreground.first == 9 &&
        pose.foreground.end == 10 && pose.phases == 10 && pose.top == 22 && pose.bottom == 44);
    m.End(11);
    SAMPLE_CHECK(!m.Scene(11) && issue(12));
    actor.PositionCoord = finish;
    seal(12);
    SAMPLE_CHECK(!m.Scene(12) && issue(13));
    {
        RenderMotion::Movement native(&actor);
        actor.PositionCoord = Coord(288,272,4);
        actor.PositionCoord = finish;
    }
    seal(13);
    SAMPLE_CHECK(!m.Scene(13) && issue(14));
    {
        RenderMotion::Movement another(&owner);
        actor.PositionCoord = finish;
    }
    seal(14);
    SAMPLE_CHECK(!m.Scene(14) && validations == 8);
    std::puts("PASS native actor scene: tactical token, XY projection, nested locomotion, script, foreign mover and temporary altitude.");
    std::printf("PASS motion: native tactical admission, position/height writes, immutable midpoint, no rescan, jump, transport, death, owner, registration, audience and idle. Storage=%zu bytes.\n",
        sizeof(RenderMotion));
    return true;
}
