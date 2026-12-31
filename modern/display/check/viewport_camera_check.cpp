// SPDX-License-Identifier: GPL-3.0-or-later
// Compile the actual camera once, in place of its object. Advance only
// the animation clock and the wheel coalescing deadline, without sleeps.
#define INCLUDE_COM
#include "game/battlefield_camera.cpp"
#include "game/engine_scenario.h"
#include "display/window_presentation.h"
#include "wwmous.h"
#include "keyboard.h"
extern KeyboardClass* Keyboard;
#include "rules.h"
#include "_rules.h"
#include "unit.h"
#include <cstdio>

extern Rect TacticalDimensions;
extern HWND MainWindow;
#define VIEW_CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "viewport line %d: %s\n", __LINE__, #expr); return false; } } while (false)

#include "viewport_gadget.inc"

// Access the protected flags on the actual map, without downcasting it.
namespace {
struct ViewportGesture : DisplayClass {
    static constexpr auto band = &ViewportGesture::IsRubberBand;
    static constexpr auto tentative = &ViewportGesture::IsTentative;
};
}

bool Check_Viewport_Selection(HWND window, const unsigned& presented)
{
    using namespace YR::Display;
    using YR::ECS::WorldLifetime;
    VIEW_CHECK(!VisibleSurface && !CompositeSurface && !TileSurface && !AlphaBuffer && !DepthBuffer);
    battleCapture.Reset();
    struct WindowScope {
        HWND old;
        ~WindowScope() { MainWindow = old; }
    } scope{std::exchange(MainWindow, window)};
    auto* const oldRules = Rule;
    auto* const oldScenarioObject = Scen;
    RulesClass rules;
    Rule = &rules;
    static ScenarioClass scenario;
    Scen = &scenario;
    YR::Common::Engine::Transition start(YR::Common::Phase::Loading);
    VIEW_CHECK(start.Begin(0));
    start.Commit();
    Map.MapClass::One_Time();
    Tactical tactical;
    UnitClass first, second;
    first.IsActive = second.IsActive = true;
    const auto oldVisible = VisibleRect;
    const auto oldTactical = TacticalRect;
    const auto oldLocal = Map.LocalRect;
    const bool oldGame = GameActive, oldScenario = ScenarioActive, oldActive = TacticalActive;
    const bool oldDebug = Debug_Map, oldLocked = UserInputLocked;
    const auto oldDimensions = TacticalDimensions;
    auto* const oldLogical = LogicalSurface;
    struct Cleanup {
        Tactical& tactical;
        Rect visible, viewport, local;
        bool game, scenario, active, debug, locked;
        Rect dimensions;
        Surface* logical;
        RulesClass* rules;
        ScenarioClass* scenarioObject;
        ~Cleanup() {
            Reset_Battlefield_Zoom();
            tactical.SelectableCount = 0;
            tactical.End_Rubber_Band();
            (Map.*ViewportGesture::band) = (Map.*ViewportGesture::tentative) = false;
            battleCapture.Reset();
            TacticalDimensions = dimensions;
            LogicalSurface = logical;
            // The installed planes and the cached native set always have
            // separate owners, including if a check failed mid-transition.
            Planes installed;
            installed.primary.reset(static_cast<DSurface*>(std::exchange(VisibleSurface, nullptr)));
            installed.composite.reset(std::exchange(CompositeSurface, nullptr));
            installed.tile.reset(std::exchange(TileSurface, nullptr));
            installed.alpha.reset(std::exchange(AlphaBuffer, nullptr));
            installed.depth.reset(std::exchange(DepthBuffer, nullptr));
            VisibleRect = visible;
            TacticalRect = viewport;
            Map.LocalRect = local;
            GameActive = game; ScenarioActive = scenario; TacticalActive = active;
            Debug_Map = debug; UserInputLocked = locked;
            Rule = rules; Scen = scenarioObject;
        }
    } cleanup{tactical, oldVisible, oldTactical, oldLocal, oldGame, oldScenario, oldActive,
        oldDebug, oldLocked, oldDimensions, oldLogical, oldRules, oldScenarioObject};
    Reset_Battlefield_Zoom();
    VisibleRect = Rect(0, 0, 640, 512);
    TacticalRect = Rect(0, 0, 472, 480);
    Map.LocalRect = Rect(0, 0, 64, 64);
    GameActive = ScenarioActive = TacticalActive = true;
    Debug_Map = UserInputLocked = false;
    tactical.Set_View_Dimensions(TacticalRect);
    const auto populate = [&]() -> bool {
        tactical.SelectableCount = 0;
        VIEW_CHECK(tactical.Add_To_Selectables(&first, {20, 20}) &&
            tactical.Add_To_Selectables(&second, {30, 30}));
        tactical.RubberBandStart = {10, 10};
        tactical.RubberBandEnd = {40, 40};
        (Map.*ViewportGesture::band) = (Map.*ViewportGesture::tentative) = true;
        return true;
    };
    const auto preserved = [&]() -> bool {
        VIEW_CHECK(tactical.Selectable_Count() == 2 && tactical.Selectable_Object(0) == &first &&
            tactical.Selectable_Object(1) == &second && (Map.*ViewportGesture::band) && (Map.*ViewportGesture::tentative) &&
            tactical.RubberBandStart == Point2D(10, 10) && tactical.RubberBandEnd == Point2D(40, 40));
        return true;
    };
    VIEW_CHECK(populate());
    tactical.Set_View_Dimensions(TacticalRect);
    VIEW_CHECK(preserved());
    TacticalRect = Rect(0, 0, 456, 480);
    tactical.Set_View_Dimensions(TacticalRect);
    VIEW_CHECK(!tactical.Selectable_Count() && !tactical.Selectable_Object(0) &&
        !(Map.*ViewportGesture::band) && !(Map.*ViewportGesture::tentative) && tactical.RubberBandStart == Point2D(0, 0) &&
        tactical.RubberBandEnd == Point2D(0, 0));
    VIEW_CHECK(populate() && preserved());
    tactical.Set_View_Dimensions(TacticalRect);
    VIEW_CHECK(preserved());

    const auto before = WorldLifetime();
    const auto original = battleCapture.Output();
    VIEW_CHECK(!Battlefield_Active() && Battlefield_Contains(228, 240));
    // Fail a real installation before exchange. Do not let the initial
    // 40 ms coalescing return masquerade as the failure under test.
    VIEW_CHECK(Battlefield_Zoom_Input(228, 240, -120, false, true));
    VIEW_CHECK(request.target == 75 && request.widenAt);
    request.widenAt = 0;
    Apply_Battlefield_Zoom();
    VIEW_CHECK(request.target == 100 && !Battlefield_Active() && battleCapture.Output() == original && preserved());
    std::puts("PASS native resize revoked old hits and band; same dimensions and rejected zoom preserved both.");

    // Install all five real native planes. The camera takes and returns
    // ownership of them during the transition. Use the game mouse reader.
    Planes initial;
    VIEW_CHECK(initial.Prepare(Current(), VisibleRect.Width - TacticalRect.Width, false));
    auto* const nativePrimary = initial.primary.release();
    VisibleSurface = nativePrimary;
    nativePrimary->Set_As_Window_Surface();
    VIEW_CHECK(nativePrimary->Uses_Window_Presentation());
    CompositeSurface = initial.composite.release();
    LogicalSurface = CompositeSurface;
    TileSurface = initial.tile.release();
    DepthBuffer = initial.depth.release();
    AlphaBuffer = initial.alpha.release();
    const auto render = [&]() -> bool {
        const auto stamp = battleCapture.Begin();
        CompositeSurface->Fill(0x001f);
        VIEW_CHECK(battleCapture.Complete(stamp, CompositeSurface));
        VisibleSurface->Fill(0x001f);
        battleCapture.Copied(CompositeSurface, VisibleSurface);
        VIEW_CHECK(battleCapture.Visible(VisibleSurface) && !battleCapture.Waiting());
        Request_Game_Present();
        return true;
    };
    const auto paint = [&](bool expect = true) -> bool {
        const auto count = presented;
        VIEW_CHECK(WindowPresentation::GameWindow.On_Paint(window, Read_Window_Frame));
        VIEW_CHECK(presented == count + unsigned(expect));
        return true;
    };
    VIEW_CHECK(render() && paint() && battleCapture.InputReady());
    const auto prior = battleCapture.Output();
    VIEW_CHECK(Battlefield_Zoom_Input(228, 240, -120, false, true));
    request.widenAt = 0;
    Apply_Battlefield_Zoom();
    VIEW_CHECK(camera.percent == 75 && motion.target == 75 && native.primary.get() == nativePrimary);
    VIEW_CHECK(VisibleSurface != nativePrimary && battleCapture.Output() != prior && WorldLifetime() == before);
    VIEW_CHECK(battleCapture.Waiting() && !battleCapture.InputReady() && !tactical.Selectable_Count());
    VIEW_CHECK(paint(false) && !battleCapture.InputReady());
    // A covering page can present successfully on this very same HWND.
    // It must not confirm that a tactical frame used the new planes.
    Set_Loading_Presentation(true);
    const bool covered = paint();
    Set_Loading_Presentation(false);
    VIEW_CHECK(covered && !battleCapture.InputReady() && !battleCapture.OwnsPrimary());
    VIEW_CHECK(render() && !battleCapture.InputReady() && paint() && battleCapture.InputReady());

    VIEW_CHECK(populate() && preserved());
    const auto zoomed = battleCapture.Output();
    motion.start -= std::chrono::milliseconds(motion.duration);
    Apply_Battlefield_Zoom();
    VIEW_CHECK(!motion.target && camera.percent == 75 && battleCapture.Read() == zoomed.pixels);
    VIEW_CHECK(battleCapture.Viewport() != zoomed.viewport && !battleCapture.InputReady());
    VIEW_CHECK(tactical.SelectableCount == 2 && !(Map.*ViewportGesture::band) &&
        !(Map.*ViewportGesture::tentative) && tactical.RubberBandStart == Point2D(0, 0) &&
        tactical.RubberBandEnd == Point2D(0, 0));
    VIEW_CHECK(battleCapture.Preview(CompositeSurface) && battleCapture.Visible(VisibleSurface));
    VIEW_CHECK(paint() && battleCapture.InputReady() && WorldLifetime() == before);
    const auto idle = battleCapture.Output();
    Apply_Battlefield_Zoom();
    VIEW_CHECK(battleCapture.Output() == idle && battleCapture.InputReady());

    // Returning to the original dimensions does not revive the original
    // image. A new primary copy and a successful paint are both required.
    Reset_Battlefield_Zoom();
    VIEW_CHECK(VisibleSurface == nativePrimary && !Battlefield_Active() && !native.primary);
    VIEW_CHECK(!battleCapture.Visible(nativePrimary) && !battleCapture.InputReady());
    VIEW_CHECK(render() && !battleCapture.InputReady() && paint() && battleCapture.InputReady());
    VIEW_CHECK(WorldLifetime() == before);
    std::puts("PASS 100 -> 75 -> 100 camera exchange, cover, new copy, animated crop, thumbnail and input publication.");

    // A drag may legitimately span many new frames. A release on the same
    // slot after an intervening resize must still cancel the old drag.
    struct BarScope {
        QuickBar bar = quickBar;
        BuildGrid grid = buildGrid;
        ~BarScope() { quickBar = bar; buildGrid = grid; }
    } bars;
    quickBar = {};
    VIEW_CHECK(quickBar.Add({0, 0}) && quickBar.Add({0, 1}));
    auto& grid = buildGrid;
    grid = {};
    grid.nativeCells = true;
    grid.columns = 2;
    grid.width = Sidebar_Screen_Width();
    grid.height = grid.rowHeight = grid.RowHeight();
    grid.upper = {-1, 0, 1, 0, 2, 0};
    grid.lower.y = grid.height;
    grid.lower.first = 2;
    const int left = grid.X(0) + 1, right = grid.X(1) + 1;
    const auto beginDrag = [&]() {
        grid.revision = quickBar.revision;
        return Pick_Grid_Control(left, 1, true, false, false) && quickBar.drag == 0;
    };
    const auto drop = [&]() {
        return Pick_Grid_Control(right, 1, true, false, true) && quickBar.drag == -1;
    };
    VIEW_CHECK(beginDrag() && render() && paint() && drop() && quickBar.items[0].index == 1);
    VIEW_CHECK(beginDrag());
    const auto order = quickBar.revision;
    WindowPresentation::GameWindow.On_Size(window, SIZE_MINIMIZED);
    WindowPresentation::GameWindow.On_Size(window, SIZE_RESTORED);
    VIEW_CHECK(!battleCapture.InputReady() && paint() && battleCapture.InputReady());
    VIEW_CHECK(drop() && quickBar.revision == order && quickBar.items[0].index == 1);
    VIEW_CHECK(!Pick_Grid_Control(right, 1, true, false, true));
    VIEW_CHECK(beginDrag());
    Set_Loading_Presentation(true);
    const bool page = paint();
    Set_Loading_Presentation(false);
    VIEW_CHECK(page && render() && paint() && battleCapture.InputReady());
    VIEW_CHECK(drop() && quickBar.revision == order && quickBar.items[0].index == 1);
    std::puts("PASS quick-bar drag crosses a normal frame, cancels after resize or page even if the new paint is already visible.");

    // Keyboard clicks have their own lifetime. A posted (key,x,y) can
    // stay in the ring across several more window messages and presents.
    {
        KeyboardClass keys;
        struct KeyScope {
            KeyboardClass* old;
            ~KeyScope() { Keyboard = old; }
        } owner{std::exchange(Keyboard, &keys)};
        const auto mouse = [&](UINT message) {
            return keys.Message_Handler(window, message, 0, MAKELPARAM(22,33));
        };
        const auto take = [&](unsigned expected) {
            return keys.Has_Queued_Input() && keys.Get() == expected;
        };
        const auto resize = [&]() {
            WindowPresentation::GameWindow.On_Size(window, SIZE_MINIMIZED);
            WindowPresentation::GameWindow.On_Size(window, SIZE_RESTORED);
            return !battleCapture.InputReady() && paint() && battleCapture.InputReady();
        };
        VIEW_CHECK(mouse(WM_LBUTTONDOWN) && keys.Put(KN_C) && mouse(WM_LBUTTONUP));
        VIEW_CHECK(keys.Check() == KN_LMOUSE && resize());
        VIEW_CHECK(take(KN_NONE) && take(KN_C) && take(KN_NONE));
        VIEW_CHECK(!keys.Has_Queued_Input() && !keys.MouseQX && !keys.MouseQY);
        VIEW_CHECK(mouse(WM_RBUTTONDOWN) && render() && paint() && take(KN_RMOUSE));
        VIEW_CHECK(resize() && mouse(WM_RBUTTONUP) && take(KN_NONE));
        VIEW_CHECK(mouse(WM_MBUTTONDBLCLK) && take(VK_MBUTTON) && take(VK_MBUTTON | KN_RLSE_BIT));
        VIEW_CHECK(mouse(WM_LBUTTONDBLCLK));
        Set_Loading_Presentation(true);
        Set_Loading_Presentation(false);
        VIEW_CHECK(render() && paint() && take(KN_NONE) && take(KN_NONE));
        VIEW_CHECK(mouse(WM_LBUTTONDBLCLK) && take(KN_LMOUSE) && take(KN_LMOUSE | KN_RLSE_BIT));
        VIEW_CHECK(!keys.Has_Queued_Input());
        std::puts("PASS queued down/key/up, ordinary frame, late release and double click across resize and page changes.");
    }

    VIEW_CHECK(Check_Viewport_Gadget(window));
    // Empty at slot 254, so the next three words cross the array end.
    // With 253 words queued the two remaining slots must not admit part
    // of a mouse packet or corrupt the ordinary keys immediately behind it.
    {
        KeyboardClass keys;
        struct RestoreKeyboard {
            KeyboardClass* old;
            ~RestoreKeyboard() { Keyboard = old; }
        } owner{std::exchange(Keyboard, &keys)};
        for (int i = 0; i < 254; ++i) VIEW_CHECK(keys.Put(KN_J) && keys.Get() == KN_J);
        const auto click = [&](UINT message) {
            return keys.Message_Handler(window, message, 0, MAKELPARAM(22,33));
        };
        VIEW_CHECK(click(WM_LBUTTONDOWN) && click(WM_LBUTTONUP));
        VIEW_CHECK(keys.Has_Queued_Input() && keys.Get() == KN_LMOUSE && keys.Has_Queued_Input() && keys.Get() == (KN_LMOUSE | KN_RLSE_BIT));
        for (int i = 0; i < 250; ++i) VIEW_CHECK(keys.Put(KN_J));
        VIEW_CHECK(click(WM_RBUTTONDBLCLK)); // five free words cannot hold a pair
        for (int i = 250; i < 253; ++i) VIEW_CHECK(keys.Put(KN_J));
        VIEW_CHECK(click(WM_LBUTTONDOWN) && keys.Put(KN_C) && keys.Put(KN_D) && !keys.Put(KN_E));
        for (int i = 0; i < 253; ++i) VIEW_CHECK(keys.Has_Queued_Input() && keys.Get() == KN_J);
        VIEW_CHECK(keys.Has_Queued_Input() && keys.Get() == KN_C && keys.Has_Queued_Input() && keys.Get() == KN_D);
        VIEW_CHECK(!keys.Has_Queued_Input());
        std::puts("PASS wrapped input ring reserves whole mouse packets and preserves adjacent keys.");
    }

    // A wheel burst narrows the sampled rectangle before changing planes.
    // A repeated crop is a no-op. A new crop must leave the old CPU page
    // and the world-space hits intact but cancel an outstanding selection.
    grid = {};
    const auto wheel = battleCapture.Input();
    const auto pageStamp = battleCapture.Read();
    VIEW_CHECK(populate() && Battlefield_Zoom_Input(210, 215, 120, false, true));
    VIEW_CHECK(Battlefield_Zoom_Input(214, 210, 120, false, true));
    VIEW_CHECK(request.target == 150 && !request.widenAt && battleCapture.Accepts(wheel));
    Apply_Battlefield_Zoom();
    VIEW_CHECK(motion.target == 150 && camera.percent == 100 && VisibleSurface == nativePrimary);
    VIEW_CHECK(!battleCapture.Accepts(wheel) && !battleCapture.InputReady() && tactical.SelectableCount == 2);
    VIEW_CHECK(!(Map.*ViewportGesture::band) && !(Map.*ViewportGesture::tentative) &&
        tactical.RubberBandStart == Point2D(0, 0) && tactical.RubberBandEnd == Point2D(0, 0));
    const auto changed = battleCapture.Output();
    SetCrop(battlePresentation.crop);
    VIEW_CHECK(battleCapture.Output() == changed && paint() && battleCapture.InputReady());
    VIEW_CHECK(!battleCapture.Accepts(wheel) && battleCapture.Read() == pageStamp);
    const auto current = battleCapture.Input();
    Reset_Battlefield_Zoom();
    VIEW_CHECK(!Battlefield_Active() && !battleCapture.Accepts(current) && paint() && battleCapture.InputReady());
    VIEW_CHECK(battleCapture.Read() == pageStamp && WorldLifetime() == before);
    std::puts("PASS two wheel notches, unchanged crop, animated zoom-in cancellation, stable hits and restored fit.");
    return true;
}
