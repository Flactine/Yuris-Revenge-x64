// SPDX-License-Identifier: GPL-3.0-or-later
#include "vxl_benchmark_gpu.h"
#include "dx11_presenter.h"
#include "render_pass.h"
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
#include "../game/frame_cost.h"
#include "../game/debug_log.h"
#include "render_probe.h"
#include "../game/performance_hud.h"
#include <chrono>
#endif

#include "dx11_frame_renderer.h"
#include "dx11_cursor.h"
#include "dx11_sprite_raster.h"
#include "scene_color.h"
#include "screenshot_readback.h"
#include "dx11_bloom.h"

#include <dxgi1_6.h>

#include <algorithm>
#include <new>
#include <optional>
#include <utility>

namespace YR::Display {
namespace {

using Microsoft::WRL::ComPtr;

HRESULT SubmitFrame(IDXGISwapChain& chain)
{
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    auto& sample = PerfHud::presentation;
    if (sample.drawing && sample.stamp < 0) {
        using namespace std::chrono;
        const auto start = duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
        const HRESULT status = chain.Present(1, 0);
#ifdef YR_ZEP_BENCHMARK
        YR_VXL_ADD(present_call_us, duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count() - start);
#endif
        sample.Submitted(start, status == S_OK);
        return status;
    }
#endif
    return chain.Present(1, 0);
}

HRESULT CreateDevice(IDXGIAdapter* adapter, bool warp, ID3D11Device** device, ID3D11DeviceContext** context)
{
    constexpr D3D_FEATURE_LEVEL levels[] = {
        D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0,
    };
    const auto kind = adapter ? D3D_DRIVER_TYPE_UNKNOWN
        : (warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE);
    return D3D11CreateDevice(adapter, kind, nullptr,
        D3D11_CREATE_DEVICE_SINGLETHREADED | D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        levels, static_cast<UINT>(sizeof(levels) / sizeof(*levels)), D3D11_SDK_VERSION,
        device, nullptr, context);
}

} // namespace

struct Dx11Presenter::State {
    HRESULT MakeTarget()
    {
        ComPtr<ID3D11Texture2D> backBuffer;
        const HRESULT result = swapChain->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf()));
        if (FAILED(result)) return result;
        return device->CreateRenderTargetView(backBuffer.Get(), nullptr, target.GetAddressOf());
    }

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain> swapChain;
    ComPtr<ID3D11RenderTargetView> target;
    Dx11FrameRenderer renderer;
    Dx11Cursor cursor;
    Dx11SpriteRaster spriteRaster;
    RenderDevicePublication publication;
    Dx11Bloom bloomProcessor;
    ID3D11ShaderResourceView* bloom = nullptr;
    RECT bloomWorld{};
    WaterView water{};
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    ColorStatus888 rasterColor = ColorStatus888::MissingTable;
    unsigned blockedMode = ~0u;
    unsigned colorSeen{}, colorSamples{}, highSamples{};
    void ReportColor(ColorStatus888 reason) noexcept
    {
        if (!requestRgb888 || !DebugLog::enabled) return;
        constexpr const char* names[] = {"pending", "indexed", "missing_table", "unsupported_batch",
            "budget", "allocation", "shader", "render_failed", "composite", "software"};
        static_assert(unsigned(ColorStatus888::Software)+1 == ARRAYSIZE(names));
        const auto flag = 1u << unsigned(reason);
        const bool high = reason == ColorStatus888::Ready;
        if (reason != ColorStatus888::Software) {
            ++colorSamples;
            highSamples += high;
        }
        // First observation per cause and a periodic coverage count. Never
        // write one line per frame when mixed scenes alternate formats.
        if ((colorSeen & flag) && (reason == ColorStatus888::Software || colorSamples % 600)) return;
        colorSeen |= flag;
        DebugLog::Write("scene-color: output=%s reason=%s mode=%d high=%u/%u",
            high ? "RGB888" : "RGB565", names[unsigned(reason)],
            reason == ColorStatus888::UnsupportedBatch || reason == ColorStatus888::MissingTable ?
                int(blockedMode) : -1, highSamples, colorSamples);
    }

    // Profile one scene in 17 (coprime with the 8/120 tick groups). One
    // outstanding triplet per device. Never flush or wait for the GPU.
    ComPtr<ID3D11Query> disjoint, start, finish;
    FrameCost::SceneSample sample{};
