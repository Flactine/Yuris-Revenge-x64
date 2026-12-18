// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/battlefield_camera.h"
#include "game/battlefield_bounds.h"
#include "game/extensions/cinema.h"
#include "game/extensions/service_lookup.h"
#include "game/extensions/tactical_zoom.h"
#include "game/extensions/line_sidebar.h"
#include "game/sidebar_scale.h"
#include "game/sidebar_modules.h"
#include "display/battle_presentation.h"
#include "rect.h"
#include "geometry.h"
#include "dsurface.h"
#include "bsurface.h"
#include "_surface.h"
#include "_rect.h"
#include "_map.h"
#include "_convert.h"
#include "convert.h"
#include "draw.h"
#include "shapeset.h"
#include "_tactica.h"
#include "globals.h"
#include "scenario.h"
#include "session.h"
#include "mouse.h"
#include "tactical.h"
#include "zbuffer.h"
#include "abuffer.h"
#include "game/gpu_sprite_batch.h"
#include "game/gpu_shroud.h"
#include <chrono>
#include <memory>
#include <utility>

extern bool Debug_Map;
extern bool GameInFocus;
extern bool UserInputLocked;
extern HouseClass* DAT_00AC1198;
bool Exchange_Window_Surface(DSurface*, Surface*&);

namespace YR::Display {
namespace {
BattleCamera camera;
BattleZoomRequest request;
struct CameraCut {
    int target{};
    bool smooth{};
    uint64_t revision{};
    int retries{};
    int width{}, height{};
    Coord center{};
} pendingCut, pinned;
Point2D pinnedPosition{};
struct ZoomOptions {
    int duration{BattleView::Duration};
    bool smooth{};
    uint64_t messageRevision{};
} zoomOptions;
using Clock = std::chrono::steady_clock;
auto NowMs() noexcept
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}
struct Motion {
    Clock::time_point start{};
    BattleView from{}, to{};
    int target{};
    int duration{BattleView::Duration};
    int Elapsed() const noexcept
    {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start);
        return elapsed.count() >= duration ? duration : int(elapsed.count());
    }
};
Motion motion;
BattleSlide edge, drawer;
BattleSlide gridSlide;
int requestedColumns{}, offsets[4]{};
int dockShift{};
struct Planes {
    std::unique_ptr<DSurface> primary, composite;
    std::unique_ptr<Surface> tile;
    std::unique_ptr<ZBuffer> depth;
    std::unique_ptr<ABuffer> alpha;

    // Tactical::Render swaps tile and composite on a pan. Both must fit
    // the native button strip even when the rendered world is narrower.
    bool Prepare(const BattleCamera& next, int sidebar, bool staged)
    {
        const Rect view(next.left, 0, next.width, next.height);
        if (!primary) {
            primary.reset(DSurface::Create_Memory_Surface(next.Pitch() + sidebar, next.Rows()));
            if (!primary) return false;
            depth = std::make_unique<ZBuffer>(view);
            if (staged) return true;
        }
        const int pitch = next.Pitch() + next.left, rows = next.height + next.Bar;
        if (!composite) {
            composite.reset(DSurface::Create_Memory_Surface(pitch, rows));
            if (!composite) return false;
            alpha = std::make_unique<ABuffer>(view);
            if (staged) return true;
        }
        if (!tile) tile.reset(DSurface::Create_Memory_Surface(pitch, rows));
        return bool(tile);
    }
};

// Keep the native planes for allocation-free recovery before dialogs, scripts
// and scenario teardown. Other sizes live only while active or being prepared.
Planes native;
std::unique_ptr<BSurface> hud;
std::unique_ptr<DSurface> radarPanel;
std::unique_ptr<DSurface> drawerPanel;
std::unique_ptr<DSurface> gridPanel;
std::unique_ptr<DSurface> gridArt;
BattleCamera docked;
bool wantRadar = false;
bool forcedWide = false;

struct Preparation {
    Planes planes;
    int requestZoom{}, left{}, width{}, height{}, sidebar{};

    bool Matches(const BattleCamera& next, int bar) const
    {
        return next.left == left && next.width == width && next.height == height && bar == sidebar;
    }
};
Preparation preparing;

void UpdateMargins()
{
    // Match Tactical::Clamp_To_Tactical_Rect even after a mission expands LocalRect.
    const auto gap = Map_Margins(Map.LocalRect, camera.width, camera.height);
    battlePresentation.outside = {gap.X, gap.Y};
}

BattleCamera Current()
{
    return !camera.Native() ? camera :
        BattleCamera::Make(TacticalRect.X, TacticalRect.Width, TacticalRect.Height, 100);
}

void PrepareWiderView(std::int64_t remaining)
{
    const auto old = Current();
    const int bar = VisibleRect.Width - old.screenWidth;
    if (request.target >= 100) return;
    const int minimum = old.MinimumZoom(bar);
    // Give a second notch half the existing burst window to arrive before
    // preparing an intermediate size. At the widest level start immediately.
    if (request.target > minimum && remaining > 20) return;
    const auto next = BattleCamera::Make(old.left, old.screenWidth, old.screenHeight, request.target);
    if (old.percent <= next.percent || !next.Fits(bar)) return;
    if (!preparing.Matches(next, bar))
        preparing = {{}, request.target, next.left, next.width, next.height, bar};
    try {
        if (preparing.planes.Prepare(next, bar, true)) return;
    } catch (const std::bad_alloc&) {}
    preparing = {};
    request.widenAt = 0; // Let Install handle a failed allocation once.
}

