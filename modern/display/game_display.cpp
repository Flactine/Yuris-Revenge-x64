// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_display.h"

#include "dx11_presenter.h"
#include "cpu_presenter.h"
#include "tutorial_layer.h"
#include "battle_overlay_frame.h"
#include "battle_samples.h"
#include "game/render_clock.h"
#include "game/ecs/render_motion.h"
#include "cursor_motion.h"
#include "vxl_benchmark.h"
#include "device_recovery.h"
#include "gpu_path_trace.h"
#include "raster_preparation.h"
#include "building_preparation.h"
#include "screenshot_readback.h"
#include "dx11_menu_layer.h"
#include "dx11_movie_layer.h"
#include "dx11_radar_movie.h"
#include "dx11_page_panels.h"
#include "game_movie.h"
#include "window_presentation.h"
#include "game/gpu_sprite_batch.h"
#include "game/actor_submit.h"
#include "game/world_geometry.h"
#include "game/battle_capture.h"
#include "game/ecs/mobile_projection.h"
#include "game/ecs/tactical_markers.h"
#include "game/terrain_plan.h"
#include "game/performance_hud.h"
#include "game/frame_cost.h"
#include "render_budget.h"
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
#include "render_probe.h"
#endif
#include "render_pass.h"
#include "game_color_settings.h"
#include "ui_colors.h"
#include "game/debug_log.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <utility>
#include <d3d11.h>
#include <wrl/client.h>

void Trace_Startup(const char* stage, HRESULT result);
extern HANDLE DAT_00B78168;

namespace YR::Display {
namespace {

struct MenuMovie {
    BinkInfo* owner = nullptr;
    HWND dialog = nullptr;
    HWND control = nullptr;
    Dx11MovieLayer layer;
    bool traced = false;
    bool closing = false;
};

struct FullscreenMovie {
    BinkInfo* owner = nullptr;
    BinkHandle* player = nullptr;
    VQHandle* vqa = nullptr;
    MovieCaption caption;
    Dx11MovieLayer layer;
    POINT position{};
    SIZE backdrop{};
    bool enabled = false;
    bool active = false;
    bool restore = false;
    bool traced = false;

    void Release_Device() noexcept
    {
        restore = restore || active;
        active = false;
        layer = {};
        caption = {};
        backdrop = {};
    }
};

struct ScreenshotRequest {
    const ScreenshotConsumer& consume;
    const BattleCapture::OutputStamp source = battleCapture.Output();
    bool attempted{}, copied{}, completed{};
    bool Current() const noexcept { return source == battleCapture.Output(); }
};

// Window-only ownership of one battle paint. The worker receives only the
// sealed world input. Its HUD and cursor must travel together on dispatch,
// and remain independent of any replacement staged during the next tick.
class BattlePaint {
    BattleOverlayExchange& exchange;
    BattleOverlayExchange::Ticket overlay{};
    BattleCapture::OutputStamp source{};
    CursorMotion motion;
    SIZE logical{}, client{};

public:
    PendingWorldRaster raster;

    BattlePaint(BattleOverlayExchange& owner, Dx11Presenter& presenter,
        SpriteDetail::WorldGeometry* geometry = nullptr) noexcept
        : exchange(owner), raster(presenter, geometry) {}
    ~BattlePaint() { ReleaseLayers(); }

    bool Capture(BattleOverlayEpoch epoch, SIZE size, SIZE bounds, const BattleHudView& hud,
        const CursorView& cursor, POINT origin) noexcept
    {
        if (overlay || bounds.cx <= 0 || bounds.cy <= 0) return false;
        overlay = exchange.Capture(epoch, size, hud, cursor);
        if (!overlay) return false;
        source = battleCapture.Output();
        exchange.Retain(overlay,epoch,source.pixels.revision);
        logical = size;
        client = bounds;
        if (cursor.indices && cursor.palette && cursor.width && cursor.height)
            motion.Open(origin.x, origin.y);
        return true;
    }

    bool Current(BattleOverlayEpoch epoch, SIZE size, SIZE bounds) const noexcept
    {
        return battleCapture.CanPresent(source) && size.cx == logical.cx && size.cy == logical.cy &&
            bounds.cx == client.cx && bounds.cy == client.cy && exchange.Current(overlay, epoch);
    }

    BattleCapture::OutputStamp Source() const noexcept { return source; }
    BattleOverlayExchange::Ticket Layers() const noexcept { return overlay; }

    bool Dispatch(BattlePaint& pending) noexcept
    {
        if (!overlay || pending.overlay || &exchange != &pending.exchange ||
            !raster.Dispatch(pending.raster)) return false;
        pending.source = source;
        pending.logical = logical;
        pending.client = client;
        pending.overlay = std::exchange(overlay, {});
        motion.TransferTo(pending.motion);
        return true;
    }

    void ReleaseLayers() noexcept
    {
        if (overlay) exchange.Cancel(std::exchange(overlay, {}));
        // If the draw never took the last point, polling may have suppressed
        // a paint request. Close the old sequence before asking for another.
        if (motion.Opened()) {
            motion.Cancel();
            Request_Cursor_Present();
        }
    }

    template<class Draw>
    HRESULT SubmitLayers(BattleOverlayEpoch epoch, const Draw& draw)
    {
        return exchange.Submit(overlay, epoch,
            [&](const BattleHudView& hud, const CursorView& cursor, SIZE size) -> HRESULT {
                if (size.cx != logical.cx || size.cy != logical.cy) return E_ABORT;
                return draw(hud, cursor, logical, motion);
            });
    }
};

struct GameDisplay {
    Dx11Presenter presenter;
    CpuPresenter cpu;
    SpriteDetail::WorldGeometry geometry;
    BattleOverlayExchange overlayFrame;
    struct Samples {
        unsigned rate{}, tick{};
        std::uint64_t ticket{}, revision{};
        BattleOverlayEpoch epoch{};
        BattleOverlayExchange::Ticket layers{};
        Dx11Presenter::SampleSource scene{};
        SIZE logical{}, client{};
        int x{}, y{};
        unsigned width{}, height{};
        std::uint64_t armed{}, captured{}, attempted{}, shown{}, unchanged{}, busy{}, interrupted{};
        std::uint64_t moved{}, units{}, pages{}, refs{}, uploads{}, reuse{}, refused{};
        std::uint64_t held{}, projectionBytes{};
        std::uint64_t worldReplays{}, localReplays{}, regionalReplays{}, worldPixels{}, worldBlocked{};
        bool fixedActors{};
    } samples;
    // One submitted world plus its overlays. The simulation is free to
    // advance, but a second submission cannot overtake this ticket.
    struct PendingBattle : BattlePaint {
        using BattlePaint::BattlePaint;
        bool finishing{};
        bool crossTick{}, doubleFrame{};
        BattlePresentTicket offer{};
        struct Recording {
            unsigned offered{}, begun{}, primary{}, sidebar{}, interrupted{};
            std::uint64_t queued{};
        } recording;
        unsigned started{}, completed{}, discarded{}, passed{}, inputs{};
        struct Returns {
            unsigned notBusy{}, busy[unsigned(BattleBarrier::Count)]{};
            unsigned At(BattleBarrier at) const noexcept { return busy[unsigned(at)]; }
        } returns;
    } overlap{overlayFrame, presenter};
    struct OverlayStats {
        unsigned released{}, fallback{}, composed{}, retries{};
        unsigned rasterized{}, rasterRetries{}, revoked{}, abandoned{};
        unsigned staged{}, moved{};
        std::uint64_t copied{};
    } overlays;
    GameColorSettings colors;
    HMONITOR colorMonitor{};
    ScreenshotRequest* screenshot = nullptr;
    Dx11MenuLayer menu;
    MenuMovie movie;
    FullscreenMovie fullscreen;
    Dx11RadarMovie radar;
    Dx11Page page;
    Dx11PagePanels panels;
    Dx11PausePanels pause, confirmation;
    PauseRegion pauseRegion;
    RECT modalBounds{};
    HWND modal{};
    bool pauseTraced{}, confirmationTraced{};
    std::uint64_t tracedPanels{};
    bool pageTraced = false;
    bool mapProgressTraced = false;
    HWND window = nullptr;
    HWND restoreMenu = nullptr;
    DisplayRecovery recovery;
    HardwareRetry hardware;
    HRESULT lastFailure = S_OK;
    HRESULT lastCursorFailure = S_OK;
    unsigned tracedMenuItems = 0;
    SIZE menuBase{};
    HWND fallbackDialog{};
    bool presented = false;
    bool deferBattle = false;
    SIZE presentedClient{}, presentedLogical{};
    BattleCapture::OutputStamp queuedOutput{};
    std::uint64_t queuedOutputTicket{};
    bool gpuMenu = false;
    bool loadingPresentation = false;
    bool allowUpscale = true;

    bool Presenting() const noexcept { return cpu.Presenting() || presenter.Presenting(); }

    bool Show_Menu() const noexcept
    {
        // Ownership spans seeks and software frames as well as GPU draws.
        return !fullscreen.owner && !fullscreen.vqa && (movie.dialog || menu.Has_Items() || panels.Owner()
            || pause.Owner() || confirmation.Owner());
    }
};

// IDs are never reused during the process lifetime: queued WM_TIMER messages
// from a detached display cannot request recovery on its replacement.
UINT_PTR presentTimer = 0xD311;
const DWORD displayThread = GetCurrentThreadId();
std::atomic<std::uint64_t> publishedDisplay{};
std::atomic<std::uint64_t> requestedStop{};
std::uint64_t displayGeneration{};
unsigned displayOperations{};
bool stopPending{}, stopping{};

#if defined(YR_DX11_PUBLICATION_CHECK)
// Fixture-only return injection after the real HUD draw, including a draw
// which has already modified the backbuffer. Never present a partial frame.
struct HudSubmissionCheck {
    HRESULT status = E_FAIL;
    int remaining{}; // Negative keeps failing until the fixture clears it.
    unsigned calls{}, locked{}, unlocked{};
} hudSubmissionCheck;
#endif

bool Display_Thread() noexcept { return displayThread == GetCurrentThreadId(); }

class DisplayOperation {
public:
    DisplayOperation() noexcept { ++displayOperations; }
    ~DisplayOperation() {
        if (!--displayOperations && stopPending) Stop_Game_Display();
    }
};
GameDisplay display;
std::atomic<bool> framePending = false;
bool battleFrameOpen = false;
std::uint64_t battleFrameCover{};

bool UncoveredBattle() noexcept
{
    return !gamePage.visible && !display.modal && !display.fullscreen.owner
        && !display.fullscreen.vqa && !display.Show_Menu();
}

bool BattleOwnsPresent() noexcept
{
    return battleFrameOpen && battleFrameCover == battleCapture.CoverRevision() && UncoveredBattle();
}

bool BattleOutputAvailable() noexcept
{
    return !display.loadingPresentation && !display.screenshot && !display.radar.visible &&
        !display.fullscreen.active && !display.recovery.rebuild && !display.recovery.retryAt;
}

bool CanDelayBattlePaint() noexcept
{
    return display.presented && display.allowUpscale && battleCapture.FitReady() && BattleOutputAvailable();
}

BattleOverlayEpoch OverlayEpoch() noexcept
{
    return {stopPending ? 0 : displayGeneration, ECS::WorldLifetime(),
        RenderDevicePublication::Read().generation, battleCapture.CoverRevision(), battleCapture.Viewport()};
}

// Window owner only. In particular Request_Cursor_Present on the polling
// thread never reads battleHud or tries to acquire the surface.
void Stage_Battle_Hud(GameDisplay& game) noexcept
{
    if (!battleHud.mask || !battleCapture.HudReady() || !BattleOwnsPresent() || !CanDelayBattlePaint() || !UseSealedFrame()) {
        game.overlayFrame.DropPending();
        return;
    }
    const auto hud = BattleHudView::Current();
    const auto epoch=OverlayEpoch();
    if (game.overlayFrame.Retained() && !game.overlayFrame.Active() &&
        !game.overlayFrame.Matches(epoch,battleCapture.Read().revision)) game.overlayFrame.Retire();
    if (game.overlayFrame.Stage(epoch, hud.logical, hud)) {
        ++game.overlays.staged;
        game.overlays.copied += game.overlayFrame.StagedBytes();
        YR_VXL_ADD(overlay_staged, 1);
        YR_VXL_ADD(overlay_copy_bytes, game.overlayFrame.StagedBytes());
    }
}
// A paint request can be consumed before a frame can be borrowed (e.g.
// while minimized). Retain invalidation until the source is actually read.
WindowFrameDamage baseDirty;

bool Gpu_Movie_Enabled() noexcept
{
    if (display.cpu.Active()) return false;
    wchar_t enabled[2]{};
    return GetEnvironmentVariableW(L"YR_X64_GPU_MOVIE", enabled, 2) != 1 || enabled[0] != L'0';
}

HRESULT Initialize_Presenter(Dx11Presenter& presenter, HWND window,
    Dx11Driver driver = Dx11Driver::HardwareThenWarp)
{
    char preference[32]{};
    const DWORD length = GetEnvironmentVariableA("YR_X64_GPU_PREFERENCE", preference, sizeof preference);
    const bool lowPower = length && length < sizeof preference && std::strcmp(preference, "power-saving") == 0;
    const HRESULT result = presenter.Initialize(window, driver,
        lowPower ? GpuPreference::MinimumPower : GpuPreference::HighPerformance);
    if (FAILED(result) || (!DebugLog::enabled &&
        !GetEnvironmentVariableW(L"YR_X64_STARTUP_TRACE", nullptr, 0))) return result;

    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    DXGI_ADAPTER_DESC desc{};
    if (presenter.Get_Device(device, context) && SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dxgi)))
        && SUCCEEDED(dxgi->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&desc))) {
        char name[512]{}, line[640]{};
        WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, sizeof name, nullptr, nullptr);
        std::snprintf(line, sizeof line, "DX11 adapter %s [%04X:%04X] feature level 0x%04X", name,
            desc.VendorId, desc.DeviceId, static_cast<unsigned>(device->GetFeatureLevel()));
        Trace_Startup(line, S_OK);
    }
    return result;
}

