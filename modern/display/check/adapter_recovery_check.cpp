// SPDX-License-Identifier: GPL-3.0-or-later
// check_adapter_recovery.ps1 links the Release x64 objects without starting the game.
#define INCLUDE_COM
#include <d3d11.h>
#include <d3d11on12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <array>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <optional>
#include <thread>
#include "local_device.h"

#include "../dx11_presenter.h"
#include "../window_presentation.h"
#include "game/gpu_sprite_batch.h"

extern HANDLE DAT_00B78168;

namespace {
using Microsoft::WRL::ComPtr;
enum class Fault { None, Hardware, All, Level10 };
Fault fault = Fault::None;
unsigned rejectedHardware = 0, rejectedWarp = 0;
bool injectReset = false;

enum class Removal { None, Redraw, Present, Raster };

using YR::Check::LocalDevice;
LocalDevice* local = nullptr;

// Fail only calls made by this copy of the presenter. Successful devices,
// including WARP, always come from the system D3D11 runtime.
HRESULT CheckedCreate(IDXGIAdapter* adapter, D3D_DRIVER_TYPE driver, HMODULE software, UINT flags,
    const D3D_FEATURE_LEVEL* levels, UINT count, UINT sdk, ID3D11Device** device,
    D3D_FEATURE_LEVEL* level, ID3D11DeviceContext** context)
{
    if (local && local->setup == E_PENDING)
        return local->setup = local->Create(adapter, flags, levels, count, device, level, context);
    if (fault == Fault::Level10) {
        constexpr D3D_FEATURE_LEVEL low = D3D_FEATURE_LEVEL_10_0;
        ++rejectedHardware;
        return D3D11CreateDevice(adapter, driver, software, flags, &low, 1, sdk, device, level, context);
    }
    if (fault != Fault::None && driver != D3D_DRIVER_TYPE_WARP) {
        ++rejectedHardware;
        return DXGI_ERROR_UNSUPPORTED;
    }
    if (fault == Fault::All) {
        ++rejectedWarp;
        return E_OUTOFMEMORY;
    }
    return D3D11CreateDevice(adapter, driver, software, flags, levels, count, sdk, device, level, context);
}

bool CheckedSubmit(YR::Display::Dx11Presenter& presenter, YR::Display::Rgb565FrameView& frame,
    bool changed, long& result, YR::Display::PendingWorldRaster* pending)
{
    const bool submitted = YR::Display::Try_Present_Sprites(presenter, frame, changed, result, pending);
    if (injectReset && submitted && result == S_OK) {
        injectReset = false;
        result = DXGI_ERROR_DEVICE_RESET; // Synthetic status only, never reset a real adapter.
    }
    return submitted;
}
} // namespace

#define YR_CHECK_CREATE_DEVICE CheckedCreate
#include "../dx11_presenter.cpp"
#undef YR_CHECK_CREATE_DEVICE

namespace {
// Observe the draw callback and the entire Draw_Then_Present call.
// The latter can report device loss before the swap chain's Present.
struct ObservedPresenter final : YR::Display::Dx11Presenter {
    unsigned attempts = 0;
    HRESULT firstDraw{}, firstResult{}, lastResult{};
    bool inspectHud{}, sawHud{};
    bool sourceReleased{}, rejectComposition{};

    HRESULT Compose_Scene(YR::Display::PendingSceneComposition& pending)
    {
        if (!sourceReleased) return E_UNEXPECTED;
        if (std::exchange(rejectComposition, false)) return E_FAIL;
        return Dx11Presenter::Compose_Scene(pending);
    }

    HRESULT Draw_Then_Present(const std::function<HRESULT()>& draw, bool allowQueue = false)
    {
        HRESULT status = E_PENDING;
        lastResult = Dx11Presenter::Draw_Then_Present([&] {
            status = draw();
            if (inspectHud && status == S_OK) {
                // This fixture alone reads the completed back buffer. Row 0
                // must still show the red/green subtitle captured under lock.
                sawHud = Capture_Screenshot([](const auto& frame) {
                    if (!frame.pixels || !frame.height || frame.width < 2) return false;
                    auto* pixels = static_cast<const unsigned*>(frame.pixels);
                    return pixels[0] == 0xffff0000u && pixels[1] == 0xff00ff00u;
                });
            }
            return status;
        }, allowQueue);
        if (++attempts == 1) {
            firstDraw = status;
            firstResult = lastResult;
        }
        return lastResult;
    }
};
} // namespace

#define Dx11Presenter ObservedPresenter
#define Try_Present_Sprites CheckedSubmit
#include "../game_display.cpp"
#undef Try_Present_Sprites
#undef Dx11Presenter

#include "always.h"
#include "geometry.h"
#include "_rect.h"
#include "dsurface.h"
#include "wwmous.h"
#include "game/gpu_sprite_test.h"

namespace YR::Display {
extern thread_local std::size_t shroudUploadBytes;
}