bool Install(int zoom, Point2D center, bool floating = Floating_Radar(), const CameraCut* fixed = &pinned)
{
    const bool layoutChange = floating != Floating_Radar();
    const bool lock = fixed && fixed->width > 0;
    if (zoom == camera.percent && !layoutChange && lock == camera.fixed &&
        (!lock || (camera.width == fixed->width && camera.height == fixed->height))) return true;
    const auto old = Current();
    const auto base = Floating_Radar() ? docked : old;
    auto next = BattleCamera::Make(floating ? 0 : base.left,
        floating ? VisibleRect.Width : base.screenWidth, base.screenHeight, zoom);
    if (lock) {
        next.fixed = true;
        next.width = fixed->width;
        next.height = fixed->height;
    }
    const int sidebar = VisibleRect.Width - next.screenWidth;
    const bool reset = next.Native() && !floating;
    const auto panel = !floating ? RadarPanelLayout{} : layoutChange
        ? Floating_Radar_Layout(VisibleRect.Width, SidebarClass::TabButtons[0].Y) : floatingRadar;
    if (floating && (!SidebarSurface || panel.sourceHeight <= 0 ||
        panel.sourceHeight > SidebarSurface->Get_Height() || panel.left < 0 ||
        panel.height > next.screenHeight)) return false;
    if (!TacticalMap || !CompositeSurface || !TileSurface || !VisibleSurface || !DepthBuffer || !AlphaBuffer ||
        CompositeSurface->Is_Locked() || TileSurface->Is_Locked() || (!reset && !next.Fits(sidebar))) return false;

    const Rect view(next.left, 0, next.width, next.height);
    Planes pending;
    auto& target = reset ? native : pending;
    std::unique_ptr<BSurface> overlay;
    std::unique_ptr<DSurface> newPanel;
    if (!reset) {
        try {
            if (floating && layoutChange) {
                newPanel.reset(DSurface::Create_Memory_Surface(panel.width, panel.height));
                if (!newPanel) return false;
            }
            if (preparing.Matches(next, sidebar)) pending = std::move(preparing.planes);
            if (!pending.Prepare(next, sidebar, false)) return false;
            if (!hud) overlay = std::make_unique<BSurface>(VisibleRect.Width, VisibleRect.Height, 2);
        } catch (const std::bad_alloc&) { return false; }
    }
    if (!target.primary) return false;
    Surface* previous = nullptr;
    if (!Exchange_Window_Surface(target.primary.get(), previous)) return false;
    target.primary.release();
    Planes retired;
    auto& prior = old.Native() && !Floating_Radar() ? native : retired;
    prior.primary.reset(static_cast<DSurface*>(previous));
    prior.composite.reset(std::exchange(CompositeSurface, target.composite.release()));
    prior.tile.reset(std::exchange(TileSurface, target.tile.release()));
    if (LogicalSurface == previous) LogicalSurface = VisibleSurface;
    if (LogicalSurface == prior.composite.get()) LogicalSurface = CompositeSurface;
    if (LogicalSurface == prior.tile.get()) LogicalSurface = TileSurface;
    Forget_Sprite_Surface(prior.composite.get());
    Forget_Sprite_Surface(prior.tile.get());
    Shroud_Reset(*AlphaBuffer, false);
    prior.alpha.reset(std::exchange(AlphaBuffer, target.alpha.release()));
    prior.depth.reset(std::exchange(DepthBuffer, target.depth.release()));
    if (reset) {
        Set_Battle_Presentation({});
        CompositeSurface->Fill(0);
        TileSurface->Fill(0);
        DepthBuffer->Set_Scroll(ZBUFFER_MAX);
        DepthBuffer->Fill(0xffff);
        AlphaBuffer->Fill(0x7f);
    } else {
        if (overlay) hud = std::move(overlay);
        Set_Battle_Presentation({{next.Pitch() + sidebar, next.Rows()}, {VisibleRect.Width, VisibleRect.Height},
            {next.left, 0, next.left + next.width, next.height},
            {next.left, 0, next.left + next.screenWidth, next.screenHeight}});
        battlePresentation.smoothDownscale = zoomOptions.smooth;
        if (next.fixed) {
            const auto d = next.Destination();
            battlePresentation.image = {d.x, d.y, d.x+d.w, d.y+d.h};
        }
        Shroud_Reset(*AlphaBuffer, true);
    }
    Note_Terrain_Clear(*CompositeSurface, 0);
    Note_Terrain_Clear(*TileSurface, 0);
    if (layoutChange) {
        edge = {};
        drawer = {};
        dockShift = 0;
        drawerPanel.reset();
        gridPanel.reset();
        gridArt.reset();
        buildGrid = {};
        gridSlide = {};
        if (floating) docked = old;
        floatingRadar = panel;
        radarPanel = std::move(newPanel);
        DisplayClass::Set_Tactical_Input_Rect({next.left, 0, next.screenWidth, next.screenHeight});
        // The old background gadget catches moves below the radar.
        SidebarClass::Background.Set_Size(floating ? 0 : Sidebar_Screen_Width(),
            floating ? 0 : VisibleRect.Height - SidebarClass::Background.Y);
    }
    camera = next;
    if (floating) {
        battlePresentation.panelWidth = panel.width;
        battlePresentation.panelHeight = panel.height;
        if (edge.Active()) battlePresentation.shift = edge.Advance(NowMs(), panel.width);
    }
    if (!reset) UpdateMargins();
    TacticalRect = view;
    TacticalMap->CellRedrawCount = 0;
    TacticalMap->SelectableCount = 0;
    Tactical::DirtyAreas.Reset_Active();
    TacticalMap->DesiredTacticalCoord = center;
    TacticalMap->Set_View_Dimensions(view);
    Map.IsForceCompleteRedraw = true;
    Map.IsToBlitSidebar = true;
    Map.Flag_To_Redraw(GS_REDRAW_ALL);
    return true;
}

void ClearMotion()
{
    motion = {};
    battlePresentation.crop = {};
    if (camera.Native() && !Floating_Radar()) {
        Set_Battle_Presentation();
        hud.reset();
    }
}

void StartMotion()
{
    const auto old = Current();
    // Advance the old animation before retargeting. Reusing only the last
    // displayed rectangle would freeze the view on every wheel event.
    const auto view = motion.target ? motion.from.Towards(motion.to, motion.Elapsed(), motion.duration) : Battlefield_View();
    const int sidebar = VisibleRect.Width - old.screenWidth;
    auto destination = [&](int percent) {
        return BattleCamera::Make(old.left, old.screenWidth, old.screenHeight, percent);
    };
    if (request.target == 50 && !destination(50).Fits(sidebar)) request.target = 75;
    const auto next = destination(request.target);
    if (next.percent != 100 && !next.Fits(sidebar)) {
        request.target = motion.target ? motion.target : old.percent;
        return;
    }
    const bool anchor = old.Contains(request.x, request.y);
    int x = anchor ? view.X(request.x, old) - next.X(request.x) : view.x + view.width / 2 - next.width / 2;
    int y = anchor ? view.Y(request.y, old) - next.Y(request.y) : view.y + view.height / 2 - next.height / 2;
    auto from = view;
    // Use the larger of the two views throughout the transition. Allocate
    // once on entry when widening, or once on completion when narrowing.
    if (next.percent < old.percent) {
        const int ox = TacticalMap->TacPixelX, oy = TacticalMap->TacPixelY;
        if (!Install(next.percent, {ox + x + next.width / 2, oy + y + next.height / 2})) {
            request.target = motion.target ? motion.target : old.percent;
            return;
        }
        from.x = std::clamp(ox + view.x - TacticalMap->TacPixelX, 0, next.width - view.width);
        from.y = std::clamp(oy + view.y - TacticalMap->TacPixelY, 0, next.height - view.height);
        x = y = 0;
    } else {
        const auto gap = battlePresentation.outside;
        auto limit = [](int p, int span, int outside) {
            if (span < outside) return span / 2;
            return std::clamp(p, outside / 2, span - (outside + 1) / 2);
        };
        x = limit(x, old.width - next.width, gap.cx);
        y = limit(y, old.height - next.height, gap.cy);
    }
    // At 100% the original surfaces already have the right size. Only the
    // temporary HUD and the presentation transform need to be enabled.
    if (camera.percent == 100) {
        camera = Current();
        try {
            if (!hud) hud = std::make_unique<BSurface>(VisibleRect.Width, VisibleRect.Height, 2);
        } catch (const std::bad_alloc&) {
            ClearMotion();
            request.target = 100;
            return;
        }
        const SIZE size{VisibleRect.Width, VisibleRect.Height};
        const RECT world{camera.left, 0, camera.left + camera.width, camera.height};
        Set_Battle_Presentation({size, size, world, world});
        UpdateMargins();
    }
    motion = {Clock::now(), from, {x, y, next.width, next.height}, next.percent, zoomOptions.duration};
}