// Inspect the actual D3D device and desktop output, not the legacy 16-bit
// DSurface. Only called at startup, device recovery or an output change.
ColorLimit Color_Support(GameDisplay& game)
{
    ID3D11Device* device{};
    ID3D11DeviceContext* context{};
    Cancel_Battle_Raster();
    if (!game.presenter.Get_Device(device, context)) return ColorLimit::Software;
    UINT support{};
    const bool bgra = SUCCEEDED(device->CheckFormatSupport(DXGI_FORMAT_B8G8R8A8_UNORM, &support))
        && (support & D3D11_FORMAT_SUPPORT_RENDER_TARGET);
    game.colorMonitor = MonitorFromWindow(game.window, MONITOR_DEFAULTTONEAREST);
    MONITORINFOEXW monitor{};
    monitor.cbSize = sizeof monitor;
    DEVMODEW mode{};
    mode.dmSize = sizeof mode;
    const bool known = game.colorMonitor && GetMonitorInfoW(game.colorMonitor, &monitor)
        && EnumDisplaySettingsW(monitor.szDevice, ENUM_CURRENT_SETTINGS, &mode);
    return Color_Capability(game.presenter.Uses_Warp(), device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0,
        bgra, known ? mode.dmBitsPerPel : 0);
}

const char* Color_Reason(ColorLimit limit)
{
    switch (limit) {
    case ColorLimit::Software: return "software_device";
    case ColorLimit::FeatureLevel: return "feature_level";
    case ColorLimit::Format: return "bgra_target";
    case ColorLimit::Display: return "desktop_depth";
    case ColorLimit::UnknownDisplay: return "unknown_display";
    case ColorLimit::Palette: return "palette_bank";
    default: return "none";
    }
}

// Retryable device loss. Shutdown also drops logical state and stays separate.
static void Release_Presentation_Resources(GameDisplay& game)
{
    game.geometry.Cancel(game.geometry.Ticket());
    game.overlayFrame.Reset();
    // Pause/modal draw lists, fullscreen source and radar data can be replayed.
    game.pause.Release_Device();
    game.confirmation.Release_Device();
    game.movie.layer = {};
    game.movie.dialog = nullptr;
    game.fullscreen.Release_Device();
    game.radar.Release_Device();
    // Rebuild pages from gamePage and controls from restoreMenu on success.
    game.page = {};
    game.panels = {};
    game.menuBase = {};
    game.fallbackDialog = nullptr;
    game.menu = {};
    Release_Sprite_Device();
}

bool Lost_Presenter(GameDisplay& game, HRESULT status) noexcept
{
    if (Device_Lost(status)) return true;
    ID3D11Device* device;
    ID3D11DeviceContext* immediate;
    return FAILED(status) && game.presenter.Get_Device(device, immediate) &&
        FAILED(device->GetDeviceRemovedReason());
}

void Finish_Pending_Frame(GameDisplay& game, bool discard) noexcept
{
    if (!Display_Thread() || stopPending || !game.presenter.Has_Queued_Present()) return;
    const DisplayOperation operation;
    const HWND window = game.window;
    const auto output = game.queuedOutput;
    const bool ownsOutput = game.queuedOutputTicket == game.presenter.Queued_Ticket() &&
        game.presenter.Queued_Frame_Current();
    game.queuedOutputTicket = 0;
    const HRESULT result = game.presenter.Finish_Queued_Present(discard);
    if (result==S_OK || discard || !ownsOutput || !battleCapture.TracksHud()) game.overlayFrame.Retire();
    if (stopPending || !window || game.window != window) return;
    if (result == E_ABORT) {
        baseDirty.Invalidate();
        Request_Cursor_Present();
        return;
    }
    if (result == S_OK) {
        if (ownsOutput) battleCapture.Presented(output,
            UncoveredBattle() && !game.loadingPresentation && !game.fullscreen.active);
        game.lastFailure = S_OK;
        return;
    }
    // A retry has no borrowed frame to replay. Preserve incoming damage
    // and let the next paint obtain a fresh view, also after device loss.
    if (FAILED(result)) {
        if (game.recovery.rebuild || Lost_Presenter(game, result)) {
            game.recovery.rebuild = true;
            game.restoreMenu = game.movie.dialog ? game.movie.dialog :
                (game.panels.Owner() ? game.panels.Owner() : game.menu.Owner());
        } else if (result == E_OUTOFMEMORY) {
            game.recovery.Defer(GetTickCount64(), false);
        }
        if (result != game.lastFailure) Trace_Startup("DX11 queued present failed", result);
        game.lastFailure = result;
        baseDirty.Invalidate();
    }
    Request_Cursor_Present();
}

SIZE Present_CPU_Frame(GameDisplay& game, HWND window, SIZE client, const WindowPresentation::FrameSource& source,
    const BattleHudView& tutorial)
{
    const auto stamp = battleCapture.Output();
    if (game.recovery.retryAt && !game.recovery.Due(GetTickCount64())) return {};
    const bool movie = game.fullscreen.owner || game.fullscreen.vqa;
    const bool upscale = !game.loadingPresentation || game.modal || movie;
    if (movie || game.modal) Clear_Battle_Shake();
    auto& output = game.cpu.frame;
    HRESULT result = S_FALSE;
    const bool read = source([&](const WindowPresentation::FrameView& frame) {
        const bool battle = battlePresentation.Matches(frame.width, frame.height);
        const auto hud = !movie && !game.loadingPresentation && battleHud.mask && battleCapture.HudReady() &&
            (battle || battleHud.MatchesNative(frame.width, frame.height)) ? BattleHudView::Current() : BattleHudView{};
        result = output.Compose(frame, client, Frame_Layout(), hud, baseDirty.Take(), upscale);
        if (result != S_OK) return;
        if (tutorial.mask) output.Overlay_Guide(tutorial);
        if (game.screenshot && game.screenshot->Current() && !game.screenshot->attempted) {
            auto& request = *game.screenshot;
            request.attempted = true;
            request.copied = request.consume(output.View());
        }
        output.Overlay_Cursor(Get_Game_Cursor());
    });
    // Never submit a failed borrow, or call the driver with the mouse mutex held.
    if (!read || stamp != battleCapture.Output() || result != S_OK || stopPending || game.window != window) {
        output.Invalidate();
        baseDirty.Invalidate();
        if (FAILED(result)) game.recovery.Defer(GetTickCount64(), false);
        Request_Cursor_Present();
        return {};
    }
    const bool dx9 = game.cpu.Uses_DX9();
    // Same submission clock as DX11. A driver call may re-enter the window
    // and invalidate this paint, so publish only after checking the output.
    auto& sample = PerfHud::presentation;
    const auto started = sample.drawing && sample.stamp < 0
        ? std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()
        : -1;
    const auto measured = FrameCost::active ? FrameCost::Now() : 0;
    result = game.cpu.Present();
    if (stopPending || game.window != window) return {};
    const bool current = stamp == battleCapture.Output();
    if (measured) FrameCost::RecordPresent(FrameCost::PresentCall::Sync, measured, current && result == S_OK, false);
    if (!current) {
        output.Invalidate();
        baseDirty.Invalidate();
        Request_Cursor_Present();
        return {};
    }
    if (dx9 != game.cpu.Uses_DX9())
        Trace_Startup(dx9 ? "CPU output switched to GDI" : "CPU output restored DX9", result);
    if (FAILED(result)) {
        output.Invalidate();
        game.recovery.Defer(GetTickCount64(), false);
        if (game.lastFailure != result) Trace_Startup("CPU present failed", result);
        game.lastFailure = result;
        return {};
    }
    if (started >= 0) sample.Submitted(started, result == S_OK);
    game.recovery.Restored();
    game.lastFailure = S_OK;
    if (!game.presented) Trace_Startup(game.cpu.Uses_DX9() ? "DX9 first present" : "GDI first present", S_OK);
    game.presented = true;
    game.presentedClient = client;
    game.presentedLogical = output.Logical();
    battleCapture.Presented(stamp.viewport, UncoveredBattle() && !game.loadingPresentation && !movie);
    if (game.allowUpscale != upscale) {
        WindowPresentation::GameWindow.Allow_Upscale(window, upscale);
        game.allowUpscale = upscale;
    }
    if (game.screenshot) game.screenshot->completed = game.screenshot->Current() && game.screenshot->copied;
    return game.presentedLogical;
}

HRESULT Draw_Hud_Layer(GameDisplay& game, const BattleHudView& hud, bool detached)
{
    if (!hud.mask) return S_OK;
    HRESULT status = game.presenter.Draw_Battle_Hud(hud);
#if defined(YR_DX11_PUBLICATION_CHECK)
    ++hudSubmissionCheck.calls;
    ++(detached ? hudSubmissionCheck.unlocked : hudSubmissionCheck.locked);
    if (hudSubmissionCheck.remaining) {
        if (hudSubmissionCheck.remaining > 0) --hudSubmissionCheck.remaining;
        if (SUCCEEDED(status)) status = hudSubmissionCheck.status;
    }
#else
    (void)detached;
#endif
    return FAILED(status) ? status : S_OK;
}

HRESULT Draw_Cursor_Layer(GameDisplay& game, const CursorView& cursor, SIZE logical)
{
    const HRESULT status = game.presenter.Draw_Cursor(cursor, logical);
    if (FAILED(status) && !Device_Lost(status) && status != game.lastCursorFailure)
        Trace_Startup("DX11 cursor failed", status);
    game.lastCursorFailure = status;
    return Device_Lost(status) ? status : S_OK;
}

// Draw only sealed data. A screenshot, a modal transition or a revoked
// display takes priority over a pending battle. A producer access which
// needs the primary back drains the offscreen work without presenting it.
bool Battle_Paint_Current(const GameDisplay& game, const BattlePaint& paint, SIZE logical, SIZE client) noexcept
{
    return !stopPending && !stopping && UncoveredBattle() && !game.screenshot && !game.loadingPresentation &&
        !game.fullscreen.active && !game.radar.visible && paint.Current(OverlayEpoch(), logical, client);
}

HRESULT Compose_Battle(GameDisplay& game, BattlePaint& paint, PendingSceneComposition& composite,
    SIZE logical, SIZE client)
{
    if (!Battle_Paint_Current(game, paint, logical, client)) return E_ABORT;
    if (composite) {
        const auto result = game.presenter.Compose_Scene(composite);
        if (result != S_OK) return result;
        ++game.overlays.composed;
    } else {
        // Retained, sampled or CPU frames may already have a backbuffer.
        // They do not pass through Compose_Scene's window check.
        RECT bounds{};
        if (IsIconic(game.window) || !GetClientRect(game.window, &bounds) ||
            bounds.right - bounds.left != client.cx || bounds.bottom - bounds.top != client.cy) return E_ABORT;
    }
    const HRESULT result = paint.SubmitLayers(OverlayEpoch(),
        [&](const BattleHudView& hud, const CursorView& cursor, SIZE size, CursorMotion& motion) -> HRESULT {
            const auto status = Draw_Hud_Layer(game, hud, true);
            if (FAILED(status)) return status;
            auto latest = cursor;
            if (motion.Take(latest)) {
                ++game.overlays.moved;
                YR_VXL_ADD(cursor_latched, 1);
            }
            const auto pointer = Draw_Cursor_Layer(game, latest, size);
            auto& s = game.samples;
            // Record only a detached battle image produced by this tick.
            // Capture does not imply Present. The wait rechecks both receipts.
            if (s.ticket && !s.layers && pointer == S_OK && s.epoch == OverlayEpoch() &&
                paint.Source() == battleCapture.Output() && paint.Source().pixels.revision == s.revision) {
                s.scene = game.presenter.Sample_Source(s.tick);
                if (s.scene) {
                    s.layers = paint.Layers();
                    s.logical = size;
                    s.client = client;
                    s.x = latest.x;
                    s.y = latest.y;
                    s.width = latest.width;
                    s.height = latest.height;
                    ++s.captured;
                }
            }
            return pointer;
        });
    if (result == S_OK) {
        ++game.overlays.released;
        game.overlays.copied += game.overlayFrame.CopiedBytes();
        YR_VXL_ADD(overlay_unlocked, 1);
        YR_VXL_ADD(overlay_copy_bytes, game.overlayFrame.CopiedBytes());
    }
    return result;
}

