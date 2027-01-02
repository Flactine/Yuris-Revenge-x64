// SPDX-License-Identifier: GPL-3.0-or-later
// check_surface_write.ps1 -Fixture present_queue_check. No user window, data or input.
#define INCLUDE_COM
#include "../dxgi_present.h"
#include "../window_presentation.h"
#include "../game_display.h"
#if defined(YR_CHECK_SAMPLES)
#include "../motion_bins.h"
#include "../render_pass.h"
#include "../display_program.h"
#include "../dx11_world_regions.h"
#include "game/ecs/world_scene_view.h"
#include "game/extensions/extension_host.h"
#include "game/common_scenario.h"
#include <filesystem>
#include "../dx11_scene_effects.h"
#endif
#include "game/gpu_sprite_test.h"
#include "game/gpu_actor_commands.h"
#include "game/battlefield_camera.h"
#include "game/hud_input.h"
#include "game/terrain_camera.h"
#include "game/terrain_handoff.h"
#include "game/ares_screenshot.h"
#include "game/cinema_frame.h"
#include "game/engine_scenario.h"
#include "game/save_preview.h"
#include "tactical.h"
#include "_tactica.h"
#include "_rect.h"
#include "abuffer.h"
#include "zbuffer.h"
#include "palette.h"
#include "game/gpu_panel.h"
#include <functional>
#include <array>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <thread>
// Only the synthetic provider uses the compiler. Host shaders are embedded.
#include <d3dcompiler.h>
#pragma comment(lib, "d3dcompiler.lib")

#if defined(YR_CHECK_CROSS_TICK)
bool Check_Battle_Boundaries(const std::function<bool()>& publish, const std::function<bool()>& readback,
    const std::function<bool()>& record);
bool Check_Battle_Record_Turn(YR::Display::BattlePresentTail& next, const std::function<bool()>& draw);
bool Check_Battle_Record_Admission(YR::Display::BattlePresentTail& previous,
    const YR::Display::BattlePresentScope& scope, bool skip);
#endif
#if defined(YR_CHECK_SAMPLES)
#include "game/ecs/visible_draw.h"
bool Check_Local_Sample_Wait(const std::function<bool()>& issue, const std::function<void()>& move);
bool Check_Actor_Samples();
#endif
#if defined(YR_CHECK_OBSERVER_VIEW)
bool Check_Observer_View(bool (*exercise)(bool (*)()));
bool Stage_Observer_Panel(bool replacement);
bool Check_Observer_Presented();
#endif
#if defined(YR_CHECK_VIEWPORT)
bool Check_Viewport_Selection(HWND, const unsigned&);
#endif

namespace {
HRESULT CheckedSwap(IDXGISwapChain&, IDXGISwapChain1*) noexcept;
BOOL PaintHidden(HWND, const RECT*, HRGN, UINT);
bool injectMouse{}, checkLayers{}, coverAfterBorrow{}, replacePageAfterBorrow{};
unsigned char pointerIndex = 1;
int pointerX = 42;
int verifyPointerX{};
unsigned short pointerPalette[256]{};
YR::Display::CursorView FixtureMouse(POINT* point = nullptr) noexcept
{
    if (!injectMouse) return YR::Display::Get_Game_Cursor(point);
    if (point) *point = {43, 25};
    return {pointerX, 24, 1, 1, &pointerIndex, pointerPalette};
}
}

// Delay submission in this fixture only. A real join must always run the
// actual work, even on failure cleanup. No racing sleeps or fake GPU output.
namespace RasterStart {
bool hold{};
PTP_WORK pending{};
void Start(PTP_WORK work) noexcept
{
    if (hold && !pending) pending = work;
    else SubmitThreadpoolWork(work);
}
void Release(bool wait = false) noexcept
{
    if (auto work = std::exchange(pending, nullptr)) {
        SubmitThreadpoolWork(work);
        if (wait) WaitForThreadpoolWorkCallbacks(work, FALSE);
    }
}
void Join(PTP_WORK work, BOOL cancel) noexcept
{
    if (work == pending) Release();
    WaitForThreadpoolWorkCallbacks(work, cancel);
}
}

// Only this fixture intercepts DXGI, window invalidation and the input cursor.
// Device, sprite renderer, actual swap buffers, frame borrow and HUD use the Release paths.
#if defined(YR_CHECK_VIEWPORT)
#define YR_DEVICE_HANDOFF_FACTORY
#include "device_handoff.inc"
#undef YR_DEVICE_HANDOFF_FACTORY
#endif
#define SubmitSwapChain CheckedSwap
#define SubmitThreadpoolWork RasterStart::Start
#define WaitForThreadpoolWorkCallbacks RasterStart::Join
#include "../dx11_presenter.cpp"
#if defined(YR_CHECK_VIEWPORT)
#undef YR_CHECK_CREATE_DEVICE
#endif
#undef WaitForThreadpoolWorkCallbacks
#undef SubmitThreadpoolWork
#undef SubmitSwapChain
#define RedrawWindow PaintHidden
#define YR_DX11_PUBLICATION_CHECK
#define Get_Game_Cursor FixtureMouse
#include "../game_display.cpp"
#undef Get_Game_Cursor
#undef YR_DX11_PUBLICATION_CHECK
#undef RedrawWindow

namespace {
using namespace YR::Display;
using Clock = std::chrono::steady_clock;
constexpr int Width = 128, Height = 72;
constexpr int X = 10, Y = 20, Sample = Y * Width + X;
constexpr unsigned Red = 0xff0000, Green = 0x00ff00, Blue = 0x0000ff;
constexpr int HudX = 20, HudY = 10;
unsigned short hudPixel{};
unsigned expectedHud{};
bool compareHud{}, replaceHudAfterBorrow{}, checkRetriedLayers{};
void PublishHud(unsigned short color);
HWND window{};
std::array<std::uint16_t,Width * Height> pixels{};
DSurface* rasterSource{};
bool borrowed{}, bad{}, reenter{}, refuseRead{}, compare{}, coverDuringProbe{};
unsigned reads{}, probes{}, syncs{}, accepted{}, busy{}, mismatches{};
unsigned expected = Red, expectedNeighbor = Red;
int logicalWidth = Width;
#if defined(YR_CHECK_SAMPLES)
struct PoseCheck {
    int dx{}, dy{};
    bool vehicle{};
    unsigned body = Green;
} poseCheck;
#endif
HRESULT probeStatus = S_OK, syncStatus = S_OK;
long long callUs{};
Clock::time_point lastAccepted{};

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s (reads=%u probes=%u sync=%u failure=0x%08lX)\n", \
    __LINE__, #expr, reads, probes, syncs, static_cast<unsigned long>(display.lastFailure)); return false; } } while (false)

bool Match(const ScreenshotFrame& frame)
{
    if (frame.width != Width || frame.height != Height) return false;
    if (verifyPointerX) {
        const auto* scan = reinterpret_cast<const unsigned*>(static_cast<const unsigned char*>(frame.pixels) + 24 * frame.pitch);
        if ((scan[verifyPointerX] & 0xffffff) != Blue || (verifyPointerX != 42 && (scan[42] & 0xffffff) != Red))
            return false;
    }
#if defined(YR_CHECK_SAMPLES)
    if (poseCheck.dx) {
        const auto get = [&](int x, int y) {
            const auto* data = static_cast<const unsigned char*>(frame.pixels) + y * frame.pitch;
            return reinterpret_cast<const unsigned*>(data)[x] & 0xffffff;
        };
        const int px = X + poseCheck.dx, py = Y + poseCheck.dy;
        const auto shadow = get(px, py + 1);
        const bool lit = poseCheck.vehicle
            ? shadow >= 0x700000 && shadow <= 0x900000 && !(shadow & 65535u) : shadow == Blue;
        if (!lit || get(px, py) != poseCheck.body || get(px, py - 1) != Blue || get(px, py + 2) != Blue ||
            get(X,Y) != Red || get(X,Y-1) != Red || get(X,Y+1) != Red || get(X,Y+2) != Red) {
            std::fprintf(stderr, "motion swap (%d,%d) old=%06x body=%06x status=%06x shadow=%06x mark=%06x\n",
                px, py, get(X,Y), get(px,py), get(px,py-1), shadow, get(px,py+2));
            return false;
        }
    }
#endif
    if (checkLayers || checkRetriedLayers) {
        const auto pixel = [&](int x, int y) {
            const auto* data = static_cast<const unsigned char*>(frame.pixels) + y * frame.pitch;
            return reinterpret_cast<const unsigned*>(data)[x] & 0xffffff;
        };
        if (pixel(110, 16) != Green || pixel(62, 60) != Green ||
            pixel(64, 60) != Green || pixel(65, 60) != Blue || pixel(66, 60) != Blue ||
            (checkLayers && (pixel(42, 24) != Red || pixel(46, 29) != Blue))) {
            std::fprintf(stderr, "drawer=%06x subtitle=%06x production=%06x overlap=%06x replay=%06x origin=%06x pointer=%06x\n",
                pixel(110, 16), pixel(62, 60), pixel(64, 60), pixel(65, 60), pixel(66, 60),
                pixel(42, 24), pixel(46, 29));
            return false;
        }
    }
    auto* row = reinterpret_cast<const unsigned*>(static_cast<const unsigned char*>(frame.pixels) + Y * frame.pitch);
    auto* hudRow = reinterpret_cast<const unsigned*>(static_cast<const unsigned char*>(frame.pixels) + HudY * frame.pitch);
    return (row[X] & 0xffffff) == expected && (row[X + 1] & 0xffffff) == expectedNeighbor &&
        (!compareHud || (hudRow[HudX] & 0xffffff) == expectedHud);
}

#if defined(YR_CHECK_VIEWPORT)
enum class SizePump { None, SourceRelease, Swap };
SizePump sizePump{};
void PumpSize(SizePump site)
{
    if (sizePump != site) return;
    sizePump = SizePump::None;
    WindowPresentation::GameWindow.On_Size(window, SIZE_MINIMIZED);
    WindowPresentation::GameWindow.On_Size(window, SIZE_RESTORED);
}
#endif

unsigned hiddenRedraws{};
bool ReadFrame(const WindowPresentation::FrameConsumer& consume)
{
    if (borrowed || display.presenter.Presenting() || display.presenter.Has_Queued_Present()) bad = true;
    if (refuseRead) return false;
    ++reads;
    borrowed = true;
    if (rasterSource) {
        const SpriteLockScope raw(rasterSource);
        const auto* base = static_cast<const std::uint16_t*>(rasterSource->Lock());
        if (!base) { borrowed = false; return false; }
        consume({base, Width, Height, static_cast<std::size_t>(rasterSource->Stride())});
        if (!rasterSource->Unlock()) bad = true;
    } else consume({pixels.data(), logicalWidth, Height, Width * sizeof(std::uint16_t)});
#if defined(YR_CHECK_VIEWPORT)
    PumpSize(SizePump::SourceRelease);
#endif
    if (std::exchange(coverAfterBorrow, false)) display.movie.dialog = window;
    if (std::exchange(replacePageAfterBorrow, false)) Cover_Battle_Presentation();
    if (std::exchange(replaceHudAfterBorrow, false)) {
        Clear_Battle_Hud();
        // The previous image is sealed. Let two newer HUD publications
        // reach the real owner entry without borrowing the primary again.
        const auto before = reads;
        PublishHud(0xf800);
        Request_Cursor_Present();
        Present_Game_Window(window);
        PublishHud(0x001f);
        Present_Game_Window(window);
        if (!display.overlayFrame.Pending() || !display.overlayFrame.Active() ||
            !framePending.load() || reads != before) bad = true;
    }
    borrowed = false;
    return true;
}

bool Paint()
{
    return WindowPresentation::GameWindow.On_Paint(window);
}

BOOL PaintHidden(HWND target, const RECT*, HRGN, UINT flags)
{
    if (target != window || !(flags & RDW_UPDATENOW)) return FALSE;
    ++hiddenRedraws;
    return Paint();
}

HRESULT CheckedSwap(IDXGISwapChain& chain, IDXGISwapChain1* probe) noexcept
{
    auto& p = display.presenter;
    if (borrowed || !p.Presenting()) bad = true;
    if (probe) ++probes;
    else ++syncs;
    if (compare) {
        // During Present the public borrow must be closed, even to a
        // reentrant owner-thread message. The test intercepts DXGI itself
        // before the call and can inspect that exact swap chain directly.
        ID3D11Device* borrowedDevice{};
        ID3D11DeviceContext* borrowedContext{};
        if (p.Get_Device(borrowedDevice, borrowedContext) || borrowedDevice || borrowedContext) bad = true;
        Microsoft::WRL::ComPtr<ID3D11Device> device;
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> gpu;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> back;
        if (SUCCEEDED(chain.GetDevice(IID_PPV_ARGS(&device)))) device->GetImmediateContext(&gpu);
        if (!device || !gpu || FAILED(chain.GetBuffer(0, IID_PPV_ARGS(&back))) ||
            !ReadScreenshotTexture(*device.Get(), *gpu.Get(), *back.Get(), Match)) ++mismatches;
    }
    if (std::exchange(reenter, false)) {
        const auto before = reads;
        Request_Cursor_Present();
        Present_Game_Window(window);
        if (!framePending.load()) bad = true;
        if (!Paint() || reads != before || p.Finish_Queued_Present() != S_FALSE ||
            p.Resize(Width, Height) != E_UNEXPECTED || p.Redraw() != E_UNEXPECTED) bad = true;
    }
#if defined(YR_CHECK_VIEWPORT)
    PumpSize(SizePump::Swap);
#endif
    if (probe && std::exchange(coverDuringProbe, false)) Cover_Battle_Presentation();
    const HRESULT fault = std::exchange(probe ? probeStatus : syncStatus, S_OK);
    if (fault != S_OK) return fault;
    const auto start = Clock::now();
    const auto status = SubmitSwapChain(chain, probe);
    callUs += std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - start).count();
    if (status == S_OK) {
        lastAccepted = Clock::now();
        ++accepted;
    }
    if (status == DXGI_ERROR_WAS_STILL_DRAWING) ++busy;
    return status;
}