void AnnounceZoom()
{
    if (!zoomOptions.messageRevision || !PlayerPtr ||
        zoomOptions.messageRevision != GameExtensions::GameModule().ServiceRevision()) return;
    const auto* api = GameExtensions::Lookup<YR_TacticalZoomV1>(YR_TACTICAL_ZOOM_SERVICE, 1);
    wchar_t text[192]{};
    if (api && api->message && api->message(api->state, camera.percent, text, 192) && *text) {
        text[191] = 0;
        Session.Messages.Add_Message(nullptr, 0, text, PlayerPtr->Scheme, TextPrintType(0x4046), 225, true);
    }
}
} // namespace

BattleView Battlefield_View() noexcept
{
    const auto& r = battlePresentation.crop;
    if (r.right) return {r.left, r.top, r.right - r.left, r.bottom - r.top};
    return {0, 0, TacticalRect.Width, TacticalRect.Height};
}

BattleView Battlefield_Visible_View() noexcept
{
    auto view = Battlefield_View();
    if (battlePresentation.shift) {
        const int cut = int(battlePresentation.shift) * view.width / camera.screenWidth;
        view.x += cut;
        view.width -= cut;
    }
    return view;
}

static bool AtRightLimit() noexcept
{
    auto point = TacticalMap->Get_Tactical_Position();
    ++point.X;
    return TacticalMap->Clamp_Pixel_To_Tactical(point).X < point.X;
}

bool Battlefield_Edge_Scroll(bool east, bool apply) noexcept
{
    if (camera.fixed) return false;
    if (!Floating_Radar() || !TacticalMap || Debug_Map || SpecialDialog || UserInputLocked) return false;
    if (east ? !AtRightLimit() : !edge.Active()) return false;
    if (apply) edge.Aim(east, NowMs());
    return true;
}

bool Battlefield_Active() noexcept { return Floating_Radar() || !camera.Native() || motion.target != 0; }
bool Battlefield_Fixed() noexcept { return camera.fixed; }
int Battlefield_Screen_Width() noexcept { return Battlefield_Active() ? camera.screenWidth : TacticalRect.Width; }
int Battlefield_Screen_Height() noexcept { return Battlefield_Active() ? camera.screenHeight : TacticalRect.Height; }
int Battlefield_Screen_Left() noexcept { return TacticalRect.X; }
int Battlefield_Bar_Offset() noexcept { return Battlefield_Active() ? camera.height - camera.screenHeight : 0; }
static Rect NativeMapArea() noexcept
{
    const auto& view = TacticalRect;
    if (Debug_Map) return view;
    const auto gap = Map_Margins(Map.LocalRect, view.Width, view.Height);
    return {view.X + gap.X / 2, view.Y + gap.Y / 2, view.Width - gap.X, view.Height - gap.Y};
}

void Mask_Native_Map_Edges(Surface& surface)
{
    // Zoom and floating radar already clip in the DX11 presentation shader.
    if (Battlefield_Active()) return;
    const auto& view = TacticalRect;
    const auto area = NativeMapArea();
    if (area == view) return;
    const int left = area.X - view.X, top = area.Y - view.Y;
    const int right = view.Width - area.Width - left, bottom = view.Height - area.Height - top;
    if (top) surface.Fill_Rect(Rect(view.X, view.Y, view.Width, top), 0);
    if (bottom) surface.Fill_Rect(Rect(view.X, area.Y + area.Height, view.Width, bottom), 0);
    if (left) surface.Fill_Rect(Rect(view.X, area.Y, left, area.Height), 0);
    if (right) surface.Fill_Rect(Rect(area.X + area.Width, area.Y, right, area.Height), 0);
}

bool Battlefield_Contains(int x, int y) noexcept
{
    if (floatingRadar.Contains(x, y) || buildGrid.Contains(x, y)) return false;
    if (drawer.Active() && battlePresentation.drawerWidth && x >= camera.screenWidth - int(battlePresentation.drawerWidth))
        return false;
    if (!Battlefield_Active()) return NativeMapArea().Is_Point_Within(Point2D(x, y));
    if (!camera.Contains(x, y)) return false;
    x += int(battlePresentation.shift);
    if (x >= camera.left + camera.screenWidth) return false;
    if (camera.fixed && !camera.Destination().Contains(x-camera.left, y)) return false;
    const auto gap = battlePresentation.outside;
    const auto view = Battlefield_View();
    return (!gap.cx || unsigned(view.X(x, camera) - gap.cx / 2) < unsigned(camera.width - gap.cx)) &&
        (!gap.cy || unsigned(view.Y(y, camera) - gap.cy / 2) < unsigned(camera.height - gap.cy));
}

void Battlefield_To_Render(int& x, int& y) noexcept
{
    if (!Battlefield_Active()) return;
    const auto view = Battlefield_View();
    x = camera.left + view.X(x + int(battlePresentation.shift), camera);
    y = view.Y(y, camera);
}