void Finish_Overlapped_Battle(GameDisplay& game, bool cancel, BattleBarrier at) noexcept
{
    auto& pending = game.overlap;
    if (!pending.raster || pending.finishing) return;
    const DisplayOperation operation;
    pending.finishing = true;
    const auto window = game.window;
    const auto output = pending.Source();
    RECT bounds{};
    cancel = cancel || !window || !CanDelayBattlePaint() ||
        !Battle_Paint_Current(game, pending, game.presentedLogical, game.presentedClient) ||
        IsIconic(window) || !GetClientRect(window, &bounds) ||
        game.presentedClient.cx != bounds.right - bounds.left || game.presentedClient.cy != bounds.bottom - bounds.top;
    PendingSceneComposition composite{};
    // Only this exact owner reached the collection point. An old ticket,
    // an already returned task and a nested message must not count twice.
    // Busy is an observation before Collect, not a measurement of wait time.
    if (game.presenter.World_Raster_Busy()) ++pending.returns.busy[unsigned(at)];
    else ++pending.returns.notBusy;
    HRESULT result = pending.raster.Collect(composite, cancel);
    if (result == S_OK && !cancel && !stopPending && game.window == window) {
        ++game.overlays.rasterized;
        YR_VXL_ADD(world_sealed, 1);
        // Match the normal battle sample even when the original paint ended
        // before Logic.AI. The swap chain and its message pump stay here.
        struct Drawing {
            bool before = std::exchange(PerfHud::presentation.drawing, true);
            ~Drawing() { PerfHud::presentation.drawing = before; }
        } drawing;
        try {
            result = game.presenter.Draw_Then_Present([&]() -> HRESULT {
                if (!composite) return E_ABORT;
                return Compose_Battle(game, pending, composite, game.presentedLogical, game.presentedClient);
            });
        } catch (const std::bad_alloc&) {
            result = E_OUTOFMEMORY;
        }
    }
    pending.ReleaseLayers();
    pending.finishing = false;
    if (cancel || (result==S_OK && !stopPending)) game.overlayFrame.Retire();
    if (result == S_OK && !cancel && !stopPending) {
        if (game.window == window) battleCapture.Presented(output, true);
        ++pending.completed;
        YR_VXL_ADD(overlap_completed, 1);
        game.lastFailure = S_OK;
        game.recovery.Restored();
        return;
    }
    ++pending.discarded;
    YR_VXL_ADD(overlap_discarded, 1);
    if (stopping || stopPending || !window || game.window != window) return;

    // A cancelled predecessor may have partially updated GPU state. Force
    // the existing owner retry path to reacquire an independent base.
    baseDirty.Invalidate();
    Request_Cursor_Present();
    if (FAILED(result) && result != E_ABORT) {
        if (Lost_Presenter(game, result)) game.recovery.rebuild = true;
        if (result != game.lastFailure) Trace_Startup("DX11 overlapped scene failed", result);
        game.lastFailure = result;
        // Retry at most once, without another asynchronous handoff. Never
        // enter the window pump from a CPU access or a teardown barrier.
        if (!cancel && !battleFrameOpen && UncoveredBattle() && (game.recovery.rebuild ||
            (output==battleCapture.Output() && game.overlayFrame.Matches(OverlayEpoch(),output.pixels.revision)))) {
            ++game.overlays.retries;
            YR_VXL_ADD(overlay_retry, 1);
            Present_Game_Window(window);
        }
    }
    if (!battleCapture.TracksHud()) game.overlayFrame.Retire();
}

using BattleStage = BattlePresentTicket::Stage;
enum class BattleEnd { Complete, Discard };

// Only one stage can own a tick. Read its existing serial instead of keeping
// a second queue, and never look for another stage after a reentrant draw.
BattlePresentTicket Pending_Battle_Work() noexcept
{
    if (const auto job = display.geometry.Ticket())
        return {BattleStage::Geometry, displayGeneration, job};
    if (const auto raster = display.overlap.raster.Serial())
        return {BattleStage::Raster, displayGeneration, raster};
    if (const auto flip = display.presenter.Queued_Ticket())
        return {BattleStage::Flip, displayGeneration, flip};
    return {};
}

void End_Battle_Work(BattlePresentTicket work, BattleEnd action,
    BattleBarrier at = BattleBarrier::Other) noexcept
{
    if (!work || work != Pending_Battle_Work()) return;
    if (display.overlap.offer == work) display.overlap.offer = {};
    const bool discard = action == BattleEnd::Discard || stopping || stopPending || !UncoveredBattle() ||
        display.loadingPresentation || display.fullscreen.active || display.radar.visible || display.recovery.rebuild;
    switch (work.stage) {
    case BattleStage::Geometry:
        // No surface or mouse loan survives Logic.AI. Borrow at most once,
        // only for a still-current job, and do not promote a replacement.
        if (discard || !display.geometry.Current(RenderDevicePublication::Read().generation))
            baseDirty.Invalidate();
        else if (!battleFrameOpen && !displayOperations && CanDelayBattlePaint()) {
            BattlePresentScope late(true);
            if (late.Local() && BattleOwnsPresent()) {
                struct Drawing {
                    bool before = std::exchange(PerfHud::presentation.drawing, true);
                    ~Drawing() { PerfHud::presentation.drawing = before; }
                } drawing;
                late.Present();
            }
        }
        if (work.generation == displayGeneration && work.serial == display.geometry.Ticket()) {
            display.geometry.Cancel(work.serial);
            display.overlayFrame.DropPending();
            if (!stopping && !stopPending) Request_Cursor_Present();
        }
        break;
    case BattleStage::Raster:
        Finish_Overlapped_Battle(display, discard, at);
        break;
    case BattleStage::Flip:
        Finish_Pending_Frame(display, discard);
        break;
    case BattleStage::None:
        break;
    }
}

// A timer may maintain the device or service a covering page. An ordinary
// mouse update cannot steal a valid tick's pending presentation.
bool Battle_Work_Current(BattleStage stage) noexcept
{
    switch (stage) {
    case BattleStage::Geometry:
        return battleCapture.FitReady() && display.geometry.Current(RenderDevicePublication::Read().generation);
    case BattleStage::Raster:
        return Battle_Paint_Current(display, display.overlap, display.presentedLogical, display.presentedClient);
    case BattleStage::Flip:
        return display.presenter.Queued_Frame_Current();
    case BattleStage::None:
        return false;
    }
    return false;
}