void Battle(BattlePresentTail* tail)
{
    YR::PerfHud::BattleDraw draw;
    BattlePresentScope frame(true);
    Request_Cursor_Present();
    frame.Present(tail);
}

bool CheckOverlayLifetime()
{
    BattleOverlayFrame packet, other;
    const BattleOverlayEpoch epoch{11, 22, 33};
    constexpr SIZE size{4, 2};
    unsigned short text[]{0x07e0, 0xf800, 0xdead, 0x001f, 0xffff, 0xdead};
    BattleHud source{};
    source.mask = 1u << BattleHud::SubtitleSlot;
    source.layers[BattleHud::SubtitleSlot] = {text, 6, {1,0,3,2}, 1};
    BattleHudView hud{source.layers, source.mask, size, 2, 1};
    unsigned char indices[]{1};
    unsigned short palette[256]{};
    BGRA8 colors[256]{};
    palette[1] = 0x07e0;
    colors[1] = BGRA8::Pack({0, 255, 0});
    CursorView mouse{2, 1, 1, 1, indices, palette, colors};
    auto ticket = packet.Capture(epoch, size, hud, mouse);
    CHECK(ticket && packet.CopiedBytes() == 8);
    text[0] = 0;
    indices[0] = 0;
    palette[1] = 0;
    colors[1] = {};
    source.layers[BattleHud::SubtitleSlot].opacity = 450;
    unsigned calls{};
    const auto verify = [&](const BattleHudView& saved, const CursorView& cursor, SIZE logical) -> HRESULT {
        ++calls;
        const auto& layer = saved.layers[BattleHud::SubtitleSlot];
        if (logical.cx != 4 || logical.cy != 2 || saved.drawerWidth != 2 || saved.radarLift != 1 ||
            layer.data[0] != 0x07e0 || layer.pitch != 4 || layer.opacity != 1000 ||
            cursor.indices[0] != 1 || cursor.palette[1] != 0x07e0 ||
            cursor.colors.size() != 256 || cursor.colors[1].Color().g != 255) return E_FAIL;
        // A nested publication cannot overwrite the active consumer's pixels.
        return packet.Capture(epoch, size, {}, {}) ? E_FAIL : S_OK;
    };
    CHECK(other.Submit(ticket, epoch, verify) == E_ABORT && !calls);
    CHECK(packet.Submit(ticket, epoch, verify) == S_OK && calls == 1);
    CHECK(packet.Submit(ticket, epoch, verify) == E_ABORT && calls == 1);
    // Metadata changes independently from the cached image's content version.
    ticket = packet.Capture(epoch, size, hud, {});
    CHECK(ticket && !packet.CopiedBytes());
    CHECK(packet.Submit(ticket, epoch, [&](const BattleHudView& saved, const CursorView&, SIZE) -> HRESULT {
        return saved.layers[BattleHud::SubtitleSlot].opacity == 450 ? S_OK : E_FAIL;
    }) == S_OK);
    ticket = packet.Capture(epoch, size, hud, {});
    CHECK(packet.Submit(ticket, epoch, [&](const BattleHudView& saved, const CursorView&, SIZE) -> HRESULT {
        const auto* retained = saved.layers[BattleHud::SubtitleSlot].data;
        packet.Reset();
        return retained[0] == 0x07e0 && !packet.Capture(epoch, size, {}, {}) ? S_OK : E_FAIL;
    }) == E_ABORT);
    CHECK(!packet.Current(ticket, epoch) && !packet.CopiedBytes());
    const auto empty = [](const auto&, const auto&, SIZE) -> HRESULT { return S_FALSE; };
    for (const auto changed : {BattleOverlayEpoch{12,22,33}, BattleOverlayEpoch{11,23,33}, BattleOverlayEpoch{11,22,34}}) {
        ticket = packet.Capture(epoch, size, {}, {});
        CHECK(ticket && packet.Submit(ticket, changed, empty) == E_ABORT && !packet.Current(ticket, epoch));
    }
    const auto old = packet.Capture(epoch, size, {}, {});
    ticket = packet.Capture(epoch, size, {}, {});
    CHECK(old && ticket && old.content != ticket.content);
    CHECK(packet.Submit(old, epoch, empty) == E_ABORT && packet.Current(ticket, epoch));
    CHECK(packet.Submit(ticket, epoch, empty) == S_FALSE && !packet.Current(ticket, epoch));
    ticket = packet.Capture(epoch, size, {}, {});
    packet.Cancel(ticket);
    CHECK(packet.Submit(ticket, epoch, empty) == E_ABORT);
    ticket = packet.Capture(epoch, size, {}, {});
    packet.Reset();
    const auto replacement = packet.Capture(epoch, size, {}, {});
    CHECK(replacement && replacement.content != ticket.content && packet.Submit(ticket, epoch, empty) == E_ABORT);
    CHECK(packet.Current(replacement, epoch));
    CHECK(packet.Submit(replacement, epoch, [](const auto&, const auto&, SIZE) -> HRESULT { return E_FAIL; }) == E_FAIL);
    CHECK(!packet.Current(replacement, epoch));
    ticket = packet.Capture(epoch, size, {}, {});
    mouse.width = 65537;
    mouse.height = 1;
    CHECK(!packet.Capture(epoch, size, {}, mouse) && !packet.Current(ticket, epoch));
    CHECK(!packet.Capture({0,22,33}, size, {}, {}) && !packet.Capture(epoch, {}, {}, {}));
    std::puts("PASS overlay packet: owned pixels and palettes, metadata, single consumption, generations, replacement, cancellation and failure.");
    return true;
}

bool CheckOverlayExchange()
{
    BattleOverlayExchange queue;
    constexpr BattleOverlayEpoch epoch{11, 22, 33};
    constexpr SIZE size{2, 2};
    unsigned short text[]{0x07e0, 2, 3, 4};
    BattleHud source{};
    source.layers[0] = {text, 4, {0,0,2,2}, 1};
    BattleHudView hud{source.layers, 1, size};
    auto active = queue.Capture(epoch, size, hud, {});
    CHECK(active && queue.Active() && !queue.Pending() && queue.CopiedBytes() == 8);
    const auto publish = [&](unsigned short color) {
        text[0] = color;
        ++source.layers[0].revision;
        return queue.Stage(epoch, size, hud);
    };
    auto old = publish(0xf800);
    auto next = publish(0x001f);
    CHECK(old && next && queue.Pending() && queue.AllocatedBytes() == 16);
    queue.Cancel(old);
    CHECK(queue.Pending() && !queue.Capture(epoch, size, {}, {}));
    const auto skip = [](const auto&, const auto&, SIZE) -> HRESULT { return S_OK; };
    CHECK(queue.Submit(next, epoch, skip) == E_ABORT && queue.Active());
    CHECK(queue.Submit(active, epoch, [&](const auto& saved, const auto&, SIZE) -> HRESULT {
        if (queue.Submit(active, epoch, skip) != E_ABORT) return E_FAIL;
        return saved.layers[0].data[0] == 0x07e0 ? S_OK : E_FAIL;
    }) == S_OK);
    CHECK(queue.Pending() && !queue.Active() && queue.AllocatedBytes() == 8);
    queue.Cancel(active);
    source.layers[0].opacity = 350;
    active = queue.Capture(epoch, size, hud, {});
    CHECK(active && !queue.Pending() && !queue.CopiedBytes());
    CHECK(queue.Submit(active, epoch, [&](const auto& saved, const auto&, SIZE) -> HRESULT {
        const auto& layer = saved.layers[0];
        if (!publish(0x1234) || layer.data[0] != 0x001f || layer.opacity != 350) return E_FAIL;
        queue.Reset();
        return layer.data[0] == 0x001f ? S_OK : E_FAIL;
    }) == E_ABORT);
    CHECK(!queue.Active() && !queue.Pending() && !queue.AllocatedBytes());
    active = queue.Capture(epoch, size, hud, {});
    CHECK(active && publish(0x5678));
    CHECK(!queue.Stage({}, size, hud) && !queue.Pending() && queue.Active());
    CHECK(queue.Submit(active, {11,22,34}, skip) == E_ABORT && !queue.Active());
    // The first ticket is consumed even if a required layer fails. Recovery
    // owns a different ticket in the same slot, with no extra image storage.
    active = queue.Capture(epoch, size, hud, {});
    const auto failed = [](const auto&, const auto&, SIZE) -> HRESULT { return E_FAIL; };
    queue.Retain(active,epoch,71);
    CHECK(active && publish(0x4321) && queue.Submit(active, epoch, failed) == E_FAIL);
    CHECK(!queue.Replay(epoch,72,size) && !queue.Replay({11,23,33},71,size));
    CHECK(!queue.Replay(epoch,71,{3,2}) && !queue.Capture(epoch,size,hud,{}));
    const auto recovery=queue.Replay(epoch,71,size);
    CHECK(recovery && recovery.content != active.content && queue.Current(recovery, epoch));
    CHECK(!queue.Current(active, epoch) && queue.Submit(active, epoch, skip) == E_ABORT);
    CHECK(queue.AllocatedBytes() == 16 && publish(0x2345) && queue.Pending());
    CHECK(queue.Submit(recovery, epoch, [&](const auto& saved, const auto&, SIZE) -> HRESULT {
        return saved.layers[0].data[0] == 0x5678 ? S_OK : E_FAIL;
    }) == S_OK);
    CHECK(!queue.Active() && queue.Pending() && queue.AllocatedBytes()==16 && queue.Matches(epoch,71));
    queue.Retire();
    CHECK(!queue.Active() && queue.Pending() && queue.AllocatedBytes()==8);
    CHECK(queue.Submit(recovery,epoch,skip)==E_ABORT && !queue.Replay(epoch,71,size));
    active = queue.Capture(epoch,size,hud,{});
    queue.Retain(active,epoch,72);
    CHECK(queue.Submit(active,epoch,[&](const auto&,const auto&,SIZE) -> HRESULT {
        queue.Reset();
        return E_FAIL;
    })==E_FAIL && !queue.Retained() && !queue.Active() && !queue.AllocatedBytes());
    BattleHudFrame limited;
    CHECK(limited.Capture(hud, 8) && !limited.Capture(hud, 7) && !limited.AllocatedBytes());
    CHECK(queue.Stage(epoch, size, hud));
    CHECK(queue.Capture({11,23,33}, size, hud, {}) && queue.CopiedBytes() == 8);
    queue.Reset();
    CHECK(!queue.Active() && !queue.AllocatedBytes());
    std::puts("PASS two HUD generations, coalescing, stale release, reset and bounded allocation.");
    return true;
}

void PublishHud(unsigned short color)
{
    battleHud.native = {Width, Height};
    hudPixel = color;
    Set_Battle_Hud(&hudPixel, sizeof hudPixel, {HudX,HudY,HudX + 1,HudY + 1}, BattleHud::PerformanceSlot);
}

bool CheckOverlayQueue()
{
    BattlePresentTail tail;
    auto& p = display.presenter;
    compare = compareHud = true;
    expectedHud = Green;
    PublishHud(0x07e0);
    replaceHudAfterBorrow = true;
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    const auto released = display.overlays.released;
    Battle(&tail);
    CHECK(!replaceHudAfterBorrow && !bad && !mismatches && display.overlays.released == released + 1);
    const bool queued = p.Has_Queued_Present();
    // New producer content must not alter the already completed queued image.
    CHECK(display.overlayFrame.Pending());
    tail.Finish();
    CHECK(!p.Has_Queued_Present() && !bad && !mismatches);
    expectedHud = Blue;
    probeStatus = S_OK;
    Battle(&tail);
    tail.Finish();
    CHECK(!bad && !mismatches && !display.overlayFrame.Pending() && !display.overlayFrame.CopiedBytes());
    // A menu appeared while releasing the frame. No stale HUD or immediate
    // second borrow can displace it, even without an offscreen worker.
    const auto swaps = syncs + probes, beforeReads = reads;
    coverAfterBorrow = true;
    Battle(nullptr);
    CHECK(display.movie.dialog == window && reads == beforeReads + 1 && probes + syncs == swaps);
    CHECK(!display.overlayFrame.Active() && framePending.load());
    display.movie.dialog = nullptr;
    Clear_Battle_Hud();
    compare = compareHud = false;
    YR::PerfHud::presentation.Take();
    std::printf("PASS released HUD source and replacement across %s presentation.\n", queued ? "queued" : "synchronous");
    return true;
}