#ifdef YR_ZEP_BENCHMARK
    VxlBench::ProjectionTiming projectionTiming;
    VxlBench::SubmissionProgress progress;
    ComPtr<IDXGIAdapter3> memoryAdapter;
    unsigned memoryPhase{};

    void ObserveBenchmark()
    {
        const bool battle = PerfHud::presentation.drawing;
        progress.Observe(*device.Get(), *context.Get(), battle);
        // Per-process residency is sampled separately from reserved color
        // capacities. Older DXGI and unsupported segments report no sample.
        auto* sample = VxlBench::current;
        if (!battle || !sample || !memoryAdapter || memoryPhase++ % 31) return;
        DXGI_QUERY_VIDEO_MEMORY_INFO info{};
        if (SUCCEEDED(memoryAdapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &info))) {
            ++sample->video_local_samples;
            sample->video_local_bytes = (std::max)(sample->video_local_bytes, info.CurrentUsage);
        }
        if (SUCCEEDED(memoryAdapter->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &info))) {
            ++sample->video_shared_samples;
            sample->video_shared_bytes = (std::max)(sample->video_shared_bytes, info.CurrentUsage);
        }
    }
#endif
    bool reporting{}, profiling{};
    unsigned revision{};
    ComPtr<ID3D11Query> composite;
    unsigned cooldown = 0;
    bool pending = false;
    bool disabled = false;

    bool BeginTiming()
    {
        if ((!FrameCost::active && !renderBudget.observing) || disabled) return false;
        if (pending && cooldown <= 13) {
            constexpr auto flags = D3D11_ASYNC_GETDATA_DONOTFLUSH;
            D3D11_QUERY_DATA_TIMESTAMP_DISJOINT status{};
            const auto result = context->GetData(disjoint.Get(), &status, sizeof(status), flags);
            if (result == S_FALSE) return false;
            pending = false;
            UINT64 first{}, last{};
            if (result == S_OK && !status.Disjoint && status.Frequency &&
                context->GetData(start.Get(), &first, sizeof(first), flags) == S_OK &&
                context->GetData(finish.Get(), &last, sizeof(last), flags) == S_OK && last >= first) {
#ifdef YR_ZEP_BENCHMARK
                projectionTiming.Collect(first,last,status.Frequency);
#endif
                const double us = (last - first) * 1.0e6 / status.Frequency;
                if (reporting && FrameCost::active && us <= UINT_MAX) FrameCost::RecordScene(sample, static_cast<unsigned>(us));
                if (profiling && renderBudget.actualGPU && revision==renderBudget.revision &&
                    context->GetData(composite.Get(),&last,sizeof(last),flags)==S_OK && last>=first)
                    renderBudget.Sample(float((last-first)*1000.0/status.Frequency));
            }
        }
        if (cooldown) {
            --cooldown;
            return false;
        }
        if (!disjoint) {
            const D3D11_QUERY_DESC range{D3D11_QUERY_TIMESTAMP_DISJOINT, 0};
            const D3D11_QUERY_DESC stamp{D3D11_QUERY_TIMESTAMP, 0};
            if (FAILED(device->CreateQuery(&range, disjoint.GetAddressOf())) ||
                FAILED(device->CreateQuery(&stamp, start.GetAddressOf())) ||
                FAILED(device->CreateQuery(&stamp, finish.GetAddressOf()))) {
                disabled = true;
                return false;
            }
        }
        reporting=FrameCost::active;
        if (reporting) sample = FrameCost::CaptureScene();
        profiling=renderBudget.observing && renderBudget.actualGPU;
        revision=renderBudget.revision;
        if (profiling && !composite) {
            const D3D11_QUERY_DESC stamp{D3D11_QUERY_TIMESTAMP,0};
            if (FAILED(device->CreateQuery(&stamp,&composite))) profiling=false;
        }
        context->Begin(disjoint.Get());
        context->End(start.Get());
#ifdef YR_ZEP_BENCHMARK
        projectionTiming.Begin(context.Get());
#endif
        return true;
    }

    void EndTiming(bool rendered=false)
    {
        if (!rendered) context->End(finish.Get());
        if (profiling) context->End(composite.Get());
        profiling=profiling && rendered;
#ifdef YR_ZEP_BENCHMARK
        projectionTiming.End();
#endif
        context->End(disjoint.Get());
        pending = true;
        cooldown = profiling && !reporting ? 5 : 16;
    }