SIZE Present_Game_Frame(void* context, HWND window, SIZE client, const WindowPresentation::FrameSource& source,
    WindowPresentation::FrameIntent intent = WindowPresentation::FrameIntent::Repaint)
{
    if (!Display_Thread() || stopPending) return {};
    auto& game = *static_cast<GameDisplay*>(context);
    if (stopPending || game.window != window) return {};
    const DisplayOperation operation;
    const auto viewport = battleCapture.Viewport();
    if (game.overlap.raster && !Battle_Paint_Current(game, game.overlap, game.presentedLogical, client))
        Cancel_Battle_Raster();
    // A tick-tail Present can pump messages outside Host::On_Paint.
    // Do not borrow, resize or redraw the backbuffer while DXGI owns it.
    if (game.Presenting() || game.overlayFrame.Active()) {
        Stage_Battle_Hud(game);
        Request_Cursor_Present();
        return {};
    }
    const auto tutorial = prepareTutorial ? prepareTutorial(window, game.presentedLogical,
        game.loadingPresentation, game.fullscreen.owner || game.fullscreen.vqa) : BattleHudView{};
    if (stopPending || game.window != window) return {};
    if (battleCapture.Waiting() && UncoveredBattle() && !game.loadingPresentation) {
        // Both WM_PAINT and the timer enter here. Do not consume source
        // pixels, pending damage or a screenshot until a fresh copy exists.
        End_Battle_Work(Pending_Battle_Work(), BattleEnd::Discard);
        game.overlayFrame.DropPending();
        baseDirty.Invalidate();
        Request_Cursor_Present();
        return {};
    }
    if (viewport != battleCapture.Viewport()) return {};
    if (game.cpu.Active()) return Present_CPU_Frame(game, window, client, source, tutorial);
    // A real WM_PAINT, dialog or screenshot can preempt a scheduled battle.
    // Never bind that preparation to another paint, even if source access
    // fails. Destruction after a transfer or on a stale ticket is a no-op.
    struct EndGeometry {
        SpriteDetail::WorldGeometry& stage;
        std::uint64_t ticket;
        ~EndGeometry() { stage.Cancel(ticket); }
    } staged{game.geometry, game.geometry.Ticket()};
    if (!BattleOwnsPresent() || game.screenshot || (staged.ticket && (!battleCapture.FitReady() || !game.geometry.Current()))) {
        if (!game.overlayFrame.Retained()) game.overlayFrame.DropPending();
        game.geometry.Cancel(staged.ticket);
    }
    // Host publishes the new input mapping only on a successful paint.
    // Do not leave the first frame for a new fit to a detached owner.
    const bool allowQueue = intent == WindowPresentation::FrameIntent::Deferred && game.presented &&
        battleCapture.FitReady() &&
        game.presentedClient.cx == client.cx && game.presentedClient.cy == client.cy &&
        game.allowUpscale && !game.loadingPresentation && !game.screenshot && BattleOwnsPresent() &&
        !game.recovery.rebuild && !game.recovery.retryAt;
    // A dialog, screenshot or resize may have arrived before the tick tail.
    if (game.presenter.Has_Queued_Present())
        End_Battle_Work(Pending_Battle_Work(), BattleEnd::Complete);
    if (stopPending || game.window != window) return {};
    if (game.recovery.retryAt && !game.recovery.Due(GetTickCount64())) return {};
    SIZE logical{};
    bool frameAllowUpscale = true;
    unsigned menuDrawn = 0;
    BattleCapture::OutputStamp submittedOutput{};
    const auto drawOnce = [&](bool allowDetach, bool& retryLocked) -> HRESULT {
        submittedOutput = battleCapture.Output();
        auto& exchange=game.overlayFrame;
        if (exchange.Retained() && !exchange.Matches(OverlayEpoch(),submittedOutput.pixels.revision))
            exchange.Retire();
        const bool replay=exchange.Retained();
        if (!allowDetach && !replay) return E_ABORT;
        // A retry after device loss cannot accept pixels from the failed draw.
        if (game.screenshot) {
            game.screenshot->copied = false;
            game.screenshot->completed = false;
        }
        logical = {};
        menuDrawn = 0;
        auto& screen = game.fullscreen;
        const bool allowUpscale = !game.loadingPresentation || game.modal || screen.owner || screen.vqa
            || (!gamePage.visible && game.Show_Menu());
        frameAllowUpscale = allowUpscale;
        game.presenter.Allow_Upscale(allowUpscale);
        if ((Frame_Layout().shake.x || Frame_Layout().shake.y) &&
            (gamePage.visible || game.modal || screen.owner || screen.vqa || game.Show_Menu()))
            Clear_Battle_Shake();
        if (screen.restore) {
            // Before borrowing the base, re-submit the paused decoder image.
            // If the new device rejects the planes the player writes this
            // same frame to VisibleSurface. Never present just its backdrop.
            const bool restored = screen.vqa ? Repaint_Vqa_Frame(screen.vqa)
                : Repaint_Fullscreen_Frame(screen.owner, screen.player, screen.position.x, screen.position.y);
            if (!restored) {
                Request_Cursor_Present();
                return S_FALSE;
            }
            screen.restore = false;
        }
        if (gamePage.visible && !game.page.View() && gamePage.restore) gamePage.restore();
        const bool showRadar = game.radar.visible && !screen.owner && !screen.vqa && !game.movie.dialog;
        if (showRadar && game.radar.restore) {
            // Plane conversion and resource creation must not hold the
            // primary read lock or invoke the playback clock.
            ID3D11Device* device;
            ID3D11DeviceContext* renderContext;
            if (!game.presenter.Get_Device(device, renderContext) || !game.radar.Restore(*device, *renderContext))
                Request_Cursor_Present();
        }
        HRESULT result = S_FALSE;
        // The source callback may open and close a page before returning.
        // Recheck even the synchronous path before it can reach Present.
        const auto cover = battleCapture.CoverRevision();
        bool detached = false;
        BattlePaint paint(game.overlayFrame, game.presenter, game.geometry.Ticket() ? &game.geometry : nullptr);
        auto& raster = paint.raster;
        PendingSceneComposition composite;
        const bool read = source([&](const WindowPresentation::FrameView& frame) {
            Rgb565FrameView rgb565{frame.pixels, static_cast<std::uint32_t>(frame.width),
                static_cast<std::uint32_t>(frame.height), frame.pitch};
            // Host::On_Paint publishes this exact size for mouse mapping.
            // Only the raster source grows when zooming out.
            const bool battle = battlePresentation.Matches(rgb565.width, rgb565.height);
            logical = battle ? battlePresentation.logical : SIZE{frame.width, frame.height};
            const bool pageFits = !screen.owner && !screen.vqa
                && gamePage.size.cx == logical.cx && gamePage.size.cy == logical.cy;
            const auto damage = baseDirty.Take_For_Paint(gamePage.visible, pageFits);
            const bool changed = damage.Has_Update();
            const bool page = gamePage.visible && pageFits;
            const auto currentHud = [&]() {
                const bool visible = battleHud.mask && !page && !screen.active && battleCapture.HudReady() &&
                    !game.loadingPresentation && UncoveredBattle() &&
                    (battle || battleHud.MatchesNative(rgb565.width, rgb565.height));
                return visible ? BattleHudView::Current() : BattleHudView{};
            };
            // Capture the last overlays before transferring the world. Menus,
            // video and readback retain their original draw order.
            if (replay && (page || screen.active || showRadar || game.loadingPresentation || !UncoveredBattle())) {
                result=E_ABORT;
                return;
            }
            if (!replay && allowDetach && !tutorial.mask && UseSealedFrame() && BattleOwnsPresent() && !showRadar && !screen.active &&
                !game.loadingPresentation && !game.screenshot && !page) {
                POINT origin{};
                const auto cursor = Get_Game_Cursor(&origin);
                detached = paint.Capture(OverlayEpoch(), logical, client, currentHud(), cursor, origin);
                if (!detached) ++game.overlays.fallback;
                YR_VXL_ADD(overlay_fallback, !detached);
            }
            if (!detached && staged.ticket) game.geometry.Cancel(staged.ticket);
            if (page) {
                if (!game.page.View()) {
                    ID3D11Device* device;
                    ID3D11DeviceContext* gpu;
                    if (!game.presenter.Get_Device(device, gpu) || !game.page.Begin(*device, logical)
                        || !game.page.Render(*device, *gpu, gamePage)) {
                        result = E_FAIL;
                        return;
                    }
                }
                result = game.presenter.Submit_Page(*game.page.View(), logical, game.page.ColorView());
                if (result == S_OK && !game.pageTraced) {
                    Trace_Startup(gamePage.type == PageType::Startup ? "DX11 startup page" :
                        gamePage.type == PageType::Credits ? "DX11 credits" : "DX11 loading page", S_OK);
                    game.pageTraced = true;
                }
            } else if (screen.active && !changed && screen.backdrop.cx == logical.cx && screen.backdrop.cy == logical.cy) {
                result = game.presenter.Redraw();
            } else if (!Try_Present_Sprites(game.presenter, rgb565, changed, result, detached ? &raster : nullptr)) {
                // A new menu layer does not invalidate the software base.
                // Never reuse a tactical scene as a dialog background.
                const bool reuse = !changed && SUCCEEDED(result) && game.Show_Menu() && !game.presenter.Retains_Sprite_Scene()
                    && game.menuBase.cx == logical.cx && game.menuBase.cy == logical.cy;
                // A failed scene submission may have materialized the entire frame.
                result = reuse ? game.presenter.Redraw()
                    : game.presenter.Submit(rgb565, FAILED(result) ? FrameDamage::Full() : damage);
            }
            if (!page && result != S_OK) baseDirty.Invalidate();
            game.menuBase = !page && result == S_OK && game.Show_Menu() && !game.presenter.Retains_Sprite_Scene()
                ? logical : SIZE{};
            if (screen.active) screen.backdrop = result == S_OK ? logical : SIZE{};
            if (result == S_OK && !detached) {
                // A paused settings panel may use GPU controls. Keep the
                // uncovered portion of the movie below those controls.
                if (!page && showRadar) {
                    ID3D11Device* device;
                    ID3D11DeviceContext* renderContext;
                    if (game.presenter.Get_Device(device, renderContext)
                        && game.radar.Draw(*renderContext, client, logical) && !game.radar.traced) {
                        Trace_Startup("DX11 radar movie", S_OK);
                        game.radar.traced = true;
                    }
                }
                if (replay) {
                    // A retry reborrows the base and samples the current pointer.
                    // Use only the immutable layers reserved for this primary.
                    const auto epoch=OverlayEpoch();
                    const auto ticket=exchange.Replay(epoch,submittedOutput.pixels.revision,logical);
                    result=exchange.Submit(ticket,epoch,[&](const BattleHudView& sealed,const CursorView&,SIZE) {
                        return Draw_Hud_Layer(game,sealed,false);
                    });
                } else result = Draw_Hud_Layer(game, currentHud(), false);
                if (result != S_OK) return;
                if (screen.active) {
                    ID3D11Device* device;
                    ID3D11DeviceContext* renderContext;
                    constexpr RECT noCover[2]{};
                    if (game.presenter.Get_Device(device, renderContext)
                        && screen.layer.Draw(*renderContext, client, logical, noCover) && !screen.traced) {
                        Trace_Startup(screen.vqa ? "DX11 VQA movie" : "DX11 fullscreen movie", S_OK);
                        screen.traced = true;
                    }
                } else if (!page && game.Show_Menu()) {
                    RECT occlusion[2]{};
                    ID3D11Device* device;
                    ID3D11DeviceContext* renderContext;
                    const HWND menu = Active_Game_Menu(occlusion);
                    if (menu && game.presenter.Get_Device(device, renderContext)) {
                        auto& movie = game.movie;
                        menuDrawn = game.menu.Draw_Backdrop(*renderContext, menu, client, logical, occlusion);
                        if (menu == movie.dialog && IsWindowVisible(movie.control)
                            && movie.layer.Draw(*renderContext, client, logical, occlusion) && !movie.traced) {
                            Trace_Startup("DX11 menu movie", S_OK);
                            movie.traced = true;
                        }
                        const HWND pause = game.pause.Owner();
                        if (pause && !game.pauseRegion.shellBackdrop && (menu == pause || menu == game.modal)) {
                            // Modal dialogs have buttons and a label but no dropdown.
                            const RECT cover[2]{menu == pause ? occlusion[0] : game.modalBounds, occlusion[1]};
                            if (game.pause.Draw(*renderContext, pause, client, logical, cover) && !game.pauseTraced) {
                                Trace_Startup("DX11 pause background", S_OK);
                                game.pauseTraced = true;
                            }
                        }
                        if (menu == game.confirmation.Owner()
                            && game.confirmation.Draw(*renderContext, menu, client, logical, occlusion)
                            && !game.confirmationTraced) {
                            Trace_Startup("DX11 confirmation art", S_OK);
                            game.confirmationTraced = true;
                        }
                        if (menu == game.panels.Owner()) {
                            const auto drawn = game.panels.Draw(*renderContext, menu, client, logical, occlusion);
                            constexpr auto mapBar = 1ull << unsigned(PanelSlot::MapProgress);
                            const auto progress = (drawn & mapBar) && game.panels.Has_Map_Progress();
                            if (progress && !game.mapProgressTraced) {
                                Trace_Startup("DX11 map generation progress", S_OK);
                                game.mapProgressTraced = true;
                            }
                            const auto items = progress ? drawn & ~mapBar : drawn;
                            const auto first = items & ~game.tracedPanels;
                            if (first & 1) Trace_Startup("DX11 map preview", S_OK);
                            if (first & 30) Trace_Startup("DX11 campaign icon", S_OK);
                            constexpr auto scoreArt = ((1ull << unsigned(PanelSlot::ScoreText)) - 1)
                                & ~((1ull << unsigned(PanelSlot::ScoreAnimation)) - 1);
                            if ((first & scoreArt) && !(game.tracedPanels & scoreArt)) Trace_Startup("DX11 score art", S_OK);
                            if ((first >> unsigned(PanelSlot::ScoreText)) && !(game.tracedPanels >> unsigned(PanelSlot::ScoreText)))
                                Trace_Startup("DX11 score text", S_OK);
                            game.tracedPanels |= items;
                        }
                        if (menu == game.menu.Owner()) {
                            menuDrawn |= game.menu.Draw(*renderContext, menu, client, logical, occlusion);
                        }
                    }
                }
                // Owner-drawn controls and score/loading panels are now final.
                // Reuse the existing keyed HUD pipeline below the software cursor.
                if (!screen.active && TutorialFits(tutorial,logical)) {
                    result = Draw_Hud_Layer(game, tutorial, false);
                    if (result != S_OK) return;
                }
                // This branch is idle for ordinary frames. Read only after all
                // scene/HUD/menu layers, before the separate cursor overlay.
                if (game.screenshot && !game.screenshot->attempted) {
                    auto& request = *game.screenshot;
                    request.attempted = true;
                    request.copied = request.Current() && game.presenter.Capture_Screenshot(request.consume);
                }
                result = Draw_Cursor_Layer(game, Get_Game_Cursor(), logical);
            }
        });
        if (read) {
            if ((cover != battleCapture.CoverRevision() || viewport != battleCapture.Viewport() ||
                (replay && submittedOutput != battleCapture.Output())) && SUCCEEDED(result)) {
                baseDirty.Invalidate();
                Request_Cursor_Present();
                return E_ABORT;
            }
            if (detached && result == S_OK) {
                // Source release can synchronously enter a menu or retire the
                // display. Never dispatch or reborrow this paint in that case.
                if (!Battle_Paint_Current(game, paint, logical, client)) return E_ABORT;
                if (raster) {
                    // The primary, the mouse handoff and the source callback
                    // have all returned. Only an ordinary, stable local draw
                    // with a tick-tail owner may lend its raster context.
                    if (allowQueue && Dx11Presenter::World_Raster_Enabled() &&
                        logical.cx == game.presentedLogical.cx && logical.cy == game.presentedLogical.cy &&
                        CanDelayBattlePaint() && !game.overlap.finishing &&
                        paint.Dispatch(game.overlap)) {
                        ++game.overlap.started;
                        YR_VXL_ADD(overlap_started, 1);
                        return S_FALSE; // No backbuffer was touched by this draw.
                    }
                    result = raster.Submit(composite);
                    YR_VXL_ADD(world_sealed, result == S_OK);
                    if (result == S_OK) ++game.overlays.rasterized;
                    else {
                        baseDirty.Invalidate();
                        if (result == E_ABORT) {
                            // Discard a revoked publication. A second borrow
                            // of its old target cannot make the data current.
                            ++game.overlays.revoked;
                            YR_VXL_ADD(world_revoked, 1);
                            Request_Cursor_Present();
                            result = S_FALSE;
                        } else if (FAILED(result) && !Device_Lost(result)) {
                            ++game.overlays.rasterRetries;
                            YR_VXL_ADD(overlay_retry, 1);
                            retryLocked = true;
                            return result;
                        }
                    }
                }
                if (result == S_OK) {
                    result = Compose_Battle(game, paint, composite, logical, client);
                    if (result != S_OK) {
                        baseDirty.Invalidate();
                        if (FAILED(result) && result != E_ABORT && !Device_Lost(result)) {
                            ++game.overlays.retries;
                            YR_VXL_ADD(overlay_retry, 1);
                            retryLocked = true;
                            return result;
                        }
                    }
                }
            }
            if (result != S_OK) FrameCost::Add(FrameCost::DrawSkipped);
            return result;
        }
        if (raster) ++game.overlays.abandoned;
        YR_VXL_ADD(world_abandoned, bool(raster));
        FrameCost::Add(FrameCost::SourceFailed);
        // A busy mouse mutex or locked primary refused the borrow before
        // Take_For_Paint. Retry without overwriting queued writes or closing
        // a covering page. A failed release after consumption is different.
        if (logical.cx) baseDirty.Invalidate();
        Request_Cursor_Present();
        return FAILED(result) ? result : S_FALSE;
    };

    const auto draw = [&]() -> HRESULT {
        bool retry = false;
        const auto result = drawOnce(true, retry);
        if (!retry) return result;
        // No back buffer has been presented. Reborrow once with a full
        // update so the original synchronous path can replay in software.
        return drawOnce(false, retry);
    };

    // Resizing, swap-chain Present and device recovery run without either
    // source lock. Recovery takes a fresh view for its second upload.
    const auto present = [&](bool mayQueue) {
        if (viewport != battleCapture.Viewport()) return E_ABORT;
        const HRESULT size = game.presenter.Resize(client.cx, client.cy);
        if (size != S_OK) return size;
        if (viewport != battleCapture.Viewport()) return E_ABORT;
        return game.presenter.Draw_Then_Present(draw, mayQueue);
    };
    HRESULT result = game.recovery.rebuild ? S_FALSE : present(allowQueue);
    if (stopPending || game.window != window) return {};
    if (result == Dx11Presenter::Queued) {
        game.queuedOutput = submittedOutput;
        game.queuedOutputTicket = game.presenter.Queued_Ticket();
        // The source dimensions are only known after the borrow. Never
        // change mouse mapping on the strength of a refused submission.
        if (game.presentedLogical.cx == logical.cx && game.presentedLogical.cy == logical.cy) return {};
        result = game.presenter.Finish_Queued_Present();
        game.queuedOutputTicket = 0;
        if (stopPending || game.window != window) return {};
    }
    if (game.recovery.rebuild || Lost_Presenter(game, result)) {
        if (!game.recovery.rebuild) {
            Trace_Startup("DX11 device reset requested", result);
            game.restoreMenu = game.movie.dialog ? game.movie.dialog :
                (game.panels.Owner() ? game.panels.Owner() : game.menu.Owner());
        }
        Release_Presentation_Resources(game);
        // Device restoration replays an active page from its commands. Only an
        // actual software update should replace it with the RGB565 backdrop.
        if (!gamePage.visible) baseDirty.Invalidate();
        result = Initialize_Presenter(game.presenter, window);
        Trace_Gpu_Path("recovery", "initialize", 0, 0, result);
        if (stopPending || game.window != window) return {};
        game.recovery.rebuild = FAILED(result);
        if (result == S_OK) Refresh_Game_Color_Output(window, true);
        game.hardware.Schedule(GetTickCount64(), result == S_OK && game.presenter.Uses_Warp());
        const HWND menu = game.restoreMenu;
        if (result == S_OK) game.restoreMenu = nullptr;
        const HWND pause = game.pause.Owner(), modal = game.confirmation.Owner();
        if (result == S_OK && (pause || modal)) {
            ID3D11Device* device{};
            ID3D11DeviceContext* gpu{};
            if (!game.presenter.Get_Device(device, gpu)
                || !game.pause.Recreate(*device, *gpu) || !game.confirmation.Recreate(*device, *gpu)) {
                game.pause = {};
                game.confirmation = {};
                if (!gamePage.visible) {
                    if (pause && IsWindowVisible(pause)) RedrawWindow(pause, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
                    if (modal && IsWindowVisible(modal)) RedrawWindow(modal, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
                    game.recovery.Restored();
                    Request_Game_Present();
                    return {};
                }
            }
        }
        if (result == S_OK && !gamePage.visible && menu && IsWindowVisible(menu)) {
            // Repaint the controls against the new device before presenting the
            // menu again. This runs after the previous frame released its locks.
            RedrawWindow(menu, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
            game.recovery.Restored();
            Request_Game_Present();
            return {};
        }
        if (result == S_OK) result = present(false);
        if (stopPending || game.window != window) return {};
    }
    // A host without a tactical capture has no persistent primary identity.
    // Keep a lease there only for a synchronous retry or an unfinished job.
    if (result==S_OK || (!battleCapture.TracksHud() && !game.overlap.raster))
        game.overlayFrame.Retire();
    if (result == E_ABORT && !game.recovery.rebuild) {
        baseDirty.Invalidate();
        Request_Cursor_Present();
        return {};
    }
    if (FAILED(result)) {
        if (!gamePage.visible) baseDirty.Invalidate();
        const bool replace = game.recovery.rebuild || Lost_Presenter(game, result);
        if (replace || result == E_OUTOFMEMORY) {
            game.recovery.Defer(GetTickCount64(), replace);
            Trace_Gpu_Path("recovery", game.recovery.rebuild ? "retry_device" : "retry_frame", 0, 0, result);
        } else {
            game.recovery.Restored();
        }
        if (result != game.lastFailure) Trace_Startup("DX11 present failed", result);
        game.lastFailure = result;
        return {};
    }
    game.recovery.Restored();
    if (result == S_FALSE) return {};
    game.lastFailure = S_OK;
    constexpr unsigned decoration = 1u << static_cast<unsigned>(MenuItem::Decoration);
    if ((menuDrawn & decoration) && !(game.tracedMenuItems & decoration)) {
        Trace_Startup("DX11 menu decoration", result);
    }
    constexpr unsigned grips = (MenuTrackDrawn - 1u) & ~decoration;
    if ((menuDrawn & grips) && !(game.tracedMenuItems & grips)) {
        Trace_Startup("DX11 menu grip", result);
    }
    if ((menuDrawn & MenuTrackDrawn) && !(game.tracedMenuItems & MenuTrackDrawn)) {
        Trace_Startup("DX11 menu track", result);
    }
    if ((menuDrawn & MenuPaintDrawn) && !(game.tracedMenuItems & MenuPaintDrawn)) {
        Trace_Startup("DX11 menu controls", result);
    }
    if ((menuDrawn & MenuBackdropDrawn) && !(game.tracedMenuItems & MenuBackdropDrawn)) {
        Trace_Startup("DX11 main menu backdrop", result);
    }
    game.tracedMenuItems |= menuDrawn;
    if (result == S_OK && viewport == battleCapture.Viewport()) {
        game.presentedClient = client;
        game.presentedLogical = logical;
        battleCapture.Presented(submittedOutput,
            UncoveredBattle() && !game.loadingPresentation && !game.fullscreen.active);
    }
    if (!game.presented && result == S_OK) {
        Trace_Startup("DX11 first present", result);
        game.presented = true;
    }
    if (result == S_OK && viewport == battleCapture.Viewport() && game.allowUpscale != frameAllowUpscale) {
        WindowPresentation::GameWindow.Allow_Upscale(window, frameAllowUpscale);
        game.allowUpscale = frameAllowUpscale;
    }
    if (game.screenshot) {
        game.screenshot->completed = game.screenshot->Current() && ScreenshotComplete(result, game.screenshot->copied);
        Trace_Gpu_Path("screenshot", game.screenshot->completed ? "composited" : "fallback", 0, 0, result);
    }
    if (result == S_OK && viewport == battleCapture.Viewport()) return logical;
    if (!battleCapture.FitReady()) Request_Cursor_Present();
    return {};
}

// WM_SIZE may run inside a read, a Present or a device reset. Only mark
// the target obsolete here. Its one owner still performs all cleanup.
void Client_Size_Changed() noexcept
{
    battleCapture.ChangeViewport();
    Request_Cursor_Present();
}

} // namespace

bool Game_Display_Owner() noexcept { return Display_Thread(); }

#include "battle_samples.inc"

void Cover_Battle_Presentation() noexcept
{
    if (!Display_Thread() || !display.window || stopping || stopPending) return;
    // A page transition does not retire the simulation or the composite
    // saved behind a pause dialog. Revoke only presentation ownership.
    battleCapture.Cover();
    End_Battle_Work(Pending_Battle_Work(), BattleEnd::Discard);
    display.overlayFrame.DropPending();
    display.overlayFrame.Retire();
    Clear_Battle_Shake();
    baseDirty.Invalidate();
    Request_Cursor_Present();
}

HRESULT Start_Game_Display(HWND window, int width, int height, RenderMode mode,
    WindowPresentation::FrameReader reader)
{
    if (!Display_Thread()) return RPC_E_WRONG_THREAD;
    if (!window || !IsWindow(window)) return E_INVALIDARG;
    if (GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId()) return RPC_E_WRONG_THREAD;
    if (stopping || displayOperations || display.window || width <= 0 || height <= 0) return E_INVALIDARG;
    const DisplayOperation operation;
    stopPending = false;
    ++displayGeneration;
    ++presentTimer;
    publishedDisplay.store(displayGeneration, std::memory_order_release);
    struct StartupPublication {
        ~StartupPublication() { if (!display.window) publishedDisplay.store(0, std::memory_order_release); }
    } publication;
    // Select before the first menu or movie. Manual CPU never probes DX11.
    // Auto/GPU try every hardware adapter before choosing software output.
    renderBudget.requested = mode;
    const bool manual = mode == RenderMode::CPU;
    const auto hardware = manual ? S_FALSE :
        Initialize_Presenter(display.presenter, window, Dx11Driver::BattleHardware);
    if (stopPending) return E_ABORT;
    if (manual || FAILED(hardware)) {
        if (!manual) Trace_Startup("DX11 hardware unavailable, switching to CPU", hardware);
        const auto status = display.cpu.Initialize(window);
        Trace_Startup(display.cpu.Uses_DX9() ? "CPU output DX9" : "DX9 unavailable, CPU output GDI", status);
        if (!display.cpu.Active()) return status;
    }
    renderBudget.useGPU = !display.cpu.Active();
    renderBudget.Path(renderBudget.useGPU);
    renderBudget.profile = {};
    if (!WindowPresentation::GameWindow.Attach(window, {width, height}, Present_Game_Frame, &display, reader, Client_Size_Changed)) {
        display.presenter.Reset();
        display.cpu.Reset();
        return E_FAIL;
    }
    if (!SetTimer(window, presentTimer, USER_TIMER_MINIMUM, nullptr)) {
        WindowPresentation::GameWindow.Detach(window);
        display.presenter.Reset();
        display.cpu.Reset();
        return E_FAIL;
    }
    display.window = window;
    const auto& pipeline = Battle_Pipeline();
    display.deferBattle = !display.cpu.Active() && pipeline.deferred;
    display.overlap.crossTick = display.deferBattle && pipeline.crossTick;
    display.overlap.doubleFrame = display.overlap.crossTick && pipeline.doubleFrame;
    display.samples.rate = display.deferBattle && UseSealedFrame() ? Read_Sample_Rate() : 0;
    display.hardware.Schedule(GetTickCount64(), display.presenter.Uses_Warp());
    wchar_t menu[2]{};
    const DWORD configured = GetEnvironmentVariableW(L"YR_X64_GPU_MENU", menu, 2);
    display.gpuMenu = !display.cpu.Active() && (configured == 0 || (configured == 1 && menu[0] == L'1'));
    return stopPending ? E_ABORT : S_OK;
}

void Prepare_Game_Colors(std::optional<bool> player)
{
    if (!Display_Thread()) return;
    display.colors.Prepare(player);
}

void Configure_Game_Colors(bool rulesDefault)
{
    if (!Display_Thread() || stopPending || stopping) return;
    const DisplayOperation operation;
    auto& colors = display.colors;
    const auto device = colors.player.value_or(rulesDefault) ? Color_Support(display) : ColorLimit::None;
    requestRgb888 = colors.Resolve(rulesDefault, device);
    if (DebugLog::enabled) DebugLog::Write("scene-color: requested=%s fallback=RGB565 rules=%s video=%s active=%s reason=%s",
        colors.requested ? "RGB888" : "RGB565", rulesDefault ? "yes" : "no",
        colors.player ? (*colors.player ? "yes" : "no") : "inherit",
        requestRgb888 ? "RGB888" : "RGB565", Color_Reason(colors.limit));
}

void Refresh_Game_Color_Output(HWND window, bool modeChange)
{
    if (!Display_Thread() || stopPending || stopping) return;
    const DisplayOperation operation;
    auto& colors = display.colors;
    if (!window || display.window != window || !colors.requested || !colors.palettes) return;
    if (!modeChange && MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST) == display.colorMonitor) return;
    const auto previous = colors.limit;
    requestRgb888 = colors.Refresh(Color_Support(display));
    if (DebugLog::enabled && colors.limit != previous)
        DebugLog::Write("scene-color: device active=%s reason=%s",
            requestRgb888 ? "RGB888" : "RGB565", Color_Reason(colors.limit));
}

void Register_Menu_Movie(BinkInfo* movie) noexcept
{
    if (!Display_Thread()) return;
    if (!display.gpuMenu || !Gpu_Movie_Enabled()) return;
    display.movie = {};
    display.movie.owner = movie;
}

void Register_Fullscreen_Movie(BinkInfo* movie, BinkHandle* player) noexcept
{
    if (!Display_Thread()) return;
    if (!display.window) return;
    if (movie && movie != display.fullscreen.owner) Cover_Battle_Presentation();
    display.fullscreen = {};
    display.fullscreen.owner = movie;
    display.fullscreen.player = player;
    display.fullscreen.enabled = Gpu_Movie_Enabled();
}

bool Fullscreen_Frame_Active(BinkInfo* movie) noexcept
{
    if (!Display_Thread()) return false;
    return display.fullscreen.active && display.fullscreen.owner == movie;
}

void Register_Vqa_Movie(VQHandle* movie) noexcept
{
    if (!Display_Thread()) return;
    if (!display.window) return;
    if (movie && movie != display.fullscreen.vqa) Cover_Battle_Presentation();
    display.fullscreen = {};
    display.fullscreen.vqa = movie;
    display.fullscreen.enabled = Gpu_Movie_Enabled();
}

void Unregister_Vqa_Movie(VQHandle* movie) noexcept
{
    if (!Display_Thread()) return;
    Forget_Vqa_Backdrop(movie);
    if (movie && movie == display.radar.vqa) display.radar.Close_Vqa();
    if (!movie || movie != display.fullscreen.vqa) return;
    display.fullscreen = {};
    Request_Cursor_Present();
}

bool Vqa_Frame_Active(VQHandle* movie) noexcept
{
    if (!Display_Thread()) return false;
    return display.fullscreen.vqa == movie && (display.fullscreen.active || display.fullscreen.restore);
}

bool Try_Upload_Vqa_Movie(VQHandle* movie, const VqaPlane& frame,
    int x, int y, int width, int height, int canvasWidth, int canvasHeight,
    int sourceX, int sourceY, MovieSubtitles* subtitles)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    auto& screen = display.fullscreen;
    if (screen.vqa != movie) return false;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    if (!screen.enabled || !Get_Game_D3D11_Device(device, context)
        || !screen.layer.Upload_Vqa(*device, *context, frame, {x, y}, {width, height})
        || !screen.caption.Update(screen.layer, *device, *context, subtitles,
            canvasWidth, canvasHeight, sourceX, sourceY)) {
        screen.active = false;
        screen.backdrop = {};
        screen.layer = {};
        screen.caption = {};
        return false;
    }
    screen.active = true;
    screen.restore = false;
    return true;
}