void Battlefield_Camera_Action(int action, int param3, int param4, int param5) noexcept
{
    if (!ScenarioActive) return;
    const auto* fixed = GameExtensions::Lookup<YR_FixedViewV1>(YR_FIXED_VIEW_SERVICE, 1);
    if (fixed && fixed->plan && fixed->accept) {
        const int mode = fixed->plan(fixed->state, action, param3, param4, param5);
        if (mode) {
            CameraCut next{100, false, GameExtensions::GameModule().ServiceRevision()};
            if (mode > 0) {
                auto plane = Current();
                plane.width = param3;
                plane.height = param4;
                if (param3 < 1 || param3 > 8192 || param4 < 1 || param4 > 8192 ||
                    !plane.Fits(VisibleRect.Width - plane.screenWidth) ||
                    !Scen || !Scen->Is_Valid_Waypoint(param5) ||
                    !Map.Is_Valid(Scen->Get_Waypoint_Cell(param5))) return;
                next.width = param3;
                next.height = param4;
                next.center = Scen->Get_Waypoint_Coord(param5);
            }
            fixed->accept(fixed->state);
            pendingCut = next;
            return;
        }
    }
    if (camera.fixed || pendingCut.width) return;
    const auto* api = GameExtensions::Lookup<YR_CameraActionV1>(YR_CAMERA_ACTION_SERVICE, 1);
    if (!api || !api->cut) return;
    const auto current = Current();
    const auto rev = GameExtensions::GameModule().ServiceRevision();
    const int target = pendingCut.target && pendingCut.revision == rev ? pendingCut.target : request.target;
    const YR_ZoomInputV1 input{current.screenWidth, current.screenHeight,
        current.MinimumZoom(VisibleRect.Width - current.screenWidth), 200, target};
    YR_ZoomDecisionV1 out{};
    if (api->cut(api->state, action, param3, &input, &out) &&
        out.percent >= input.minimum && out.percent <= input.maximum)
        pendingCut = {out.percent, out.smooth_downscale != 0, rev};
}

bool Battlefield_Zoom_Input(int x, int y, int wheelDelta, bool reset, bool control) noexcept
{
    if (camera.fixed || pendingCut.width) return true;
    if (!GameActive || !ScenarioActive || !TacticalActive || !TacticalMap || UserInputLocked ||
        drawer.Active() || Debug_Map || SpecialDialog != SDLG_NONE || TacticalMap->ZoomFactor != 1.0 || !Battlefield_Contains(x, y))
        return false;
    const auto current = Current();
    const int minimum = current.MinimumZoom(VisibleRect.Width - current.screenWidth);
    const auto* api = GameExtensions::Lookup<YR_TacticalZoomV1>(YR_TACTICAL_ZOOM_SERVICE, 1);
    if (api && api->request) {
        const YR_ZoomInputV1 input{current.screenWidth, current.screenHeight, minimum, 200,
            request.target, wheelDelta, control, reset};
        YR_ZoomDecisionV1 decision{};
        if (!api->request(api->state, &input, &decision) ||
            decision.percent < minimum || decision.percent > input.maximum) return true;
        request.x = x + int(battlePresentation.shift);
        request.y = y;
        request.wheel = 0;
        request.target = decision.percent;
        zoomOptions = {std::clamp(decision.duration_ms, 0, 500), decision.smooth_downscale != 0,
            GameExtensions::GameModule().ServiceRevision()};
    } else {
        zoomOptions = {};
        request.Queue(x + int(battlePresentation.shift), y, wheelDelta, reset, minimum);
    }
    if (zoomOptions.duration) request.Coalesce(camera.percent, NowMs());
    else request.widenAt = 0;
    return true;
}

void Toggle_Floating_Radar() noexcept
{
    if (Debug_Map || UserInputLocked || !Map.IsSidebarActive || Map.Is_Playing_Movie()) return;
    if (buildGrid.columns || (requestedColumns && !Floating_Radar())) {
        requestedColumns = requestedColumns ? 0 : buildGrid.columns;
        return;
    }
    requestedColumns = 0;
    wantRadar = !wantRadar;
}

void Change_Build_Grid(bool toggleQuick) noexcept
{
    if (Debug_Map || UserInputLocked || !Map.IsSidebarActive || Map.Is_Playing_Movie() ||
        PlayerPtr == DAT_00AC1198) return;
    wantRadar = true;
    quickBar.drag = -1;
    if (toggleQuick) {
        if (!requestedColumns) requestedColumns = 2;
        quickBar.enabled = !quickBar.enabled;
    } else {
        requestedColumns = requestedColumns < 2 || requestedColumns >= 8 ? 2 : requestedColumns + 1;
    }
}

static int VisibleCameos(int tab)
{
    return GameExtensions::LineSidebar::Visible(tab, Map.Column[tab].BuildableCount);
}

bool Scroll_Build_Grid(int x, int y, bool up) noexcept
{
    if (!buildGrid.Contains(x, y)) return false;
    const auto& pane = buildGrid.At(y);
    const int stride = buildGrid.columns;
    if (pane.tab < 0) {
        quickBar.Page(stride, up ? -1 : 1);
        return true;
    }
    auto& start = offsets[pane.tab];
    if (up) start = (std::max)(0, start - stride);
    else if (start + pane.rows * stride < VisibleCameos(pane.tab)) start += stride;
    return true;
}

bool Pick_Grid_Control(int x, int y, bool alt, bool right, bool release) noexcept
{
    const auto& g = buildGrid;
    if (release) {
        if (quickBar.drag < 0) return false;
        const int slot = g.SlotAt(x, y);
        quickBar.Drop(!UserInputLocked && slot >= 0 && slot < g.upper.count ? g.upper.offset + slot : -1);
        return true;
    }
    quickBar.drag = -1;
    if (g.slide || !g.Contains(x, y) || UserInputLocked) return false;
    if (g.upper.rows && (alt || right)) {
        const int slot = g.SlotAt(x, y);
        if (slot >= 0 && slot < g.upper.count) {
            if (g.revision != quickBar.revision) return true;
            if (right) quickBar.Remove(g.upper.offset + slot);
            else quickBar.drag = g.upper.offset + slot;
            return true;
        }
        if (!right && slot >= g.lower.first) {
            auto item = g.Entry(slot);
            if (item.tab == Map.ActiveTabIndex && unsigned(item.tab) < 4) {
                const int count = Map.Column[item.tab].BuildableCount;
                item.index = GameExtensions::LineSidebar::Source(item.tab,item.index,count);
                if (item.index < count && quickBar.Add(item)) quickBar.offset = quickBar.count - 1;
            }
            return true;
        }
    }
    if (right) return false;
    if (const int start = g.FooterAt(y); start >= 0) {
        const int dx = Sidebar_To_Design(x - g.TabLeft()) + SidebarRect.X;
        const int dy = Sidebar_To_Design(y - g.top - start);
        const auto hit = [&](const ShapeButtonClass& b) {
            return dx >= b.X && dx < b.X + b.Width && dy >= 7 && dy < 7 + b.Height;
        };
        const bool up = hit(SidebarClass::Waypoint);
        if (up || hit(SidebarClass::Upgrade)) {
            Scroll_Build_Grid(x, y, up);
        }
        return true;
    }
    return false;
}