#endif
    ID3D11ShaderResourceView* scene = nullptr;
    ID3D11ShaderResourceView* scene888 = nullptr; // Borrowed for exactly the same lifetime as scene.
    UINT sceneWidth = 0;
    UINT sceneHeight = 0;
    UINT bufferWidth = 0;
    UINT bufferHeight = 0;
    bool minimized = false;
    bool software = false;
};

Dx11Presenter::Dx11Presenter() = default;
Dx11Presenter::~Dx11Presenter()
{
    Reset();
}

HRESULT Dx11Presenter::Initialize(HWND window, Dx11Driver driver, GpuPreference preference)
{
    if (!window || !IsWindow(window)) return E_INVALIDARG;
    RECT client{};
    if (!GetClientRect(window, &client)) {
        const DWORD error = GetLastError();
        return error ? HRESULT_FROM_WIN32(error) : E_FAIL;
    }

    // DXGI permits only one flip-model swap chain per HWND.
    Reset();
    if (driver == Dx11Driver::WarpOnly) return InitializeAdapter(window, client, nullptr, true);

    // Rank once at startup or device recovery. A hybrid laptop can drive
    // the monitor from the iGPU while rendering on a different adapter.
    ComPtr<IDXGIFactory6> factory;
    if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
        const auto order = preference == GpuPreference::MinimumPower
            ? DXGI_GPU_PREFERENCE_MINIMUM_POWER : DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE;
        for (UINT i = 0; ; ++i) {
            ComPtr<IDXGIAdapter1> adapter;
            if (FAILED(factory->EnumAdapterByGpuPreference(i, order, IID_PPV_ARGS(&adapter)))) break;
            DXGI_ADAPTER_DESC1 desc{};
            if (FAILED(adapter->GetDesc1(&desc)) || (desc.Flags & (DXGI_ADAPTER_FLAG_SOFTWARE | DXGI_ADAPTER_FLAG_REMOTE))) continue;
            if (SUCCEEDED(InitializeAdapter(window, client, adapter.Get(), false))) return S_OK;
        }
    }
    // Older systems may not expose IDXGIFactory6.
    const HRESULT hardware = InitializeAdapter(window, client, nullptr, false);
    if (SUCCEEDED(hardware) || driver == Dx11Driver::HardwareOnly) return hardware;
    return InitializeAdapter(window, client, nullptr, true);
}

HRESULT Dx11Presenter::InitializeAdapter(HWND window, RECT client, IDXGIAdapter* selected, bool warp)
{
    std::unique_ptr<State> next(new (std::nothrow) State);
    if (!next) return E_OUTOFMEMORY;
    HRESULT result = CreateDevice(selected, warp, next->device.GetAddressOf(), next->context.GetAddressOf());
    if (FAILED(result)) return result;
    next->software = warp;
    result = next->renderer.Initialize(*next->device.Get());
    if (FAILED(result)) return result;
    result = next->cursor.Initialize(*next->device.Get());
    if (FAILED(result)) return result;

    ComPtr<IDXGIDevice> dxgiDevice;
    result = next->device.As(&dxgiDevice);
    if (FAILED(result)) return result;
    ComPtr<IDXGIAdapter> adapter;
    result = dxgiDevice->GetAdapter(adapter.GetAddressOf());
    if (FAILED(result)) return result;
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11) && defined(YR_ZEP_BENCHMARK)
    adapter.As(&next->memoryAdapter);