void Clear_Radar_Movie() noexcept
{
    if (!Display_Thread()) return;
    auto& radar = display.radar;
    if (IsRectEmpty(&radar.bounds)) return;
    if (radar.visible) Request_Cursor_Present();
    radar = {};
}

void Begin_Radar_Movie(bool playing) noexcept
{
    if (!Display_Thread()) return;
    if (!playing) Clear_Radar_Movie();
    display.radar.tooltip = {};
}

void Cover_Radar_Movie(int x, int y, int width, int height) noexcept
{
    if (!Display_Thread()) return;
    display.radar.tooltip = {x, y, x + width, y + height};
}

void Copy_Radar_Movie(int x, int y, int width, int height, int dx, int dy) noexcept
{
    if (!Display_Thread()) return;
    if (IsRectEmpty(&display.radar.bounds)) return;
    if (dx >= battlePresentation.sourceWorld.right) dx -= battlePresentation.Right_Sidebar_Offset();
    display.radar.Publish({x, y, x + width, y + height}, {dx, dy});
}

bool Try_Upload_Radar_Movie(BinkInfo* movie, int x, int y)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    if (display.window && (display.radar.owner == movie || Gpu_Movie_Enabled())
        && Get_Game_D3D11_Device(device, context)
        && display.radar.Upload(*device, *context, movie, {x, y})) return true;
    Clear_Radar_Movie();
    return false;
}