bool CheckHudFailures()
{
    auto& hook = hudSubmissionCheck;
    auto& p = display.presenter;
    compare = compareHud = true;
    expectedHud = Green;
    PublishHud(0x07e0);
    auto beforeReads = reads, beforeAccepted = accepted;
    auto retries = display.overlays.retries;
    hook = {E_FAIL, 1};
    replaceHudAfterBorrow = true;
    Battle(nullptr); // Two new publications cannot replace the green retry.
    CHECK(!replaceHudAfterBorrow && display.overlayFrame.Pending() && !display.overlayFrame.Active());
    CHECK(hook.calls == 2 && hook.unlocked == 1 && hook.locked == 1 && !hook.remaining);
    CHECK(reads == beforeReads + 2 && accepted == beforeAccepted + 1 && display.overlays.retries == retries + 1);
    CHECK(display.lastFailure == S_OK && !p.Has_Queued_Present() && !bad && !mismatches);

    beforeReads = reads;
    beforeAccepted = accepted;
    const auto beforeSwaps = probes + syncs;
    retries = display.overlays.retries;
    hook = {E_FAIL, -1};
    Battle(nullptr);
    CHECK(hook.calls == 2 && hook.unlocked == 1 && hook.locked == 1);
    CHECK(reads == beforeReads + 2 && accepted == beforeAccepted && probes + syncs == beforeSwaps);
    CHECK(display.overlays.retries == retries + 1 && display.lastFailure == E_FAIL && !p.Has_Queued_Present());
    CHECK(!display.recovery.rebuild && !display.recovery.retryAt && !bad && !mismatches);

    hook = {};
    expectedHud = Blue;
    PublishHud(0x001f);
    Battle(nullptr);
    CHECK(hook.calls == 1 && hook.unlocked == 1 && !hook.locked && accepted == beforeAccepted + 1);
    CHECK(display.lastFailure == S_OK && !bad && !mismatches);

    // Ordinary window paints have no sealed handoff and must not retry or
    // publish a backbuffer whose required HUD returned a failure.
    beforeReads = reads;
    beforeAccepted = accepted;
    retries = display.overlays.retries;
    hook = {E_FAIL, -1};
    Request_Cursor_Present();
    Present_Game_Window(window);
    CHECK(hook.calls == 1 && hook.locked == 1 && !hook.unlocked && reads == beforeReads + 1);
    CHECK(accepted == beforeAccepted && display.overlays.retries == retries && display.lastFailure == E_FAIL);
    CHECK(!p.Has_Queued_Present() && !bad && !mismatches);
    requestRgb888 = true;
    unsigned shots{};
    CHECK(!Capture_Game_Screenshot(window, [&](const ScreenshotFrame&) { ++shots; return true; }));
    requestRgb888 = false;
    CHECK(!shots && accepted == beforeAccepted && hook.calls == 2 && hook.locked == 2);
    hook = {};
    Request_Cursor_Present();
    Present_Game_Window(window);
    CHECK(hook.calls == 1 && hook.locked == 1 && accepted == beforeAccepted + 1 && display.lastFailure == S_OK);

    // Positive no-op status does not turn a successfully drawn HUD into a
    // failed whole frame. An empty HUD likewise needs no draw at all.
    beforeAccepted = accepted;
    retries = display.overlays.retries;
    hook = {S_FALSE, 1};
    Battle(nullptr);
    CHECK(hook.calls == 1 && hook.unlocked == 1 && !hook.locked && !hook.remaining);
    CHECK(accepted == beforeAccepted + 1 && display.overlays.retries == retries && display.lastFailure == S_OK);
    Clear_Battle_Hud();
    compareHud = false;
    hook = {E_FAIL, 1};
    Battle(nullptr);
    CHECK(!hook.calls && hook.remaining == 1 && accepted == beforeAccepted + 2);
    CHECK(display.overlays.retries == retries && display.lastFailure == S_OK && !bad && !mismatches);
    hook = {};
    compare = false;
    YR::PerfHud::presentation.Take();
    std::puts("PASS HUD failures: one sealed retry, persistent and synchronous rejection, screenshot exclusion, recovery and S_FALSE.");
    return true;
}

bool CheckQueue(bool warp)
{
    auto& p = display.presenter;
    auto& sample = YR::PerfHud::presentation;
    const auto initialRedraws = hiddenRedraws;
    CHECK(!display.presented && !IsWindowVisible(window) && display.deferBattle);
    BattlePresentTail tail;
    pixels.fill(0xf800);
    Request_Game_Present();
    Battle(&tail);
    CHECK(display.presented && !p.Has_Queued_Present() && !probes && syncs == 1 && sample.Take() >= 0);
    Battle(nullptr);
    CHECK(!probes && syncs == 2 && sample.Take() >= 0 && hiddenRedraws == initialRedraws);
    refuseRead = true;
    Battle(&tail);
    CHECK(!probes && syncs == 2 && sample.Take() < 0 && framePending.load());
    refuseRead = false;
    compare = true;
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&tail);
    if (warp || !probes) {
        CHECK(!probes && syncs == 3 && !p.Has_Queued_Present() && sample.Take() >= 0);
        CHECK(!mismatches && !bad);
        std::puts("PASS synchronous software or legacy chain.");
        return true;
    }
    CHECK(probes == 1 && syncs == 2 && p.Has_Queued_Present() && sample.Take() < 0);
    ID3D11Device* queuedDevice{};
    ID3D11DeviceContext* queuedContext{};
    CHECK(!p.Get_Device(queuedDevice, queuedContext) && !queuedDevice && !queuedContext);
    {
        BattlePresentScope nested(true);
        CHECK(!nested.Local());
    }
    CHECK(p.Resize(Width + 1, Height) == E_UNEXPECTED && p.Redraw() == E_UNEXPECTED);
    CHECK(p.Draw_Then_Present([]() -> HRESULT { return E_FAIL; }) == E_UNEXPECTED);
    const auto before = reads;
    pixels[Sample] = 0x07e0;
    Request_Game_Present({X, Y, X + 1, Y + 1});
    // Map.Input's timer cannot retry the flip and draw a second frame
    // before the simulation returns. Preserve the one-pixel update.
    const auto queued = Pending_Battle_Work();
    CHECK(queued.stage == BattleStage::Flip && queued.serial == p.Queued_Ticket());
    CHECK(Handle_Game_Present_Timer(window, presentTimer) && reads == before && syncs == 2);
    CHECK(Pending_Battle_Work() == queued && framePending.load());
    reenter = true;
    tail.Finish();
    tail.Finish();
    CHECK(!p.Has_Queued_Present() && !reenter && reads == before && syncs == 3 && !bad && !mismatches);
    CHECK(sample.Take() >= 0 && framePending.load() && !sample.drawing);
    expected = Green;
    Present_Game_Window(window);
    CHECK(reads == before + 1 && syncs == 4 && probes == 1 && !mismatches && sample.Take() < 0);

    // A screenshot runs synchronously. It drains the old frame before
    // reading the fresh scene, then the original tail has nothing to do.
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&tail);
    CHECK(p.Has_Queued_Present());
    requestRgb888 = true;
    unsigned shots{};
    CHECK(Capture_Game_Screenshot(window, [&](const ScreenshotFrame& image) { ++shots; return Match(image); }));
    requestRgb888 = false;
    tail.Finish();
    CHECK(hiddenRedraws == initialRedraws);
    CHECK(!p.Has_Queued_Present() && shots == 1 && probes == 2 && syncs == 6 && !mismatches);
    sample.Take();

    // Model a modal or resize repaint while logic is still running.
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&tail);
    CHECK(p.Has_Queued_Present());
    const auto retired = p.Queued_Ticket();
    CHECK(retired && Paint() && !p.Queued_Ticket() && syncs == 8 && probes == 3);
    CHECK(!bad && !mismatches && sample.Take() >= 0);
    {
        BattlePresentTail early;
        probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
        Battle(&early);
        const auto next = p.Queued_Ticket();
        CHECK(next && next != retired);
        tail.Finish();
        CHECK(p.Queued_Ticket() == next && syncs == 8);
    }
    CHECK(!p.Has_Queued_Present() && syncs == 9 && sample.Take() >= 0);

    // No retry for a positive non-S_OK status and no HUD frame on failure.
    probeStatus = DXGI_STATUS_OCCLUDED;
    Battle(&tail);
    CHECK(!p.Has_Queued_Present() && syncs == 9 && sample.Take() < 0);
    probeStatus = DXGI_ERROR_UNSUPPORTED;
    Battle(&tail);
    CHECK(!p.Has_Queued_Present() && probes == 6 && syncs == 10 && sample.Take() >= 0);
    Battle(&tail);
    CHECK(probes == 6 && syncs == 11 && sample.Take() >= 0);
    CHECK(!bad && !mismatches);

    // Recreate a real swap chain to reset its capability, then fail only
    // the resumed submission. A full fresh source is needed for recovery.
    display.recovery.rebuild = true;
    CHECK(Paint() && !display.recovery.rebuild && !p.Uses_Warp());
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&tail);
    CHECK(p.Has_Queued_Present());
    pixels[Sample] = 0x001f;
    syncStatus = DXGI_ERROR_DEVICE_RESET;
    tail.Finish();
    CHECK(!p.Has_Queued_Present() && display.recovery.rebuild && framePending.load() && sample.Take() < 0);
    expected = Blue;
    Present_Game_Window(window);
    CHECK(!display.recovery.rebuild && !display.recovery.retryAt && !mismatches && !bad);
    CHECK(display.lastFailure == S_OK && !p.Uses_Warp());
    compare = false;
    // The first newly sized buffer must go through synchronously.
    const auto beforeResize = probes;
    for (int w : {Width + 40, Width}) {
        CHECK(SetWindowPos(window, nullptr, 0, 0, w, Height, SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE));
        Battle(&tail);
        CHECK(probes == beforeResize && !p.Has_Queued_Present() && sample.Take() >= 0);
    }
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&tail);
    CHECK(p.Has_Queued_Present());
    Set_Loading_Presentation(true);
    CHECK(!p.Has_Queued_Present() && sample.Take() >= 0);
    Battle(&tail);
    CHECK(probes == beforeResize + 1 && !p.Has_Queued_Present() && sample.Take() >= 0);
    Set_Loading_Presentation(false);
    Battle(&tail);
    CHECK(!p.Has_Queued_Present() && sample.Take() >= 0);
    // A logical resolution change without a client resize also has to
    // finish before Host publishes the next mouse mapping.
    for (int w : {Width - 4, Width}) {
        logicalWidth = w;
        probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
        Request_Game_Present();
        Battle(&tail);
        CHECK(!p.Has_Queued_Present() && display.presentedLogical.cx == w && sample.Take() >= 0);
    }
    // Logic can retire a world while the flip chain stays attached to the same HWND.
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&tail);
    CHECK(p.Has_Queued_Present());
    const auto oldSyncs = syncs;
    YR::ECS::RetireWorldViews();
    tail.Finish();
    CHECK(syncs == oldSyncs && !p.Has_Queued_Present() && framePending.load());
    Present_Game_Window(window);
    CHECK(syncs == oldSyncs + 1 && !framePending.load());
    CHECK(!bad && !mismatches && display.lastFailure == S_OK);
    // A busy backbuffer has never been displayed. Do not put it on top
    // of a dialog or publish it with a new window-to-logical mapping.
    const auto beforeDiscard = syncs;
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&tail);
    CHECK(p.Has_Queued_Present());
    display.movie.dialog = window;
    tail.Finish();
    display.movie.dialog = nullptr;
    CHECK(!Pending_Battle_Work() && syncs == beforeDiscard && framePending.load());
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&tail);
    CHECK(p.Has_Queued_Present());
    CHECK(SetWindowPos(window, nullptr, 0, 0, Width + 3, Height, SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE));
    tail.Finish();
    CHECK(!Pending_Battle_Work() && syncs == beforeDiscard && framePending.load());
    CHECK(SetWindowPos(window, nullptr, 0, 0, Width, Height, SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE));
    Present_Game_Window(window);
    CHECK(syncs == beforeDiscard + 1 && !framePending.load() && !bad && !mismatches);
    std::puts("PASS busy flip: timer leaves dirty data for tick, dialog and resize discard without Present.");
    std::puts("PASS probe, busy, reentry, one-pixel damage, screenshot, early return, occlusion, fallback, device recovery, resize, loading and logical resolution.");
    return true;
}

#if defined(YR_CHECK_VIEWPORT)
#include "window_size_handoff.inc"
#endif