#endif
    ComPtr<IDXGIFactory1> factory;
    result = adapter->GetParent(IID_PPV_ARGS(factory.GetAddressOf()));
    if (FAILED(result)) return result;

    next->bufferWidth = static_cast<UINT>((std::max)(1L, client.right));
    next->bufferHeight = static_cast<UINT>((std::max)(1L, client.bottom));
    next->minimized = client.right <= 0 || client.bottom <= 0 || IsIconic(window);
    DXGI_SWAP_CHAIN_DESC1 desc{};
    desc.Width = next->bufferWidth;
    desc.Height = next->bufferHeight;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.BufferCount = 2;
    desc.Scaling = DXGI_SCALING_STRETCH;
    desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    desc.AlphaMode = DXGI_ALPHA_MODE_IGNORE;

    // Ask for flip-discard first. DXGI 1.2 may support flip-sequential
    // only. The 1.1 path also covers partially updated Windows 7 systems
    // that expose Factory2 but cannot create a flip chain for this HWND.
    ComPtr<IDXGIFactory2> flip;
    if (SUCCEEDED(factory.As(&flip))) {
        ComPtr<IDXGISwapChain1> chain;
        for (auto effect : {DXGI_SWAP_EFFECT_FLIP_DISCARD, DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL}) {
            desc.SwapEffect=effect;
            result=flip->CreateSwapChainForHwnd(next->device.Get(),window,&desc,nullptr,nullptr,
                chain.ReleaseAndGetAddressOf());
            if (SUCCEEDED(result)) {
                next->swapChain=chain;
                break;
            }
            if (result!=DXGI_ERROR_INVALID_CALL && result!=DXGI_ERROR_UNSUPPORTED &&
                result!=E_INVALIDARG && result!=E_NOTIMPL && result!=E_NOINTERFACE) return result;
        }
    }
    if (!next->swapChain) {
        DXGI_SWAP_CHAIN_DESC legacy{};
        legacy.BufferDesc.Width=desc.Width;
        legacy.BufferDesc.Height=desc.Height;
        legacy.BufferDesc.Format=desc.Format;
        legacy.SampleDesc=desc.SampleDesc;
        legacy.BufferUsage=desc.BufferUsage;
        legacy.BufferCount=1;
        legacy.OutputWindow=window;
        legacy.Windowed=TRUE;
        legacy.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
        result=factory->CreateSwapChain(next->device.Get(),&legacy,next->swapChain.GetAddressOf());
        if (FAILED(result)) return result;
    }
    result = factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER);
    if (FAILED(result)) return result;
    result = next->MakeTarget();
    if (FAILED(result)) return result;
#ifdef YR_PRECOMPILED_RASTER
    // The settings can load after adapter creation. Prepare just the small
    // FL11 objects now. Optional effect failures can retry on first emission.
    if (next->device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0)
        next->bloomProcessor.Initialize(*next->device.Get());
#endif
    next->renderer.Allow_Upscale(allowUpscale);
    next->publication.Publish(next->device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0, warp);
    state = std::move(next);
    return S_OK;
}

HRESULT Dx11Presenter::Resize(std::uint32_t width, std::uint32_t height)
{
    if (!state) return E_UNEXPECTED;
    if (width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION) {
        return E_INVALIDARG;
    }
    state->minimized = !width || !height;
    if (state->minimized) return S_FALSE;

    if (width != state->bufferWidth || height != state->bufferHeight) {
        state->context->OMSetRenderTargets(0, nullptr, nullptr);
        state->target.Reset();
        const HRESULT result = state->swapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
        if (FAILED(result)) {
            state->MakeTarget();
            return result;
        }
        state->bufferWidth = width;
        state->bufferHeight = height;
    }
    return state->target ? S_OK : state->MakeTarget();
}

