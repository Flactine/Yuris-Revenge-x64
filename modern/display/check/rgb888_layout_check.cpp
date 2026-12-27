// SPDX-License-Identifier: GPL-3.0-or-later
// Standalone storage and output probe. rgb888_palette_check repeats it with
// rows from the engine's real ConvertClass and LightConvertClass.
#include "rgb888_layout_probe.h"
#include "../../palette_tint.h"
#include "palette.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <charconv>
#include <cstdio>
#include <cstring>

using Microsoft::WRL::ComPtr;
using namespace YR::Display;

// This fixture only uses the RGB888 entry points in the shared tint object.
extern "C" bool __cdecl Detect_MMX_Availability()
{
    return false;
}

int main(int argc, char** argv)
{
    bool pairOnly = false;
    D3D_DRIVER_TYPE driver = D3D_DRIVER_TYPE_WARP;
    ComPtr<IDXGIAdapter> adapter;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--pair-only"))
            pairOnly = true;
        else if (!std::strcmp(argv[i], "--hardware") && driver == D3D_DRIVER_TYPE_WARP)
            driver = D3D_DRIVER_TYPE_HARDWARE;
        else if (!std::strcmp(argv[i], "--adapter") && driver == D3D_DRIVER_TYPE_WARP && i + 1 < argc) {
            ++i;
            const auto end = argv[i] + std::strlen(argv[i]);
            unsigned index{};
            const auto parsed = std::from_chars(argv[i], end, index);
            if (parsed.ec != std::errc{} || parsed.ptr != end) return 2;
            ComPtr<IDXGIFactory> factory;
            if (FAILED(CreateDXGIFactory(IID_PPV_ARGS(&factory))) || FAILED(factory->EnumAdapters(index, &adapter)))
                return 77;
            driver = D3D_DRIVER_TYPE_UNKNOWN;
        } else {
            std::fputs("Usage: yr_rgb888_layout_check [--hardware | --adapter N] [--pair-only]\n", stderr);
            return 2;
        }
    }

    PaletteClass art;
    std::array<bool, 256> mask;
    mask.fill(true);
    for (int i = 0; i < 256; ++i) {
        const auto c = i < ProbeColors.size() ? ProbeColors[i] : RGB8{};
        art[i] = RGBClass(c.r, c.g, c.b);
    }
    std::array<BGRA8, 256> terrain, sprites;
    if (!RemapRow888(art, terrain, 0, 1)) return 1;
    TintRow888(art, sprites, 65536, 65536, 65536, 65536, mask);

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    constexpr D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;
    const auto hr = D3D11CreateDevice(adapter.Get(), driver, nullptr,
                                      D3D11_CREATE_DEVICE_SINGLETHREADED | D3D11_CREATE_DEVICE_BGRA_SUPPORT, &level,
                                      1, D3D11_SDK_VERSION, &device, nullptr, &context);
    if (FAILED(hr)) {
        std::fprintf(stderr, "D3D11CreateDevice failed: %08lx\n", static_cast<unsigned long>(hr));
        return driver == D3D_DRIVER_TYPE_WARP ? 1 : 77;
    }
    return CheckRgb888Layouts(device.Get(), context.Get(), terrain, sprites, pairOnly) ? 0 : 1;
}
