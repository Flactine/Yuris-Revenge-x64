// SPDX-License-Identifier: GPL-3.0-or-later
// check_surface_write.ps1 -Fixture present_queue_check. No user window, data or input.
#define INCLUDE_COM
#include "../dxgi_present.h"
#include "../window_presentation.h"
#include <array>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <thread>

namespace {
HRESULT CheckedSwap(IDXGISwapChain&, IDXGISwapChain1*) noexcept;
BOOL PaintHidden(HWND, const RECT*, HRGN, UINT);
}

// Only this translation unit intercepts DXGI and synchronous window invalidation.
// Device, sprite renderer, actual swap buffers, frame borrow and HUD use the Release paths.
#define SubmitSwapChain CheckedSwap
#include "../dx11_presenter.cpp"
#undef SubmitSwapChain
#define RedrawWindow PaintHidden
#define YR_DX11_PUBLICATION_CHECK
#include "../game_display.cpp"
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
bool compareHud{}, replaceHudAfterBorrow{};
void PublishHud(unsigned short color);
HWND window{};
std::array<std::uint16_t,Width * Height> pixels{};
bool borrowed{}, bad{}, reenter{}, refuseRead{}, compare{};
unsigned reads{}, probes{}, syncs{}, accepted{}, busy{}, mismatches{};
unsigned expected = Red;
int logicalWidth = Width;
HRESULT probeStatus = S_OK, syncStatus = S_OK;
long long callUs{};
Clock::time_point lastAccepted{};

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "line %d: %s (reads=%u probes=%u sync=%u failure=0x%08lX)\n", \
    __LINE__, #expr, reads, probes, syncs, static_cast<unsigned long>(display.lastFailure)); return false; } } while (false)

bool Match(const ScreenshotFrame& frame)
{
    if (frame.width != Width || frame.height != Height) return false;
    auto* row = reinterpret_cast<const unsigned*>(static_cast<const unsigned char*>(frame.pixels) + Y * frame.pitch);
    auto* hudRow = reinterpret_cast<const unsigned*>(static_cast<const unsigned char*>(frame.pixels) + HudY * frame.pitch);
    return (row[X] & 0xffffff) == expected && (row[X + 1] & 0xffffff) == Red &&
        (!compareHud || (hudRow[HudX] & 0xffffff) == expectedHud);
}

bool Paint()
{
    return WindowPresentation::GameWindow.On_Paint(window, [](const auto& consume) {
        if (borrowed || display.presenter.Presenting() || display.presenter.Has_Queued_Present()) bad = true;
        if (refuseRead) return false;
        ++reads;
        borrowed = true;
        consume({pixels.data(), logicalWidth, Height, Width * sizeof(std::uint16_t)});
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
    });
}

BOOL PaintHidden(HWND target, const RECT*, HRGN, UINT flags)
{
    if (target != window || !(flags & RDW_UPDATENOW)) return FALSE;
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
    Battle(nullptr); // Sealed draw, with no asynchronous Present to obscure counts.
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
    CHECK(!display.presented && !IsWindowVisible(window) && display.deferBattle);
    BattlePresentTail tail;
    pixels.fill(0xf800);
    Request_Game_Present();
    Battle(&tail);
    CHECK(display.presented && !p.Has_Queued_Present() && !probes && syncs == 1 && sample.Take() >= 0);
    Battle(nullptr);
    CHECK(!probes && syncs == 2 && sample.Take() >= 0);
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
    CHECK(!p.Has_Queued_Present() && shots == 1 && probes == 2 && syncs == 6 && !mismatches);
    sample.Take();

    // Model a modal or resize repaint while logic is still running.
    probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
    Battle(&tail);
    CHECK(p.Has_Queued_Present());
    CHECK(Paint() && !p.Has_Queued_Present() && syncs == 8 && probes == 3);
    tail.Finish();
    CHECK(!bad && !mismatches && sample.Take() >= 0);
    {
        BattlePresentTail early;
        probeStatus = DXGI_ERROR_WAS_STILL_DRAWING;
        Battle(&early);
        CHECK(p.Has_Queued_Present());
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
    std::puts("PASS probe, busy, reentry, one-pixel damage, screenshot, early return, occlusion, fallback, device recovery, resize, loading and logical resolution.");
    return true;
}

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
    Finish_Battle_Present();
    CHECK(framePending.load() && !display.geometry.Ticket() && reads == before + 3);
    Present_Game_Window(window);
    CHECK(reads == before + 4 && !framePending.load() && !bad && !mismatches);
    YR::PerfHud::presentation.Take();
    std::puts("PASS staged geometry: timer, preemption, repeated tail and world retirement.");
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
        CHECK(!RenderDevicePublication::Read().generation && FAILED(Start_Game_Display(window, Width, Height)));
    }
    CHECK(!display.window && !stopPending && !WindowPresentation::GameWindow.Is_Attached(window));
    CHECK(Start_Game_Display(window, Width, Height) == S_OK);
    CHECK(displayGeneration != generation && presentTimer != previous &&
        !Handle_Game_Present_Timer(window, previous) && display.window == window);
    std::thread([] { Stop_Game_Display(); }).join();
    CHECK(display.window == window && requestedStop.load() == displayGeneration);
    CHECK(Handle_Game_Present_Timer(window, presentTimer) && !display.window);
    return true;
}

bool Run(bool warp)
{
    CHECK(Start_Game_Display(window, Width, Height) == S_OK);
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
    CHECK(CheckOverlayLifetime() && CheckOverlayExchange() && CheckQueue(p.Uses_Warp()) &&
        CheckOverlayQueue() && CheckHudFailures() && CheckGeometryTail());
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
    if (argc != 2) return 2;
    const bool warp = !std::strcmp(argv[1], "warp");
    const bool low = !std::strcmp(argv[1], "power-saving");
    if (!warp && !low && std::strcmp(argv[1], "hardware")) return 2;
    SetEnvironmentVariableA("YR_X64_GPU_PREFERENCE", low ? "power-saving" : "high-performance");
    SetEnvironmentVariableA("YR_X64_DEFER_PRESENT", "1");
    SetEnvironmentVariableA("YR_X64_SEALED_FRAME", "1");
    window = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, Width, Height, nullptr, nullptr, nullptr, nullptr);
    if (!window) return 1;
    const bool ok = Run(warp);
    if (display.window) Stop_Game_Display();
    DestroyWindow(window);
    return ok ? 0 : 1;
}