HRESULT Dx11Presenter::Submit(Rgb565FrameView frame, FrameDamage damage)
{
    if (!state) return E_UNEXPECTED;
    const HRESULT result = state->renderer.Upload(*state->device.Get(), *state->context.Get(), frame, damage);
    if (FAILED(result)) return result;
    state->scene = state->scene888 = nullptr;
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
#ifdef YR_ZEP_BENCHMARK
    if (PerfHud::presentation.drawing) YR_VXL_ADD(color_software, 1);
#endif
    state->ReportColor(ColorStatus888::Software);
#endif
    return Redraw();
}

HRESULT Dx11Presenter::Submit_Sprite_Scene(const SpriteRasterInput& scene, const SceneColors888* colors)
{
    if (!state) return E_UNEXPECTED;
    // A later software frame must include changes made during scene rendering.
    state->renderer.Invalidate_Base();
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    const bool timing = state->BeginTiming();
    FrameCost::Timer raster_cost(FrameCost::SceneRaster);
#endif
    RasterFailure failure;
    // Only opt-in batches attempt the extra plane. Bound allocations even if
    // the texture dimensions pass D3D validation on a low-memory device.
    std::optional<ColorOutput888> extra;
    if (colors && requestRgb888) extra.emplace(ColorOutput888{*colors, ColorOutput888::DefaultBudget});
    state->scene = state->spriteRaster.Render_Checked(*state->device.Get(), *state->context.Get(), scene, failure,
        extra ? &*extra : nullptr);
    state->scene888 = extra ? extra->view : nullptr;
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    state->rasterColor = extra ? extra->status : ColorStatus888::MissingTable;
    state->blockedMode = extra ? extra->rejectedMode : ~0u;
    if (!state->scene) state->ReportColor(ColorStatus888::RenderFailed);
#endif
    if (!state->scene) {
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
        raster_cost.Stop();
        if (timing) state->EndTiming();
#endif
        const HRESULT reason = state->device->GetDeviceRemovedReason();
        if (FAILED(reason)) return reason;
        if (failure == RasterFailure::MissingOutput) return MissingSpriteOutput;
        if (failure == RasterFailure::Allocation) return E_OUTOFMEMORY;
        return MAKE_HRESULT(SEVERITY_ERROR, FACILITY_ITF, 0x610 + static_cast<unsigned>(failure));
    }
    state->sceneWidth = scene.width;
    state->sceneHeight = scene.height;
    state->water = scene.water;
    state->water.enabled = state->spriteRaster.Has_Waves();
    const auto world = scene.planes.world;
    state->bloomWorld = {LONG(world.left), LONG(world.top), LONG(world.right), LONG(world.bottom)};
    auto* emission = state->spriteRaster.Emission_View();
    state->bloom = emission ? state->bloomProcessor.Build(*state->device.Get(), *state->context.Get(),
        *emission, scene.width, scene.height, state->bloomWorld, Get_Bloom_Settings(),
        state->spriteRaster.Emission_Bounds()) : nullptr;
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    raster_cost.Stop();
    if (timing) {
        state->context->End(state->finish.Get());
        const HRESULT result=Redraw();
        state->EndTiming(true);
        return result;
    }
#endif
    return Redraw();
}

void Dx11Presenter::Allow_Upscale(bool allow) noexcept
{
    allowUpscale = allow;
    if (state) state->renderer.Allow_Upscale(allow);
}

HRESULT Dx11Presenter::Submit_Page(ID3D11ShaderResourceView& pixels, SIZE logical,
    ID3D11ShaderResourceView* colors)
{
    if (!state || !deferredPresent || !state->target) return E_UNEXPECTED;
    // The borrowed page draws only into the back buffer. Keep both the
    // RGB565 texture and the retained tactical scene intact under it.
    // A page is a UI surface: never attach the retained world's lights,
    // water, SMAA or emission buffers. Retry its own compatible view.
    const auto draw = [&](ID3D11ShaderResourceView& view, FrameSceneColor format) {
        return state->renderer.Draw_Sprite_Scene(*state->context.Get(), *state->target.Get(),
            state->bufferWidth, state->bufferHeight, view, logical.cx, logical.cy,
            {}, nullptr, {}, 0, nullptr, 1, 0, nullptr, nullptr, {}, nullptr, {}, format);
    };
    if (!(colors && requestRgb888 && draw(*colors, FrameSceneColor::BGRA8)) && !draw(pixels, FrameSceneColor::RGB565)) return E_FAIL;
    const HRESULT result = state->device->GetDeviceRemovedReason();
    *deferredPresent = SUCCEEDED(result);
    return result;
}

