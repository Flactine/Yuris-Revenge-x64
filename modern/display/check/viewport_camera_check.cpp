// SPDX-License-Identifier: GPL-3.0-or-later
// Compile the actual camera once, in place of its object. Advance only
// the animation clock and the wheel coalescing deadline, without sleeps.
#define INCLUDE_COM
#include "game/battlefield_camera.cpp"
#include "game/engine_scenario.h"
#include "game/render_pointer.h"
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
LRESULT CALLBACK Windows_Procedure(HWND, UINT, WPARAM, LPARAM);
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
    const auto add = [&]() -> bool {
        return tactical.Add_To_Selectables(&first, {20, 20}) &&
            tactical.Add_To_Selectables(&second, {30, 30});
    };
    const auto populate = [&]() -> bool {
        if (battleCapture.OwnsPrimary()) {
            // A real window has to consume the exact presented table. No
            // untagged inserts, even after the primary copy is complete.
            VIEW_CHECK(tactical.Selectable_Count() == 2 && !add());
        } else {
            tactical.SelectableCount = 0;
            VIEW_CHECK(add());
        }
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
    const auto render = [&](const BattlefieldCameo* product=nullptr) -> bool {
        const auto stamp = battleCapture.Begin();
        HudPaintScope paintScope(stamp);
        if (product) {
            Record_Battlefield_Cameo(3,*product);
            // A private chrono surface rendered during the screen must
            // not erase the main strip's input identity.
            HudPaintScope secondary({});
            Record_Battlefield_Cameo(3,{});
        }
        if (!battleCapture.PresentedPixels().world)
            VIEW_CHECK(!tactical.Selectable_Count() && !tactical.Selectable_Object(0));
        CompositeSurface->Fill(0x001f);
        {
            PointerFrame producing(stamp);
            VIEW_CHECK(add());
        }
        Record_Battlefield_Controls();
        VIEW_CHECK(battleCapture.Complete(stamp, CompositeSurface));
        VisibleSurface->Fill(0x001f);
        battleCapture.Copied(CompositeSurface, VisibleSurface);
        VIEW_CHECK(battleCapture.Visible(VisibleSurface) && !battleCapture.Waiting());
        if (!battleCapture.PresentedPixels().world)
            VIEW_CHECK(!tactical.Selectable_Count() && !tactical.Selectable_Object(1));
        Request_Game_Present();
        return true;
    };
    const auto paint = [&](bool expect = true) -> bool {
        const auto count = presented;
        VIEW_CHECK(WindowPresentation::GameWindow.On_Paint(window, Read_Window_Frame));
        VIEW_CHECK(presented == count + unsigned(expect));
        return true;
    };
    const auto inputView = [&](bool ready) -> bool {
        const auto view = Capture_Battlefield_Input_View();
        VIEW_CHECK(view.Valid() == ready && Battlefield_Input_View_Current(view) == ready);
        const auto crop = Battlefield_View();
        VIEW_CHECK(view.view.x == crop.x && view.view.y == crop.y &&
            view.view.width == crop.width && view.view.height == crop.height);
        const auto point = [&](int x, int y) -> bool {
            int renderX = x, renderY = y, localX = x, localY = y;
            view.To_Render(renderX, renderY);
            view.To_Local(localX, localY);
            if (!ready) {
                VIEW_CHECK(!view.Contains(x,y) && renderX == x && renderY == y && localX == x && localY == y);
            } else {
                int expectedX = x, expectedY = y;
                Battlefield_To_Render(expectedX, expectedY);
                VIEW_CHECK(view.Contains(x,y) == Battlefield_Contains(x,y));
                VIEW_CHECK(renderX == expectedX && renderY == expectedY &&
                    localX == expectedX - TacticalRect.X && localY == expectedY - TacticalRect.Y);
            }
            return true;
        };
        // Include outside drag endpoints and every half-open UI/image edge.
        // This bounded test traversal checks numeric mappings, never objects.
        for (int y = -1; y <= 481; y += 17)
            for (int x = -1; x <= 641; x += 19) VIEW_CHECK(point(x,y));
        for (int x : {view.camera.left-1, view.camera.left,
            view.camera.left+view.camera.screenWidth-1, view.camera.left+view.camera.screenWidth,
            view.drawerLeft-1, view.drawerLeft})
            for (int y : {-1, 0, view.camera.screenHeight-1, view.camera.screenHeight})
                VIEW_CHECK(point(x,y));
        for (const auto& area : {view.nativeArea, view.radar0, view.radar1, view.radar2,
            view.radar3, view.grid0, view.grid1, view.grid2}) {
            for (int x : {area.x-1, area.x, area.x+area.width-1, area.x+area.width})
                for (int y : {area.y-1, area.y, area.y+area.height-1, area.y+area.height})
                    VIEW_CHECK(point(x,y));
        }
        if (ready) {
            // Moving the animation clock cannot resample an unpublished crop.
            const auto start = motion.start;
            motion.start -= std::chrono::milliseconds(17);
            const bool stable = view == Capture_Battlefield_Input_View() && Battlefield_Input_View_Current(view);
            motion.start = start;
            VIEW_CHECK(stable);
            const auto frame = Frame;
            ++Frame;
            const bool oldFrame = Battlefield_Input_View_Current(view);
            Frame = frame;
            VIEW_CHECK(!oldFrame && Battlefield_Input_View_Current(view));
            const auto origin = tactical.TacPixelX;
            ++tactical.TacPixelX;
            const bool oldOrigin = Battlefield_Input_View_Current(view);
            tactical.TacPixelX = origin;
            VIEW_CHECK(!oldOrigin && Battlefield_Input_View_Current(view));
        }
        return true;
    };
    const auto occludedInputView = [&]() -> bool {
        struct RestorePanels {
            BattleCamera originalCamera = camera;
            RadarPanelLayout radar = floatingRadar;
            BuildGrid grid = buildGrid;
            BattleSlide slide = drawer;
            decltype(battlePresentation) presentation = battlePresentation;
            Rect area = TacticalRect;
            ~RestorePanels() {
                camera = originalCamera;
                floatingRadar = radar; buildGrid = grid; drawer = slide;
                battlePresentation = presentation; TacticalRect = area;
            }
        } restore;
        // Published left radar and right grid/drawer bands use real production
        // containment. Restore the numeric layout before any render or paint.
        floatingRadar = {};
        // A floating panel activates even a 100 percent camera. A normal
        // docked view has no dedicated planes until they are first needed.
        if (!camera.screenWidth) camera = BattleCamera::Make(TacticalRect.X, TacticalRect.Width, TacticalRect.Height, 100);
        floatingRadar.left = 13; floatingRadar.width = 80; floatingRadar.height = 100;
        floatingRadar.shell = true;
        buildGrid = {};
        buildGrid.columns = 2; buildGrid.left = 320; buildGrid.top = 120;
        buildGrid.width = 120; buildGrid.height = 160; buildGrid.rowHeight = 32;
        buildGrid.upper.rows = 1; buildGrid.lower.y = 64;
        buildGrid.header = 28; buildGrid.footer = 20; buildGrid.shellWidth = 36;
        drawer.elapsed = 1;
        battlePresentation.drawerWidth = camera.screenWidth > 0 ? 24 : 0;
        TacticalRect.X = 7; TacticalRect.Y = 11;
        VIEW_CHECK(inputView(true));
        auto view = Capture_Battlefield_Input_View();
        VIEW_CHECK(!view.Contains(20,20) && !view.Contains(400,160));
        if (view.drawer) VIEW_CHECK(!view.Contains(view.drawerLeft,200));
        floatingRadar.shell = false;
        floatingRadar.width = Sidebar_Screen_Width() + 80;
        floatingRadar.gauge = 7; floatingRadar.bevel = 5;
        floatingRadar.bandY = 12; floatingRadar.bandHeight = 20;
        buildGrid.support = false;
        VIEW_CHECK(!Battlefield_Input_View_Current(view) && inputView(true));
        floatingRadar.hidden = true;
        VIEW_CHECK(inputView(true));
        view = Capture_Battlefield_Input_View();
        VIEW_CHECK(!view.Contains(view.radar0.x,view.radar0.y));
        return true;
    };
    VIEW_CHECK(render() && paint() && battleCapture.InputReady());
    VIEW_CHECK(inputView(true) && occludedInputView());
    const auto prior = battleCapture.Output();
    VIEW_CHECK(Battlefield_Zoom_Input(228, 240, -120, false, true));
    request.widenAt = 0;
    Apply_Battlefield_Zoom();
    VIEW_CHECK(camera.percent == 75 && motion.target == 75 && native.primary.get() == nativePrimary);
    VIEW_CHECK(VisibleSurface != nativePrimary && battleCapture.Output() != prior && WorldLifetime() == before);
    VIEW_CHECK(battleCapture.Waiting() && !battleCapture.InputReady() && !tactical.Selectable_Count());
    VIEW_CHECK(inputView(false));
    VIEW_CHECK(paint(false) && !battleCapture.InputReady());
    // A covering page can present successfully on this very same HWND.
    // It must not confirm that a tactical frame used the new planes.
    Set_Loading_Presentation(true);
    const bool covered = paint();
    Set_Loading_Presentation(false);
    VIEW_CHECK(covered && !battleCapture.InputReady() && !battleCapture.OwnsPrimary());
    VIEW_CHECK(render() && !battleCapture.InputReady() && paint() && battleCapture.InputReady());
    VIEW_CHECK(inputView(true) && occludedInputView());

    VIEW_CHECK(populate() && preserved());
    const auto zoomed = battleCapture.Output();
    motion.start -= std::chrono::milliseconds(motion.duration);
    Apply_Battlefield_Zoom();
    VIEW_CHECK(!motion.target && camera.percent == 75 && battleCapture.Read() == zoomed.pixels);
    VIEW_CHECK(battleCapture.Viewport() != zoomed.viewport && !battleCapture.InputReady());
    VIEW_CHECK(inputView(false));
    VIEW_CHECK(tactical.SelectableCount == 2 && !(Map.*ViewportGesture::band) &&
        !(Map.*ViewportGesture::tentative) && tactical.RubberBandStart == Point2D(0, 0) &&
        tactical.RubberBandEnd == Point2D(0, 0));
    VIEW_CHECK(battleCapture.Preview(CompositeSurface) && battleCapture.Visible(VisibleSurface));
    VIEW_CHECK(paint() && battleCapture.InputReady() && WorldLifetime() == before);
    VIEW_CHECK(inputView(true) && occludedInputView());
    const auto idle = battleCapture.Output();
    Apply_Battlefield_Zoom();
    VIEW_CHECK(battleCapture.Output() == idle && battleCapture.InputReady());

    // Returning to the original dimensions does not revive the original
    // image. A new primary copy and a successful paint are both required.
    Reset_Battlefield_Zoom();
    VIEW_CHECK(VisibleSurface == nativePrimary && !Battlefield_Active() && !native.primary);
    VIEW_CHECK(!battleCapture.Visible(nativePrimary) && !battleCapture.InputReady());
    VIEW_CHECK(render() && !battleCapture.InputReady() && paint() && battleCapture.InputReady());
    VIEW_CHECK(inputView(true));
    VIEW_CHECK(WorldLifetime() == before);
    std::puts("PASS 100 -> 75 -> 100 camera exchange, cover, new copy, animated crop, thumbnail and input publication.");

    // The row, count, tab and physical ordinal stay constant. A second
    // replacement before Present must keep A visible and discard B.
    const BattlefieldCameo a{1,2,6,520,0}, b{1,2,6,521,0}, c{1,2,6,521,1}, blank{};
    VIEW_CHECK(render(&a) && !Battlefield_Cameo_Allowed(3,a) && paint());
    VIEW_CHECK(Battlefield_Cameo_Allowed(3,a) && !Battlefield_Cameo_Allowed(3,b));
    VIEW_CHECK(!Battlefield_Cameo_Allowed(3,{1,2,7,520,0}) &&
        !Battlefield_Cameo_Allowed(3,{2,2,6,520,0}) && !Battlefield_Cameo_Allowed(3,{1,3,6,520,0}));
    VIEW_CHECK(render() && paint() && Battlefield_Cameo_Allowed(3,a)); // retained, no redraw
    VIEW_CHECK(render(&b) && Battlefield_Cameo_Allowed(3,a) && !Battlefield_Cameo_Allowed(3,b));
    VIEW_CHECK(render(&c) && Battlefield_Cameo_Allowed(3,a) && !Battlefield_Cameo_Allowed(3,c));
    VIEW_CHECK(paint() && Battlefield_Cameo_Allowed(3,c) && !Battlefield_Cameo_Allowed(3,b));
    VIEW_CHECK(render(&blank) && Battlefield_Cameo_Allowed(3,c) && paint() && !Battlefield_Cameo_Allowed(3,c));
    VIEW_CHECK(!Battlefield_Cameo_Allowed(-1,a) && !Battlefield_Cameo_Allowed(1024,a));
    std::puts("PASS retained cameo: same-slot replacement, rejected candidate, nested paint, variant and empty cell.");

    // Distinct displayed, sealed and recording images can coexist. Exercise
    // native picks, retained buttons and the general HUD history with the
    // very same receipts, including a detach in the middle image.
    {
        HudInputs<int> panel;
        const auto record = [&](BattlefieldCameo item, int value, bool ahead) -> bool {
            const auto image = battleCapture.Begin(ahead);
            HudPaintScope hud(image);
            panel.Begin() = value;
            Record_Battlefield_Cameo(3,item);
            PointerFrame hits(image);
            if (value != 2) VIEW_CHECK(tactical.Add_To_Selectables(&first, {20,20}));
            if (value != 1) VIEW_CHECK(tactical.Add_To_Selectables(&second, {30,30}));
            return true;
        };
        const auto copy = [&]() -> bool {
            VIEW_CHECK(battleCapture.Complete(battleCapture.Read(), CompositeSurface));
            battleCapture.Copied(CompositeSurface, VisibleSurface);
            Request_Game_Present();
            return true;
        };
        VIEW_CHECK(record(a,1,false) && copy() && paint());
        const auto visible = battleCapture.PresentedPixels();
        VIEW_CHECK(panel.Shown() && *panel.Shown() == 1 && tactical.Selectable_Count() == 1);
        VIEW_CHECK(record(b,2,false) && copy() && battleCapture.CanRecord());
        const auto queued = battleCapture.Output();
        // A secondary paint between Copy and Present owns no input receipt.
        panel.Begin() = 99;
        VIEW_CHECK(record(a,3,true) && battleCapture.InFlightPixels() == queued.pixels);
        int* const candidate = &panel.Begin();
        VIEW_CHECK(*candidate == 3);
        VIEW_CHECK(panel.Shown() && *panel.Shown()==1 && tactical.Selectable_Object(0)==&first);
        VIEW_CHECK(Battlefield_Cameo_Allowed(3,a) && !Battlefield_Cameo_Allowed(3,b));
        // The real raster test verifies the window callback. Here the
        // explicit acknowledgement isolates promotion of the three banks.
        battleCapture.Presented(queued,true);
        battleCapture.EndRecording();
        VIEW_CHECK(panel.Shown() && *panel.Shown()==2 && tactical.Selectable_Count()==1);
        VIEW_CHECK(tactical.Selectable_Object(0)==&second && Battlefield_Cameo_Allowed(3,b));
        VIEW_CHECK(!Battlefield_Cameo_Allowed(3,a) && battleCapture.Waiting());
        // A second pass for the same frame reuses its bank, even though the
        // preceding Present just freed a lower numbered slot.
        VIEW_CHECK(&panel.Begin() == candidate);
        panel.Begin() = 33;
        VIEW_CHECK(copy() && paint() && panel.Shown() && *panel.Shown()==33 && tactical.Selectable_Count()==2);
        VIEW_CHECK(tactical.Selectable_Object(0)==&first && tactical.Selectable_Object(1)==&second);
        NativeHudPress::Fetched(visible);
        {
            NativeHudPress oldClick(true);
            VIEW_CHECK(Battlefield_Cameo_Allowed(3,a) && !Battlefield_Cameo_Allowed(3,a,true));
        }
        VIEW_CHECK(record(b,2,false) && copy());
        const auto lost = battleCapture.Output();
        VIEW_CHECK(record(c,1,true));
        tactical.Detach(&second, true);
        battleCapture.Presented(lost, true);
        battleCapture.EndRecording();
        VIEW_CHECK(tactical.Selectable_Count()==1 && !tactical.Selectable_Object(0));
        VIEW_CHECK(copy() && paint() && tactical.Selectable_Object(0)==&first);
        battleCapture.Presented(lost,true);
        VIEW_CHECK(battleCapture.PresentedPixels()==battleCapture.Read() && panel.Shown() && *panel.Shown()==1);
        VIEW_CHECK(Battlefield_Cameo_Allowed(3,c) && !Battlefield_Cameo_Allowed(3,b));
        VIEW_CHECK(render(&blank) && paint() && tactical.Selectable_Count()==2);
        std::puts("PASS double-frame: three input receipts, queued ABA click, detached pending hit and stale acknowledgement.");
    }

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
        if (!render() || !paint()) return false;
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

    // Only input-affecting data can retire a held control. Neither a new
    // progress stage nor native queue reindexing changes the pinned order.
    VIEW_CHECK(beginDrag());
    grid.stages[2] = 37;
    quickBar.Shift(0, 0, 1);
    VIEW_CHECK(drop() && quickBar.revision == order + 1 && quickBar.items[0].index == 1);
    VIEW_CHECK(beginDrag() && quickBar.Add({1, 5}));
    const auto pinned = quickBar.revision;
    grid.revision = pinned; // New list already drawn before the button-up.
    VIEW_CHECK(drop() && quickBar.revision == pinned && quickBar.items[0].index == 1);
    VIEW_CHECK(beginDrag());
    grid.top = 1; // Release still lands in the same local row.
    VIEW_CHECK(drop() && quickBar.revision == pinned);
    grid.top = 0;
    VIEW_CHECK(beginDrag());
    quickBar.Page(2, 1);
    VIEW_CHECK(drop() && quickBar.revision == pinned); // scroll requested but not drawn
    quickBar.Page(2, -1);
    VIEW_CHECK(beginDrag());
    quickBar.Remove(2); // Native removal already reset quickBar.drag.
    VIEW_CHECK(drop() && !Pick_Grid_Control(right, 1, true, false, true));
    VIEW_CHECK(beginDrag());
    RetireGridPress();
    VIEW_CHECK(drop() && !Pick_Grid_Control(right, 1, true, false, true));
    grid.revision = quickBar.revision;
    VIEW_CHECK(render() && paint() && !Battlefield_Control_Blocked(left,1));
    grid.left = 160;
    VIEW_CHECK(render()); // Copied replacement, but the old controls are still visible.
    VIEW_CHECK(Battlefield_Control_Blocked(left,1) && Battlefield_Control_Blocked(left+160,1));
    VIEW_CHECK(!Battlefield_Control_Blocked(600,400) && !Battlefield_Contains(left,1));
    VIEW_CHECK(!Capture_Battlefield_Input_View().Contains(left,1));
    VIEW_CHECK(Pick_Grid_Control(left,1,true,false,false) && quickBar.drag == -1);
    const auto pageOffset = quickBar.offset;
    VIEW_CHECK(Scroll_Build_Grid(left,1,false) && quickBar.offset == pageOffset);
    VIEW_CHECK(paint() && !Battlefield_Control_Blocked(left+160,1));
    grid.left = 0;
    VIEW_CHECK(render() && paint());
    const auto quick = grid;
    grid.six = true;
    grid.header = 16;
    grid.lower.y = 0;
    VIEW_CHECK(render() && paint());
    VIEW_CHECK(Pick_Grid_Control(1, 1, false, false, false) && gridPress.control == GridGesture::Category);
    grid.top = 1;
    VIEW_CHECK(!gridPress.Current() && Pick_Grid_Control(1, 1, false, false, true));
    grid = {};
    const auto radar = floatingRadar;
    floatingRadar.left = 100;
    floatingRadar.width = 160;
    floatingRadar.hidden = true;
    VIEW_CHECK(render() && paint());
    VIEW_CHECK(Pick_Grid_Control(259, 1, false, false, false) && gridPress.control == GridGesture::Grip);
    floatingRadar.left = 101;
    VIEW_CHECK(!gridPress.Current() && Pick_Grid_Control(259, 1, false, false, true));
    floatingRadar = radar;
    grid = quick;
    std::puts("PASS grid gestures: stable progress/reindex, changed pins/geometry, pending page, removed shortcut, category and radar grip.");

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

        const auto before = battleCapture.Output();
        const auto shown = battleCapture.PresentedPixels();
        const auto cover = battleCapture.CoverRevision();
        const auto press = battleCapture.Input();
        VIEW_CHECK(mouse(WM_LBUTTONDOWN) && keys.Put(KN_C));
        Windows_Procedure(window, WM_CANCELMODE, 0, 0);
        VIEW_CHECK(!battleCapture.Accepts(press) && battleCapture.InputReady());
        VIEW_CHECK(battleCapture.Output() == before && battleCapture.PresentedPixels() == shown &&
            battleCapture.CoverRevision() == cover);
        VIEW_CHECK(mouse(WM_LBUTTONUP) && take(KN_NONE) && take(KN_C) && take(KN_NONE));
        VIEW_CHECK(mouse(WM_LBUTTONDOWN) && mouse(WM_LBUTTONUP));
        Windows_Procedure(window, WM_CAPTURECHANGED, 0, 0);
        VIEW_CHECK(take(KN_LMOUSE) && take(KN_LMOUSE | KN_RLSE_BIT) && !keys.Has_Queued_Input());
        std::puts("PASS cancelled pointer: held up, queued down and adjacent key, normal capture release and unchanged image.");
    }

    VIEW_CHECK(Check_Viewport_Gadget(window,[&](const BattlefieldCameo& item,bool show=true) {
        return render(&item) && (!show || paint());
    }));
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
    VIEW_CHECK(inputView(false));
    VIEW_CHECK(!(Map.*ViewportGesture::band) && !(Map.*ViewportGesture::tentative) &&
        tactical.RubberBandStart == Point2D(0, 0) && tactical.RubberBandEnd == Point2D(0, 0));
    const auto changed = battleCapture.Output();
    SetCrop(battlePresentation.crop);
    VIEW_CHECK(battleCapture.Output() == changed && paint() && battleCapture.InputReady());
    VIEW_CHECK(inputView(true) && occludedInputView());
    VIEW_CHECK(!battleCapture.Accepts(wheel) && battleCapture.Read() == pageStamp);
    const auto current = battleCapture.Input();
    Reset_Battlefield_Zoom();
    VIEW_CHECK(!Battlefield_Active() && !battleCapture.Accepts(current) && paint() && battleCapture.InputReady());
    VIEW_CHECK(battleCapture.Read() == pageStamp && WorldLifetime() == before);
    std::puts("PASS two wheel notches, unchanged crop, animated zoom-in cancellation, stable hits and restored fit.");
    std::puts("PASS captured published input mappings: native, zoom, animated crop, UI bands, pending barrier and same-query retirement.");
    return true;
}