static void ClearGrid()
{
    gridSlide = {};
    if (!buildGrid.columns) return;
    buildGrid = {};
    Set_Battle_Hud(nullptr, 0, {}, BattleHud::DrawerSlot);
    gridPanel.reset();
    gridArt.reset();
    battlePresentation.drawerWidth = 0;
    battlePresentation.panelWidth = floatingRadar.width;
    Map.IsForceCompleteRedraw = true;
    Map.IsToBlitSidebar = true;
}

static void UpdateGrid()
{
    const auto available = Grid_Tabs(VisibleCameos(0), VisibleCameos(1), VisibleCameos(2), VisibleCameos(3));
    if (!available || PlayerPtr == DAT_00AC1198) {
        offsets[0] = offsets[1] = offsets[2] = offsets[3] = 0;
        ClearGrid();
        return;
    }
    if (!(available & (1u << Map.ActiveTabIndex))) Map.SetTab(Next_Grid_Tab(available, -1));
    const auto& r = floatingRadar;
    const auto now = NowMs();
    gridSlide.Aim(requestedColumns != 0, now);
    BuildGrid g;
    const int registeredRows = Map.Max_Visible();
    if (registeredRows <= 0 || !SidebarSurface) { ClearGrid(); return; }
    const int registered = Map.GetVisibleCameoCount();
    g.buttonColumns = registered / registeredRows;
    if (g.buttonColumns < 2) { ClearGrid(); return; }
    g.pitch = SidebarClass::Cameos_Width(g.buttonColumns) / 2;
    g.sourceY = Map.Column[Map.ActiveTabIndex].Y;
    g.header = Sidebar_To_Screen(g.sourceY - r.sourceHeight);
    g.top = r.height - r.bevel;
    const auto* bottom = SidebarClass::SidebarBottomShape;
    const int footerHeight = bottom ? (std::max)(int(bottom->Get_Height()), 7 + SidebarClass::Upgrade.Height) : 0;
    g.footer = Sidebar_To_Screen(footerHeight);
    const int artRows = (SidebarSurface->Get_Height() - g.sourceY) / SidebarRowHeight;
    const int slots = (std::min)({60, registered, artRows * 2});
    const int space = camera.screenHeight - g.top;
    const int base = Sidebar_To_Screen(22 + 2 * g.pitch) - Sidebar_To_Screen(22);
    if (base <= 0 || slots < 2) { ClearGrid(); return; }
    const int fit = 3 + (std::max)(0, camera.screenWidth - SidebarMinFieldWidth - r.width) * 3 / base;
    const int desired = (std::min)(fit, requestedColumns ? requestedColumns : buildGrid.columns);
    const int primaryCount = VisibleCameos(Map.ActiveTabIndex);
    const int pairColumns = Grid_Columns(desired, primaryCount, quickBar.count, slots);
    // Quick slots contain persistent native indices, never selected-line indices.
    const bool showQuick = !GameExtensions::LineSidebar::Filtered() && quickBar.enabled && slots >= 4 && pairColumns >= 2 &&
        space >= g.header + 2 * Sidebar_To_Screen(pairColumns == 2 ? 50 : 33);
    g.columns = showQuick ? pairColumns : Grid_Columns(desired, primaryCount, 0, slots);
    if (g.columns < 2) { ClearGrid(); return; }
    g.width = BuildGrid::Width(g.pitch, g.columns);
    g.rowHeight = g.RowHeight();
    if (showQuick) {
        quickBar.Page(g.columns, 0);
        g.upper = {-1, 0, 1, quickBar.offset, (std::min)(quickBar.count - quickBar.offset, g.columns), 0};
        g.revision = quickBar.revision;
        g.height = g.rowHeight;
        if (quickBar.count > g.columns && space >= g.height + g.footer + g.header + g.rowHeight)
            g.height += g.footer;
    }
    if (space < g.height + g.header + g.rowHeight + g.footer) g.footer = 0;
    g.left = camera.screenWidth - g.width;
    g.slide = g.width - gridSlide.Advance(now, g.width);
    // A partial last page must not resize or scroll the normal strip.
    const int reserved = showQuick ? (std::min)(quickBar.count, g.columns) : 0;
    const int limit = (std::min)({5, (std::max)(1, (slots - reserved) / g.columns),
        (space - g.height - g.footer - g.header) / g.rowHeight});
    if (limit < 1) { ClearGrid(); return; }
    const int totalRows = (primaryCount + g.columns - 1) / g.columns;
    const int rows = (std::min)(totalRows, limit);
    auto& offset = offsets[Map.ActiveTabIndex];
    offset = std::clamp(offset / g.columns, 0, totalRows - rows) * g.columns;
    g.lower = {Map.ActiveTabIndex, g.upper.count, rows, offset,
        (std::min)(primaryCount - offset, rows * g.columns), g.height};
    g.height += g.header + rows * g.rowHeight;
    g.height += g.footer;
    if (!gridSlide.Active()) { ClearGrid(); return; }
    buildGrid.slide = g.slide;
    if (buildGrid != g) {
        buildGrid = g;
        Map.IsForceCompleteRedraw = true;
        Map.IsToBlitSidebar = true;
    }
    battlePresentation.drawerWidth = g.width - g.slide;
    battlePresentation.panelWidth = (std::max)(r.width, g.width - g.slide);
}