bool CheckGeometryTail()
{
    if (!YR::Workers::AllowedHelpers()) return true;
    // Admit a value-only packet independently of the game's battle size
    // threshold. This fixture owns a tiny RGB565 surface, no game world.
    SpriteDetail::WorldPublication scene;
    const std::array commands{SpriteRasterCommand::Base_Update(0, 0, 0)};
    const auto begin = [&] {
        RasterBins::SharedPreparation().Drain(); // Tests only, between independent cases.
        Request_Game_Present();
        return display.geometry.Begin(scene, RenderDevicePublication::Read().generation,
            0, Width, Height, commands);
    };
    auto before = reads;
    CHECK(begin() && !scene.Detached() && framePending.load());
    CHECK(Handle_Game_Present_Timer(window, presentTimer) && reads == before && framePending.load());
    Finish_Battle_Present();
    CHECK(reads == before + 1 && !display.geometry.Ticket() && !framePending.load());
    Finish_Battle_Present();
    CHECK(reads == before + 1);
    // A genuine early repaint consumes the request. No second presentation
    // is allowed at the end of logic even if another cursor move is pending.
    CHECK(begin());
    Present_Game_Window(window);
    CHECK(reads == before + 2 && !display.geometry.Ticket());
    Request_Cursor_Present();
    Finish_Battle_Present();
    CHECK(framePending.load() && reads == before + 2);
    CHECK(begin());
    // Never starve a modal/loading timer that starts during simulation.
    display.loadingPresentation = true;
    CHECK(Handle_Game_Present_Timer(window, presentTimer));
    display.loadingPresentation = false;
    CHECK(reads == before + 3 && !display.geometry.Ticket());
    CHECK(begin());
    YR::ECS::RetireWorldViews();
    CHECK(Handle_Game_Present_Timer(window, presentTimer));
    CHECK(!Pending_Battle_Work() && framePending.load() && reads == before + 3);
    Finish_Battle_Present();
    CHECK(framePending.load() && !display.geometry.Ticket() && reads == before + 3);
    Present_Game_Window(window);
    CHECK(reads == before + 4 && !framePending.load() && !bad && !mismatches);
    YR::PerfHud::presentation.Take();
    CHECK(!scene.Current());
    scene.Replace(); // The old publication cannot start work in the new world.
    CHECK(begin());
    const auto previous = Pending_Battle_Work();
    CHECK(previous.stage == BattleStage::Geometry);
    // Failed readback still owns the interruption. It must release the
    // staged job without consuming a later geometry request.
    refuseRead = requestRgb888 = true;
    CHECK(!Capture_Game_Screenshot(window, Match));
    refuseRead = requestRgb888 = false;
    CHECK(!Pending_Battle_Work() && reads == before + 4);
    CHECK(begin());
    const auto current = Pending_Battle_Work();
    CHECK(current.serial != previous.serial);
    End_Battle_Work(previous, BattleEnd::Complete);
    End_Battle_Work({BattleStage::Flip, current.generation, current.serial}, BattleEnd::Discard);
    End_Battle_Work({current.stage, current.generation + 1, current.serial}, BattleEnd::Complete);
    Cancel_Battle_Raster();
    CHECK(Pending_Battle_Work() == current && reads == before + 4 && framePending.load());
    Finish_Battle_Present();
    CHECK(!Pending_Battle_Work() && reads == before + 5 && !bad && !mismatches);
    std::puts("PASS staged geometry: timer, failed screenshot, stale stage/serial/display and world retirement.");
    return true;
}

bool CheckCaptureRead()
{
    // A local CPU copy may resolve deferred pixels, but its address never
    // escapes to the writer. A normal external Lock must stay conservative.
    std::unique_ptr<DSurface> source(DSurface::Create_Memory_Surface(Width, Height));
    CHECK(source);
    {
        const SpriteLockScope base(source.get());
        auto* bits = static_cast<unsigned short*>(source->Lock());
        CHECK(bits);
        bits[Sample] = 0x576d;
        CHECK(source->Unlock());
    }
    AresScreenshot::Image image;
    CHECK(!pixelBorrows.Exposed(source.get()));
    CHECK(AresScreenshot::Capture_Surface(window, *source, image) && image.pixels);
    CHECK(image.header.info.biBitCount == 16 && image.pixels[Sample * 2] == 0x6d &&
        image.pixels[Sample * 2 + 1] == 0x57 && !source->Is_Locked());
    CHECK(!pixelBorrows.Exposed(source.get()));
    const auto* crop = static_cast<const unsigned short*>(Lock_Frame_Copy(*source, Point2D(X, Y)));
    CHECK(crop && *crop == 0x576d && source->Unlock() && !pixelBorrows.Exposed(source.get()));
    CHECK(!Lock_Frame_Copy(*source, Point2D(Width, Y)) && !source->Is_Locked());
    auto* external = static_cast<unsigned short*>(source->Lock());
    CHECK(external);
    external[Sample] = 0x8b04;
    CHECK(source->Unlock() && pixelBorrows.Exposed(source.get()));
    CHECK(AresScreenshot::Capture_Surface(window, *source, image) && !source->Is_Locked() &&
        image.pixels[Sample * 2] == 4 && image.pixels[Sample * 2 + 1] == 0x8b);
    CHECK(pixelBorrows.Exposed(source.get()));
    std::puts("PASS scoped CPU screenshot and preserved external pixel exposure.");
    return true;
}

struct FixtureFormat final : DSurface {
    static void Set565() {
        RedLeft = BlueLeft = 3;
        GreenLeft = 2;
        RedRight = 11;
        GreenRight = 5;
        BlueRight = 0;
        PrimaryColorMode = COLORMODE_565;
    }
};

#if defined(YR_CHECK_SAMPLES)
#include "motion_region_check.inc"
#include "motion_tiles_check.inc"
#include "render_sample_check.inc"
#endif
#include "cross_tick_check.inc"
#if defined(YR_CHECK_CROSS_TICK)
#include "double_frame_check.inc"
#endif

enum class ViewportCheck { None, Window, Device };