bool Try_Upload_Radar_Vqa(VQHandle* movie, const VqaPlane& plane, int x, int y)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    if (display.window && (display.radar.vqa == movie || Gpu_Movie_Enabled())
        && Get_Game_D3D11_Device(device, context)
        && display.radar.Upload_Vqa(*device, *context, movie, plane, {x, y})) return true;
    Clear_Radar_Movie();
    return false;
}

void Discard_Radar_Vqa(VQHandle* movie) noexcept
{
    if (!Display_Thread()) return;
    if (movie && movie == display.radar.vqa) Clear_Radar_Movie();
}

void Discard_Fullscreen_Frame(BinkInfo* movie) noexcept
{
    if (!Display_Thread()) return;
    if (movie && display.radar.owner == movie) Clear_Radar_Movie();
    auto& screen = display.fullscreen;
    if (screen.owner != movie || (!screen.active && !screen.restore)) return;
    screen.active = false;
    screen.restore = false;
    screen.caption = {};
    screen.layer.Clear_Caption();
    screen.backdrop = {};
    Request_Cursor_Present();
}

void Unregister_Movie(BinkInfo* movie) noexcept
{
    if (!Display_Thread()) return;
    if (movie && display.radar.owner == movie) display.radar.Close();
    if (display.fullscreen.owner == movie) {
        display.fullscreen = {};
        Request_Cursor_Present();
    }
    if (display.movie.owner != movie) return;
    if (display.movie.closing && display.movie.dialog) {
        // Stop audio and decoding at the original message. The uploaded
        // planes are independent of Bink and outlive it during the slide.
        display.movie.owner = nullptr;
        return;
    }
    const bool redraw = display.movie.dialog != nullptr;
    display.movie = {};
    if (redraw) Request_Cursor_Present();
}

bool Try_Upload_Fullscreen_Movie(BinkInfo* movie, int x, int y)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    auto& screen = display.fullscreen;
    if (!screen.enabled || movie != screen.owner) return false;
    LegacyBink::VideoPlanes frame{};
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    if (!LegacyBink::Frame_Planes(movie, frame) || !Get_Game_D3D11_Device(device, context)
        || !screen.layer.Upload(*device, *context, frame, {x, y})
        || (screen.player && !Update_Bink_Caption(screen.caption, screen.layer, *device, *context, *screen.player))) {
        // Never leave the previous GPU frame on top of a software fallback.
        if (!screen.restore) Discard_Fullscreen_Frame(movie);
        return false;
    }
    screen.position = {x, y};
    screen.active = true;
    screen.restore = false;
    // Movie_Request_Redraw invalidates the window after the frame is complete.
    return true;
}

bool Try_Upload_Menu_Movie(BinkInfo* movie, int x, int y)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    auto& layer = display.movie;
    if (movie != layer.owner) return false;
    RECT cover[2]{};
    HWND dialog = Active_Game_Menu(cover);
    HWND control = dialog ? GetDlgItem(dialog, 0x71A) : nullptr;
    LegacyBink::VideoPlanes frame{};
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    if (control && IsWindowVisible(control) && LegacyBink::Frame_Planes(movie, frame)
        && Get_Game_D3D11_Device(device, context)
        && layer.layer.Upload(*device, *context, frame, {x, y})) {
        if (layer.dialog != dialog && !display.menu.Has_Backdrop(dialog)) InvalidateRect(dialog, nullptr, FALSE);
        layer.dialog = dialog;
        layer.control = control;
        Request_Cursor_Present();
        return true;
    }
    Fail_Menu_Backdrop(layer.dialog);
    if (dialog != layer.dialog) Fail_Menu_Backdrop(dialog);
    layer.dialog = nullptr;
    return false;
}

bool Game_Menu_Enabled() noexcept
{
    if (!Display_Thread()) return false;
    return display.gpuMenu;
}

bool Menu_Grip_Ready(HWND dialog) noexcept
{
    if (!Display_Thread()) return false;
    return display.menu.Has_Grip(dialog);
}

bool Upload_Menu_Grip(HWND dialog, SIZE size, const void* pixels, unsigned pitch)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    return display.gpuMenu && Get_Game_D3D11_Device(device, context)
        && display.menu.Upload_Grip(*context, dialog, size, pixels, pitch);
}

bool Set_Menu_Grip(HWND dialog, HWND control, MenuItem item, RECT area, int disabledAlpha)
{
    if (!Display_Thread()) return false;
    return display.menu.Set_Grip(dialog, control, item, area, disabledAlpha);
}

bool Menu_Number_Art_Ready(HWND dialog, const void* bitmaps) noexcept
{
    if (!Display_Thread()) return false;
    return display.menu.Has_Number_Art(dialog, bitmaps);
}

bool Upload_Menu_Number_Art(HWND dialog, const MenuNumberArt& art)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    return display.gpuMenu && Get_Game_D3D11_Device(device, context)
        && display.menu.Upload_Number_Art(*context, dialog, art);
}

bool Set_Menu_Track(HWND dialog, HWND control, MenuItem item, POINT position,
    const MenuTrack& track, int disabledAlpha, const void* pixels, unsigned pitch)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    return display.gpuMenu && Get_Game_D3D11_Device(device, context)
        && display.menu.Set_Track(*context, dialog, control, item, position, track, disabledAlpha, pixels, pitch);
}

bool Set_Menu_Decoration(HWND dialog, HWND control, RECT area, const std::uint8_t* indices,
    const std::uint16_t* palette)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    if (!display.gpuMenu || !Get_Game_D3D11_Device(device, context)
        || !display.menu.Set_Decoration(*context, dialog, control, area, indices, palette)) return false;
    Request_Cursor_Present();
    return true;
}

bool Menu_Backdrop_Ready(HWND dialog) noexcept
{
    if (!Display_Thread()) return false;
    return display.menu.Has_Backdrop(dialog);
}

bool Menu_Backdrop_Available(HWND dialog) noexcept
{
    if (!Display_Thread()) return false;
    return display.gpuMenu && dialog && dialog != display.fallbackDialog;
}

bool Menu_Movie_Ready(HWND dialog) noexcept
{
    if (!Display_Thread()) return false;
    return dialog && display.movie.dialog == dialog;
}

void Hold_Menu_Movie_Frame(HWND dialog, bool hold) noexcept
{
    if (!Display_Thread()) return;
    auto& movie = display.movie;
    if (!dialog || movie.dialog != dialog) return;
    movie.closing = hold;
    if (!hold && !movie.owner) {
        movie = {};
        Request_Cursor_Present();
    }
}

void Fail_Menu_Backdrop(HWND dialog) noexcept
{
    if (!Display_Thread()) return;
    if (!dialog || !display.menu.Has_Backdrop(dialog)) return;
    display.fallbackDialog = dialog;
    display.menu.Remove(dialog);
    RedrawWindow(dialog, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN);
}

bool Set_Menu_Paint(HWND dialog, HWND window, const MenuPaint& paint, MenuPlane plane)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    if (!display.gpuMenu || (plane == MenuPlane::Backdrop && dialog == display.fallbackDialog)
        || !Get_Game_D3D11_Device(device, context)
        || !display.menu.Set_Paint(*context, dialog, window, paint, plane)) return false;
    Request_Cursor_Present();
    return true;
}

void Remove_Game_Menu_Item(HWND window) noexcept
{
    if (!Display_Thread()) return;
    if (!display.gpuMenu) return;
    const bool panel = display.panels.Remove(window);
    const bool pause = display.pause.Remove(window);
    const bool popup = display.confirmation.Remove(window);
    if (window == display.modal) display.modal = nullptr;
    if (display.menu.Remove(window) || panel || pause || popup) Request_Cursor_Present();
}

void Destroy_Game_Menu_Item(HWND window) noexcept
{
    if (!Display_Thread()) return;
    // Removing a failed paint or hiding the dialog must not rearm a
    // failing backdrop on the very next invalidation.
    if (window == display.fallbackDialog) display.fallbackDialog = nullptr;
    if (window == display.movie.dialog || window == display.movie.control) {
        Hold_Menu_Movie_Frame(display.movie.dialog, false);
    }
    Remove_Game_Menu_Item(window);
}

PageCommands* Begin_Pause_Art(HWND window, const PauseRegion& region, bool popup)
{
    if (!Display_Thread()) return nullptr;
    if (!display.gpuMenu || !window) return nullptr;
    if (popup ? display.modal != window : display.pause.Owner() != window)
        Cover_Battle_Presentation();
    if (popup) {
        display.modal = window;
        display.modalBounds = region.bounds;
    } else {
        display.pauseRegion = region;
    }
    auto& image = popup ? display.confirmation : display.pause;
    return image.Begin(window, window, PanelSlot::PauseArt, region.bounds, nullptr);
}

PageCommands* Begin_Pause_Control(HWND dialog, HWND control, PanelSlot slot, RECT rect, bool popup)
{
    if (!Display_Thread()) return nullptr;
    if (!display.gpuMenu) return nullptr;
    auto& panel = popup ? display.confirmation : display.pause;
    return panel.Begin_Control(dialog, control, slot, rect);
}

PageCommands* Begin_Pause_Field(HWND dialog, HWND control, PanelSlot slot, RECT outer, RECT field)
{
    if (!Display_Thread()) return nullptr;
    return display.pause.Begin_Field(dialog, control, slot, outer, field);
}

bool Pause_Field_Ready(HWND dialog, HWND control, PanelSlot slot, RECT outer)
{
    if (!Display_Thread()) return false;
    return display.pause.Field_Ready(dialog, control, slot, outer);
}

PauseFields Omit_Pause_Fields(HWND dialog)
{
    if (!Display_Thread() || display.pause.Owner() != dialog) return {};
    auto& cuts = display.pauseRegion.omitted;
    cuts = {display.pause.Field_Bounds(PanelSlot::PauseListFrame),
        display.pause.Field_Bounds(PanelSlot::PauseEditFrame)};
    return cuts;
}

bool Missing_Pause_Field(HWND dialog, PanelSlot slot)
{
    if (!Display_Thread()) return false;
    const auto& cuts = display.pauseRegion.omitted;
    return dialog && display.pause.Owner() == dialog
        && !IsRectEmpty(slot == PanelSlot::PauseListFrame ? &cuts.list : &cuts.edit);
}

void Restore_Pause_Field(HWND dialog, PanelSlot slot, void* pixels, unsigned pitch, SIZE size)
{
    if (!Display_Thread()) return;
    if (display.pause.Owner() != dialog) return;
    auto& cuts = display.pauseRegion.omitted;
    display.pause.Recover_Field(pixels, pitch, size, slot == PanelSlot::PauseListFrame ? cuts.list : cuts.edit);
}

void Restore_Pause_Controls(void* pixels, unsigned pitch, RECT area)
{
    if (!Display_Thread()) return;
    display.pause.Replay_Controls(pixels, pitch, area);
}

bool Show_Pause_Art(bool popup)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* gpu;
    auto& image = popup ? display.confirmation : display.pause;
    if (!Get_Game_D3D11_Device(device, gpu) || !image.Commit(*device, *gpu)) return false;
    Request_Cursor_Present();
    return true;
}

void Pause_Shell_Backdrop() noexcept
{
    if (!Display_Thread()) return;
    display.pauseRegion.shellBackdrop = true;
}

bool Pause_Underlay(PauseRegion& region)
{
    if (!Display_Thread()) return false;
    // Save/load hides its parent HWND before drawing the wait message.
    // AlternateSurface still contains the parent's partial background.
    if (!display.pause.Owner()) return false;
    region = display.pauseRegion;
    return true;
}

void Clear_Pause_Art(HWND window, bool popup)
{
    if (!Display_Thread()) return;
    auto& image = popup ? display.confirmation : display.pause;
    if (image.Remove(window)) Request_Cursor_Present();
}

PageCommands* Begin_Game_Panel(HWND dialog, HWND control, PanelSlot slot, RECT area, const void* source)
{
    if (!Display_Thread()) return nullptr;
    if (!display.gpuMenu || !IsWindowEnabled(dialog)) return nullptr;
    // The hidden group box 1593 supplies the location, not the visibility,
    // of the bar painted by the parent random-map dialog.
    const bool progress = slot == PanelSlot::MapProgress && source == dialog && control
        && GetParent(control) == dialog && GetDlgCtrlID(control) == 1593;
    if (!progress && !IsWindowVisible(control)) return nullptr;
    RECT cover[2]{};
    if (Active_Game_Menu(cover) != dialog) return nullptr;
    return display.panels.Begin(dialog, control, slot, area, source);
}