namespace {
using namespace YR::Display;
constexpr int Width = 37, Height = 17, Count = Width * Height;
constexpr unsigned Background = 0x39e7;
const Rect Area(0, 0, Width, Height);
const char* stage = "setup";

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "FAIL %s line %d: %s\n", stage, __LINE__, #expr); return false; } } while (false)

bool SameAdapter(const DXGI_ADAPTER_DESC1& a, const DXGI_ADAPTER_DESC1& b)
{
    return a.AdapterLuid.HighPart == b.AdapterLuid.HighPart && a.AdapterLuid.LowPart == b.AdapterLuid.LowPart;
}

HRESULT Preferred(IDXGIFactory6& factory, DXGI_GPU_PREFERENCE order, DXGI_ADAPTER_DESC1& desc)
{
    ComPtr<IDXGIAdapter1> adapter;
    const HRESULT hr = factory.EnumAdapterByGpuPreference(0, order, IID_PPV_ARGS(&adapter));
    if (FAILED(hr)) return hr;
    return adapter->GetDesc1(&desc);
}

bool CheckAdapter(ID3D11Device& device, const DXGI_ADAPTER_DESC1* expected)
{
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIAdapter1> actual;
    DXGI_ADAPTER_DESC1 desc{};
    CHECK(SUCCEEDED(device.QueryInterface(IID_PPV_ARGS(&dxgi))) && SUCCEEDED(dxgi->GetAdapter(&adapter)) &&
        SUCCEEDED(adapter.As(&actual)) && SUCCEEDED(actual->GetDesc1(&desc)));
    const HRESULT reason = device.GetDeviceRemovedReason();
    std::printf("%s pid=%lu hwnd=%p d11=%p %ls [%04X:%04X] LUID=%08lX:%08lX FL=%04X software=%u reason=0x%08lX\n",
        stage, GetCurrentProcessId(), static_cast<void*>(MainWindow), static_cast<void*>(&device),
        desc.Description, desc.VendorId, desc.DeviceId,
        static_cast<DWORD>(desc.AdapterLuid.HighPart), desc.AdapterLuid.LowPart,
        static_cast<unsigned>(device.GetFeatureLevel()), unsigned(bool(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)),
        static_cast<DWORD>(reason));
    CHECK(!(desc.Flags & DXGI_ADAPTER_FLAG_REMOTE) && device.GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0);
    CHECK(reason == S_OK);
    CHECK(display.presenter.Uses_Warp() == !expected && bool(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) == !expected);
    CHECK(!expected || (SameAdapter(desc, *expected) && desc.VendorId == expected->VendorId &&
        desc.DeviceId == expected->DeviceId));
    return true;
}

unsigned Mask(int x, int y)
{
    return (x * 13 + y * 29) & 255;
}

unsigned Ink(unsigned value)
{
    return 0xa000 | (value * 17);
}

unsigned Bgra(unsigned color);

bool Publish(ABuffer& alpha)
{
    CHECK(VisibleSurface->Fill_Rect(Area, Background) && alpha.Fill(127));
    batch.frameActive = true;
    {
        auto scope = Capture_Shroud(&alpha, Area);
        auto* target = Raster::Active_Shroud_Mask(alpha);
        CHECK(scope && target);
        std::array<unsigned char, Count> pixels;
        for (int i = 0; i < Count; ++i) pixels[i] = static_cast<unsigned char>(Mask(i % Width, i / Width));
        target->Stamp({Area, {0, 0}, Width, pixels, Raster::ShroudAsset::Shroud, 0, Raster::ShroudOp::Replace});
    }
    batch.frameActive = false;
    CHECK(published.shroud.Capture(Area, Area));
    CHECK(alpha.Fill(42)); // Recovery must use the snapshot, not the live ring.

    // One lit sprite, with a transparent column and a depth-occluded pixel.
    // Publish once. The same CPU inputs must survive all failed/retried draws.
    published.surface = VisibleSurface;
    published.width = Width;
    published.height = Height;
    published.depth.assign(Count, 0xffff);
    published.depth[2 * Width + 3] = 1;
    published.depthContent = {3, 2, 4, 3};
    published.commands.push_back({0, 0, Width, Height, 0, 0, 256, 0, 0, SceneRasterMode::IndexedSprite, 0});
    published.hudStart = 1;
    published.rows.assign(Height, {0, Width, SpriteRasterRow::FlatDepth, 10});
    published.bytes.assign((Width + 3) / 4, 0x01010101u);
    published.bytes[0] = 0x01010100u;
    // Full palette rows for the dual-adapter test. Use one distinguishable
    // low bit so a stale high-color frame cannot pass as a WARP fallback.
    const unsigned stride = requestRgb888 ? 256 : 2;
    published.tables.resize(256 + stride * 256);
    std::vector<BGRA8> high(requestRgb888 ? stride * 256 : 0);
    for (unsigned i = 0; i < 256; ++i) {
        published.tables[i] = i * stride;
        published.tables[256 + i * stride + 1] = Ink(i);
        if (!high.empty()) high[i * stride + 1].word = Bgra(Ink(i)) ^ 1u;
    }
    if (!high.empty()) {
        published.indexed.Capture(std::span<const unsigned>(published.tables).first(256), 0, SceneColors888::Role::Shades);
        published.indexed.Capture(published.tables, 256, SceneColors888::Role::Palette, high);
        CHECK(published.indexed.Matches(published.tables));
    }
    return true;
}

unsigned Bgra(unsigned color)
{
    const auto r = color >> 11, g = color >> 5 & 63, b = color & 31;
    return 0xff000000u | ((r * 8 + r / 4) << 16) | ((g * 4 + g / 16) << 8) | (b * 8 + b / 4);
}

bool Compare(ID3D11Device& device, ID3D11DeviceContext& context, ID3D11View& view, bool mask)
{
    ComPtr<ID3D11Resource> resource;
    view.GetResource(&resource);
    ComPtr<ID3D11Texture2D> texture, staging;
    CHECK(SUCCEEDED(resource.As(&texture)));
    ComPtr<ID3D11Device> owner;
    texture->GetDevice(&owner);
    CHECK(owner.Get() == &device);
    D3D11_TEXTURE2D_DESC desc{};
    texture->GetDesc(&desc);
    CHECK(desc.Width == Width && desc.Height == Height &&
        desc.Format == (mask ? DXGI_FORMAT_R32_UINT : DXGI_FORMAT_B8G8R8A8_UNORM));
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.BindFlags = desc.MiscFlags = 0;
    CHECK(SUCCEEDED(device.CreateTexture2D(&desc, nullptr, &staging)));
    context.CopyResource(staging.Get(), texture.Get());
    D3D11_MAPPED_SUBRESOURCE data{};
    CHECK(SUCCEEDED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &data)));
    // Test-only full readback of the two tiny planes, respecting GPU row padding.
    for (int y = 0; y < Height; ++y) {
        const auto* row = reinterpret_cast<const unsigned*>(static_cast<const char*>(data.pData) + y * data.RowPitch);
        for (int x = 0; x < Width; ++x) {
            const auto value = Mask(x, y);
            const auto light = value == 0xfe ? 127u : value;
            const bool covered = x && !(x == 3 && y == 2);
            const auto expected = mask ? light : !covered ? Bgra(Background) : Bgra(Ink(light)) ^ unsigned(requestRgb888);
            if (row[x] != expected) {
                std::fprintf(stderr, "%s %s (%d,%d) expected %08X actual %08X\n",
                    stage, mask ? "mask" : "scene", x, y, expected, row[x]);
                context.Unmap(staging.Get(), 0);
                return false;
            }
        }
    }
    context.Unmap(staging.Get(), 0);
    return true;
}