bool CheckWorldOverlap(bool transitionsOnly = false, bool (*changeViewer)() = nullptr, bool crossTick = false,
    ViewportCheck viewport = ViewportCheck::None)
{
    auto& p = display.presenter;
#if !defined(YR_CHECK_SAMPLES)
    if (!YR::Workers::AllowedHelpers()) {
        CHECK(!crossTick && viewport == ViewportCheck::None); // A synchronous fallback cannot certify the carry path.
#if defined(YR_CHECK_OBSERVER_VIEW)
        if (changeViewer) {
            // No worker available: still exercise publication and cancellation
            // with both pictures, without claiming a raster overlap.
            FixtureFormat::Set565();
            std::unique_ptr<DSurface> page(DSurface::Create_Memory_Surface(2,2));
            CHECK(page);
            const auto stage=[&](bool pending) {
                const auto start=battleCapture.Begin();
                if (!Stage_Observer_Panel(pending) || !battleCapture.Complete(start,page.get())) return false;
                battleCapture.Copied(page.get(),page.get());
                if (!pending) battleCapture.Presented(battleCapture.Output(),true);
                return true;
            };
            const bool ok=stage(false) && stage(true) && changeViewer() && stage(false) && Check_Observer_Presented();
            battleCapture.Forget(page.get());
            CHECK(ok);
            std::puts("PASS synchronous observer handoff without worker overlap.");
            return true;
        }
#endif
        std::puts("SKIP world overlap: no permitted helper thread; existing synchronous checks still ran.");
        return true;
    }
    CHECK(Dx11Presenter::World_Raster_Enabled());
#endif
    CHECK(RasterBins::Mode() != RasterBins::PreparationMode::BeforeLogic);
    FixtureFormat::Set565();
    std::unique_ptr<DSurface> storage(DSurface::Create_Memory_Surface(Width, Height));
    CHECK(storage);
    auto& source = *storage;
    VisibleSurface = &source;
    rasterSource = &source;
    struct Cleanup {
        ~Cleanup() {
            Cancel_Battle_Raster();
            Finish_Battle_Present();
            Forget_Sprite_Surface(VisibleSurface);
            rasterSource = nullptr;
            VisibleSurface = nullptr;
            Clear_Battle_Hud();
            RasterStart::hold = false;
            expectedNeighbor = Red;
            hudSubmissionCheck = {};
            compare = compareHud = false;
            YR::PerfHud::presentation.Take();
        }
    } cleanup;
    BattlePresentTail tail;
    const SpriteRasterCommand* stream{};
    std::uint64_t revision{};
    unsigned acceptedAtDispatch{};
    bool pairTest{};
#if defined(YR_CHECK_OBSERVER_VIEW)
    bool replacePanel{};
#endif
    const auto seed = [&]() -> bool {
        CHECK(!Sprite_Raster_In_Flight() && !p.World_Raster_Active());
        // This is the linked queue's real publication, not a second TLS or
        // a stand-in worker. The source callback borrows this memory surface.
        // As in GScreen, start the new capture before reusing its surfaces.
        const auto capture=transitionsOnly || pairTest ? battleCapture.Begin() : BattleCapture::Stamp{};
        Forget_Sprite_Surface(&source);
        if (transitionsOnly || pairTest) {
#if defined(YR_CHECK_OBSERVER_VIEW)
            if (changeViewer) CHECK(Stage_Observer_Panel(replacePanel));
#endif
            CHECK(battleCapture.Complete(capture, &source));
            battleCapture.Copied(&source, &source);
        }
        const SpriteLockScope raw(&source);
        auto* base = static_cast<unsigned short*>(source.Lock());
        CHECK(base);
        for (int y = 0; y < Height; ++y)
            std::fill_n(base + y * (source.Stride() / 2), Width, 0xf800);
        CHECK(source.Unlock());
        published.rows.clear();
        published.bytes.clear();
        published.tables.clear();
        published.indexed.Reset();
        published.depth.clear();
        published.alpha.clear();
        published.width = Width;
        published.height = Height;
        published.worldCopy = published.mapped = Rect(0, 0, Width, Height);
        published.outsideMapping = false;
        published.surface = &source;
        published.rows.push_back({});
        // A visible real raster command distinguishes this from a raw upload.
        published.commands.push_back({X, Y, 1, 1, 0, 0, 0, 0, 0x07e0, SceneRasterMode::Solid, 0});
        if (crossTick || viewport != ViewportCheck::None) {
            // At X the lit sprite changes colour with alpha; a closer Z
            // sample instead exposes the red background. X+1 is base only.
            published.rows[0] = {0, 1, SpriteRasterRow::FlatDepth, 100};
            published.bytes = {1u};
            published.tables.assign(768, 0u);
            published.tables[17] = 256;
            published.tables[257] = 0x001f;
            published.tables[513] = 0x07e0;
            published.commands[0] = {X, Y, 1, 1, 0, 0, 256, 0, 0, SceneRasterMode::LitSprite, 0};
            published.depth.assign(Width * Height, 0xffff);
            published.alpha.assign(Width * Height, 17);
            published.depthContent = {0, 0, Width, Height};
            published.colorPatches.SetSize(Width, Height);
            published.depthPatches.SetSize(Width, Height);
            published.alphaPatches.SetSize(Width, Height);
            expectedNeighbor = Red;
        }
        published.Close_Foreground();
        stream = published.commands.data();
        expected = expectedHud = Green;
        compare = compareHud = true;
        PublishHud(0x07e0);
        Request_Game_Present();
        return true;
    };
#if defined(YR_CHECK_SAMPLES)
    if (display.samples.rate) return CheckRenderSamples(seed);
#endif
    const auto begin = [&]() -> bool {
        // GPU timestamp sample frames are intentionally synchronous. Advance
        // actual draws rather than changing that gate or faking dispatch.
        for (unsigned attempt = 0; attempt != 64; ++attempt) {
            CHECK(seed());
            const auto started = display.overlap.started;
            acceptedAtDispatch = accepted;
            Battle(&tail);
            if (display.overlap.raster) {
                revision = published.changes.revision;
                CHECK(display.overlap.started == started + 1 && p.World_Raster_Active());
                CHECK(Sprite_Raster_In_Flight() && published.publication.Detached());
                CHECK(published.commands.empty() && !source.Is_Locked() && !borrowed);
                CHECK(accepted == acceptedAtDispatch && !p.Has_Queued_Present());
                if (viewport != ViewportCheck::None)
                    CHECK(battleCapture.PresentedPixels() != battleCapture.Output().pixels);
                return true;
            }
            tail.Finish();
            CHECK(!Sprite_Raster_In_Flight() && !published.publication.Detached());
            CHECK(!bad && !mismatches && display.lastFailure == S_OK);
        }
        CHECK(false); // Enabling the switch alone is not a passing async test.
    };
    const auto released = [&]() -> bool {
        ID3D11Device* device{};
        ID3D11DeviceContext* context{};
        CHECK(!display.overlap.raster && !p.World_Raster_Active() && !Sprite_Raster_In_Flight());
        CHECK(!published.publication.Detached() && !display.overlayFrame.Active());
        CHECK(p.Get_Device(device, context) && device && context);
        return true;
    };

#if defined(YR_CHECK_VIEWPORT)
    if (viewport == ViewportCheck::Device) {
#include "device_handoff.inc"
    }
    if (viewport == ViewportCheck::Window) {
        RasterStart::hold = true;
        // A sealed frame is not a displayed frame. Confirm the exact held
        // candidate only when its original raster ticket actually presents.
        CHECK(begin() && RasterStart::pending);
        const auto rasterOutput = battleCapture.Output();
        CHECK(battleCapture.PresentedPixels() != rasterOutput.pixels);
        tail.Finish();
        CHECK(released() && battleCapture.PresentedPixels() == rasterOutput.pixels);
        enum class Change { Resize, Crop, Planes };
        const auto exchange = [&](Change change) -> bool {
            // Exercise the production camera's plane-retirement entry here.
            // The camera allocator/zoom animation is checked separately by
            // Check_Viewport_Selection; this fixture retains its fixed-size
            // raster source so its GPU/HUD/Z/alpha readback stays comparable.
            struct RestoreMap {
                Tactical* prior = TacticalMap;
                ~RestoreMap() { TacticalMap = prior; }
            } restoreMap;
            Tactical tactical;
            std::unique_ptr<DSurface> replacement;
            if (change == Change::Planes) {
                replacement.reset(DSurface::Create_Memory_Surface(Width, Height));
                CHECK(replacement && replacement->Fill(0xf800));
            }
            CHECK(begin() && tail.CanContinue() && RasterStart::pending);
            const auto old = Pending_Battle_Work();
            const auto before = battleCapture.Output();
            const auto discardCount = display.overlap.discarded;
            const auto painted = accepted, borrows = reads;
            BattlePresentTail next;
            CHECK(tail.PassTo(next));
            {
                BattlePresentScope input(true, &next);
                CHECK(input.Local() && next.HasPreparationTime());
                if (change == Change::Resize) {
                    WindowPresentation::GameWindow.On_Size(window, SIZE_MINIMIZED);
                    WindowPresentation::GameWindow.On_Size(window, SIZE_RESTORED);
                } else if (change == Change::Planes) {
                    tactical.Retire_Viewport_Input(true);
                } else {
                    battleCapture.ChangeCamera(false);
                }
                // Only the old owner may return the loan. No new work on an
                // obsolete fit, no waiting or borrowing from the notification.
                CHECK(RasterStart::pending && !next.HasPreparationTime() && Pending_Battle_Work() == old);
                CHECK(!battleCapture.InputReady() && battleCapture.Output() != before);
                if (change == Change::Planes) {
                    CHECK(battleCapture.Read() != before.pixels && battleCapture.Waiting() &&
                        !battleCapture.Preview(&source) && !battleCapture.Visible(&source));
                } else {
                    CHECK(battleCapture.Read() == before.pixels && battleCapture.Preview(&source));
                }
                next.Finish();
                CHECK(released() && !RasterStart::pending && !Pending_Battle_Work());
                CHECK(battleCapture.PresentedPixels() != before.pixels);
                CHECK(display.overlap.discarded == discardCount + 1 && painted == accepted &&
                    reads == borrows && framePending.load() && published.commands.data() == stream);
            }
            if (change == Change::Planes) {
                CHECK(!published.uploaded && !published.changes.previousRevision);
                // Neither a timer nor a normal paint may borrow the retired
                // primary. Completing a new composite alone is insufficient.
                const auto beforeCopyReads = reads;
                Battle(&tail);
                CHECK(!tail && reads == beforeCopyReads && accepted == painted && battleCapture.Waiting());
                const auto fresh = battleCapture.Begin();
                CHECK(battleCapture.Complete(fresh, replacement.get()));
                Battle(&tail);
                CHECK(!tail && reads == beforeCopyReads && accepted == painted &&
                    battleCapture.Preview(replacement.get()) && !battleCapture.InputReady());
                {
                    // The fixture publishes its command/plane stream directly
                    // in seed(). A public Blit_From would notify the producer
                    // of a new scene copy and replace that synthetic stream.
                    // Copy locked rows as seed() does, then publish the actual
                    // completed-primary ownership through Copied below.
                    const SpriteLockScope raw(&source, replacement.get());
                    const auto* from = static_cast<const unsigned char*>(replacement->Lock());
                    CHECK(from);
                    auto* to = static_cast<unsigned char*>(source.Lock());
                    if (!to) {
                        replacement->Unlock();
                        CHECK(to);
                    }
                    for (int row = 0; row != Height; ++row)
                        std::memcpy(to + row * source.Stride(), from + row * replacement->Stride(),
                            Width * sizeof(unsigned short));
                    CHECK(source.Unlock() && replacement->Unlock());
                }
                battleCapture.Copied(replacement.get(), &source);
                CHECK(!battleCapture.Waiting() && battleCapture.Visible(&source) && !battleCapture.InputReady());
            }
            // Same source, same HUD, same depth/alpha. A refused source and
            // an occluded swap must not prematurely confirm the mapping.
            refuseRead = true;
            const auto candidate = battleCapture.Output();
            Battle(&tail);
            refuseRead = false;
            CHECK(!battleCapture.InputReady() && !tail && accepted == painted);
            CHECK(battleCapture.PresentedPixels() != candidate.pixels);
            syncStatus = DXGI_STATUS_OCCLUDED;
            Battle(&tail);
            CHECK(!battleCapture.InputReady() && !tail && accepted == painted && framePending.load());
            CHECK(battleCapture.PresentedPixels() != candidate.pixels);
            Battle(&tail);
            CHECK(battleCapture.InputReady() && accepted == painted + 1 && !tail && !bad && !mismatches);
            CHECK(battleCapture.PresentedPixels() == candidate.pixels);
            CHECK(!Pending_Battle_Work() && released() && published.depth[Sample] == 0xffff &&
                published.alpha[Sample] == 17 && published.uploaded);
            End_Battle_Work(old, BattleEnd::Complete);
            CHECK(accepted == painted + 1 && !Pending_Battle_Work());
            return true;
        };
        CHECK(exchange(Change::Resize) && exchange(Change::Crop) && exchange(Change::Planes));
        // Exercise real raw/CPU-source submission with no sealed scene. A
        // software chain may submit synchronously; hardware may retain a flip.
        Forget_Sprite_Surface(&source);
        CHECK(source.Fill(0xf800));
        expected = expectedNeighbor = Red;
        const auto captureRaw = [&]() -> bool {
            const auto stamp = battleCapture.Begin();
            CHECK(battleCapture.Complete(stamp, &source));
            battleCapture.Copied(&source, &source);
            return true;
        };
        CHECK(captureRaw());
        const auto raw = battleCapture.Output();
        probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
        Battle(&tail);
        if (p.Has_Queued_Present()) {
            CHECK(battleCapture.PresentedPixels() != raw.pixels);
            tail.Finish();
        } else probeStatus = S_OK;
        CHECK(battleCapture.PresentedPixels() == raw.pixels && !Pending_Battle_Work());
        // Repainting the same revision is valid and remains idempotent.
        Battle(nullptr);
        CHECK(battleCapture.Output() == raw && battleCapture.PresentedPixels() == raw.pixels);
        CHECK(captureRaw());
        probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
        Battle(&tail);
        if (p.Has_Queued_Present()) {
            const auto retired = battleCapture.Output();
            CHECK(captureRaw());
            const auto successor = battleCapture.Output();
            tail.Finish();
            CHECK(battleCapture.PresentedPixels() != retired.pixels &&
                battleCapture.PresentedPixels() != successor.pixels && !Pending_Battle_Work());
            Battle(nullptr);
            CHECK(battleCapture.PresentedPixels() == successor.pixels);
        } else probeStatus = S_OK;
        std::puts("PASS exact presented pixels: held raster, cancelled view, failed/occluded retry, raw source and optional queued flip identity.");
        std::puts("PASS viewport: invalidated cross-input work, returned loan once, occluded/failed retry, restored scene/HUD/Z/alpha.");
        std::puts("PASS plane handoff: production retirement during held raster, no old-primary read, fresh composite/copy and successful-present input barrier.");
        return true;
    }
#endif
    if (crossTick) {
        // Lose the receiving paint after dispatch, before the normal tick
        // tail can collect it. The fixture delays actual submission until
        // the destructor joins it. Returning detached spans early must fail.
        const auto abandoned = [&]() -> bool {
            RasterStart::hold = true;
            const auto before = accepted;
            for (unsigned attempt = 0; attempt != 64; ++attempt) {
                CHECK(seed());
                {
                    PendingWorldRaster dropped(p);
                    const HRESULT result = p.Draw_Then_Present([&]() -> HRESULT {
                        PendingWorldRaster ready(p);
                        HRESULT sealed = E_UNEXPECTED;
                        {
                            const SpritePresentScope guard(&source);
                            if (!guard || !ReadFrame([&](const WindowPresentation::FrameView& frame) {
                                Rgb565FrameView input{frame.pixels, Width, Height, frame.pitch};
                                if (!Try_Present_Sprites(p, input, true, sealed, &ready)) sealed = E_FAIL;
                            })) return E_FAIL;
                        }
                        PendingSceneComposition discard;
                        if (!ready || sealed != S_OK || ready.Collect(discard, true) != E_UNEXPECTED)
                            return E_FAIL;
                        if (!ready.Dispatch(dropped)) return S_FALSE; // Timing sample.
                        if (ready || dropped.Submit(discard) != E_UNEXPECTED ||
                            !dropped.Current() || !RasterStart::pending) return E_FAIL;
                        return S_FALSE;
                    });
                    CHECK(result == S_FALSE);
                    if (!dropped) continue;
                    CHECK(Sprite_Raster_In_Flight() && p.World_Raster_Active() && published.publication.Detached());
                    CHECK(!source.Is_Locked() && !borrowed && published.commands.empty());
                }
                RasterStart::hold = false;
                CHECK(!RasterStart::pending && released() && accepted == before);
                CHECK(published.commands.data() == stream && published.depth.size() == Width * Height &&
                    published.alpha.size() == Width * Height && !published.uploaded &&
                    !published.changes.previousRevision && !published.changes.scroll.planes);
                std::puts("PASS abandoned dispatch joined once and restored all CPU planes without Present.");
                return true;
            }
            return false;
        };
        CHECK(abandoned());
        // Changing the next frame's renderer must not hide CPU work still
        // owned by the previous GPU frame, whether borrowed or only retained.
        const auto switchedRead = [&](bool inFlight) -> bool {
            CHECK(inFlight ? begin() : seed());
            const auto before = accepted;
            const bool gpu = renderBudget.useGPU;
            renderBudget.useGPU = false;
            const auto* bits = static_cast<const unsigned short*>(source.Lock());
            const bool pixelsReady = bits && bits[Y * (source.Stride() / 2) + X] == 0x07e0;
            const bool unlocked = !bits || source.Unlock();
            const bool returned = !Sprite_Raster_In_Flight() && !published.publication.Detached() && !published.surface;
            renderBudget.useGPU = gpu;
            // Retire even a failed probe before reporting its result.
            if (!returned) Cancel_Battle_Raster();
            tail.Finish();
            std::printf("switch CPU read %s: pixels=%d returned=%d unlocked=%d\n",
                inFlight ? "borrowed" : "retained", pixelsReady, returned, unlocked);
            return pixelsReady && returned && unlocked && accepted == before;
        };
        const bool retainedRead = switchedRead(false);
        const bool borrowedRead = switchedRead(true);
        CHECK(retainedRead && borrowedRead);

        // The regular paint callback borrows the raw RGB565 storage. There
        // need not be an intervening CPU Lock to consume the old scene.
        const auto switchedPaint = [&](bool borrowedRaster) -> bool {
            CHECK(borrowedRaster ? begin() : seed());
            const auto before = accepted;
            const bool gpu = std::exchange(renderBudget.useGPU, false);
            tail.Finish();
            const bool dropped = accepted == before && !published.uploaded && !published.changes.previousRevision;
            Request_Game_Present();
            Battle(&tail);
            const bool software = !display.overlap.raster && !published.surface && published.commands.empty();
            tail.Finish();
            renderBudget.useGPU = gpu;
            const SpriteLockScope raw(&source);
            const auto* bits = static_cast<const unsigned short*>(source.Lock());
            CHECK(bits);
            const auto* sample = bits + Y * (source.Stride() / 2) + X;
            const bool pixelsReady = sample[0] == 0x07e0 && sample[1] == 0xf800;
            CHECK(source.Unlock() && released());
            std::printf("switch CPU paint %s: dropped=%d resolved=%d pixels=%d displays=%u\n",
                borrowedRaster ? "borrowed" : "retained", dropped, software, pixelsReady, accepted - before);
            return dropped && software && pixelsReady && accepted == before + 1 && !bad && !mismatches;
        };
        const bool retainedPaint = switchedPaint(false);
        const bool borrowedPaint = switchedPaint(true);
        CHECK(retainedPaint && borrowedPaint);

        // A paint snapshot may have released its borrow already. Its old
        // storage is read-only and must not receive replay writes.
        CHECK(seed());
        const auto untouched = pixels[Sample];
        Rgb565FrameView snapshot{pixels.data(), Width, Height, Width * sizeof(std::uint16_t)};
        HRESULT status = S_OK;
        {
            const SpritePresentScope guard(&source);
            CHECK(guard);
            const bool wasGPU = std::exchange(renderBudget.useGPU, false);
            const bool handled = Try_Present_Sprites(p, snapshot, false, status);
            renderBudget.useGPU = wasGPU;
            CHECK(!handled && FAILED(status));
        }
        const auto* copy = static_cast<const std::uint16_t*>(snapshot.pixels);
        CHECK(copy && copy != pixels.data() && pixels[Sample] == untouched && snapshot.pitch == Width * sizeof(*copy));
        CHECK(copy[Sample] == 0x07e0 && copy[Sample + 1] == 0xf800 && !published.surface && released());
        std::puts("PASS CPU paint resolved raw and detached RGB565 without an extra GPU frame.");
        // Closing the destination while the new renderer is disabled must
        // also revoke it, including when its address is immediately reused.
        CHECK(seed());
        const bool gpu = renderBudget.useGPU;
        renderBudget.useGPU = false;
        Forget_Sprite_Surface(&source);
        renderBudget.useGPU = gpu;
        CHECK(!published.surface && published.commands.empty() && released());
        CHECK(CheckCrossTick(source, tail, begin, released));
#if defined(YR_CHECK_CROSS_TICK)
        const auto record = [&] { return CheckDoubleFrame(source, tail, begin, released); };
        const auto readback = [&]() -> bool {
            // Verify the barrier before Lock(), which could drain a late task itself.
            CHECK(!RasterStart::pending && released() && published.uploaded && published.changes.previousRevision);
            const auto* pixels = static_cast<const unsigned short*>(source.Lock());
            CHECK(pixels);
            const auto* sample = pixels + Y * (source.Stride() / 2) + X;
            const bool current = sample[0] == 0x07e0 && sample[1] == 0xf800;
            CHECK(source.Unlock() && current);
            return true;
        };
        const auto prior = display.overlap.returns;
        const auto paced = markerCommandTotals.paced;
        CHECK(Check_Battle_Boundaries(seed, readback, record) && released() && !bad && !mismatches);
        CHECK(markerCommandTotals.paced == paced + (p.Uses_Warp() ? 0 : 2));
        const auto delta = [&](BattleBarrier at) {
            return display.overlap.returns.At(at) - prior.At(at);
        };
        CHECK(delta(BattleBarrier::Observer) == 1 && delta(BattleBarrier::Simulation) == 3);
        CHECK(delta(BattleBarrier::Pacing) == 2 && delta(BattleBarrier::Unlock) == 1);
        CHECK(delta(BattleBarrier::Commands) == 1 && delta(BattleBarrier::Handoff) == 1);
        CHECK(delta(BattleBarrier::Scene) > 0);
        std::puts("PASS actual collection gates separate observer, simulation, pacing, input unlock, commands, handoff and scene.");
#endif
        return true;
    }

    if (changeViewer) {
#if defined(YR_CHECK_OBSERVER_VIEW)
        CHECK(begin());
        tail.Finish();
        CHECK(released() && battleCapture.PresentedPixels()==battleCapture.Output().pixels);
        replacePanel=true;
#endif
        CHECK(begin() && changeViewer());
        tail.Finish();
        CHECK(released() && accepted == acceptedAtDispatch && !battleCapture.Preview(&source));
        const auto before = reads;
        CHECK(Paint() && reads == before);
        CHECK(begin());
        tail.Finish();
        CHECK(released() && accepted == acceptedAtDispatch + 1 && !bad && !mismatches);
#if defined(YR_CHECK_OBSERVER_VIEW)
        CHECK(Check_Observer_Presented());
#endif
        std::puts("PASS old observer raster retired, stale WM_PAINT rejected and new owner displayed.");
        return true;
    }

    if (transitionsOnly) {
        // A movie can finish before the tick tail. Its registration must
        // revoke the raster even when no movie frame reached the display.
        CHECK(begin());
        const auto old = Pending_Battle_Work();
        VQHandle* movie = reinterpret_cast<VQHandle*>(&source); // identity only
        Register_Vqa_Movie(movie);
        Unregister_Vqa_Movie(movie);
        CHECK(released() && !Pending_Battle_Work() && framePending.load());
        tail.Finish();
        CHECK(accepted == acceptedAtDispatch && battleCapture.Preview(&source) && !battleCapture.Visible(&source));
        CHECK(begin());
        const auto replacement = Pending_Battle_Work();
        End_Battle_Work(old, BattleEnd::Complete);
        CHECK(replacement != old && Pending_Battle_Work() == replacement);
        Cover_Battle_Presentation();
        tail.Finish();
        CHECK(released() && accepted == acceptedAtDispatch);
        CHECK(begin());
        YR::ECS::RetireWorldViews();
        tail.Finish();
        CHECK(released() && accepted == acceptedAtDispatch && !battleCapture.Preview(&source));
        CHECK(begin());
        tail.Finish();
        CHECK(released() && accepted == acceptedAtDispatch + 1 && !bad && !mismatches);
        std::puts("PASS actual overlapped raster: VQA, dialog, world retirement and replacement.");
        return true;
    }

    CHECK(begin());
    const auto completed = display.overlap.completed;
    ID3D11Device* device{};
    ID3D11DeviceContext* context{};
    CHECK(!p.Get_Device(device, context) && !device && !context);
    CHECK(!p.Begin_World_Raster({}, nullptr, {}));
    CHECK(p.Initialize(window) == E_UNEXPECTED);
    CHECK(p.Resize(Width, Height) == E_UNEXPECTED && p.Redraw() == E_UNEXPECTED);
    CHECK(p.Submit({pixels.data(), Width, Height, Width * sizeof(std::uint16_t)}) == E_UNEXPECTED);
    CHECK(p.Submit_Sprite_Scene({}) == E_UNEXPECTED);
    CHECK(p.Draw_Then_Present([] { return S_OK; }) == E_UNEXPECTED);
    unsigned screenshots{};
    CHECK(!p.Capture_Screenshot([&](const ScreenshotFrame&) { ++screenshots; return true; }) && !screenshots);
    {
        BattlePresentScope nested(true);
        CHECK(!nested.Local());
    }
    const auto beforeReads = reads;
    Request_Cursor_Present();
    CHECK(Handle_Game_Present_Timer(window, presentTimer) && reads == beforeReads);
    // Only overwrite the original unlocked CPU inputs. The worker's sealed
    // vectors remain exclusively owned until Collect returns them.
    {
        const SpriteLockScope raw(&source);
        auto* base = static_cast<unsigned short*>(source.Lock());
        CHECK(base);
        base[Y * (source.Stride() / 2) + X + 1] = 0x001f;
        CHECK(source.Unlock());
    }
    hudPixel = 0x001f;
    tail.Finish();
    CHECK(released() && display.overlap.completed == completed + 1 && accepted == acceptedAtDispatch + 1);
    CHECK(published.uploaded && !published.changes.revision && published.changes.previousRevision == revision);
    CHECK(published.commands.data() == stream && published.commands.size() == 1);
    CHECK(!bad && !mismatches && display.lastFailure == S_OK);
    const auto once = accepted;
    tail.Finish();
    CHECK(accepted == once);
    CHECK(begin());
    tail.Finish();
    CHECK(released() && display.overlap.completed == completed + 2 && !bad && !mismatches);

    // The old drawer and subtitle remain paired with their world while the
    // producer reuses both buffers. Only the pointer position may advance.
    const RECT world{0, 0, Width, Height};
    Set_Battle_Presentation({{Width, Height}, {Width, Height}, world, world});
    unsigned short drawer[]{0x07e0, 0x07e0}, subtitle = 0x07e0, replay[2]{};
    const auto updateHud = [&](unsigned width) {
        battlePresentation.drawerWidth = width;
        // The production panel and replay controls may coexist. Their shared
        // pixel must follow the visible replay bar's input priority.
        replay[0] = replay[1] = width ? 0x001f : 0x07e0;
        Set_Battle_Hud(drawer, sizeof drawer, {64,60,66,61}, BattleHud::ProductionSlot);
        Set_Battle_Hud(replay, sizeof replay, {65,60,67,61}, BattleHud::ReplaySlot);
        Set_Battle_Hud(drawer, sizeof drawer, {110,16,112,17}, BattleHud::DrawerSlot);
        Set_Battle_Hud(&subtitle, sizeof subtitle, {62,60,63,61}, BattleHud::SubtitleSlot);
    };
    updateHud(2);
    injectMouse = true;
    pointerPalette[1] = 0x001f;
    const auto moved = display.overlays.moved;
    CHECK(begin());
    CHECK(display.overlap.Current(OverlayEpoch(), {Width, Height}, {Width, Height}));
    CHECK(!display.overlap.Current(OverlayEpoch(), {Width - 1, Height}, {Width, Height}));
    drawer[0] = drawer[1] = subtitle = 0x001f;
    updateHud(0);
    CHECK(display.overlayFrame.Stage(OverlayEpoch(), {Width, Height}, BattleHudView::Current()));
    pointerPalette[1] = 0x07e0;
    pointerIndex = 0;
    bool polled{};
    std::thread([&] { polled = CursorMotion::Publish(47, 30); }).join();
    CHECK(polled);
    checkLayers = true;
    tail.Finish();
    checkLayers = false;
    CHECK(released() && accepted == acceptedAtDispatch + 1 && !bad && !mismatches);
    CHECK(display.overlays.moved == moved + 1 && !CursorMotion::Publish(1, 1));
    CHECK(display.overlayFrame.Pending());
    Set_Battle_Presentation();
    pointerIndex = 1;
    CHECK(begin());
    CHECK(CursorMotion::Publish(49, 30));
    display.movie.dialog = window;
    const auto beforeMenu = accepted;
    tail.Finish();
    display.movie.dialog = nullptr;
    injectMouse = false;
    CHECK(released() && accepted == beforeMenu && framePending.load() && !CursorMotion::Publish(45, 25));
    CHECK(display.overlays.moved == moved + 1 && !display.overlayFrame.Pending());
    std::puts("PASS paired world, drawer, subtitle, production/replay order, late pointer motion and menu cancellation.");

    // A real worker completes after both UI layers and the performance
    // pixel change. A single HUD failure must reborrow only the base. The
    // replacement slot is still eligible for a later, independent frame.
    Set_Battle_Presentation({{Width, Height}, {Width, Height}, world, world});
    drawer[0] = drawer[1] = subtitle = 0x07e0;
    updateHud(2);
    CHECK(begin());
    drawer[0] = drawer[1] = subtitle = 0x001f;
    updateHud(0);
    PublishHud(0x001f);
    CHECK(display.overlayFrame.Stage(OverlayEpoch(), {Width, Height}, BattleHudView::Current()));
    hudSubmissionCheck = {E_FAIL, 1};
    checkRetriedLayers = true;
    tail.Finish();
    checkRetriedLayers = false;
    CHECK(released() && accepted == acceptedAtDispatch + 1 && !bad && !mismatches);
    CHECK(hudSubmissionCheck.unlocked == 1 && hudSubmissionCheck.locked == 1 && hudSubmissionCheck.calls == 2);
    CHECK(display.overlayFrame.Pending() && !display.overlayFrame.Retained() && display.lastFailure == S_OK);
    hudSubmissionCheck = {};
    Set_Battle_Presentation();
    std::puts("PASS worker retry keeps the submitted world, drawer, subtitle and HUD despite a producer replacement.");

    // A successful HUD draw followed by a failed/occluded swap still needs
    // its original pairing. Test an immediate retry and a later WM_PAINT.
    const auto priorCapture=battleCapture;
    pairTest=true;
    for (const HRESULT fault : {HRESULT(E_FAIL),HRESULT(DXGI_STATUS_OCCLUDED)}) {
        Set_Battle_Presentation({{Width,Height},{Width,Height},world,world});
        drawer[0]=drawer[1]=subtitle=0x07e0;
        updateHud(2);
        CHECK(begin());
        const auto picture=battleCapture.Output();
        drawer[0]=drawer[1]=subtitle=0x001f;
        updateHud(0);
        PublishHud(0x001f);
        CHECK(display.overlayFrame.Stage(OverlayEpoch(),{Width,Height},BattleHudView::Current()));
        syncStatus=fault;
        checkRetriedLayers=true;
        tail.Finish();
        if (fault==DXGI_STATUS_OCCLUDED) {
            CHECK(accepted==acceptedAtDispatch && display.overlayFrame.Retained());
            CHECK(battleCapture.PresentedPixels()!=picture.pixels && Paint());
        }
        checkRetriedLayers=false;
        CHECK(released() && accepted==acceptedAtDispatch+1 && !bad && !mismatches);
        CHECK(!display.overlayFrame.Retained() && battleCapture.PresentedPixels()==picture.pixels);
        Set_Battle_Presentation();
    }
    pairTest=false;
    battleCapture=priorCapture;
    std::puts("PASS rejected and occluded swaps keep the exact prior HUD through owner retry and WM_PAINT.");

    // The worker really completes, but a persistent required-HUD failure
    // must reject both this composite and the owner's synchronous retry.
    CHECK(begin());
    auto discarded = display.overlap.discarded;
    const auto beforeHudFailure = accepted;
    hudSubmissionCheck = {E_FAIL, -1};
    tail.Finish();
    CHECK(released() && display.overlap.discarded == discarded + 1 && accepted == beforeHudFailure);
    CHECK(hudSubmissionCheck.unlocked == 1 && hudSubmissionCheck.locked == 1 && hudSubmissionCheck.calls == 2);
    CHECK(display.lastFailure == E_FAIL && !p.Has_Queued_Present() && !bad && !mismatches);
    hudSubmissionCheck = {};
    CHECK(seed());
    Battle(nullptr);
    CHECK(released() && display.lastFailure == S_OK && !bad && !mismatches);

    // The RGB565 screenshot has to take the pending scene back, materialize
    // the green command over the red base, and prevent the stale tail swap.
    CHECK(begin());
    discarded = display.overlap.discarded;
    const auto beforeCapture = accepted;
    AresScreenshot::Image screen;
    CHECK(!pixelBorrows.Exposed(&source));
    CHECK(AresScreenshot::Capture_Surface(window, source, screen) && screen.pixels);
    CHECK(screen.pixels[Sample * 2] == 0xe0 && screen.pixels[Sample * 2 + 1] == 0x07);
    CHECK(released() && !source.Is_Locked() && !pixelBorrows.Exposed(&source));
    tail.Finish();
    CHECK(display.overlap.discarded == discarded + 1 && accepted == beforeCapture);

    CHECK(begin());
    const auto staleRaster = Pending_Battle_Work();
    CHECK(staleRaster.stage == BattleStage::Raster && staleRaster.serial == display.overlap.raster.Serial());
    const auto beforeCancel = accepted;
    Cancel_Battle_Raster();
    CHECK(released() && accepted == beforeCancel && !Pending_Battle_Work());
    CHECK(begin());
    const auto currentRaster = Pending_Battle_Work();
    CHECK(currentRaster.stage == BattleStage::Raster && currentRaster != staleRaster);
    End_Battle_Work(staleRaster, BattleEnd::Complete);
    CHECK(Pending_Battle_Work() == currentRaster && p.World_Raster_Active());
    tail.Finish();
    CHECK(released() && accepted == acceptedAtDispatch + 1 && !bad && !mismatches);
    std::puts("PASS urgent CPU barrier and stale raster tail leave successor untouched.");

    // No tail owner, invalid publication and loading all retain a real
    // synchronous path. None may leave a worker/context borrowed.
    CHECK(seed());
    auto started = display.overlap.started;
    Battle(nullptr);
    CHECK(released() && display.overlap.started == started && !bad && !mismatches);
    CHECK(seed());
    published.width = Width - 1;
    compare = compareHud = false;
    Battle(&tail);
    tail.Finish();
    CHECK(released() && display.overlap.started == started);
    Set_Loading_Presentation(true);
    CHECK(seed());
    expectedHud = Red; // A loading page cannot inherit the previous battle HUD.
    Battle(&tail);
    tail.Finish();
    CHECK(released() && display.overlap.started == started && !bad && !mismatches);
    Set_Loading_Presentation(false);

    CHECK(begin());
    discarded = display.overlap.discarded;
    const auto beforeRetire = accepted;
    const auto readsAtRetire = reads;
    YR::ECS::RetireWorldViews();
    CHECK(Handle_Game_Present_Timer(window, presentTimer));
    CHECK(released() && reads == readsAtRetire && framePending.load());
    tail.Finish();
    CHECK(released() && display.overlap.discarded == discarded + 1 && accepted == beforeRetire);
    CHECK(framePending.load() && !published.uploaded);
    CHECK(begin());
    tail.Finish();
    CHECK(released() && !bad && !mismatches);

    // Reset joins the real raster worker before releasing device resources;
    // the stale tail can return storage but cannot present its old result.
    const bool wasWarp = p.Uses_Warp();
    wchar_t preference[32]{};
    GetEnvironmentVariableW(L"YR_X64_GPU_PREFERENCE", preference, 32);
    const auto gpuPreference = !std::wcscmp(preference, L"power-saving")
        ? GpuPreference::MinimumPower : GpuPreference::HighPerformance;
    CHECK(begin());
    discarded = display.overlap.discarded;
    const auto beforeReset = accepted;
    p.Reset();
    CHECK(!p.World_Raster_Active() && !RenderDevicePublication::Read().generation);
    tail.Finish();
    CHECK(!display.overlap.raster && !Sprite_Raster_In_Flight() && !published.publication.Detached());
    CHECK(display.overlap.discarded == discarded + 1 && accepted == beforeReset);
    CHECK(p.Initialize(window, wasWarp ? Dx11Driver::WarpOnly : Dx11Driver::HardwareOnly, gpuPreference) == S_OK);
    CHECK(seed());
    Battle(nullptr);
    CHECK(released() && !bad && !mismatches);
    CHECK(begin());
    tail.Finish();
    CHECK(released() && !bad && !mismatches);

    CHECK(begin());
    const auto beforeStop = accepted;
    const auto generation = displayGeneration;
    Stop_Game_Display();
    tail.Finish();
    CHECK(!display.window && !display.overlap.raster && !p.World_Raster_Active() && !Sprite_Raster_In_Flight());
    CHECK(!published.publication.Detached() && !display.overlayFrame.Active() && accepted == beforeStop);
    CHECK(Start_Game_Display(window, Width, Height, YR::Display::RenderMode::Auto, ReadFrame) == S_OK && displayGeneration != generation);
    if (wasWarp) CHECK(p.Initialize(window, Dx11Driver::WarpOnly) == S_OK);
    CHECK(seed());
    Battle(nullptr);
    CHECK(released() && !bad && !mismatches);
    CHECK(begin());
    tail.Finish();
    CHECK(released() && !bad && !mismatches && display.lastFailure == S_OK);
    std::puts("PASS real world overlap: immutable pixels/HUD, exclusive context, tail return/reuse, refusals, world retirement, device reset and display restart.");
    return true;
}