bool Show_Game_Panel()
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* gpu;
    if (!Get_Game_D3D11_Device(device, gpu) || !display.panels.Commit(*device, *gpu)) return false;
    Request_Cursor_Present();
    return true;
}

bool Has_Parent_Preview(HWND dialog, HWND control, const void* source) noexcept
{
    if (!Display_Thread()) return false;
    return display.panels.Has_Preview(dialog, control, source);
}

void Remove_Game_Preview(const void* source) noexcept
{
    if (!Display_Thread()) return;
    if (display.panels.Remove_Preview(source)) Request_Cursor_Present();
}

#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
void Configure_Battle_Renderer(unsigned width,unsigned height)
{
    if (!Display_Thread() || stopPending || stopping) return;
    const DisplayOperation operation;
    const bool cached = display.cpu.Active() ? RenderProbe::ConfigureCpu(width, height)
        : display.presenter.Calibrate(width, height);
    const auto& p=renderBudget.profile;
    char line[240]{};
    std::snprintf(line,sizeof line,"Battle renderer %s (%s) %ux%u CPU %.2f ms GPU %.2f ms%s budget=%.2f ms decision=%s output=%s",
        renderBudget.useGPU ? "GPU" : "CPU",renderBudget.requested==RenderMode::Auto ? "Auto" : "manual",
        width,height,p.cpu,p.gpu,cached ? " cached" : "",renderBudget.budget,renderBudget.decision,
        display.cpu.Active() ? (display.cpu.Uses_DX9() ? "DX9" : "GDI") : "DX11");
    Trace_Startup(line,S_OK);
}
#endif

std::uint64_t Game_Sprite_Capture_Device(bool independent) noexcept
{
    // A lost presenter can remain published until the next window paint.
    // Its generation alone does not authorize more scene recording.
    if (!Display_Thread() || stopPending || stopping || !display.window || display.recovery.rebuild) return 0;
    return display.presenter.Sprite_Capture_Device(independent);
}

bool Get_Game_D3D11_Device(ID3D11Device*& device, ID3D11DeviceContext*& context) noexcept
{
    Cancel_Battle_Raster();
    return display.presenter.Get_Device(device, context);
}

void Close_Game_Page() noexcept
{
    if (!Display_Thread()) return;
    gamePage = {};
    display.page.Reset_Page();
    display.pageTraced = false;
}

bool Begin_Game_Page(PageType type, int width, int height)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    Close_Game_Page();
    ID3D11Device* device;
    ID3D11DeviceContext* gpu;
    if (!display.gpuMenu || !Get_Game_D3D11_Device(device, gpu)
        || !display.page.Begin(*device, {width, height})) return false;
    gamePage.type = type;
    gamePage.size = {width, height};
    return true;
}

bool Show_Game_Page()
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* gpu;
    if (!Get_Game_D3D11_Device(device, gpu) || !display.page.Render(*device, *gpu, gamePage)) return false;
    // Keep earlier writes even if another page replaces this one before paint.
    if (!gamePage.visible) Cover_Battle_Presentation();
    baseDirty.Cover_With_Page();
    gamePage.visible = true;
    Request_Cursor_Present();
    return true;
}

void Bind_Preparation_Lifetime() noexcept
{
    // Register static destructors before the game's atexit cleanup. Merely
    // constructing the owners does not start callbacks or create a pool.
    (void)RasterBins::SharedPreparation();
    (void)BuildingPreparation();
    (void)BuildingForwardPreparation();
}

void Stop_Game_Display() noexcept
{
    if (!Display_Thread()) {
        // The existing window timer consumes this request. No cross-thread
        // HWND call, device release, borrowed view or wait is needed.
        const auto generation = publishedDisplay.load(std::memory_order_acquire);
        auto requested = requestedStop.load(std::memory_order_relaxed);
        while (generation > requested && !requestedStop.compare_exchange_weak(requested, generation,
            std::memory_order_release, std::memory_order_relaxed)) {}
        return;
    }
    if (stopping) return;
    if (displayOperations) {
        stopPending = true;
        display.presenter.Suspend_For_Stop();
        return;
    }
    stopping = true;
    stopPending = false;
    End_Battle_Work(Pending_Battle_Work(), BattleEnd::Discard);
    auto& overlap = display.overlap;
    const auto actors = std::exchange(actorCommandTotals, ActorCommandTotals{});
    if (actors.rows) {
        DebugLog::Write("world-actor: prepared_shapes=%llu prepared_rows=%llu accepted_rle=%llu "
            "accepted_raw=%llu accepted_shadow=%llu accepted_blend=%llu accepted_depth_planes=%llu accepted_rows=%llu bound_bytes=%llu",
            actors.shapes, actors.rows, actors.rle, actors.raw, actors.shadows, actors.blends,
            actors.depthPlanes, actors.boundRows, actors.bytes);
    }
    const auto strips = std::exchange(markerCommandTotals, MarkerCommandTotals{});
    if (strips.prepared) {
        DebugLog::Write("world-strips: prepared=%llu recorded_commands=%llu accepted_horizontal=%llu "
            "accepted_diagonal=%llu saved_rows=%llu partial_runs=%llu paced=%llu",
            strips.prepared, strips.recorded, strips.horizontal, strips.diagonal, strips.reused, strips.partial, strips.paced);
    }
    const auto pans = std::exchange(terrainPanTotals, TerrainPanTotals{});
    if (overlap.inputs || pans.requested) {
        DebugLog::Write("world-pan: requested=%llu unavailable=%llu no_time=%llu prepared=%llu "
            "selections=%llu reused=%llu tiles=%llu used_tiles=%llu rows=%llu used_rows=%llu "
            "recorded_commands=%llu accepted_commands=%llu moved_commands=%llu",
            pans.requested, pans.unavailable, pans.noTime, pans.prepared, pans.selections,
            pans.reused, pans.tiles, pans.usedTiles, pans.rows, pans.usedRows,
            pans.recorded, pans.accepted, pans.moved);
    }
    if (overlap.started) {
        DebugLog::Write("world-overlap: started=%u completed=%u discarded=%u passed=%u inputs=%u",
            overlap.started, overlap.completed, overlap.discarded, overlap.passed, overlap.inputs);
        const auto& reason = overlap.returns;
        DebugLog::Write("world-collect: not_busy=%u busy_cpu=%u busy_simulation=%u busy_observer=%u "
            "busy_commands=%u busy_pacing=%u busy_unlock=%u busy_handoff=%u busy_input=%u busy_scene=%u busy_other=%u",
            reason.notBusy, reason.At(BattleBarrier::CpuAccess), reason.At(BattleBarrier::Simulation),
            reason.At(BattleBarrier::Observer), reason.At(BattleBarrier::Commands), reason.At(BattleBarrier::Pacing),
            reason.At(BattleBarrier::Unlock), reason.At(BattleBarrier::Handoff), reason.At(BattleBarrier::Input),
            reason.At(BattleBarrier::Scene), reason.At(BattleBarrier::Other));
        const auto& r = overlap.recording;
        if (overlap.doubleFrame || r.offered) {
            DebugLog::Write("world-double: offered=%u begun=%u primary=%u sidebar=%u interrupted=%u "
                "queued_at_join=%llu busy_primary=%u",
                r.offered, r.begun, r.primary, r.sidebar, r.interrupted, r.queued, reason.At(BattleBarrier::Primary));
        }
        overlap.recording = {};
        overlap.returns = {};
        overlap.started = overlap.completed = overlap.discarded = overlap.passed = overlap.inputs = 0;
    }
    publishedDisplay.store(0, std::memory_order_release);
    if (ECS::mobileProjection) ECS::mobileProjection->Retire();
    if (ECS::tacticalMarkers) ECS::tacticalMarkers->Reset();
    const auto markers = std::exchange(ECS::tacticalMarkerTotals, ECS::TacticalMarkerTotals{});
    if (markers.passes) {
        DebugLog::Write("world-markers: passes=%llu visited=%llu skipped=%llu wake_misses=%llu",
            markers.passes, markers.visited, markers.skipped, markers.wakeMisses);
    }
    const auto reportProjections = [](const char* label, ECS::MobileProjectionTotals& totals) {
        const auto sample = std::exchange(totals, ECS::MobileProjectionTotals{});
        if (sample.sampled)
            DebugLog::Write("%s: sampled=%llu prepared=%llu cached=%llu reused=%llu reused_cached=%llu",
                label, sample.sampled, sample.prepared, sample.cached, sample.reused, sample.reusedCached);
    };
    reportProjections("world-mobile", ECS::mobileProjectionTotals);
    reportProjections("world-effects", ECS::effectProjectionTotals);
    const auto geometry = std::exchange(RasterBins::stagedCounts, RasterBins::StagedCounts{});
    if (geometry.staged) {
        DebugLog::Write("world-geometry: staged=%llu ready=%llu late=%llu layout_changed=%llu",
            geometry.staged, geometry.ready, geometry.late, geometry.changed);
    }
    if (display.overlays.released || display.overlays.fallback || display.overlays.retries ||
        display.overlays.rasterized || display.overlays.rasterRetries || display.overlays.revoked || display.overlays.abandoned) {
        DebugLog::Write("overlay-frame: after_unlock=%u fallback=%u hud_bytes=%llu scene_after_unlock=%u scene_retries=%u "
            "raster_after_unlock=%u raster_retries=%u raster_revoked=%u raster_abandoned=%u",
            display.overlays.released, display.overlays.fallback, display.overlays.copied,
            display.overlays.composed, display.overlays.retries, display.overlays.rasterized,
            display.overlays.rasterRetries, display.overlays.revoked, display.overlays.abandoned);
        DebugLog::Write("overlay-producer: hud_staged=%u cursor_latched=%u", display.overlays.staged, display.overlays.moved);
        display.overlays = {};
    }
    battleCapture.Reset();
    Set_Battle_Presentation();
    if (display.window) {
        KillTimer(display.window, presentTimer);
        WindowPresentation::GameWindow.Detach(display.window);
    }
    RasterBins::SharedPreparation().Drain();
    BuildingPreparation().Drain();
    BuildingForwardPreparation().Drain();
    display.menu = {};
    display.movie = {};
    display.fullscreen = {};
    display.radar = {};
    Forget_Vqa_Backdrop(nullptr);
    Close_Game_Page();
    display.page = {};
    display.panels = {};
    display.pause = {};
    display.confirmation = {};
    display.modal = nullptr;
    display.pauseTraced = display.confirmationTraced = false;
    display.tracedPanels = 0;
    display.mapProgressTraced = false;
    display.restoreMenu = nullptr;
    display.recovery.Restored();
    display.hardware = {};
    Release_Sprite_Device();
    display.presenter.Reset();
    display.cpu.Reset();
    display.loadingPresentation = false;
    display.allowUpscale = true;
    display.overlayFrame.Reset();
    requestRgb888 = false;
    uiColors888 = {};
    display.colors.Reset();
    display.colorMonitor = nullptr;
    display.window = nullptr;
    display.lastFailure = S_OK;
    display.lastCursorFailure = S_OK;
    display.tracedMenuItems = 0;
    display.menuBase = {};
    display.fallbackDialog = nullptr;
    display.presented = false;
    display.presentedClient = {};
    display.presentedLogical = {};
    display.queuedOutput = {};
    display.queuedOutputTicket = 0;
    display.deferBattle = false;
    display.overlap.crossTick = display.overlap.doubleFrame = false;
    const auto& samples = display.samples;
    if (samples.rate) {
        DebugLog::Write("world-samples: hz=%u armed=%llu captured=%llu attempted=%llu shown=%llu "
            "unchanged=%llu busy=%llu interrupted=%llu",
            samples.rate, samples.armed, samples.captured, samples.attempted, samples.shown,
            samples.unchanged, samples.busy, samples.interrupted);
        DebugLog::Write("world-motion-display: shown=%llu actors=%llu rasterTiles=%llu rangeRefs=%llu "
            "uploadBytes=%llu reused=%llu refused=%llu held=%llu projectionBytes=%llu "
            "worldReplays=%llu localReplays=%llu regionalReplays=%llu worldPixelBudget=%llu worldBlocked=%llu",
            samples.moved, samples.units, samples.pages, samples.refs, samples.uploads,
            samples.reuse, samples.refused, samples.held, samples.projectionBytes,
            samples.worldReplays, samples.localReplays, samples.regionalReplays, samples.worldPixels, samples.worldBlocked);
    }
    if (ECS::renderMotion) {
        const auto& m = ECS::renderMotion->Counts();
        DebugLog::Write("world-motion: tracked=%llu collisions=%llu invalidated=%llu discontinuous=%llu "
            "changed=%llu ready=%llu samples=%llu maxAxis=%.3f grouped=%llu rejected=%llu "
            "groupSamples=%llu pixelMoves=%llu",
            m.tracked, m.collisions, m.invalidated, m.discontinuous, m.changed, m.ready, m.samples, m.maxOffset,
            m.grouped, m.rejected, m.groupSamples, m.pixelMoves);
        ECS::renderMotion.reset();
    }
    display.samples = {};
    display.overlap.offer = {};
    display.gpuMenu = false;
    framePending.store(false, std::memory_order_relaxed);
    baseDirty.Reset();
    battleFrameOpen = false;
    stopping = false;
}