// Inspect the flip-discard target inside the frame callback. Release every
// back-buffer reference before Present and before the next device change.
bool Verify(const DXGI_ADAPTER_DESC1* expected, bool upload)
{
    CHECK(published.uploaded && published.changes.previousRevision && display.presenter.Retains_Sprite_Scene());
    CHECK(published.shroud.Source() && published.commands.size() == 1);
    CHECK(shroudUploadBytes == (upload ? Count : 0));
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    CHECK(display.presenter.Get_Device(device, context) && CheckAdapter(*device, expected));
    ComPtr<ID3D11RenderTargetView> target;
    context->OMGetRenderTargets(1, &target, nullptr);
    auto* mask = published.shroud.Resolve(*device, *context, Width, Height);
    CHECK(target && mask && shroudUploadBytes == (upload ? Count : 0));
    CHECK(Compare(*device, *context, *target.Get(), false) && Compare(*device, *context, *mask, true));
    // Seed only the published numeric identity. Release_Sprite_Device must
    // clear it before the very first read on a replacement device.
    const auto generation = RenderDevicePublication::Read().generation;
    CHECK(generation);
    batch.capture.device = generation;
    return true;
}

bool RemoveLocalDevice(const DXGI_ADAPTER_DESC1& expected)
{
    DWORD pid{};
    CHECK(local && local->setup == S_OK && local->pid == GetCurrentProcessId());
    CHECK(GetWindowThreadProcessId(MainWindow, &pid) == GetCurrentThreadId() && pid == local->pid &&
        display.window == MainWindow && !IsWindowVisible(MainWindow) && !VisibleSurface->Is_Locked());
    CHECK(!injectReset && fault == Fault::None && !display.recovery.rebuild && !display.recovery.retryAt);
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    CHECK(display.presenter.Get_Device(device, context) && device == local->wrapped.Get() &&
        batch.capture.device && batch.capture.device == RenderDevicePublication::Read().generation &&
        CheckAdapter(*device, &expected));
    ComPtr<IUnknown> actual, created;
    CHECK(SUCCEEDED(local->bridge->GetD3D12Device(IID_PPV_ARGS(&actual))) &&
        SUCCEEDED(local->owner.As(&created)) && actual.Get() == created.Get());
    const auto luid = local->owner->GetAdapterLuid();
    CHECK(luid.HighPart == expected.AdapterLuid.HighPart && luid.LowPart == expected.AdapterLuid.LowPart);
    const auto before12 = local->owner->GetDeviceRemovedReason(), before11 = device->GetDeviceRemovedReason();
    CHECK(before12 == S_OK && before11 == S_OK);
    local->owner->RemoveDevice();
    const auto native = local->owner->GetDeviceRemovedReason(), wrapped = device->GetDeviceRemovedReason();
    std::printf("  local RemoveDevice pid=%lu d12=%p d11=%p before12=0x%08lX before11=0x%08lX "
        "after12=0x%08lX after11=0x%08lX\n",
        pid, static_cast<void*>(local->owner.Get()), static_cast<void*>(device),
        static_cast<DWORD>(before12), static_cast<DWORD>(before11),
        static_cast<DWORD>(native), static_cast<DWORD>(wrapped));
    CHECK(native == DXGI_ERROR_DEVICE_REMOVED && wrapped == DXGI_ERROR_DEVICE_REMOVED);
    return true;
}