bool Measure(bool queue, bool burst)
{
    // Deliberately unpaced, with a small CPU window. A hidden chain is a
    // driver smoke test only. Never infer in-game pacing or latency from it.
    constexpr int N = 65;
    std::array<long long,N> cpu{}, total{}, overlap{}, logic{}, delivery{}, gaps{};
    const auto us = [](auto delta) { return std::chrono::duration_cast<std::chrono::microseconds>(delta).count(); };
    BattlePresentTail tail;
    auto& p = display.presenter;
    unsigned deferred{}, sent = accepted, calls = probes, waits = busy;
    for (int i = 0; i < N; ++i) {
        const auto before = callUs;
        const auto previous = lastAccepted;
        const auto begin = Clock::now();
        Battle(queue ? &tail : nullptr);
        const bool pending = p.Has_Queued_Present();
        deferred += pending;
        const auto mid = Clock::now();
        // Keep the same work in both arms. No busy polling of DXGI.
        const auto until = mid + std::chrono::milliseconds(burst && i % 8 == 7 ? 8 : 1);
        while (Clock::now() < until) YieldProcessor();
        const auto retry = Clock::now();
        tail.Finish();
        const auto end = Clock::now();
        cpu[i] = callUs - before;
        overlap[i] = pending ? us(retry - mid) : 0;
        total[i] = us(end - begin);
        logic[i] = us(retry - begin);
        delivery[i] = us(lastAccepted - begin);
        gaps[i] = us(lastAccepted - previous);
        CHECK(!p.Has_Queued_Present() && !bad && display.lastFailure == S_OK);
        CHECK(YR::PerfHud::presentation.Take() >= 0 && accepted == sent + i + 1);
    }
    CHECK(accepted - sent == N && deferred == busy - waits);
    std::printf("load=%s mode=%s samples=%d accepted=%u probes=%u deferred=%u",
        burst ? "burst" : "steady", queue ? "probe" : "sync", N, accepted - sent, probes - calls, deferred);
    const auto report = [](const char* name, auto& data) {
        std::sort(data.begin(), data.end());
        std::printf(" %s_us=%lld/%lld/%lld", name, data[32], data[61], data.back());
    };
    report("call", cpu);
    report("total", total);
    report("overlap", overlap);
    report("logic", logic);
    report("delivery", delivery);
    report("gap", gaps);
    std::puts("");
    return true;
}