HRESULT Dx11Presenter::Draw_Cursor(const CursorView& cursor, SIZE logical)
{
    if (!state || !deferredPresent || !*deferredPresent || !state->target) return E_UNEXPECTED;
    return state->cursor.Draw(*state->context.Get(), *state->target.Get(),
        {static_cast<LONG>(state->bufferWidth), static_cast<LONG>(state->bufferHeight)}, logical, cursor, allowUpscale);
}

HRESULT Dx11Presenter::Draw_Battle_Hud()
{
    if (!state || !deferredPresent || !*deferredPresent || !state->target) return E_UNEXPECTED;
    return state->renderer.Draw_Battle_Hud(*state->device.Get(), *state->context.Get(), *state->target.Get(),
        state->bufferWidth, state->bufferHeight);
}

bool Dx11Presenter::Capture_Screenshot(const ScreenshotConsumer& consume)
{
    if (!state || !deferredPresent || !*deferredPresent || state->minimized || !state->target) return false;
    ComPtr<ID3D11Resource> resource;
    state->target->GetResource(resource.GetAddressOf());
    ComPtr<ID3D11Texture2D> texture;
    if (FAILED(resource.As(&texture))) return false;
    return ReadScreenshotTexture(*state->device.Get(), *state->context.Get(), *texture.Get(), consume);
}

bool Dx11Presenter::Retains_Sprite_Scene() const noexcept
{
    return state && state->scene;
}

void Dx11Presenter::Update_Clouds(float time, float opacity) noexcept
{
    if (!state || !state->scene) return;
    state->water.cloudTime = time;
    state->water.surface.clouds = SurfaceSettings::Strength(opacity);
    state->water.surface.cloudEnabled = true;
}

bool Dx11Presenter::Uses_Warp() const noexcept
{
    return state && state->software;
}

HRESULT Dx11Presenter::Probe_Hardware() noexcept
{
    // Do not disturb the live software swap chain just to test availability.
    // Initialization still applies the user's adapter preference on success.
    ComPtr<ID3D11Device> candidate;
    ComPtr<ID3D11DeviceContext> immediate;
    const auto result = CreateDevice(nullptr, false, &candidate, &immediate);
    if (FAILED(result)) return result;
    return candidate->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0 ? S_OK : DXGI_ERROR_UNSUPPORTED;
}

HRESULT Dx11Presenter::Draw_Then_Present(const std::function<HRESULT()>& draw)
{
    if (!state || deferredPresent) return E_UNEXPECTED;

    const auto swapChain = state->swapChain;
    bool ready = false;
    {
        struct DeferPresent {
            bool*& pending;
            ~DeferPresent() { pending = nullptr; }
        } defer{deferredPresent};
        deferredPresent = &ready;

#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
        FrameCost::Timer submit_cost(FrameCost::Submit);
#endif
        const HRESULT result = draw();
        if (result != S_OK) return result;
    }
    if (!ready) return S_FALSE;
    if (!state || state->swapChain.Get() != swapChain.Get()) return E_UNEXPECTED;
    // The device can be lost during the draw or source unlock. Present
    // still reports a loss that occurs after this check.
    const HRESULT reason = state->device->GetDeviceRemovedReason();
    if (FAILED(reason)) return reason;
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
#ifdef YR_ZEP_BENCHMARK
    state->ObserveBenchmark();
#endif
    FrameCost::Add(FrameCost::Presents);
    if (FrameCost::active && Uses_Warp()) FrameCost::Add(FrameCost::WarpPresents);
    FrameCost::Timer present_cost(FrameCost::Present);
#endif
    return SubmitFrame(*swapChain.Get());
}