bool Frame(const char* name, const DXGI_ADAPTER_DESC1* expected, bool upload, Removal loss = Removal::None)
{
    stage = name;
    shroudUploadBytes = 0;
    auto& presenter = display.presenter;
    presenter.attempts = 0;
    const bool reset = injectReset || loss != Removal::None;
    const auto previousDevice = batch.capture.device;
    unsigned reads = 0;
    bool verified = false;
    bool removed = false;
    std::optional<BattlePresentScope> battle;
    if (loss == Removal::Raster) {
        battle.emplace(true);
        CHECK(UseSealedFrame() && battle->Local());
        baseDirty.Invalidate();
    }
    if (loss == Removal::Redraw) {
        CHECK(expected && RemoveLocalDevice(*expected));
        removed = true;
    }
    const auto size = Present_Game_Frame(&display, MainWindow, {Width, Height}, [&](const auto& consume) {
        bool ready = false;
        const bool read = Read_Window_Frame([&](const auto& frame) {
            ++reads;
            const bool failing = reset && reads == 1;
            const bool fresh = !published.uploaded && !published.changes.previousRevision &&
                !display.presenter.Retains_Sprite_Scene() && !batch.capture.device;
            consume(frame);
            // Read back the old target too. Map completes this draw before
            // retiring the 11-on-12 device, with no outstanding draw to flush.
            if (loss == Removal::Present && reads == 1) ready = !fresh && Verify(expected, false);
            if (!failing) verified = fresh == upload && frame.pixels[1] == Background && Verify(expected, upload);
        });
        // The old frame has been drawn and unlocked, but DXGI has not presented it.
        if (loss == Removal::Present && reads == 1)
            removed = read && ready && expected && RemoveLocalDevice(*expected);
        if (loss == Removal::Raster && reads == 1) {
            // The new window between capture and submission. Revoke only
            // the fixture device, then inspect the full synchronous recovery.
            presenter.sourceReleased = read && !VisibleSurface->Is_Locked();
            removed = presenter.sourceReleased && Sprite_Raster_In_Flight() &&
                published.commands.empty() && expected && RemoveLocalDevice(*expected);
            battle.reset();
        }
        return read;
    });
    ID3D11Device* currentDevice{};
    ID3D11DeviceContext* currentContext{};
    CHECK(display.presenter.Get_Device(currentDevice, currentContext));
    const auto generation = RenderDevicePublication::Read().generation;
    if (loss != Removal::None) {
        std::printf("  draw=0x%08lX draw_then_present=0x%08lX retry=0x%08lX attempts=%u replacement=%p\n",
            static_cast<DWORD>(presenter.firstDraw), static_cast<DWORD>(presenter.firstResult),
            static_cast<DWORD>(presenter.lastResult), presenter.attempts, static_cast<void*>(currentDevice));
        // The runtime can diagnose removal at draw or at the following Present.
        CHECK(removed && !Sprite_Raster_In_Flight());
        CHECK((loss != Removal::Present && presenter.firstDraw == DXGI_ERROR_DEVICE_REMOVED) ||
            (loss != Removal::Redraw && presenter.firstDraw == S_OK));
        CHECK(presenter.firstResult == DXGI_ERROR_DEVICE_REMOVED && currentDevice != local->wrapped.Get());
        CHECK(local->wrapped->GetDeviceRemovedReason() == DXGI_ERROR_DEVICE_REMOVED);
    }
    CHECK(size.cx == Width && size.cy == Height && verified && !injectReset && reads == (reset ? 2u : 1u));
    CHECK(presenter.attempts == reads && presenter.lastResult == S_OK);
    CHECK(!VisibleSurface->Is_Locked() && currentDevice->GetDeviceRemovedReason() == S_OK &&
        generation && batch.capture.device == generation);
    CHECK(!reset || (previousDevice && generation != previousDevice));
    CHECK(display.window == MainWindow && !IsWindowVisible(MainWindow) && !display.recovery.rebuild &&
        !display.recovery.retryAt && display.lastFailure == S_OK && bool(display.hardware.next) == !expected);
    // The CPU capture query carries no COM pointer or context lease. WARP
    // can present the retained scene, but cannot authorize GPU capture.
    if (!local) {
        const auto eligible = expected ? generation : 0;
        CHECK(Game_Sprite_Capture_Device(false) == eligible && Game_Sprite_Capture_Device(true) == eligible);
        CHECK(batch.capture.device == generation && currentDevice->GetDeviceRemovedReason() == S_OK);
    }
    std::printf("  scene=%d mask=%d mismatches=0 mask_upload=%zu reads=%u\n", Count, Count, shroudUploadBytes, reads);
    return true;
}

enum class Retry { None, Raster, Composition, Resize };

