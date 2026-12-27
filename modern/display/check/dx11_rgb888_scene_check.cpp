// SPDX-License-Identifier: GPL-3.0-or-later
#include "rgb888_native_test.h"
#include "rgb888_fast_test.h"
#include "rgb888_pause_test.h"
#include "rgb888_chrono_test.h"
#include "rgb888_ordered_test.h"
#include "rgb888_screenshot_test.h"
#include "rgb888_effect_test.h"
#include "rgb888_overlay_test.h"
#include "rgb888_beam_test.h"
#include "rgb888_atlas_test.h"
#include "rgb888_warp_test.h"
#include "rgb888_layout_probe.h"
#include <charconv>

using namespace YR::Display;
using Microsoft::WRL::ComPtr;

int main(int argc, char** argv)
{
    D3D_DRIVER_TYPE driver = D3D_DRIVER_TYPE_WARP;
    ComPtr<IDXGIAdapter> adapter;
    if (argc == 3 && !std::strcmp(argv[1], "--adapter")) {
        unsigned index{};
        const auto end = argv[2] + std::strlen(argv[2]);
        const auto parsed = std::from_chars(argv[2], end, index);
        if (parsed.ec != std::errc{} || parsed.ptr != end) return 2;
        ComPtr<IDXGIFactory> factory;
        if (FAILED(CreateDXGIFactory(IID_PPV_ARGS(&factory))) || FAILED(factory->EnumAdapters(index, &adapter)))
            return 77;
        driver = D3D_DRIVER_TYPE_UNKNOWN;
    } else if (argc == 2 && !std::strcmp(argv[1], "hardware"))
        driver = D3D_DRIVER_TYPE_HARDWARE;
    else if (argc != 2 || std::strcmp(argv[1], "warp"))
        return 2;
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    constexpr D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    if (FAILED(D3D11CreateDevice(adapter.Get(), driver, nullptr,
                                 D3D11_CREATE_DEVICE_SINGLETHREADED | D3D11_CREATE_DEVICE_BGRA_SUPPORT, &level, 1,
                                 D3D11_SDK_VERSION, &device, nullptr, &ctx)))
        return driver == D3D_DRIVER_TYPE_WARP ? 1 : 77;
    std::array<unsigned short, 512> packed{};
    std::array<BGRA8, 512> ground{}, objects{};
    for (unsigned i = 0; i < packed.size(); ++i) {
        const auto index = i % 256;
        auto c = index < ProbeColors.size() ? ProbeColors[index] : RGB8{};
        if (i >= 256) c.r += 21;
        packed[i] = c.LegacyPixel<5, 6, 5>();
        ground[i] = BGRA8::Pack(c);
        objects[i] = BGRA8::Pack(c, index ? 255 : 0);
    }
    if (!SceneProbe888::Check(*device.Get(), *ctx.Get(), packed, ground, packed, objects)) return 1;
    if (!CheckScreenshotReadback(*device.Get(), *ctx.Get())) return 1;
    if (!SceneProbe888::CheckChrono888(*device.Get(), *ctx.Get())) return 1;
    if (!SceneProbe888::CheckOrdered(*device.Get(), *ctx.Get())) return 1;
    if (!SceneProbe888::CheckPause(*device.Get(), *ctx.Get())) return 1;
    if (!SceneProbe888::CheckNative(*device.Get(), *ctx.Get())) return 1;
    if (!SceneProbe888::CheckFastPaths(*device.Get(), *ctx.Get())) return 1;
    if (!SceneProbe888::CheckEffects(*device.Get(), *ctx.Get())) return 1;
    if (!SceneProbe888::CheckOverlays(*device.Get(), *ctx.Get())) return 1;
    if (!SceneProbe888::CheckBeams(*device.Get(), *ctx.Get())) return 1;
    if (!SceneProbe888::CheckAtlas(*device.Get(), *ctx.Get())) return 1;
    if (!SceneProbe888::CheckWarp(*device.Get(), *ctx.Get())) return 1;
    return FrameProbe888::Check(*device.Get(), *ctx.Get()) ? 0 : 1;
}