static void UpdateDrawer()
{
    preparing = {};
    auto center = TacticalMap->Get_Tactical_Position();
    if (!Floating_Radar()) {
        // Install the wide planes just once. Preserve the leftmost map pixel
        // unless the map limit forces the wider camera to move left.
        const int origin = TacticalMap->TacPixelX;
        const auto wide = BattleCamera::Make(0, VisibleRect.Width, TacticalRect.Height, camera.percent);
        if (!camera.fixed) center.X = origin + wide.width / 2;
        if (!Install(camera.percent, center, true)) {
            wantRadar = false;
            return;
        }
        dockShift = std::clamp((origin - TacticalMap->TacPixelX) * camera.screenWidth / camera.width,
            0, floatingRadar.width);
        drawer = {BattleSlide::Duration, true, NowMs()};
    }
    const auto now = NowMs();
    if (!drawer.Active()) dockShift = int(battlePresentation.shift);
    drawer.Aim(!wantRadar, now);
    const int width = floatingRadar.width;
    const int shown = drawer.Advance(now, width);
    battlePresentation.drawerWidth = shown;
    battlePresentation.radarLift = (shown * floatingRadar.gauge + width / 2) / width;
    const int base = edge.Advance(now, width);
    battlePresentation.shift = (base * (width - shown) + dockShift * shown + width / 2) / width;
    if (!drawer.Active()) {
        Set_Battle_Hud(nullptr, 0, {}, BattleHud::DrawerSlot);
        drawerPanel.reset();
        dockShift = 0;
    } else if (!wantRadar && drawer.elapsed == BattleSlide::Duration) {
        const auto narrow = BattleCamera::Make(docked.left, docked.screenWidth, docked.screenHeight, camera.percent);
        if (!camera.fixed) center.X = TacticalMap->TacPixelX + int(battlePresentation.shift) * camera.width / camera.screenWidth
            + narrow.width / 2;
        if (!Install(camera.percent, center, false)) wantRadar = true;
        else if (camera.percent == 100) ClearMotion();
    }
    if (Map.PendingObject) Map.Set_Cursor_Pos();
}

static void ApplyCameraCut()
{
    // Is_Scrolling also reports a cinematic input lock. Fixed views must
    // still be allowed to begin and end while the script owns the controls.
    if (!GameActive || !ScenarioActive || !TacticalActive || !TacticalMap ||
        (!camera.fixed && !pendingCut.width && Map.Is_Scrolling()) ||
        SpecialDialog || TacticalMap->ZoomFactor != 1.0) return;
    if (!GameInFocus || !Scen || Scen->IsGamePaused || Map.Is_Playing_Movie()) return;
    const auto view = Battlefield_View();
    const auto current = Current();
    const auto minimum = current.MinimumZoom(VisibleRect.Width - current.screenWidth);
    const int target = std::max(minimum, pendingCut.target);
    const auto previous = zoomOptions;
    zoomOptions = {0, pendingCut.smooth, 0};
    if (!Install(target, {TacticalMap->TacPixelX + view.x + view.width / 2,
            TacticalMap->TacPixelY + view.y + view.height / 2}, Floating_Radar(), &pendingCut)) {
        zoomOptions = previous;
        // A locked surface can become available next frame. Do not keep
        // retrying an allocation failure on every frame of the mission.
        if (++pendingCut.retries >= 3) pendingCut = {};
        return;
    }
    pinned = {};
    if (pendingCut.width) {
        pinned = pendingCut;
        TacticalMap->Set_Tactical_Position(pinned.center);
        pinnedPosition = TacticalMap->Get_Tactical_Position();
        edge = {};
        battlePresentation.shift = 0;
    }
    request = {};
    request.target = target;
    pendingCut = {};
    preparing = {};
    ClearMotion();
    if (Map.PendingObject) Map.Set_Cursor_Pos();
}

void Apply_Battlefield_Zoom()
{
    // Scripted cuts are also valid with the HUD hidden. Do not let a queued
    // cut reopen the sidebar or re-enable wheel input during a cinematic.
    if (pendingCut.target && pendingCut.revision != GameExtensions::GameModule().ServiceRevision()) pendingCut = {};
    if (camera.fixed && !pendingCut.target) {
        if (pinned.revision != GameExtensions::GameModule().ServiceRevision())
            pendingCut = {100, false, GameExtensions::GameModule().ServiceRevision()};
        else if (GameActive && ScenarioActive && TacticalActive && TacticalMap &&
                 TacticalMap->Get_Tactical_Position() != pinnedPosition) {
            TacticalMap->Set_Tactical_Position(pinned.center);
            pinnedPosition = TacticalMap->Get_Tactical_Position();
            Map.IsForceCompleteRedraw = true;
            Map.Flag_To_Redraw(GS_REDRAW_ALL);
        }
    }
    if ((camera.fixed || pendingCut.width) && pendingCut.target) {
        ApplyCameraCut();
        return;
    }
    if (forcedWide && !motion.target) {
        if (pendingCut.target) ApplyCameraCut();
        return;
    }
    if ((wantRadar != Floating_Radar() || drawer.Active()) && !motion.target && GameActive && ScenarioActive &&
        TacticalActive && TacticalMap && !Map.Is_Scrolling() && !SpecialDialog &&
        TacticalMap->ZoomFactor == 1.0 && !Map.Is_Playing_Movie()) UpdateDrawer();
    if (preparing.requestZoom && preparing.requestZoom != request.target) preparing = {};
    if (Battlefield_Active()) UpdateMargins();
    if (drawer.Active()) return;
    if (Floating_Radar() && (requestedColumns || buildGrid.columns)) UpdateGrid();
    if (edge.Active() && TacticalMap) {
        const auto now = NowMs();
        // Radar clicks, hotkeys and mission scripts can leave the limit directly.
        if (!AtRightLimit()) edge.Aim(false, now);
        const auto shift = unsigned(edge.Advance(now, battlePresentation.panelWidth));
        if (shift != battlePresentation.shift) {
            battlePresentation.shift = shift;
            if (Map.PendingObject) Map.Set_Cursor_Pos();
        }
    }
    if (pendingCut.target) {
        ApplyCameraCut();
        return;
    }
    if (!motion.target && request.target == camera.percent) return;
    if (!GameActive || !ScenarioActive || !TacticalActive || !TacticalMap || Map.Is_Scrolling() ||
        SpecialDialog || TacticalMap->ZoomFactor != 1.0) return;
    if (request.target != motion.target) {
        if (request.widenAt) {
            const auto remaining = request.widenAt - NowMs();
            if (remaining > 0) {
                PrepareWiderView(remaining);
                return;
            }
        }
        request.widenAt = 0;
        StartMotion();
        preparing = {};
    }
    if (!motion.target) return;
    const int elapsed = motion.Elapsed();
    if (elapsed >= motion.duration) {
        const auto& end = motion.to;
        if (!Install(motion.target, {TacticalMap->TacPixelX + end.x + end.width / 2,
                TacticalMap->TacPixelY + end.y + end.height / 2})) request.target = camera.percent;
        else AnnounceZoom();
        zoomOptions.messageRevision = 0;
        ClearMotion();
    } else {
        const auto view = motion.from.Towards(motion.to, elapsed, motion.duration);
        battlePresentation.crop = {view.x, view.y, view.x + view.width, view.y + view.height};
    }
    if (Map.PendingObject) Map.Set_Cursor_Pos();
}