bool DelayedSubtitle(Retry fail = Retry::None)
{
    if (!UseSealedFrame()) return true;
    stage = "detached-subtitle";
    BattlePresentScope battle(true);
    CHECK(battle.Local());
    auto& presenter = display.presenter;
    const auto before = display.overlays;
    unsigned short line[]{0xf800, 0x07e0, 0x001f};
    baseDirty.Invalidate(); // Exercise a fresh raster, not a retained redraw.
    const bool resize = fail == Retry::Resize;
    const bool retry = fail != Retry::None && !resize;
    const auto changeWidth = [](int w) {
        return SetWindowPos(MainWindow, nullptr, 0, 0, w, Height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    };
    const bool rejectRaster = fail == Retry::Raster;
    if (rejectRaster) {
        // A retained command bar for an unavailable revision is a real
        // MissingOutput failure. Replay must reattach it on the second borrow.
        CHECK(!published.bar && published.changes.previousRevision && presenter.Retains_Sprite_Scene());
        auto& bar = published.bar.emplace();
        bar.attached = false;
        bar.resident = true;
        bar.art.bounds = Rect(0, 0, 1, 1);
        published.changes.previousRevision ^= 1ull << 48;
    }
    presenter.rejectComposition = fail == Retry::Composition;
    presenter.inspectHud = true;
    presenter.sawHud = false;
    unsigned reads = 0;
    const auto* image = published.shroud.Source();
    bool staged = false, polling = false, blocked = false;
    const auto size = Present_Game_Frame(&display, MainWindow, {Width, Height}, [&](const auto& consume) {
        ++reads;
        presenter.sourceReleased = false;
        Set_Battle_Presentation({{Width, Height}, {Width, Height}, {0,0,Width,Height}, {0,0,Width,Height}});
        line[0] = retry && reads > 1 ? 0x001f : 0xf800;
        line[1] = 0x07e0;
        Set_Battle_Hud(line, sizeof(line), {0,0,2,1}, BattleHud::SubtitleSlot);
        const bool read = Read_Window_Frame([&](const auto& frame) {
            consume(frame);
            if (reads == 1) staged = VisibleSurface->Is_Locked() && Sprite_Raster_In_Flight() &&
                published.commands.empty() && image && published.shroud.Source() == image;
        });
        presenter.sourceReleased = read && !VisibleSurface->Is_Locked();
        if (reads == 1 && presenter.sourceReleased && Sprite_Raster_In_Flight()) {
            // A real second thread can poll the mouse between capture and
            // rasterization. A recursive paint must leave the lease intact.
            std::thread poll([&] { polling = bool(WindowPresentation::FrameMutex(DAT_00B78168)); });
            poll.join();
            bool nested = false;
            const bool borrowed = Read_Window_Frame([&](const auto&) { nested = true; });
            const SpritePresentScope guard(VisibleSurface);
            blocked = !borrowed && !nested && !guard;
        }
        // The producer is now entitled to reuse both the layer and its pixels.
        Set_Battle_Presentation();
        line[0] = line[1] = 0x001f;
        if (resize && reads == 1 && !changeWidth(Width + 1)) return false;
        return read;
    });
    presenter.inspectHud = false;
    if (resize) {
        CHECK(changeWidth(Width));
        CHECK(staged && presenter.sourceReleased && !Sprite_Raster_In_Flight());
        CHECK(!size.cx && !size.cy && reads == 1 && !presenter.sawHud && !presenter.Retains_Sprite_Scene());
        CHECK(display.overlays.retries == before.retries && display.overlays.composed == before.composed);
        std::puts("  PASS resize after source release cancels composition without stale retry");
        return true;
    }
    CHECK(staged && polling && blocked && !Sprite_Raster_In_Flight());
    CHECK(published.uploaded && published.commands.size() == 1 && published.shroud.Source());
    if (rejectRaster) {
        CHECK(published.bar && published.bar->attached && published.bar->resident);
        published.bar.reset();
    }
    CHECK(presenter.sourceReleased && size.cx == Width && size.cy == Height && presenter.sawHud);
    CHECK(!presenter.rejectComposition && display.overlays.fallback == before.fallback);
    CHECK(reads == 1u + retry && display.overlays.retries == before.retries + (fail == Retry::Composition));
    CHECK(display.overlays.rasterized == before.rasterized + !rejectRaster &&
        display.overlays.rasterRetries == before.rasterRetries + rejectRaster);
    CHECK(display.overlays.released == before.released + !retry && display.overlays.composed == before.composed + !retry);
    CHECK(display.overlays.copied == before.copied + (retry ? 0 : 4));
    std::puts(rejectRaster ? "  PASS missing raster output reattaches bar and reborrows once"
        : retry ? "  PASS composition failure reborrows the base once and preserves the sealed subtitle"
                : "  PASS primary and mouse released before world raster, recursive paint refused, subtitle preserved");
    return true;
}

bool AbortedRaster(bool revoke)
{
    if (!UseSealedFrame()) return true;
    stage = revoke ? "revoke-raster" : "abandon-raster";
    BattlePresentScope battle(true);
    CHECK(battle.Local());
    const auto before = display.overlays;
    const auto settings = Get_Bloom_Settings();
    baseDirty.Invalidate();
    unsigned reads = 0;
    bool staged = false;
    const auto size = Present_Game_Frame(&display, MainWindow, {Width, Height}, [&](const auto& consume) {
        ++reads;
        Set_Battle_Presentation({{Width, Height}, {Width, Height}, {0,0,Width,Height}, {0,0,Width,Height}});
        const bool read = Read_Window_Frame(consume);
        staged = read && Sprite_Raster_In_Flight() && !VisibleSurface->Is_Locked();
        Set_Battle_Presentation();
        if (revoke) {
            auto changed = settings;
            changed.enabled = !settings.enabled;
            Set_Bloom_Settings(changed);
        }
        return revoke && read; // Otherwise emulate an unsuccessful release after capture.
    });
    Set_Bloom_Settings(settings);
    CHECK(reads == 1 && staged && !Sprite_Raster_In_Flight() && !size.cx && !size.cy);
    CHECK(!published.uploaded && !published.changes.previousRevision &&
        published.commands.size() == 1 && published.shroud.Source());
    CHECK(display.presenter.lastResult == S_FALSE && display.overlays.rasterized == before.rasterized &&
        display.overlays.revoked == before.revoked + revoke && display.overlays.abandoned == before.abandoned + !revoke);
    std::puts(revoke ? "  PASS changed target discards pending raster and restores stream"
                     : "  PASS unsuccessful source release cancels raster and restores stream");
    return true;
}

bool CpuStartup()
{
    namespace Hud = YR::PerfHud;
    stage = "CPU startup";
    CHECK(SetEnvironmentVariableW(L"YR_X64_FRAME_COST", L"NUL"));
    MainWindow = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, Width, Height, nullptr, nullptr, nullptr, nullptr);
    CHECK(MainWindow);
    std::array<unsigned short, Count> pixels{};
    pixels[0] = 0xf800;
    for (auto mode : {RenderMode::CPU, RenderMode::Auto, RenderMode::GPU}) {
        const auto before = rejectedHardware;
        fault = mode == RenderMode::GPU ? Fault::Level10 : Fault::All;
        CHECK(Start_Game_Display(MainWindow, Width, Height, mode) == S_OK);
        CHECK(display.cpu.Active() && !Game_Menu_Enabled() && !Gpu_Movie_Enabled());
        CHECK((mode == RenderMode::CPU ? rejectedHardware == before : rejectedHardware > before) && !rejectedWarp);
        CHECK(!renderBudget.useGPU && !renderBudget.actualGPU && !RenderDevicePublication::Read().generation);
        Configure_Battle_Renderer(Width, Height);
        CHECK(!renderBudget.useGPU && !renderBudget.actualGPU && renderBudget.requested == mode);
        CHECK(renderBudget.profile.cpu > 0 && renderBudget.profile.gpu == 0);
        CHECK(RenderProbe::ConfigureCpu(Width, Height));
        CHECK(!Begin_Game_Page(PageType::Startup, Width, Height));
        Prepare_Game_Colors(true);
        Configure_Game_Colors(true);
        CHECK(!requestRgb888 && !PaletteBank888::Active() && display.colors.limit == ColorLimit::Software);
        auto borrow = [&](const WindowPresentation::FrameConsumer& consume) {
            consume({pixels.data(), Width, Height, Width * 2});
            return true;
        };
        const SIZE client{Width,Height};
        Hud::Reset();
        {
            Hud::BattleDraw draw;
            const auto canceled = Present_Game_Frame(&display, MainWindow, client, [&](const auto& consume) {
                borrow(consume);
                return false;
            });
            CHECK(!canceled.cx && !display.presented && Hud::presentation.stamp < 0);
            // A window resize can reenter the CPU paint before the source loan
            // returns. Only a paint for the new fit may unlock tactical input.
            const auto stale = Present_Game_Frame(&display, MainWindow, client, [&](const auto& consume) {
                const bool read = borrow(consume);
                Client_Size_Changed();
                return read;
            });
            CHECK(!stale.cx && !display.presented && !battleCapture.InputReady() && Hud::presentation.stamp < 0);
        }
        pixels[1] = 0x07e0;
        ScreenshotConsumer capture = [](const ScreenshotFrame& frame) {
            const auto* data = static_cast<const unsigned*>(frame.pixels);
            return frame.width == Width && frame.height == Height && data[0] == 0xffff0000 && data[1] == 0xff00ff00;
        };
        ScreenshotRequest request{capture};
        display.screenshot = &request;
        const auto size = Present_Game_Frame(&display, MainWindow, client, borrow);
        display.screenshot = nullptr;
        CHECK(size.cx == Width && size.cy == Height && request.completed && display.presented);
        CHECK(battleCapture.InputReady());
        CHECK(Hud::presentation.Take() < 0); // This repaint was outside a battle draw.
        std::int64_t first;
        FrameCost::Begin(1);
        {
            Hud::BattleDraw draw;
            CHECK(Present_Game_Frame(&display, MainWindow, client, borrow).cx == Width);
            first = Hud::presentation.stamp;
            CHECK(first >= 0);
            CHECK(Present_Game_Frame(&display, MainWindow, client, borrow).cx == Width);
            CHECK(Hud::presentation.stamp == first);
        }
        // The cost log counts both driver calls, even though the HUD counts
        // only the first successful submission within a single battle draw.
        CHECK(FrameCost::metrics[FrameCost::Presents] == 2 && !FrameCost::metrics[FrameCost::WarpPresents]);
        FrameCost::Finish();
        CHECK(Hud::Current() == Hud::Mode::Hidden);
        Hud::Cycle();
        Hud::Cycle();
        Hud::Cycle();
        Hud::Tick(60);
        CHECK(Hud::presentation.stamp < 0 && Hud::Read().rows == 6);
        CHECK(!std::wcscmp(Hud::Read().lines[5].text, L"CPU \u7ed8\u5236"));
        if (mode == RenderMode::CPU) {
            // Start with the real CPU present above. Advance 100 intervals
            // deterministically so the low percentile and FPS both warm up.
            for (int i = 1; i <= 100; ++i) {
                {
                    Hud::BattleDraw draw;
                    Hud::presentation.Submitted(first + i * 20000, true);
                }
                Hud::Tick(60);
            }
            const auto& panel = Hud::Read();
            CHECK(std::wcsstr(panel.lines[0].text, L"50.0") && std::wcsstr(panel.lines[1].text, L"50.0") &&
                std::wcsstr(panel.lines[2].text, L"50.0"));
            CHECK(!std::wcscmp(panel.lines[5].text, L"CPU \u7ed8\u5236"));
            Hud::Panel labels;
            const Hud::Load load{21,12,95,536870912};
            labels.UpdateLoad(load, L"adapter", false);
            CHECK(std::wcsstr(labels.lines[3].text, L"21.0%") && std::wcsstr(labels.lines[4].text, L"512.0 MiB"));
            CHECK(!std::wcscmp(labels.lines[5].text, L"CPU \u7ed8\u5236"));
            labels.UpdateLoad(load, L"adapter", true);
            CHECK(std::wcsstr(labels.lines[5].text, L"95.0%") && std::wcsstr(labels.lines[5].text, L"adapter"));
            std::puts("PASS CPU battle HUD: submission counts, FPS/AVG/1% Low, CPU label and GPU restore");
        }
        Hud::Cycle();
        Hud::Reset();
        std::printf("PASS startup %s -> CPU/%s, no GPU or WARP, canceled borrow, screenshot and restart\n",
            mode == RenderMode::CPU ? "manual" : mode == RenderMode::Auto ? "no hardware" : "feature level 10",
            display.cpu.Uses_DX9() ? "DX9" : "GDI");
        Stop_Game_Display();
        CHECK(!display.cpu.Active() && !display.window && !WindowPresentation::GameWindow.Is_Attached(MainWindow));
    }
    DestroyWindow(MainWindow);
    MainWindow = nullptr;
    return true;
}