bool CheckRestart()
{
    // Hold a real display operation open, revoke from inside it and re-use
    // the very same HWND. An old WM_TIMER must not stop the new display.
    const auto previous = presentTimer;
    const auto generation = displayGeneration;
    {
        const DisplayOperation outer;
        Stop_Game_Display();
        ID3D11Device* device{};
        ID3D11DeviceContext* gpu{};
        CHECK(stopPending && display.window == window && !display.presenter.Get_Device(device, gpu));
        CHECK(!RenderDevicePublication::Read().generation && FAILED(Start_Game_Display(window, Width, Height, YR::Display::RenderMode::Auto, ReadFrame)));
    }
    CHECK(!display.window && !stopPending && !WindowPresentation::GameWindow.Is_Attached(window));
    CHECK(Start_Game_Display(window, Width, Height, YR::Display::RenderMode::Auto, ReadFrame) == S_OK);
    CHECK(displayGeneration != generation && presentTimer != previous &&
        !Handle_Game_Present_Timer(window, previous) && display.window == window);
    std::thread([] { Stop_Game_Display(); }).join();
    CHECK(display.window == window && requestedStop.load() == displayGeneration);
    CHECK(Handle_Game_Present_Timer(window, presentTimer) && !display.window);
    return true;
}

bool CheckSceneComposition()
{
    auto& p = display.presenter;
    std::array<unsigned, Width * Height> base{};
    base.fill(0xf800);
    const SpriteRasterCommand mark{X - 3, Y, 1, 1, 0, 0, 0, 0, 0x07e0, SceneRasterMode::Solid, 0};
    const SpriteRasterRow row{};
    const SpriteRasterInput input{Width, Height, base, {}, {&mark, 1}, {&row, 1}, {}, {}};
    const RECT world{0, 0, Width, Height};
    CHECK(Set_Battle_Shake({Width, Height}, world, {3, 0}));
    const ScenePresentation view{Frame_Layout(), Get_Bloom_Settings(), false};
    // Read the real swap target, then decline Present to leave queue counters intact.
    const auto inspect = [&](auto draw) {
        return p.Draw_Then_Present([&]() -> HRESULT { return draw() ? S_FALSE : E_FAIL; }) == S_FALSE;
    };
    expected = Green;
    CHECK(inspect([&] { return p.Submit_Sprite_Scene(input) == S_OK && p.Capture_Screenshot(Match); }));
    Clear_Battle_Shake();
    PendingSceneComposition abandoned{};
    CHECK(inspect([&] {
        return p.Submit_Sprite_Scene(input, nullptr, &view, &abandoned) == S_OK && abandoned &&
            !p.Retains_Sprite_Scene() && p.Redraw() == E_UNEXPECTED;
    }));
    CHECK(!p.Retains_Sprite_Scene());
    CHECK(inspect([&] {
        auto changed = view;
        PendingSceneComposition old{}, current{};
        CHECK(p.Submit_Sprite_Scene(input, nullptr, &changed, &old) == S_OK && old);
        CHECK(p.Submit_Sprite_Scene(input, nullptr, &changed, &current) == S_OK && current);
        changed.layout = {};
        changed.bloom.exposure = 0.1f;
        auto otherDevice = current;
        ++otherDevice.device;
        CHECK(p.Compose_Scene(otherDevice) == E_UNEXPECTED && !otherDevice);
        CHECK(p.Compose_Scene(abandoned) == E_UNEXPECTED && !abandoned);
        CHECK(p.Compose_Scene(old) == E_UNEXPECTED && !old);
        CHECK(p.Resize(Width, Height) == S_OK);
        ID3D11Device* device{};
        ID3D11DeviceContext* context{};
        CHECK(!p.Get_Device(device, context) && !device && !context);
        CHECK(p.Compose_Scene(current) == S_OK && !current && p.Capture_Screenshot(Match));
        return true;
    }));
    expected = Red;
    CHECK(inspect([&] { return p.Redraw() == S_OK && p.Capture_Screenshot(Match); }));
    const auto size = [](int w) {
        return SetWindowPos(window, nullptr, 0, 0, w, Height, SWP_NOZORDER | SWP_NOMOVE | SWP_NOACTIVATE);
    };
    CHECK(inspect([&] {
        PendingSceneComposition claim{};
        CHECK(p.Submit_Sprite_Scene(input, nullptr, &view, &claim) == S_OK && claim);
        CHECK(size(Width + 1));
        CHECK(p.Compose_Scene(claim) == E_ABORT && !p.Retains_Sprite_Scene());
        CHECK(size(Width));
        CHECK(p.Submit_Sprite_Scene(input, nullptr, &view, &claim) == S_OK && claim);
        CHECK(p.Resize(0, 0) == S_FALSE && p.Resize(Width, Height) == S_OK);
        CHECK(p.Compose_Scene(claim) == E_UNEXPECTED && !p.Retains_Sprite_Scene());
        CHECK(p.Submit_Sprite_Scene(input, nullptr, &view, &claim) == S_OK && claim);
        YR::ECS::RetireWorldViews();
        CHECK(p.Compose_Scene(claim) == E_ABORT && !p.Retains_Sprite_Scene());
        return true;
    }));
    std::puts("PASS scene composition: captured shake, live redraw, supersession, device, resize and world retirement.");
    return true;
}