void Reset_Battlefield_Zoom(bool resume)
{
    forcedWide = false;
    zoomOptions.messageRevision = 0;
    GameExtensions::CinemaFrame = {};
    if (!resume) {
        pendingCut = {};
        zoomOptions = {};
        wantRadar = false;
        requestedColumns = 0;
        quickBar.drag = -1;
        offsets[0] = offsets[1] = offsets[2] = offsets[3] = 0;
    }
    const int zoom = motion.target ? motion.target : camera.percent;
    request = {};
    preparing = {};
    if (!Battlefield_Active()) return;
    if ((!camera.Native() || Floating_Radar()) && !Install(100, TacticalMap->Get_Tactical_Position(), false, nullptr)) {
        request.target = zoom;
        return;
    }
    if (resume && pinned.width && !pendingCut.target) pendingCut = pinned;
    pinned = {};
    ClearMotion();
    if (resume) {
        request.target = zoom;
        request.x = -1;
    }
}

Surface* Battle_Hud_Surface() noexcept { return hud.get(); }

// Temporarily borrow the full-width planes. Keep the desired panel mode
// and zoom settings intact, including the player's floating grid choice.
void Set_Full_Width_Presentation(bool wide)
{
    if (forcedWide == wide || motion.target || !TacticalMap || SpecialDialog || Debug_Map) return;
    if (!Install(camera.percent, TacticalMap->Get_Tactical_Position(), wide || wantRadar)) return;
    forcedWide = wide;
    if (!wide && camera.percent == 100 && !Floating_Radar()) ClearMotion();
    battlePresentation.shift = 0;
    battleHud.mask = 0;
    Map.IsForceCompleteRedraw = true;
    Map.IsToBlitSidebar = true;
    Map.Flag_To_Redraw(GS_REDRAW_ALL);
}

static bool DrawGrid()
{
    const auto& g = buildGrid;
    const auto& r = floatingRadar;
    if (!gridPanel || gridPanel->Get_Width() != g.width || gridPanel->Get_Height() < g.height) {
        auto* surface = DSurface::Create_Memory_Surface(g.width, camera.screenHeight - g.top);
        if (!surface) return false;
        Set_Battle_Hud(nullptr, 0, {}, BattleHud::DrawerSlot);
        gridPanel.reset(surface);
    }
    const int head = g.sourceY - r.sourceHeight;
    const int quickFooter = g.upper.rows ? g.lower.y - g.rowHeight : 0;
    const int foot = Sidebar_To_Design((std::max)(g.footer, quickFooter));
    const int artHeight = (std::max)(head, foot);
    if (!gridArt || gridArt->Get_Height() < artHeight)
        gridArt.reset(DSurface::Create_Memory_Surface(SidebarDesignWidth, artHeight));
    auto* parts = Sidebar_Module_Atlas(g.pitch);
    if (!gridArt || !parts || !SidebarDrawer) return false;
    const Rect clip(0, 0, g.width, g.height);
    // Keep each native control strip directly under the radar. The extra
    // columns have their own rim, without magnifying the curved artwork.
    auto trim = [&](int y, int height, int sourceHeight) {
        const int extra = g.width - r.width;
        if (extra) {
            const bool bottom = y + height == g.height;
            const int band = y && !bottom ? height : (std::min)(height, Sidebar_To_Screen(24));
            const int top = bottom ? y : y + height - band;
            if (band < height) gridPanel->Fill_Rect(clip, {0, y, extra, height}, 0xf81f);
            // Right-anchored controls cover the right cap. Clip the left
            // cap and only repeat the exposed middle, at most four tiles.
            for (int x = 0; x < extra;) {
                const auto& part = SupportPieces[x ? 1 : 0];
                const int w = (std::min)(extra - x, Sidebar_To_Screen(part.width));
                const int source = (std::max)(1, Sidebar_To_Design(w));
                if (!gridPanel->Blit_From({x, top, w, band}, *parts,
                    {part.x, part.y, source, part.height}, false, true)) return false;
                x += w;
            }
        }
        return gridPanel->Blit_From({extra, y, r.width, height}, *gridArt,
            {0, 0, SidebarDesignWidth, sourceHeight}, false, true);
    };
    auto draw = [&](const GridPane& pane) {
        const int header = pane.tab < 0 ? 0 : g.header;
        if (header) {
            const Rect tabs(0, 0, SidebarDesignWidth, head);
            if (!gridArt->Blit_From(tabs, *SidebarSurface, {0, r.sourceHeight, SidebarDesignWidth, head},
                false, true) || !trim(pane.y, header, head)) return false;
        }
        // Each visible frame must be sampled separately when its column
        // changes. At most 60 cells and six pairs of faction rails on redraw,
        // with no intermediate resampling or per-cell texture allocation.
        for (int row = 0; row < pane.rows; ++row) {
            const int y = pane.y + header + row * g.rowHeight;
            if (!gridPanel->Blit_From({0, y, g.X(0), g.rowHeight}, *parts, {0, 0, 22, 50}, false, true) ||
                !gridPanel->Blit_From({g.X(g.columns), y, g.width - g.X(g.columns), g.rowHeight},
                    *parts, {142, 0, 26, 50}, false, true)) return false;
            for (int col = 0; col < g.columns; ++col) {
                const int n = row * g.columns + col, slot = pane.first + n;
                const Rect cell(g.X(col), y, g.CellWidth(col), g.rowHeight);
                const auto& frame = GridPieces[col + 1 == g.columns ? 2 : 1];
                if (!gridPanel->Blit_From(cell, *parts, {frame.x, 0, frame.width, frame.height}, false, true))
                    return false;
                if (n < pane.count) {
                    const Rect icon(cell.X, y + g.IconInset(), g.IconWidth(col), g.IconHeight());
                    if (!gridPanel->Blit_From(icon, *SidebarSurface,
                        {22 + slot % 2 * g.pitch, g.sourceY + slot / 2 * 50 + 1, 60, 48}, false, true)) return false;
                }
            }
        }
        const int total = pane.tab < 0 ? quickBar.count : VisibleCameos(pane.tab);
        if (pane.tab >= 0 && total > pane.count) {
            const int track = pane.rows * g.rowHeight;
            gridPanel->Fill_Rect(clip, {g.width - 8, pane.y + header + track * pane.offset / total,
                3, (std::max)(1, track * pane.count / total)}, 0x47ff);
        }
        return true;
    };
    if ((g.upper.rows && !draw(g.upper)) || !draw(g.lower)) return false;
    // Both rows use the same faction art and button positions. Only the
    // scroll state and vertical origin differ.
    auto drawFooter = [&](int y, int height, const GridPane& pane, int total) {
        if (!height) return true;
        const Rect footer(0, 0, SidebarDesignWidth, foot);
        gridArt->Fill(0);
        Draw_Shape(*gridArt, *SidebarDrawer, SidebarClass::SidebarBottomShape, 0,
            Point2D(0, 0), footer, SHAPE_WIN_REL);
        auto arrow = [&](ShapeButtonClass& b, bool enabled) {
            if (auto* shape = b.Get_Shape_Data())
                Draw_Shape(*gridArt, *SidebarDrawer, shape, enabled ? ShapeButtonClass::UP_SHAPE :
                    ShapeButtonClass::DISABLED_SHAPE, Point2D(b.X - SidebarRect.X, 7), footer, SHAPE_NORMAL);
        };
        arrow(SidebarClass::Upgrade, pane.offset + pane.count < total);
        arrow(SidebarClass::Waypoint, pane.offset > 0);
        return trim(y, height, foot);
    };
    if (!drawFooter(g.rowHeight, quickFooter, g.upper, quickBar.count) ||
        !drawFooter(g.height - g.footer, g.footer, g.lower, VisibleCameos(g.lower.tab))) return false;
    const SpriteLockScope prepared(gridPanel.get());
    const auto* pixels = static_cast<const unsigned short*>(gridPanel->Lock());
    if (!pixels) return false;
    Set_Battle_Hud(pixels, gridPanel->Stride(), {g.left, g.top, g.left + g.width, g.top + g.height},
        BattleHud::DrawerSlot);
    gridPanel->Unlock();
    return true;
}