void Set_Loading_Presentation(bool active) noexcept
{
    if (!Display_Thread()) return;
    if (active && !display.loadingPresentation) {
        Finish_Battle_Present();
        Cover_Battle_Presentation();
    }
    display.loadingPresentation = active;
    Request_Cursor_Present();
}

void Request_Game_Present() noexcept
{
    baseDirty.Invalidate();
    Request_Cursor_Present();
}

void Request_Game_Present(RECT area) noexcept
{
    baseDirty.Add(area);
    Request_Cursor_Present();
}

void Request_Menu_Present(FrameDamage damage) noexcept
{
    if (battleCapture.OwnsPrimary()) Cover_Battle_Presentation();
    baseDirty.Merge(damage.edges ? damage : FrameDamage::Unchanged_Copy());
    Request_Cursor_Present();
}

void Request_Cursor_Present() noexcept
{
    // A cursor-only update leaves the retained scene intact. Coalesce moves
    // until the next paint rather than competing with child control paints.
    framePending.store(true, std::memory_order_relaxed);
}

// The engine owns battle submission. Native control pages and hosts that
// supply their source only during WM_PAINT keep their existing paint entry.
static void Submit_Game_Frame(HWND window, WindowPresentation::FrameIntent intent)
{
    using namespace WindowPresentation;
    if (UncoveredBattle() && !display.loadingPresentation) {
        const auto result = GameWindow.Submit(window, intent);
        if (result == DispatchResult::Busy) Request_Cursor_Present();
        if (result != DispatchResult::NoReader) return;
    }
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOCHILDREN);
}

bool Capture_Game_Screenshot(HWND window, const ScreenshotConsumer& consume)
{
    // The CPU presenter also owns the transformed, HUD-complete image.
    if (!Display_Thread() || stopPending || (!display.cpu.Active() && !requestRgb888 && !prepareWorldPasses) ||
        !consume || !window || display.window != window ||
        display.screenshot || IsIconic(window) || GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId() ||
        display.Presenting()) return false;
    // A read needs a fresh borrow. Release CPU preparation or borrowed
    // raster inputs even if the later screenshot borrow is refused. A
    // complete flip is drained by the ordinary paint before drawing.
    const auto work = Pending_Battle_Work();
    if (work.stage != BattleStage::Flip) End_Battle_Work(work, BattleEnd::Discard);
    ScreenshotRequest request{consume};
    struct Reset { GameDisplay& game; ~Reset() { game.screenshot = nullptr; } } reset{display};
    display.screenshot = &request;
    // Repaint through the normal source borrow and overlay ordering. No
    // cached backbuffer read: it may contain a cursor or a prior swap image.
    Submit_Game_Frame(window, WindowPresentation::FrameIntent::Immediate);
    return request.completed && request.Current();
}

static void Submit_Pending_Frame(HWND window, WindowPresentation::FrameIntent intent)
{
    if (!Display_Thread()) {
        if (WindowPresentation::GameWindow.Is_Attached(window)) Request_Cursor_Present();
        return;
    }
    if (stopPending || stopping || !window || display.window != window) return;
    const DisplayOperation operation;
    if (!UncoveredBattle()) End_Battle_Work(Pending_Battle_Work(), BattleEnd::Discard);
    // Keep the dirty bit set if DXGI pumps a nested timer during a flip.
    if (display.Presenting() || display.overlayFrame.Active()) {
        if (framePending.load(std::memory_order_relaxed)) Stage_Battle_Hud(display);
        return;
    }
    if (battleCapture.Waiting() && UncoveredBattle() && !display.loadingPresentation) return;
    if (framePending.exchange(false, std::memory_order_relaxed) && !IsIconic(window)) {
        Submit_Game_Frame(window, intent);
    }
}

void Present_Game_Window(HWND window)
{
    Submit_Pending_Frame(window, WindowPresentation::FrameIntent::Immediate);
}

static bool Can_Overlap_Battle_Raster(BattlePresentTicket work) noexcept
{
    // No probing of DXGI, locks or wait on this path. End_Battle_Work
    // validates again, even when a callback completed or replaced the job.
    return work.stage == BattleStage::Raster && Display_Thread() &&
        display.overlap.crossTick && !battleFrameOpen && !displayOperations &&
        work == Pending_Battle_Work() && display.presenter.World_Raster_Busy() &&
        CanDelayBattlePaint() && Battle_Work_Current(work.stage) && display.overlap.raster.Current();
}

BattlePresentScope::BattlePresentScope(bool enabled, BattlePresentTail* previous) noexcept
{
    if (!Display_Thread()) return;
    const bool prepare = enabled && previous && previous->received && Can_Overlap_Battle_Raster(previous->work);
    if (!prepare && previous && *previous) {
        const auto before = displayGeneration;
        previous->Finish(BattleBarrier::Input);
        if (before != displayGeneration) return;
    }
    if (!stopPending && enabled && display.window && !battleFrameOpen &&
        (prepare || !display.overlap.raster) && !display.overlap.finishing &&
        !display.presenter.Has_Queued_Present() && !display.Presenting()) {
        if (prepare) ++display.overlap.inputs;
        window = display.window;
        generation = displayGeneration;
        battleFrameCover = battleCapture.CoverRevision();
        battleFrameOpen = true;
    }
}

BattlePresentScope::~BattlePresentScope()
{
    if (Display_Thread() && window && generation == displayGeneration) {
        display.overlap.offer = {};
        battleFrameOpen = false;
    }
}

void Cancel_Battle_Raster() noexcept
{
    // Urgent CPU access only needs the borrowed context/command storage.
    // Do not draw, consume geometry or call Present from this barrier.
    if (Display_Thread() && display.overlap.raster)
        End_Battle_Work({BattleStage::Raster, displayGeneration, display.overlap.raster.Serial()},
            BattleEnd::Discard, BattleBarrier::CpuAccess);
}

void Finish_Battle_Present() noexcept
{
    if (!Display_Thread() || stopPending || stopping) return;
    End_Battle_Work(Pending_Battle_Work(), BattleEnd::Complete);
}

bool BattlePresentTail::CanContinue() const noexcept
{
    return !received && Can_Overlap_Battle_Raster(work);
}

bool BattlePresentTail::HasPreparationTime() const noexcept
{
    // Called between small batches of owner-only projections. Do not touch
    // the DXGI context or turn an opportunistic head start into a wait.
    return received && Display_Thread() && battleFrameOpen && !stopPending && battleCapture.FitReady() &&
        work.generation == displayGeneration && work.serial == display.overlap.raster.Serial() &&
        display.presenter.World_Raster_Busy();
}

// Unlike speculative view preparation this starts the native producer.
// Admit only the exact late local raster. A completed job must not sit
// behind another full draw when it can already go to the swap chain.
static bool Can_Record_Battle(BattlePresentTicket work) noexcept
{
    return work.stage == BattleStage::Raster && Display_Thread() &&
        display.overlap.doubleFrame && display.overlap.crossTick &&
        !displayOperations && !display.overlap.finishing && BattleOwnsPresent() &&
        work == Pending_Battle_Work() && display.presenter.World_Raster_Busy() &&
        CanDelayBattlePaint() && battleCapture.CanRecord() && Battle_Work_Current(work.stage) &&
        display.overlap.raster.Current() && Game_Sprite_Capture_Device(true) && SpriteFrameScope::CanRecord();
}

bool BattlePresentTail::DeferToRecording() const noexcept
{
    if (!received || !Can_Record_Battle(work) || display.overlap.offer) return false;
    display.overlap.offer = work;
    ++display.overlap.recording.offered;
    return true;
}

BattlePresentTicket Take_Battle_Recording(bool eligible) noexcept
{
    if (!Display_Thread() || !display.overlap.offer) return {};
    const auto work = std::exchange(display.overlap.offer, {});
    if (!eligible || !Can_Record_Battle(work)) {
        End_Battle_Work(work, BattleEnd::Complete, BattleBarrier::Scene);
        return {};
    }
    ++display.overlap.recording.begun;
    return work;
}

bool Battle_Recording_Busy(BattlePresentTicket previous) noexcept
{
    // At a pass boundary the producer has released its locks. Do not hold
    // a completed picture behind an unrelated foreground or sidebar draw.
    return Display_Thread() && previous.generation == displayGeneration &&
        previous.serial == display.overlap.raster.Serial() && display.presenter.World_Raster_Busy();
}

void Finish_Battle_Recording(BattlePresentTicket previous, std::size_t queued, bool sidebar) noexcept
{
    if (!previous || !Display_Thread() || previous.generation != displayGeneration) return;
    auto& r = display.overlap.recording;
    if (previous != Pending_Battle_Work()) {
        ++r.interrupted;
        return;
    }
    if (sidebar) ++r.sidebar;
    else ++r.primary;
    r.queued += queued;
    End_Battle_Work(previous, BattleEnd::Complete, BattleBarrier::Primary);
}

bool BattlePresentTail::PassTo(BattlePresentTail& next) noexcept
{
    if (next.work || !CanContinue()) return false;
    next.work = std::exchange(work, {});
    next.received = true;
    ++display.overlap.passed;
    return true;
}

void BattlePresentTail::Finish(BattleBarrier at) noexcept
{
    if (!work || !Display_Thread()) return;
    // Consume before a draw can pump nested events. A screenshot, load or
    // redraw may have retired this job and queued a different one.
    received = false;
    End_Battle_Work(std::exchange(work, {}), BattleEnd::Complete, at);
}

void BattlePresentScope::Present(BattlePresentTail* tail) const
{
    if (Display_Thread() && !stopPending && generation == displayGeneration && window && window == display.window &&
        !display.overlap.raster && !display.overlap.finishing && BattleOwnsPresent()) {
        // Opt-in only for the existing local, paced, non-recorded battle
        // path. A cache candidate or a busy worker keeps the normal paint.
        // No window request is consumed until the actual frame is borrowed.
        if (tail && display.deferBattle && UseSealedFrame() &&
            RasterBins::Mode() == RasterBins::PreparationMode::BeforeLogic &&
            CanDelayBattlePaint() && framePending.load(std::memory_order_relaxed) &&
            !displayOperations && !display.geometry.Ticket() && !IsIconic(window) &&
            Stage_World_Geometry(display.presenter, display.geometry)) {
            Stage_Battle_Hud(display);
            ++RasterBins::stagedCounts.staged;
            YR_VXL_ADD(bins_staged, 1);
            Trace_Gpu_Path("world_geometry", "staged");
            tail->work = {BattleStage::Geometry, generation, display.geometry.Ticket()};
            return;
        }
        allowBattleBorrowRetry = true;
        Submit_Pending_Frame(window, tail && display.deferBattle
            ? WindowPresentation::FrameIntent::Deferred : WindowPresentation::FrameIntent::Immediate);
        allowBattleBorrowRetry = false;
        if (tail && generation == displayGeneration) tail->work = Pending_Battle_Work();
    }
}

bool Handle_Game_Present_Timer(HWND window, WPARAM timer)
{
    if (!Display_Thread() || window != display.window || timer != presentTimer || stopping) return false;
    if ((displayGeneration && requestedStop.load(std::memory_order_acquire) == displayGeneration) || stopPending) {
        Stop_Game_Display();
        return true;
    }
    const DisplayOperation operation;
    if (display.recovery.retryAt) {
        if (display.recovery.Due(GetTickCount64())) Request_Cursor_Present();
    } else if (display.hardware.next && display.hardware.Due(GetTickCount64()) && !IsIconic(window)) {
        const HRESULT ready = Dx11Presenter::Probe_Hardware();
        Trace_Gpu_Path("recovery", "hardware_probe", 0, 0, ready);
        if (ready == S_OK) {
            display.hardware.next = 0;
            display.restoreMenu = display.movie.dialog ? display.movie.dialog :
                (display.panels.Owner() ? display.panels.Owner() : display.menu.Owner());
            display.recovery.rebuild = true;
            Request_Cursor_Present();
        } else {
            display.hardware.Schedule(GetTickCount64(), true);
        }
    }
    // Map.Input and a nested DXGI message must leave the dirty bit for
    // their owner. Maintenance above still runs during a pending draw.
    if (BattleOwnsPresent() || displayOperations > 1 || display.overlap.finishing) return true;
    if (const auto work = Pending_Battle_Work()) {
        // A prior loading page may still have disabled upscaling. That
        // affects admission, not the lifetime of the scene being retired.
        const bool battle = UncoveredBattle() && BattleOutputAvailable();
        const bool stale = battle && !Battle_Work_Current(work.stage);
        if (battle && !stale && CanDelayBattlePaint()) return true;
        End_Battle_Work(work, BattleEnd::Discard);
        // A retired world has no replacement pixels yet. Leave the request
        // pending rather than borrowing its old primary in this same timer.
        // Covering pages and device recovery still paint immediately.
        if (stale) return true;
    }
    Present_Game_Window(window);
    return true;
}

} // namespace YR::Display
