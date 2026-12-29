// SPDX-License-Identifier: GPL-3.0-or-later
#include "game_display.h"

#include "dx11_presenter.h"
#include "cpu_presenter.h"
#include "battle_overlay_frame.h"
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
#include "game/world_geometry.h"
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
#include <cstdio>
#include <cstring>
#include <utility>
#include <d3d11.h>
#include <wrl/client.h>

void Trace_Startup(const char* stage, HRESULT result);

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

struct ScreenshotRequest { const ScreenshotConsumer& consume; bool attempted = false, copied = false, completed = false; };

struct GameDisplay {
    Dx11Presenter presenter;
    CpuPresenter cpu;
    SpriteDetail::WorldGeometry geometry;
    BattleOverlayExchange overlayFrame;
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
    bool queueNextPaint = false;
    SIZE presentedClient{}, presentedLogical{};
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

bool UncoveredBattle() noexcept
{
    return !gamePage.visible && !display.modal && !display.fullscreen.owner
        && !display.fullscreen.vqa && !display.Show_Menu();
}

bool BattleOwnsPresent() noexcept { return battleFrameOpen && UncoveredBattle(); }

bool CanDelayBattlePaint() noexcept
{
    return display.presented && display.allowUpscale && !display.loadingPresentation && !display.screenshot &&
        !display.radar.visible && !display.fullscreen.active && !display.recovery.rebuild && !display.recovery.retryAt;
}

BattleOverlayEpoch OverlayEpoch() noexcept
{
    return {stopPending ? 0 : displayGeneration, ECS::WorldLifetime(), RenderDevicePublication::Read().generation};
}

// Window owner only. In particular Request_Cursor_Present on the polling
// thread never reads battleHud or tries to acquire the surface.
void Stage_Battle_Hud(GameDisplay& game) noexcept
{
    if (!battleHud.mask || !BattleOwnsPresent() || !CanDelayBattlePaint() || !UseSealedFrame()) {
        game.overlayFrame.DropPending();
        return;
    }
    const auto hud = BattleHudView::Current();
    if (game.overlayFrame.Stage(OverlayEpoch(), hud.logical, hud)) {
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

void Finish_Pending_Frame(GameDisplay& game) noexcept
{
    if (!Display_Thread() || stopPending || !game.presenter.Has_Queued_Present()) return;
    const DisplayOperation operation;
    const HWND window = game.window;
    const HRESULT result = game.presenter.Finish_Queued_Present();
    if (stopPending || !window || game.window != window) return;
    if (result == E_ABORT) {
        baseDirty.Invalidate();
        Request_Cursor_Present();
        return;
    }
    if (result == S_OK) {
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

SIZE Present_CPU_Frame(GameDisplay& game, HWND window, SIZE client, const WindowPresentation::FrameSource& source)
{
    if (game.recovery.retryAt && !game.recovery.Due(GetTickCount64())) return {};
    const bool movie = game.fullscreen.owner || game.fullscreen.vqa;
    const bool upscale = !game.loadingPresentation || game.modal || movie;
    if (movie || game.modal) Clear_Battle_Shake();
    auto& output = game.cpu.frame;
    HRESULT result = S_FALSE;
    const bool read = source([&](const WindowPresentation::FrameView& frame) {
        const bool battle = battlePresentation.Matches(frame.width, frame.height);
        const auto hud = !movie && !game.loadingPresentation && battleHud.mask &&
            (battle || battleHud.MatchesNative(frame.width, frame.height)) ? BattleHudView::Current() : BattleHudView{};
        result = output.Compose(frame, client, Frame_Layout(), hud, baseDirty.Take(), upscale);
        if (result != S_OK) return;
        if (game.screenshot && !game.screenshot->attempted) {
            auto& request = *game.screenshot;
            request.attempted = true;
            request.copied = request.consume(output.View());
        }
        output.Overlay_Cursor(Get_Game_Cursor());
    });
    // Never submit a failed borrow, or call the driver with the mouse mutex held.
    if (!read || result != S_OK || stopPending || game.window != window) {
        output.Invalidate();
        baseDirty.Invalidate();
        if (FAILED(result)) game.recovery.Defer(GetTickCount64(), false);
        Request_Cursor_Present();
        return {};
    }
    const bool dx9 = game.cpu.Uses_DX9();
    result = game.cpu.Present();
    if (stopPending || game.window != window) return {};
    if (dx9 != game.cpu.Uses_DX9())
        Trace_Startup(dx9 ? "CPU output switched to GDI" : "CPU output restored DX9", result);
    if (FAILED(result)) {
        output.Invalidate();
        game.recovery.Defer(GetTickCount64(), false);
        if (game.lastFailure != result) Trace_Startup("CPU present failed", result);
        game.lastFailure = result;
        return {};
    }
    game.recovery.Restored();
    game.lastFailure = S_OK;
    if (!game.presented) Trace_Startup(game.cpu.Uses_DX9() ? "DX9 first present" : "GDI first present", S_OK);
    game.presented = true;
    game.presentedClient = client;
    game.presentedLogical = output.Logical();
    if (game.allowUpscale != upscale) {
        WindowPresentation::GameWindow.Allow_Upscale(window, upscale);
        game.allowUpscale = upscale;
    }
    if (game.screenshot) game.screenshot->completed = game.screenshot->copied;
    return game.presentedLogical;
}

SIZE Present_Game_Frame(void* context, HWND window, SIZE client, const WindowPresentation::FrameSource& source)
{
    if (!Display_Thread() || stopPending) return {};
    auto& game = *static_cast<GameDisplay*>(context);
    if (stopPending || game.window != window) return {};
    const DisplayOperation operation;
    // A tick-tail Present can pump messages outside Host::On_Paint.
    // Do not borrow, resize or redraw the backbuffer while DXGI owns it.
    if (game.Presenting() || game.overlayFrame.Active()) {
        Stage_Battle_Hud(game);
        Request_Cursor_Present();
        return {};
    }
    if (game.cpu.Active()) return Present_CPU_Frame(game, window, client, source);
    // A real WM_PAINT, dialog or screenshot can preempt a scheduled battle.
    // Never bind that preparation to another paint, even if source access
    // fails. Destruction after a transfer or on a stale ticket is a no-op.
    struct EndGeometry {
        SpriteDetail::WorldGeometry& stage;
        std::uint64_t ticket;
        ~EndGeometry() { stage.Cancel(ticket); }
    } staged{game.geometry, game.geometry.Ticket()};
    if (!BattleOwnsPresent() || game.screenshot || (staged.ticket && !game.geometry.Current())) {
        game.overlayFrame.DropPending();
        game.geometry.Cancel(staged.ticket);
    }
    const bool allowQueue = std::exchange(game.queueNextPaint, false) && game.presented &&
        game.presentedClient.cx == client.cx && game.presentedClient.cy == client.cy &&
        game.allowUpscale && !game.loadingPresentation && !game.screenshot && BattleOwnsPresent() &&
        !game.recovery.rebuild && !game.recovery.retryAt;
    // A dialog, screenshot or resize may have arrived before the tick tail.
    Finish_Pending_Frame(game);
    if (stopPending || game.window != window) return {};
    if (game.recovery.retryAt && !game.recovery.Due(GetTickCount64())) return {};
    SIZE logical{};
    bool frameAllowUpscale = true;
    unsigned menuDrawn = 0;
    const auto drawOnce = [&](bool allowDetach, bool& retryLocked) -> HRESULT {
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
        bool detached = false;
        BattleOverlayExchange::Ticket overlayTicket;
        CursorMotion motion;
        struct EndOverlay {
            BattleOverlayExchange& frame;
            BattleOverlayExchange::Ticket& ticket;
            CursorMotion& motion;
            ~EndOverlay() {
                frame.Cancel(ticket);
                // A move accepted before a failed borrow or revoked world
                // must still request a paint, even if there is no next tick.
                if (motion.Opened()) Request_Cursor_Present();
            }
        } overlay{game.overlayFrame, overlayTicket, motion};
        PendingWorldRaster raster(game.geometry.Ticket() ? &game.geometry : nullptr);
        PendingSceneComposition composite;
        const auto drawHud = [&](const BattleHudView& hud) {
            if (!hud.mask) return;
            HRESULT status = game.presenter.Draw_Battle_Hud(hud);
#if defined(YR_DX11_PUBLICATION_CHECK)
            ++hudSubmissionCheck.calls;
            ++(detached ? hudSubmissionCheck.unlocked : hudSubmissionCheck.locked);
            if (hudSubmissionCheck.remaining) {
                if (hudSubmissionCheck.remaining > 0) --hudSubmissionCheck.remaining;
                if (SUCCEEDED(status)) status = hudSubmissionCheck.status;
            }
#endif
            if (FAILED(status)) result = status;
        };
        const auto drawCursor = [&](const CursorView& cursor) {
            const HRESULT status = game.presenter.Draw_Cursor(cursor, logical);
            if (Device_Lost(status)) result = status;
            else if (FAILED(status) && status != game.lastCursorFailure) Trace_Startup("DX11 cursor failed", status);
            game.lastCursorFailure = status;
        };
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
                const bool visible = battleHud.mask && !page && !screen.active &&
                    (battle || (battleHud.MatchesNative(rgb565.width, rgb565.height) && !game.Show_Menu()));
                return visible ? BattleHudView::Current() : BattleHudView{};
            };
            // Capture the last overlays before transferring the world. Menus,
            // video and readback retain their original draw order.
            if (allowDetach && UseSealedFrame() && BattleOwnsPresent() && !showRadar && !screen.active &&
                !game.loadingPresentation && !game.screenshot && !page) {
                POINT origin{};
                const auto cursor = Get_Game_Cursor(&origin);
                overlayTicket = game.overlayFrame.Capture(OverlayEpoch(), logical, currentHud(), cursor);
                detached = bool(overlayTicket);
                if (detached && cursor.indices && cursor.palette && cursor.width && cursor.height)
                    motion.Open(origin.x, origin.y);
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
                drawHud(currentHud());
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
                // This branch is idle for ordinary frames. Read only after all
                // scene/HUD/menu layers, before the separate cursor overlay.
                if (game.screenshot && !game.screenshot->attempted) {
                    auto& request = *game.screenshot;
                    request.attempted = true;
                    request.copied = game.presenter.Capture_Screenshot(request.consume);
                }
                drawCursor(Get_Game_Cursor());
            }
        });
        if (read) {
            if (detached && result == S_OK) {
                if (raster) {
                    result = raster.Submit(game.presenter, composite);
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
                if (result == S_OK && composite.device) {
                    result = game.presenter.Compose_Scene(composite);
                    if (result == S_OK) ++game.overlays.composed;
                    else {
                        baseDirty.Invalidate();
                        if (FAILED(result) && !Device_Lost(result)) {
                            ++game.overlays.retries;
                            YR_VXL_ADD(overlay_retry, 1);
                            retryLocked = true;
                            return result;
                        }
                    }
                }
                if (result == S_OK) {
                    result = game.overlayFrame.Submit(overlayTicket, OverlayEpoch(),
                        [&](const BattleHudView& hud, const CursorView& cursor, SIZE size) {
                            if (size.cx != logical.cx || size.cy != logical.cy) return E_ABORT;
                            drawHud(hud);
                            if (result == S_OK) {
                                auto latest = cursor;
                                if (motion.Take(latest)) {
                                    ++game.overlays.moved;
                                    YR_VXL_ADD(cursor_latched, 1);
                                }
                                drawCursor(latest);
                            }
                            return result;
                        });
                    if (result == S_OK) {
                        ++game.overlays.released;
                        game.overlays.copied += game.overlayFrame.CopiedBytes();
                        YR_VXL_ADD(overlay_unlocked, 1);
                        YR_VXL_ADD(overlay_copy_bytes, game.overlayFrame.CopiedBytes());
                    } else {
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
        const HRESULT size = game.presenter.Resize(client.cx, client.cy);
        return size == S_OK ? game.presenter.Draw_Then_Present(draw, mayQueue) : size;
    };
    HRESULT result = game.recovery.rebuild ? S_FALSE : present(allowQueue);
    if (stopPending || game.window != window) return {};
    if (result == Dx11Presenter::Queued) {
        // The source dimensions are only known after the borrow. Never
        // change mouse mapping on the strength of a refused submission.
        if (game.presentedLogical.cx == logical.cx && game.presentedLogical.cy == logical.cy) return {};
        result = game.presenter.Finish_Queued_Present();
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
    if (result == S_OK) {
        game.presentedClient = client;
        game.presentedLogical = logical;
    }
    if (!game.presented && result == S_OK) {
        Trace_Startup("DX11 first present", result);
        game.presented = true;
    }
    if (game.allowUpscale != frameAllowUpscale) {
        WindowPresentation::GameWindow.Allow_Upscale(window, frameAllowUpscale);
        game.allowUpscale = frameAllowUpscale;
    }
    if (game.screenshot) {
        game.screenshot->completed = ScreenshotComplete(result, game.screenshot->copied);
        Trace_Gpu_Path("screenshot", game.screenshot->completed ? "composited" : "fallback", 0, 0, result);
    }
    return logical;
}

} // namespace

bool Game_Display_Owner() noexcept { return Display_Thread(); }

HRESULT Start_Game_Display(HWND window, int width, int height, RenderMode mode)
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
    if (!WindowPresentation::GameWindow.Attach(window, {width, height}, Present_Game_Frame, &display)) {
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
    wchar_t defer[2]{};
    display.deferBattle = !display.cpu.Active() && GetEnvironmentVariableW(L"YR_X64_DEFER_PRESENT", defer, 2) == 1 && defer[0] == L'1';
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
    if (!screen.enabled || !display.presenter.Get_Device(device, context)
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
        && display.presenter.Get_Device(device, context)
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
        && display.presenter.Get_Device(device, context)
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
    if (!LegacyBink::Frame_Planes(movie, frame) || !display.presenter.Get_Device(device, context)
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
        && display.presenter.Get_Device(device, context)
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
    return display.gpuMenu && display.presenter.Get_Device(device, context)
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
    return display.gpuMenu && display.presenter.Get_Device(device, context)
        && display.menu.Upload_Number_Art(*context, dialog, art);
}

bool Set_Menu_Track(HWND dialog, HWND control, MenuItem item, POINT position,
    const MenuTrack& track, int disabledAlpha, const void* pixels, unsigned pitch)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    return display.gpuMenu && display.presenter.Get_Device(device, context)
        && display.menu.Set_Track(*context, dialog, control, item, position, track, disabledAlpha, pixels, pitch);
}

bool Set_Menu_Decoration(HWND dialog, HWND control, RECT area, const std::uint8_t* indices,
    const std::uint16_t* palette)
{
    if (!Display_Thread() || stopPending || stopping) return false;
    const DisplayOperation operation;
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    if (!display.gpuMenu || !display.presenter.Get_Device(device, context)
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
        || !display.presenter.Get_Device(device, context)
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
    if (!display.presenter.Get_Device(device, gpu) || !image.Commit(*device, *gpu)) return false;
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
    if (!display.presenter.Get_Device(device, gpu) || !display.panels.Commit(*device, *gpu)) return false;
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
    std::snprintf(line,sizeof line,"Battle renderer %s (%s) %ux%u CPU %.2f ms GPU %.2f ms%s",
        renderBudget.useGPU ? "GPU" : "CPU",renderBudget.requested==RenderMode::Auto ? "Auto" : "manual",
        width,height,p.cpu,p.gpu,cached ? " cached" : "");
    Trace_Startup(line,S_OK);
}
#endif

bool Get_Game_D3D11_Device(ID3D11Device*& device, ID3D11DeviceContext*& context) noexcept
{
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
    if (!display.gpuMenu || !display.presenter.Get_Device(device, gpu)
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
    if (!display.presenter.Get_Device(device, gpu) || !display.page.Render(*device, *gpu, gamePage)) return false;
    // Keep earlier writes even if another page replaces this one before paint.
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
    publishedDisplay.store(0, std::memory_order_release);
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
    Set_Battle_Presentation();
    if (display.window) {
        KillTimer(display.window, presentTimer);
        WindowPresentation::GameWindow.Detach(display.window);
    }
    display.geometry.Cancel(display.geometry.Ticket());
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
    display.deferBattle = display.queueNextPaint = false;
    display.gpuMenu = false;
    framePending.store(false, std::memory_order_relaxed);
    baseDirty.Reset();
    battleFrameOpen = false;
    stopping = false;
}

void Set_Loading_Presentation(bool active) noexcept
{
    if (!Display_Thread()) return;
    if (active) Finish_Battle_Present();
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
    baseDirty.Merge(damage.edges ? damage : FrameDamage::Unchanged_Copy());
    Request_Cursor_Present();
}

void Request_Cursor_Present() noexcept
{
    // A cursor-only update leaves the retained scene intact. Coalesce moves
    // until the next paint rather than competing with child control paints.
    framePending.store(true, std::memory_order_relaxed);
}

bool Capture_Game_Screenshot(HWND window, const ScreenshotConsumer& consume)
{
    // The CPU presenter also owns the transformed, HUD-complete image.
    if (!Display_Thread() || stopPending || (!display.cpu.Active() && !requestRgb888 && !prepareWorldPasses) ||
        !consume || !window || display.window != window ||
        display.screenshot || IsIconic(window) || GetWindowThreadProcessId(window, nullptr) != GetCurrentThreadId() ||
        display.Presenting()) return false;
    ScreenshotRequest request{consume};
    struct Reset { GameDisplay& game; ~Reset() { game.screenshot = nullptr; } } reset{display};
    display.screenshot = &request;
    // Repaint through the normal source borrow and overlay ordering. No
    // cached backbuffer read: it may contain a cursor or a prior swap image.
    RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOCHILDREN);
    return request.completed;
}

void Present_Game_Window(HWND window)
{
    if (!Display_Thread()) {
        if (WindowPresentation::GameWindow.Is_Attached(window)) Request_Cursor_Present();
        return;
    }
    if (stopPending || stopping || !window || display.window != window) return;
    const DisplayOperation operation;
    // Keep the dirty bit set if DXGI pumps a nested timer during a flip.
    if (display.Presenting() || display.overlayFrame.Active()) {
        if (framePending.load(std::memory_order_relaxed)) Stage_Battle_Hud(display);
        return;
    }
    if (framePending.exchange(false, std::memory_order_relaxed) && !IsIconic(window)) {
        RedrawWindow(window, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW | RDW_NOCHILDREN);
    }
}

BattlePresentScope::BattlePresentScope(bool enabled) noexcept
{
    if (Display_Thread() && !stopPending && enabled && display.window && !battleFrameOpen &&
        !display.presenter.Has_Queued_Present() && !display.Presenting()) {
        window = display.window;
        generation = displayGeneration;
        battleFrameOpen = true;
    }
}

BattlePresentScope::~BattlePresentScope()
{
    if (Display_Thread() && window && generation == displayGeneration) battleFrameOpen = false;
}

void Finish_Battle_Present() noexcept
{
    if (!Display_Thread() || stopPending || stopping) return;
    if (const auto pending = display.geometry.Ticket()) {
        // No surface, frame loan or mouse mutex survived Logic.AI. Borrow
        // the latest pixels and overlay state only inside the normal paint.
        // A replacement can still paint, but cannot adopt the older job.
        if (!display.geometry.Current()) baseDirty.Invalidate();
        else if (!battleFrameOpen && !displayOperations) {
            BattlePresentScope late(true);
            if (late.Local() && BattleOwnsPresent()) {
                struct Drawing {
                    bool before = std::exchange(PerfHud::presentation.drawing, true);
                    ~Drawing() { PerfHud::presentation.drawing = before; }
                } drawing;
                late.Present();
            }
        }
        if (pending == display.geometry.Ticket()) {
            display.geometry.Cancel(pending);
            display.overlayFrame.DropPending();
            Request_Cursor_Present();
        }
    }
    Finish_Pending_Frame(display);
}

void BattlePresentTail::Finish() noexcept
{
    if (!std::exchange(queued, false) || !Display_Thread() || generation != displayGeneration) return;
    if (!geometry) Finish_Pending_Frame(display);
    else if (geometry == display.geometry.Ticket()) Finish_Battle_Present();
}

void BattlePresentScope::Present(BattlePresentTail* tail) const
{
    if (Display_Thread() && !stopPending && generation == displayGeneration && window && window == display.window && BattleOwnsPresent()) {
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
            tail->generation = generation;
            tail->geometry = display.geometry.Ticket();
            tail->queued = true;
            return;
        }
        allowBattleBorrowRetry = true;
        display.queueNextPaint = tail && display.deferBattle;
        Present_Game_Window(window);
        display.queueNextPaint = false;
        allowBattleBorrowRetry = false;
        if (tail) {
            tail->generation = generation;
            tail->geometry = 0;
            tail->queued = display.presenter.Has_Queued_Present();
        }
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
    // WM_TIMER often arrives in Map.Input, before the new scene exists.
    // Leave its pending bit for the completed scene. Device maintenance
    // above, nested dialogs and playback outside the battle still run.
    // The tick tail owns a staged local paint. A real WM_PAINT can still
    // preempt it. A cursor timer must not take away its overlap with logic.
    if (!BattleOwnsPresent() &&
        !(display.geometry.Ticket() && UncoveredBattle() && CanDelayBattlePaint())) Present_Game_Window(window);
    return true;
}

} // namespace YR::Display