bool Draw_Floating_Radar(bool changed, int output, int drain)
{
    const auto& r = floatingRadar;
    if (!radarPanel || !SidebarSurface) return false;
    if (forcedWide) {
        const int reveal = std::clamp(GameExtensions::CinemaFrame.sidebar_reveal, 0, 1000);
        if (!reveal || wantRadar || !hud) return true;
        const int h = VisibleRect.Height * reveal / 1000;
        if (h <= 0) return true;
        const int sourceHeight = (std::max)(1, SidebarSurface->Get_Height() * reveal / 1000);
        const int x = docked.left ? 0 : VisibleRect.Width - r.width;
        if (!hud->Blit_From({x, 0, r.width, h}, *SidebarSurface,
            {0, 0, SidebarDesignWidth, sourceHeight}, false, true)) return false;
        const auto* scene = GameExtensions::Lookup<YR_CinemaV1>(YR_CINEMA_SERVICE, 1);
        if (scene && scene->decorate) {
            auto* pixels = static_cast<uint16_t*>(hud->Lock(Point2D(x, 0)));
            if (pixels) {
                scene->decorate(scene->state, GetTickCount(), pixels, hud->Stride() / 2, r.width, h);
                hud->Unlock();
            }
        }
        Publish_Battle_Hud(x, 0, r.width, h, BattleHud::CinemaPanelSlot);
        return true;
    }
    if (buildGrid.columns && !(battleHud.mask & (1u << BattleHud::DrawerSlot)) && !DrawGrid()) return false;
    // Snapshot only on transition entry. The GPU moves the same texture
    // through the whole slide, including mid-flight direction reversals.
    if (drawer.Active() && !(battleHud.mask & (1u << BattleHud::DrawerSlot))) {
        const int top = r.ContentHeight();
        const int height = VisibleRect.Height - top;
        if (!drawerPanel) drawerPanel.reset(DSurface::Create_Memory_Surface(r.width, height));
        if (drawerPanel && drawerPanel->Blit_From(drawerPanel->Get_Rect(), *SidebarSurface,
            {0, r.sourceHeight, SidebarDesignWidth, SidebarSurface->Get_Height() - r.sourceHeight}, false, true)) {
            const SpriteLockScope prepared(drawerPanel.get());
            if (auto* data = static_cast<const unsigned short*>(drawerPanel->Lock())) {
                Set_Battle_Hud(data, drawerPanel->Stride(), {r.left, top, r.left + r.width, VisibleRect.Height},
                    BattleHud::DrawerSlot);
                drawerPanel->Unlock();
            }
        }
    }
    constexpr unsigned slot = BattleHud::RadarSlot;
    static int lastOutput, lastDrain;
    const bool refresh = changed || !(battleHud.mask & (1u << slot));
    if (!refresh && output == lastOutput && drain == lastDrain) return true;
    const Rect clip = radarPanel->Get_Rect();
    if (refresh) {
        const int y = r.height - r.bevel;
        if (!radarPanel->Blit_From({0, r.gauge, r.width, r.ContentHeight()},
            *SidebarSurface, {0, 0, SidebarDesignWidth, r.sourceHeight}, false, true) ||
            !radarPanel->Fill_Rect(clip, {0, y, r.width, r.bevel}, 0x1063) ||
            !radarPanel->Fill_Rect(clip, {2, y, r.width - 4, r.bevel - 1}, 0x52ab) ||
            !radarPanel->Fill_Rect(clip, {4, y, r.width - 8, 1}, 0xad76)) return false;
    }
    const int used = drain > output ? r.width : output > 0 ? int(std::int64_t(drain) * r.width / output) : 0;
    if (!radarPanel->Fill_Rect(clip, {0, 0, r.width, r.gauge}, 0x18e3)) return false;
    if (used > 0 && !radarPanel->Fill_Rect(clip, {0, 1, used, r.gauge - 2},
        drain > output ? 0xf9a4 : 0x5e89)) return false;
    const SpriteLockScope prepared(radarPanel.get());
    const auto* pixels = static_cast<const unsigned short*>(radarPanel->Lock());
    if (!pixels) return false;
    Set_Battle_Hud(pixels, radarPanel->Stride(), {r.left, 0, r.left + r.width,
        buildGrid.columns ? buildGrid.top : r.height}, slot);
    radarPanel->Unlock();
    lastOutput = output;
    lastDrain = drain;
    return true;
}

void Publish_Battle_Hud(int x, int y, int width, int height, unsigned slot)
{
    if (!hud) return;
    const auto region = Intersect(Rect(x, y, width, height), hud->Get_Rect());
    if (!region.Is_Valid()) return;
    // The BSurface owns stable CPU storage. Only the published rectangle is uploaded.
    const auto* data = static_cast<const unsigned short*>(hud->Lock(region.Top_Left()));
    Set_Battle_Hud(data, hud->Stride(), {region.X, region.Y, region.X + region.Width,
        region.Y + region.Height}, slot);
    hud->Unlock();
}
} // namespace YR::Display