bool CheckExtensionLifetime()
{
    auto& p = display.presenter;
    const auto device = RenderDevicePublication::Read();
    if (!(device.capabilities & YR_RENDER_VISIBLE_WORLD)) return true;
    // Write blue everywhere. A native redraw must still return red.
    static constexpr char shader[] = R"(
        RWStructuredBuffer<uint> ink : register(u0);
        [numthreads(8,8,1)]
        void Main(uint3 id : SV_DispatchThreadID) {
            if (id.x < 128 && id.y < 72) ink[id.y * 128 + id.x] = 0xff0000ff;
        }
    )";
    Microsoft::WRL::ComPtr<ID3DBlob> code;
    CHECK(SUCCEEDED(D3DCompile(shader, sizeof(shader)-1, nullptr, nullptr, nullptr, "Main",
        "cs_5_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, &code, nullptr)));
    const auto old = renderScenario.exchange(71);
    RenderSubmission passes{};
    passes.world = YR::ECS::WorldLifetime();
    passes.frame = {sizeof(YR_RenderFrameV1), 37, 71, device, Width, Height, 0, 0, Width, Height};
    passes.count = passes.worldEnd = 1;
    auto& pass = passes.passes[0];
    const auto install = [&] {
        auto program = std::make_shared<RenderProgram>();
        const auto bytes = static_cast<const unsigned char*>(code->GetBufferPointer());
        program->dxbc.assign(bytes, bytes + code->GetBufferSize());
        pass.program = program;
        return program;
    };
    std::array<unsigned short, Width * Height> base{}, alpha{};
    base.fill(0xf800);
    alpha.fill(127);
    // Only terrain coverage is eligible for an extension. A colored CPU
    // page on its own cannot establish visibility.
    const SpriteRasterCommand mark{0, Y, 16, 1, 0, 0, 256, 10, 0, SceneRasterMode::Terrain, 0};
    const SpriteRasterRow row{0, 16, SpriteRasterRow::FlatDepth, 10, 0, 0, 16};
    std::array<unsigned, 4> indices{};
    indices.fill(0x01010101);
    std::array<unsigned, 512> palette{};
    palette[257] = 0xf800;
    SpriteRasterInput input{Width, Height, {}, {}, {&mark, 1}, {&row, 1}, indices, palette};
    input.planes.color = base.data();
    input.planes.pitch = Width * 2;
    input.planes.alpha = alpha;
    input.planes.world = {0, 0, Width, Height};
    input.render = &passes;
    const auto pixel = [&](unsigned color) {
        return p.Capture_Screenshot([&](const ScreenshotFrame& frame) {
            auto* data = static_cast<const unsigned char*>(frame.pixels) + frame.pitch * Y;
            const auto actual = reinterpret_cast<const unsigned*>(data)[X] & 0xffffff;
            if (actual != color) std::fprintf(stderr, "extension pixel %06x expected %06x\n", actual, color);
            return actual == color;
        });
    };
    auto program = install();
    pass.flash = 41;
    const auto before = accepted;
    CHECK(p.Draw_Then_Present([&]() -> HRESULT {
        if (p.Submit_Sprite_Scene(input) != S_OK || !pixel(Blue) || program->submittedFlash) return E_FAIL;
        program->active = false; // Unloaded after composition but before Present.
        bool exposed = false;
        const bool captured = p.Capture_Screenshot([&](const ScreenshotFrame&) {
            exposed = true;
            return true;
        });
        return captured || exposed ? E_FAIL : S_OK;
    }) == E_ABORT);
    CHECK(!program->submittedFlash && accepted == before);
    CHECK(p.Draw_Then_Present([&] { return p.Redraw() == S_OK && pixel(Red) ? S_OK : E_FAIL; }) == S_OK);
    CHECK(!program->submittedFlash);
    program = install(); // Reuse the same host slot with a different provider.
    const auto draw = [&]() -> HRESULT {
        return p.Submit_Sprite_Scene(input) == S_OK && pixel(Blue) ? S_OK : E_FAIL;
    };
    pass.flash = 42;
    syncStatus = DXGI_STATUS_OCCLUDED;
    CHECK(p.Draw_Then_Present(draw) == DXGI_STATUS_OCCLUDED && !program->submittedFlash);
    CHECK(p.Draw_Then_Present(draw) == S_OK && program->submittedFlash == 42);
    if (!p.Uses_Warp() && probes) {
        pass.flash = 43;
        probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
        CHECK(p.Draw_Then_Present(draw, true) == Dx11Presenter::Queued);
        CHECK(p.Queued_Frame_Current() && program->submittedFlash == 42);
        CHECK(p.Finish_Queued_Present() == S_OK && program->submittedFlash == 43);
        pass.flash = 44;
        probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
        CHECK(p.Draw_Then_Present(draw, true) == Dx11Presenter::Queued);
        const auto swaps = syncs;
        program->active = false;
        CHECK(!p.Queued_Frame_Current() && p.Finish_Queued_Present() == E_ABORT);
        CHECK(!p.Has_Queued_Present() && syncs == swaps && program->submittedFlash == 43);
        std::puts("PASS extension flip: successful retry confirms once, withdrawal prevents old swap and thunder.");
    }
    // A seek can leave both the provider and device live, with the same
    // scenario id. Retiring the view alone must veto the pending composite.
    program = install();
    pass.flash = 45;
    const auto prior = accepted;
    CHECK(p.Draw_Then_Present([&]() -> HRESULT {
        if (draw() != S_OK) return E_FAIL;
        YR::ECS::RetireWorldViews();
        return S_OK;
    }) == E_ABORT);
    CHECK(!program->submittedFlash && accepted == prior && !p.Has_Queued_Present());
    renderScenario = old;
    Request_Game_Present();
    std::puts("PASS extension composition: revoked screenshot, native fallback, slot replacement, flash after Present and seek cancellation.");
    return true;
}

#include "battle_transition_check.inc"

bool Run(bool warp, bool transitionsOnly, bool crossTick, ViewportCheck viewport)
{
    CHECK(Start_Game_Display(window, Width, Height, YR::Display::RenderMode::Auto, ReadFrame) == S_OK);
    auto& p = display.presenter;
    if (warp) CHECK(p.Initialize(window, Dx11Driver::WarpOnly) == S_OK);
    ID3D11Device* device{};
    ID3D11DeviceContext* gpu{};
    Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    DXGI_ADAPTER_DESC desc{};
    CHECK(p.Get_Device(device, gpu) && SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dxgi))) &&
        SUCCEEDED(dxgi->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&desc)));
    std::printf("adapter=%04X:%04X warp=%u\n", desc.VendorId, desc.DeviceId, p.Uses_Warp());
    adapter.Reset();
    dxgi.Reset();
#if defined(YR_CHECK_VIEWPORT)
    if (viewport != ViewportCheck::None) {
        CHECK(p.Uses_Warp() == warp && display.overlap.crossTick);
        if (viewport == ViewportCheck::Window) {
            FixtureFormat::Set565();
            return CheckWindowSizeHandoff(warp) && CheckWorldOverlap(true, nullptr, false, viewport) &&
                Check_Viewport_Selection(window, accepted) && !bad && !mismatches;
        }
        pixels.fill(0xf800);
        Request_Game_Present();
        Battle(nullptr);
        CHECK(display.presented && !bad);
        return CheckWorldOverlap(true, nullptr, false, viewport);
    }
#endif
#if defined(YR_CHECK_SAMPLES)
    if (display.samples.rate) {
        CHECK(display.samples.rate == 120 && p.Uses_Warp() == warp && CheckRenderClock());
        if (!warp) CHECK(Check_Actor_Samples());
        pixels.fill(0xf800);
        Request_Game_Present();
        Battle(nullptr);
        CHECK(display.presented && !bad);
        return CheckWorldOverlap(true);
    }
#endif
    if (crossTick) {
        CHECK(p.Uses_Warp() == warp && display.overlap.crossTick && display.overlap.doubleFrame);
        display.overlap.doubleFrame = false; // Exercise the preparation-only baseline first.
        pixels.fill(0xf800);
        Request_Game_Present();
        Battle(nullptr);
        CHECK(display.presented && !bad);
        return CheckWorldOverlap(true, nullptr, true);
    }
#if defined(YR_CHECK_OBSERVER_VIEW)
    if (transitionsOnly) {
        pixels.fill(0xf800);
        Request_Game_Present();
        Battle(nullptr);
        CHECK(display.presented && !bad);
        return Check_Observer_View([](bool (*change)()) { return CheckWorldOverlap(true, change); });
    }
#endif
    if (transitionsOnly)
        return CheckBattleTransitions() && CheckFrameSources() && CheckCinemaSource() &&
            CheckCaptureRead() && CheckWorldOverlap(true);
    CHECK(CheckSceneComposition());
    CHECK(CheckOverlayLifetime() && CheckOverlayExchange() && CheckQueue(p.Uses_Warp()) &&
        CheckOverlayQueue() && CheckHudFailures() && CheckGeometryTail() && CheckCaptureRead() && CheckWorldOverlap());
    CHECK(CheckExtensionLifetime());
    if (!probes) return CheckRestart();
    wchar_t bench[16]{};
    if (const auto size = GetEnvironmentVariableW(L"YR_X64_PRESENT_BENCH", bench, 16); size && size < 16) {
        const bool reverse = !std::wcscmp(bench, L"burst-reverse");
        const bool burst = reverse || !std::wcscmp(bench, L"burst");
        if (burst || !std::wcscmp(bench, L"steady"))
            CHECK(Measure(reverse, burst) && Measure(!reverse, burst));
    }
    BattlePresentTail stop;
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&stop);
    CHECK(p.Has_Queued_Present());
    const auto old = syncs;
    Stop_Game_Display();
    stop.Finish();
    CHECK(!display.window && !p.Has_Queued_Present() && !p.Presenting() && syncs == old);
    std::puts("PASS pending frame retired on display shutdown.");
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    const bool transitionsOnly = argc == 3 && !std::strcmp(argv[2], "--transitions");
    const bool crossTick = argc == 3 && !std::strcmp(argv[2], "--cross-tick");
#if defined(YR_CHECK_VIEWPORT)
    const auto viewport = argc == 3 && !std::strcmp(argv[2], "--viewport") ? ViewportCheck::Window :
        argc == 3 && !std::strcmp(argv[2], "--viewport-device") ? ViewportCheck::Device : ViewportCheck::None;
    SetEnvironmentVariableA("YR_X64_VIEWPORT_DEVICE", viewport == ViewportCheck::Device ? "1" : nullptr);
#else
    constexpr auto viewport = ViewportCheck::None;
#endif
#if defined(YR_CHECK_SAMPLES)
    if (argc != 3 || std::strcmp(argv[2], "--samples")) return 2;
    SetEnvironmentVariableA("YR_X64_RENDER_HZ", "120");
    SetEnvironmentVariableA("YR_X64_FRAME_PACING", "1");
    SetEnvironmentVariableA("YR_X64_ECS_WORKERS", "1");
#else
    if (!transitionsOnly && !crossTick && viewport == ViewportCheck::None && argc != 2) return 2;
    SetEnvironmentVariableA("YR_X64_RENDER_HZ", nullptr);
#endif
    const bool warp = !std::strcmp(argv[1], "warp");
    const bool low = !std::strcmp(argv[1], "power-saving");
    if (!warp && !low && std::strcmp(argv[1], "hardware")) return 2;
    SetEnvironmentVariableA("YR_X64_GPU_PREFERENCE", low ? "power-saving" : "high-performance");
    // Cross-tick must work in a normal installation, without launch overrides.
    SetEnvironmentVariableA("YR_X64_DEFER_PRESENT", crossTick ? nullptr : "1");
    SetEnvironmentVariableA("YR_X64_SEALED_FRAME", crossTick ? nullptr : "1");
    SetEnvironmentVariableA("YR_X64_FRAME_OVERLAP", crossTick ? nullptr : "1");
    const bool carry = crossTick || viewport != ViewportCheck::None;
    SetEnvironmentVariableA("YR_X64_CROSS_TICK", !crossTick && carry ? "1" : nullptr);
    SetEnvironmentVariableA("YR_X64_DOUBLE_FRAME", "0");
    const auto off = YR::Display::BattlePipeline::Read();
    if (off.doubleFrame || (crossTick && (off.sealed || off.deferred || off.overlap || off.crossTick))) return 1;
    SetEnvironmentVariableA("YR_X64_DOUBLE_FRAME", nullptr);
    if (carry) SetEnvironmentVariableA("YR_X64_ECS_WORKERS", "1");
    SetEnvironmentVariableA("YR_X64_GPU_PREPARE", "0");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITE_TRACE", nullptr);
    window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, Width, Height, nullptr, nullptr, nullptr, nullptr);
    if (!window) return 1;
    const bool ok = Run(warp, transitionsOnly, crossTick, viewport);
    if (display.window) Stop_Game_Display();
    DestroyWindow(window);
    const auto& totals = YR::Display::terrainPanTotals;
    if (crossTick && (totals.requested || totals.selections || totals.rows || totals.usedRows ||
        totals.recorded || totals.accepted || totals.moved)) {
        std::fputs("FAIL pan diagnostics survived display shutdown.\n", stderr);
        return 1;
    }
#if defined(YR_CHECK_VIEWPORT)
    // Lack of D3D12 must not prevent the DX11-only viewport checks from
    // running. Fail all other errors, including a missing injection.
    if (viewport == ViewportCheck::Device && ViewportDeviceHandoff::local) {
        const auto setup = ViewportDeviceHandoff::local->setup;
        // Release the removed device and its runtime after display shutdown,
        // before process teardown starts destroying other graphics statics.
        ViewportDeviceHandoff::local.reset();
        if (setup == E_NOINTERFACE || setup == E_NOTIMPL || setup == DXGI_ERROR_UNSUPPORTED) {
            std::printf("SKIP disposable 11-on-12 device unavailable (0x%08lX).\n", DWORD(setup));
            return 77;
        }
    }
#endif
    return ok ? 0 : 1;
}