HRESULT Dx11Presenter::Redraw()
{
    if (!state) return E_UNEXPECTED;
    if (state->minimized) return S_FALSE;
    if (!state->target) return DXGI_ERROR_INVALID_CALL;
    // A retained scene may be redrawn without any prior device operation.
    // Avoid queuing work on a removed device for Reset to flush.
    // Draw_Then_Present checks again after the source is unlocked.
    if (deferredPresent) {
        *deferredPresent = false;
        const HRESULT reason = state->device->GetDeviceRemovedReason();
        if (FAILED(reason)) return reason;
    }
    if (state->scene) {
        const auto bloomSettings = Get_Bloom_Settings();
        auto* composite = state->spriteRaster.Extension_View();
        // Effects can change while the scene is retained. The high-precision
        // path declines unsupported composites before binding or clearing the
        // target. In that case display this submission's complete 565 result.
        const auto draw = [&](ID3D11ShaderResourceView& view, FrameSceneColor format) {
            auto* bloom = bloomSettings.enabled ? state->bloom : nullptr;
            return state->renderer.Draw_Sprite_Scene(*state->context.Get(), *state->target.Get(),
                state->bufferWidth, state->bufferHeight, view, state->sceneWidth, state->sceneHeight,
                Frame_Layout(), bloom, state->bloomWorld,
                bloom || format == FrameSceneColor::RGB565 ? bloomSettings.intensity : 0.f,
                state->spriteRaster.Emission_View(), bloomSettings.exposure, bloomSettings.debug,
                state->spriteRaster.Bloom_Visibility_View(), state->spriteRaster.Water_View(), state->water,
                state->spriteRaster.Reflection_View(), state->bloomProcessor.Composite_Bounds(), format);
        };
        auto* highScene = composite ? state->spriteRaster.Extension_High_View() : state->scene888;
        const bool high = highScene && requestRgb888 && draw(*highScene, FrameSceneColor::BGRA8);
        if (!high && !draw(composite ? *composite : *state->scene, FrameSceneColor::RGB565)) return E_FAIL;
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
#ifdef YR_ZEP_BENCHMARK
        // Count the view that survived composition. A requested mode or
        // successful raster by itself does not prove the image reached it.
        if (PerfHud::presentation.drawing) {
            YR_VXL_ADD(color_scene, 1);
            if (high) YR_VXL_ADD(color_high, 1);
        }
#endif
        state->ReportColor(state->scene888 && !high ? ColorStatus888::Composite : state->rasterColor);
#endif
    } else if (!state->renderer.Draw(*state->context.Get(), *state->target.Get(),
                   state->bufferWidth, state->bufferHeight, Frame_Layout())) {
        return S_FALSE;
    }
    if (deferredPresent) {
        *deferredPresent = true;
        return S_OK;
    }
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
#ifdef YR_ZEP_BENCHMARK
    state->ObserveBenchmark();
#endif
    FrameCost::Add(FrameCost::Presents);
    if (FrameCost::active && Uses_Warp()) FrameCost::Add(FrameCost::WarpPresents);
    FrameCost::Timer present_cost(FrameCost::Present);
#endif
    return SubmitFrame(*state->swapChain.Get());
}

#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
bool Dx11Presenter::Calibrate(unsigned width,unsigned height)
{
    return state && RenderProbe::Configure(*state->device.Get(),*state->context.Get(),state->renderer,
        width,height,state->software);
}
#endif

bool Dx11Presenter::Get_Device(ID3D11Device*& device, ID3D11DeviceContext*& context) const noexcept
{
    device = state ? state->device.Get() : nullptr;
    context = state ? state->context.Get() : nullptr;
    return device && context;
}

void Dx11Presenter::Reset() noexcept
{
    if (!state) return;
    // Flush deferred destruction so a new flip-model chain can use this HWND.
    state->context->ClearState();
    state->target.Reset();
    state->swapChain.Reset();
    state->context->Flush();
    state.reset();
}

} // namespace YR::Display
