// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/battlefield_camera.h"
#include "display/battle_presentation.h"
#include "rect.h"
#include "geometry.h"
#include "dsurface.h"
#include "bsurface.h"
#include "_surface.h"
#include "_rect.h"
#include "_map.h"
#include "_tactica.h"
#include "globals.h"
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
extern bool UserInputLocked;
bool Exchange_Window_Surface(DSurface*, Surface*&);

namespace YR::Display {
namespace {
BattleCamera camera;
BattleZoomRequest request;
using Clock = std::chrono::steady_clock;
auto NowMs() noexcept
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now().time_since_epoch()).count();
}
struct Motion {
    Clock::time_point start{};
    BattleView from{}, to{};
    int target{};
    int Elapsed() const noexcept
    {
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start);
        return elapsed.count() >= BattleView::Duration ? BattleView::Duration : int(elapsed.count());
    }
};
Motion motion;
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
    battlePresentation.outside = {
        (std::max)(0, camera.width - 60 * Map.LocalRect.Width),
        (std::max)(0, camera.height - 15 * (2 * Map.LocalRect.Height + 9))};
}

BattleCamera Current()
{
    return camera.percent != 100 ? camera :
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

bool Install(int zoom, Point2D center)
{
    if (zoom == camera.percent) return true;
    const auto old = Current();
    const auto next = BattleCamera::Make(old.left, old.screenWidth, old.screenHeight, zoom);
    const int sidebar = VisibleRect.Width - old.screenWidth;
    const bool reset = zoom == 100;
    if (!TacticalMap || !CompositeSurface || !TileSurface || !VisibleSurface || !DepthBuffer || !AlphaBuffer ||
        CompositeSurface->Is_Locked() || TileSurface->Is_Locked() || (!reset && !next.Fits(sidebar))) return false;

    const Rect view(next.left, 0, next.width, next.height);
    Planes pending;
    auto& target = reset ? native : pending;
    std::unique_ptr<BSurface> overlay;
    if (!reset) {
        try {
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
    auto& prior = old.percent == 100 ? native : retired;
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
        Shroud_Reset(*AlphaBuffer, true);
    }
    Note_Terrain_Clear(*CompositeSurface, 0);
    Note_Terrain_Clear(*TileSurface, 0);
    camera = next;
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
    if (camera.percent == 100) {
        Set_Battle_Presentation();
        hud.reset();
    }
}

void StartMotion()
{
    const auto old = Current();
    // Advance the old animation before retargeting. Reusing only the last
    // displayed rectangle would freeze the view on every wheel event.
    const auto view = motion.target ? motion.from.Towards(motion.to, motion.Elapsed()) : Battlefield_View();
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
    motion = {Clock::now(), from, {x, y, next.width, next.height}, next.percent};
}
} // namespace

BattleView Battlefield_View() noexcept
{
    const auto& r = battlePresentation.crop;
    if (r.right) return {r.left, r.top, r.right - r.left, r.bottom - r.top};
    return {0, 0, TacticalRect.Width, TacticalRect.Height};
}

bool Battlefield_Active() noexcept { return camera.percent != 100 || motion.target != 0; }
int Battlefield_Screen_Width() noexcept { return Battlefield_Active() ? camera.screenWidth : TacticalRect.Width; }
int Battlefield_Screen_Height() noexcept { return Battlefield_Active() ? camera.screenHeight : TacticalRect.Height; }
int Battlefield_Screen_Left() noexcept { return TacticalRect.X; }
int Battlefield_Bar_Offset() noexcept { return Battlefield_Active() ? camera.height - camera.screenHeight : 0; }
bool Battlefield_Contains(int x, int y) noexcept
{
    if (!Battlefield_Active()) return TacticalRect.Is_Point_Within(Point2D(x, y));
    if (!camera.Contains(x, y)) return false;
    const auto gap = battlePresentation.outside;
    const auto view = Battlefield_View();
    return (!gap.cx || unsigned(view.X(x, camera) - gap.cx / 2) < unsigned(camera.width - gap.cx)) &&
        (!gap.cy || unsigned(view.Y(y, camera) - gap.cy / 2) < unsigned(camera.height - gap.cy));
}

void Battlefield_To_Render(int& x, int& y) noexcept
{
    if (!Battlefield_Active()) return;
    const auto view = Battlefield_View();
    x = camera.left + view.X(x, camera);
    y = view.Y(y, camera);
}

bool Battlefield_Zoom_Input(int x, int y, int wheelDelta, bool reset) noexcept
{
    if (!GameActive || !ScenarioActive || !TacticalActive || !TacticalMap || UserInputLocked ||
        Debug_Map || SpecialDialog != SDLG_NONE || TacticalMap->ZoomFactor != 1.0 || !Battlefield_Contains(x, y))
        return false;
    const auto current = Current();
    request.Queue(x, y, wheelDelta, reset, current.MinimumZoom(VisibleRect.Width - current.screenWidth));
    request.Coalesce(camera.percent, NowMs());
    return true;
}

void Apply_Battlefield_Zoom()
{
    if (preparing.requestZoom && preparing.requestZoom != request.target) preparing = {};
    if (Battlefield_Active()) UpdateMargins();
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
    if (elapsed >= BattleView::Duration) {
        const auto& end = motion.to;
        if (!Install(motion.target, {TacticalMap->TacPixelX + end.x + end.width / 2,
                TacticalMap->TacPixelY + end.y + end.height / 2})) request.target = camera.percent;
        ClearMotion();
    } else {
        const auto view = motion.from.Towards(motion.to, elapsed);
        battlePresentation.crop = {view.x, view.y, view.x + view.width, view.y + view.height};
    }
    if (Map.PendingObject) Map.Set_Cursor_Pos();
}

void Reset_Battlefield_Zoom(bool resume)
{
    const int zoom = motion.target ? motion.target : camera.percent;
    request = {};
    preparing = {};
    if (!Battlefield_Active()) return;
    if (camera.percent != 100 && !Install(100, TacticalMap->Get_Tactical_Position())) {
        request.target = zoom;
        return;
    }
    ClearMotion();
    if (resume) {
        request.target = zoom;
        request.x = -1;
    }
}

Surface* Battle_Hud_Surface() noexcept { return hud.get(); }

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