bool RunRemoval(Removal loss, bool lowPower, const DXGI_ADAPTER_DESC1& expected, ABuffer& alpha)
{
    CHECK(SetEnvironmentVariableA("YR_X64_GPU_PREFERENCE", lowPower ? "power-saving" : "high-performance"));
    const HRESULT hr = Start_Game_Display(MainWindow, Width, Height);
    if (FAILED(local->setup)) {
        std::printf("11-on-12 setup failed 0x%08lX\n", static_cast<DWORD>(local->setup));
        return false;
    }
    CHECK(hr == S_OK && Publish(alpha));
    CHECK(Frame("11-on-12-initial", &expected, true));
    ID3D11Device* device{};
    ID3D11DeviceContext* context{};
    CHECK(display.presenter.Get_Device(device, context) && device == local->wrapped.Get() &&
        batch.capture.device == RenderDevicePublication::Read().generation);
    CHECK(Frame("11-on-12-retained", &expected, false));
    CHECK(Frame(loss == Removal::Redraw ? "remove-before-redraw" :
        loss == Removal::Raster ? "remove-before-raster" : "remove-before-present", &expected, true, loss));
    CHECK(Frame("replacement-retained", &expected, false));
    return true;
}

bool Run(const DXGI_ADAPTER_DESC1& high, const DXGI_ADAPTER_DESC1& low, ABuffer& alpha)
{
    CHECK(SetEnvironmentVariableA("YR_X64_GPU_PREFERENCE", "high-performance"));
    CHECK(Start_Game_Display(MainWindow, Width, Height) == S_OK);
    Prepare_Game_Colors(std::nullopt);
    Configure_Game_Colors(true);
    CHECK(requestRgb888 && display.colors.limit == ColorLimit::None && PaletteBank888::Active());
    Refresh_Game_Color_Output(MainWindow, true);
    CHECK(requestRgb888);
    CHECK(Publish(alpha));
    CHECK(Frame("initial", &high, true));
    CHECK(Frame("retained", &high, false));
    CHECK(DelayedSubtitle() && DelayedSubtitle(Retry::Raster) && DelayedSubtitle(Retry::Composition));
    CHECK(DelayedSubtitle(Retry::Resize) && DelayedSubtitle());
    CHECK(AbortedRaster(false) && DelayedSubtitle() && AbortedRaster(true) && DelayedSubtitle());

    CHECK(SetEnvironmentVariableA("YR_X64_GPU_PREFERENCE", "power-saving"));
    display.recovery.rebuild = true; // Application-requested replacement.
    CHECK(Frame("application-switch", &low, true));
    CHECK(DelayedSubtitle());
    CHECK(requestRgb888);

    CHECK(SetEnvironmentVariableA("YR_X64_GPU_PREFERENCE", "high-performance"));
    injectReset = true;
    CHECK(Frame("injected-reset", &high, true));

    fault = Fault::Hardware;
    injectReset = true;
    CHECK(Frame("injected-hardware-failure", nullptr, true));
    CHECK(DelayedSubtitle());
    CHECK(!requestRgb888 && display.colors.limit == ColorLimit::Software && PaletteBank888::Active());
    CHECK(rejectedHardware && !rejectedWarp && display.hardware.interval == 30000);
    const auto rejected = rejectedHardware;
    display.hardware.next = 1; // Advance only the fixture's deadline, not the clock.
    CHECK(Handle_Game_Present_Timer(MainWindow, presentTimer));
    CHECK(rejectedHardware == rejected + 1 && display.hardware.interval == 60000 && !display.recovery.rebuild);
    CHECK(Frame("failed-probe-retained-WARP", nullptr, false));

    fault = Fault::None;
    CHECK(SetEnvironmentVariableA("YR_X64_GPU_PREFERENCE", "power-saving"));
    display.hardware.next = 1;
    CHECK(Handle_Game_Present_Timer(MainWindow, presentTimer));
    CHECK(display.recovery.rebuild && !display.hardware.next);
    CHECK(Frame("probe-restored", &low, true));
    CHECK(requestRgb888 && display.colors.limit == ColorLimit::None);

    stage = "injected-all-failed";
    fault = Fault::All;
    display.recovery.rebuild = true;
    unsigned reads = 0;
    const auto unexpectedRead = [&](const auto&) {
        ++reads;
        return false;
    };
    const auto size = Present_Game_Frame(&display, MainWindow, {Width, Height}, unexpectedRead);
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    CHECK(!size.cx && !size.cy && !reads && rejectedHardware > rejected + 1 && rejectedWarp == 1 &&
        display.lastFailure == E_OUTOFMEMORY);
    CHECK(!display.hardware.next && display.recovery.rebuild && display.recovery.retryAt && display.recovery.delay == 500);
    CHECK(!display.presenter.Get_Device(device, context) && !display.presenter.Retains_Sprite_Scene() &&
        display.presenter.Redraw() == E_UNEXPECTED && !published.uploaded && !published.changes.previousRevision &&
        !batch.capture.device && !Game_Sprite_Capture_Device(false) && !Game_Sprite_Capture_Device(true) &&
        published.shroud.Source() && published.commands.size() == 1 && !VisibleSurface->Is_Locked());
    // Hold the deadline in the future so slow test hosts exercise the same guard.
    display.recovery.retryAt = UINT64_MAX;
    const auto delayed = Present_Game_Frame(&display, MainWindow, {Width, Height}, unexpectedRead);
    CHECK(!delayed.cx && !delayed.cy && !reads && rejectedWarp == 1 && display.recovery.retryAt == UINT64_MAX);
    display.recovery.retryAt = 1;
    const auto repeated = Present_Game_Frame(&display, MainWindow, {Width, Height}, unexpectedRead);
    CHECK(!repeated.cx && !repeated.cy && !reads && rejectedWarp == 2 &&
        display.recovery.rebuild && display.recovery.delay == 1000 &&
        !display.presenter.Get_Device(device, context) && !published.uploaded &&
        !published.changes.previousRevision && !batch.capture.device &&
        !Game_Sprite_Capture_Device(false) && !Game_Sprite_Capture_Device(true) &&
        published.shroud.Source() && published.commands.size() == 1);
    std::printf("%s rejectedHardware=%u rejectedWarp=%u device released, retry deferred, snapshot retained\n",
        stage, rejectedHardware, rejectedWarp);
    fault = Fault::None;
    CHECK(SetEnvironmentVariableA("YR_X64_GPU_PREFERENCE", "high-performance"));
    display.recovery.retryAt = 1;
    CHECK(Frame("retry-restored", &high, true));
    CHECK(display.recovery.delay == 250 && display.hardware.interval == 15000);
    CHECK(Frame("final-retained", &high, false));
    CHECK(requestRgb888);
    std::puts("PASS RGB888 hardware -> RGB565 WARP -> RGB888 hardware, retained scene checked pixel by pixel");
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc == 2 && !std::strcmp(argv[1], "--cpu-display")) return CpuStartup() ? 0 : 1;
    Removal loss = Removal::None;
    bool lowPower = false;
    if (argc != 1) {
        if (argc != 3) return 2;
        if (!std::strcmp(argv[1], "--remove-redraw")) loss = Removal::Redraw;
        else if (!std::strcmp(argv[1], "--remove-raster")) loss = Removal::Raster;
        else if (!std::strcmp(argv[1], "--remove-present")) loss = Removal::Present;
        else return 2;
        lowPower = !std::strcmp(argv[2], "power-saving");
        if (!lowPower && std::strcmp(argv[2], "high-performance")) return 2;
    }
    ComPtr<IDXGIFactory6> factory;
    DXGI_ADAPTER_DESC1 high{}, low{};
    HRESULT hr = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    if (SUCCEEDED(hr)) hr = Preferred(*factory.Get(), DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, high);
    if (SUCCEEDED(hr)) hr = Preferred(*factory.Get(), DXGI_GPU_PREFERENCE_MINIMUM_POWER, low);
    if (hr == E_NOINTERFACE || hr == DXGI_ERROR_NOT_FOUND) return 77;
    if (FAILED(hr)) {
        std::fprintf(stderr, "DXGI adapter query failed 0x%08lX\n", static_cast<DWORD>(hr));
        return 1;
    }
    const auto& expected = lowPower ? low : high;
    const auto flags = loss == Removal::None ? high.Flags | low.Flags : expected.Flags;
    if (((loss == Removal::None || lowPower) && SameAdapter(high, low)) ||
        (flags & (DXGI_ADAPTER_FLAG_REMOTE | DXGI_ADAPTER_FLAG_SOFTWARE))) return 77;
    SetEnvironmentVariableA("YR_X64_GPU_SPRITES", "1");
    SetEnvironmentVariableA("YR_X64_GPU_TERRAIN", "1");
    SetEnvironmentVariableA("YR_X64_GPU_SHROUD", "1");
    SetEnvironmentVariableA("YR_X64_GPU_SPRITE_TRACE", nullptr);
    SetEnvironmentVariableA("YR_X64_GPU_PATH_TRACE", nullptr);
    SetEnvironmentVariableA("YR_X64_STARTUP_TRACE", nullptr);
    std::unique_ptr<DSurface> surface(DSurface::Create_Memory_Surface(Width, Height));
    if (!surface) return 1;
    MainWindow = CreateWindowExW(0, L"STATIC", L"", WS_POPUP, 0, 0, Width, Height, nullptr, nullptr, nullptr, nullptr);
    if (!MainWindow) return 1;
    VisibleSurface = surface.get();
    surface->Set_As_Window_Surface();
    ABuffer alpha(Area);
    AlphaBuffer = &alpha;
    LocalDevice test;
    if (loss != Removal::None) local = &test;
    DAT_00B78168 = CreateMutexW(nullptr, FALSE, nullptr);
    if (!DAT_00B78168) return 1;
    const bool passed = local ? RunRemoval(loss, lowPower, expected, alpha) : Run(high, low, alpha);
    Stop_Game_Display();
    if (batch.capture.device || Game_Sprite_Capture_Device(false) || Game_Sprite_Capture_Device(true)) return 1;
    if (requestRgb888 || PaletteBank888::Active()) return 1;
    local = nullptr;
    published.commands.clear();
    published.shroud.Reset();
    Shroud_Reset(alpha, false);
    AlphaBuffer = nullptr;
    VisibleSurface = nullptr;
    surface.reset();
    CloseHandle(DAT_00B78168);
    DAT_00B78168 = nullptr;
    DestroyWindow(MainWindow);
    MainWindow = nullptr;
    if (test.setup == E_NOINTERFACE || test.setup == E_NOTIMPL || test.setup == DXGI_ERROR_UNSUPPORTED) return 77;
    if (!passed) return 1;
    if (loss != Removal::None)
        std::printf("PASS %s %s (runtime device removal, no physical removal).\n", argv[1], argv[2]);
    else
        std::puts("PASS dual adapter recovery in one hidden window (injected failures, no physical removal).");
    return 0;
}
