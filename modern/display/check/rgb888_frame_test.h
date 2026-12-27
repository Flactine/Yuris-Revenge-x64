// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../dx11_frame_renderer.h"
#include "../pixel_color.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <span>
#include <vector>

namespace YR::Display::FrameProbe888 {
using Microsoft::WRL::ComPtr;

// This probe calls the production renderer and its public compiled shader
// programs. It owns no window and deliberately replaces the context's state.
inline bool Require(bool ok, const char* message)
{
    if (!ok) std::fprintf(stderr, "RGB888 frame: %s\n", message);
    return ok;
}

struct Effects {
    WaterView camera{};
    ID3D11ShaderResourceView* water{};
    ID3D11ShaderResourceView* reflections{};
};

inline bool Output(ID3D11Device& device, ID3D11DeviceContext& ctx, Dx11FrameRenderer& renderer,
                   ID3D11ShaderResourceView& source, UINT sourceWidth, UINT sourceHeight,
                   std::span<const unsigned> expected, UINT outputWidth, UINT outputHeight, FrameSceneColor format,
                   bool smooth = false, const Effects& effects = {}, unsigned tolerance = 0)
{
    D3D11_TEXTURE2D_DESC d{};
    d.Width = outputWidth;
    d.Height = outputHeight;
    d.ArraySize = d.MipLevels = d.SampleDesc.Count = 1;
    d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    d.BindFlags = D3D11_BIND_RENDER_TARGET;
    ComPtr<ID3D11Texture2D> target, read;
    ComPtr<ID3D11RenderTargetView> view;
    if (!Require(SUCCEEDED(device.CreateTexture2D(&d, nullptr, &target)) &&
                     SUCCEEDED(device.CreateRenderTargetView(target.Get(), nullptr, &view)),
                 "create output"))
        return false;
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    if (!Require(SUCCEEDED(device.CreateTexture2D(&d, nullptr, &read)), "create readback")) return false;
    ctx.OMSetBlendState(nullptr, nullptr, ~0u);
    ctx.RSSetState(nullptr);
    ctx.GSSetShader(nullptr, nullptr, 0);
    BattlePresentation layout{};
    if (smooth) {
        layout.source = {LONG(sourceWidth), LONG(sourceHeight)};
        layout.logical = {LONG(outputWidth), LONG(outputHeight)};
        layout.sourceWorld = {0, 0, LONG(sourceWidth), LONG(sourceHeight)};
        layout.logicalWorld = {0, 0, LONG(outputWidth), LONG(outputHeight)};
        layout.smoothDownscale = true;
    }
    const RECT world{0, 0, LONG(sourceWidth), LONG(sourceHeight)};
    const bool drawn = renderer.Draw_Sprite_Scene(ctx, *view.Get(), outputWidth, outputHeight, source, sourceWidth,
                                                  sourceHeight, layout, nullptr, world, 0, nullptr, 1, 0, nullptr,
                                                  effects.water, effects.camera, effects.reflections, {}, format);
    if (!Require(drawn, "draw acceptance")) return false;
    ID3D11RenderTargetView* unbind = nullptr;
    ctx.OMSetRenderTargets(1, &unbind, nullptr);
    ctx.CopyResource(read.Get(), target.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (!Require(SUCCEEDED(ctx.Map(read.Get(), 0, D3D11_MAP_READ, 0, &mapped)), "map output")) return false;
    bool ok = true;
    for (UINT y = 0; y < outputHeight && ok; ++y) {
        const auto* row =
            reinterpret_cast<const unsigned*>(static_cast<const unsigned char*>(mapped.pData) + y * mapped.RowPitch);
        for (UINT x = 0; x < outputWidth; ++x) {
            const unsigned wanted = expected[y * outputWidth + x];
            bool equal = row[x] == wanted;
            if (smooth || tolerance) {
                equal = (row[x] >> 24) == 255;
                // Filtering occurs in floating point and UNORM conversion may
                // choose either neighbor at an exact half-channel boundary.
                for (unsigned shift : {0u, 8u, 16u}) {
                    const int delta = int((row[x] >> shift) & 255u) - int((wanted >> shift) & 255u);
                    const int limit = int(smooth ? (std::max)(1u, tolerance) : tolerance);
                    equal = equal && delta >= -limit && delta <= limit;
                }
            }
            if (!equal) {
                std::fprintf(stderr, "RGB888 frame %s %ux%u at %u,%u: %08x vs %08x\n",
                             format == FrameSceneColor::BGRA8 ? "BGRA8" : "565", outputWidth, outputHeight, x, y,
                             row[x], wanted);
                ok = false;
                break;
            }
        }
    }
    ctx.Unmap(read.Get(), 0);
    return ok;
}

// Check an actual rasterizer SRV against independently supplied BGRA8 pixels.
// Scene alpha is already resolved: final frame output is always opaque.
inline bool CheckScene(ID3D11Device& device, ID3D11DeviceContext& ctx, ID3D11ShaderResourceView& source, UINT width,
                       UINT height, std::span<const BGRA8> expected)
{
    if (!Require(width && height && expected.size() == std::size_t(width) * height, "scene dimensions")) return false;
    Dx11FrameRenderer renderer;
    if (!Require(SUCCEEDED(renderer.Initialize(device)), "renderer initialization")) return false;
    std::vector<unsigned> native(expected.size()), enlarged(expected.size() * 4);
    for (UINT y = 0; y < height; ++y) {
        for (UINT x = 0; x < width; ++x) {
            const unsigned c = expected[y * width + x].word | 0xff000000u;
            native[y * width + x] = c;
            for (UINT dy = 0; dy < 2; ++dy)
                for (UINT dx = 0; dx < 2; ++dx) enlarged[(y * 2 + dy) * width * 2 + x * 2 + dx] = c;
        }
    }
    if (!Output(device, ctx, renderer, source, width, height, native, width, height, FrameSceneColor::BGRA8) ||
        !Output(device, ctx, renderer, source, width, height, enlarged, width * 2, height * 2,
                FrameSceneColor::BGRA8))
        return false;
    // Non-neutral day/night tint through the real composition pass. The red
    // multiplier stays at 255, preserving adjacent low-bit source reds.
    Effects daylight;
    daylight.camera.daylight = 0xfffe80u;
    std::vector<unsigned> tinted(native.size());
    for (std::size_t i = 0; i < native.size(); ++i) {
        unsigned result = 0xff000000u;
        for (unsigned shift : {0u, 8u, 16u}) {
            const unsigned gain = (daylight.camera.daylight >> shift) & 255u;
            result |= ((((native[i] >> shift) & 255u) * gain + 127) / 255) << shift;
        }
        tinted[i] = result;
    }
    if (!Output(device, ctx, renderer, source, width, height, tinted, width, height, FrameSceneColor::BGRA8, false,
                daylight))
        return false;
    if (width >= 2 && height >= 2 && !(width & 1) && !(height & 1)) {
        std::vector<unsigned> half(expected.size() / 4);
        for (UINT y = 0; y < height / 2; ++y) {
            for (UINT x = 0; x < width / 2; ++x) {
                unsigned c = 0xff000000u;
                for (unsigned shift : {0u, 8u, 16u}) {
                    unsigned sum = 0;
                    for (UINT dy = 0; dy < 2; ++dy)
                        for (UINT dx = 0; dx < 2; ++dx)
                            sum += (expected[(y * 2 + dy) * width + x * 2 + dx].word >> shift) & 255u;
                    c |= ((sum + 2) / 4) << shift;
                }
                half[y * (width / 2) + x] = c;
            }
        }
        if (!Output(device, ctx, renderer, source, width, height, half, width / 2, height / 2, FrameSceneColor::BGRA8,
                    true))
            return false;
    }
    return true;
}

// A zero-wave wall reflection is analytic: it exercises the source reread
// and both WallNeighbor rereads without reproducing the procedural wave noise.
// Source colors are exactly displayable in 565, so both formats share the
// independently computed target. One-channel tolerance covers float/UNORM
// rounding only; direct color and day/night tests remain exact.
inline bool CheckReflection(ID3D11Device& device, ID3D11DeviceContext& ctx, Dx11FrameRenderer& renderer)
{
    constexpr std::array<unsigned, 8> scene{0xffff0000u, 0xff00ff00u, 0xff0000ffu, 0xffffffffu,
                                            0xff00ffffu, 0xff00ffffu, 0xff00ffffu, 0xff00ffffu};
    constexpr std::array<unsigned, 8> tags{(33u << 16) | 2u, (33u << 16) | 2u, (33u << 16) | 2u, (33u << 16) | 2u,
                                           0x80008080u,      0x80008080u,      0x80008080u,      0x80008080u};
    constexpr std::array<unsigned, 8> reflectedRows{0, 0, 0, 0, 1, 1, 1, 1};
    const auto make = [&](std::span<const unsigned> data, ComPtr<ID3D11ShaderResourceView>& view) {
        D3D11_BUFFER_DESC d{};
        d.ByteWidth = UINT(data.size_bytes());
        d.Usage = D3D11_USAGE_IMMUTABLE;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        d.StructureByteStride = 4;
        D3D11_SUBRESOURCE_DATA input{data.data()};
        ComPtr<ID3D11Buffer> buffer;
        return SUCCEEDED(device.CreateBuffer(&d, &input, &buffer)) &&
               SUCCEEDED(device.CreateShaderResourceView(buffer.Get(), nullptr, &view));
    };
    ComPtr<ID3D11ShaderResourceView> material, rows;
    if (!Require(make(tags, material) && make(reflectedRows, rows), "reflection planes")) return false;
    Effects effects;
    effects.camera.enabled = true;
    effects.camera.waves = 0;
    effects.camera.reflection = 1;
    effects.water = material.Get();
    effects.reflections = rows.Get();
    auto expected = scene;
    constexpr double t = (32.0 - 28.0) / (132.0 - 28.0);
    constexpr double fade = 1 - t * t * (3 - 2 * t);
    constexpr double scale[]{.97, .87, .78}; // B,G,R order.
    for (unsigned x = 0; x < 4; ++x) {
        unsigned pixel = 0xff000000u;
        const unsigned left = x ? x - 1 : x, right = x < 3 ? x + 1 : x;
        for (unsigned channel = 0; channel < 3; ++channel) {
            const unsigned shift = channel * 8;
            const auto get = [&](unsigned i) { return double((scene[i] >> shift) & 255u); };
            const double blurred = .75 * get(x) + .125 * (get(left) + get(right));
            const double value = get(x + 4) * (1 - fade) + blurred * scale[channel] * fade;
            pixel |= unsigned(std::lround(value)) << shift;
        }
        expected[x + 4] = pixel;
    }
    for (const auto format : {FrameSceneColor::RGB565, FrameSceneColor::BGRA8}) {
        auto sourceWords = scene;
        if (format == FrameSceneColor::RGB565) {
            for (unsigned i = 0; i < sourceWords.size(); ++i) {
                const auto c = BGRA8{sourceWords[i]}.Color();
                sourceWords[i] = (0x1234u << 16) | c.LegacyPixel<5, 6, 5>();
            }
        }
        ComPtr<ID3D11ShaderResourceView> source;
        if (!Require(make(sourceWords, source), "reflection source") ||
            !Output(device, ctx, renderer, *source.Get(), 4, 2, expected, 4, 2, format, false, effects, 1))
            return false;
        // Missing reflection rows keeps ordinary water instead of sampling a
        // null secondary input. This is the established production fallback.
        effects.reflections = nullptr;
        if (!Output(device, ctx, renderer, *source.Get(), 4, 2, scene, 4, 2, format, false, effects)) return false;
        effects.reflections = rows.Get();
    }
    return true;
}

// Standalone low-bit and legacy-565 compatibility vectors, through real t0
// structured SRVs and BGRA8 render targets, not a duplicated test shader.
inline bool Check(ID3D11Device& device, ID3D11DeviceContext& ctx)
{
    constexpr std::array<BGRA8, 8> colors{{{0xff102808u},
                                           {0xff112909u},
                                           {0xff000000u},
                                           {0x00000000u},
                                           {0xfffd0109u},
                                           {0xff03fb07u},
                                           {0xff0709fdu},
                                           {0xffffffffu}}};
    const auto make = [&](const void* data, ComPtr<ID3D11Buffer>& buffer, ComPtr<ID3D11ShaderResourceView>& srv) {
        D3D11_BUFFER_DESC d{};
        d.ByteWidth = sizeof(colors);
        d.Usage = D3D11_USAGE_IMMUTABLE;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        d.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        d.StructureByteStride = 4;
        D3D11_SUBRESOURCE_DATA input{data};
        return SUCCEEDED(device.CreateBuffer(&d, &input, &buffer)) &&
               SUCCEEDED(device.CreateShaderResourceView(buffer.Get(), nullptr, &srv));
    };
    ComPtr<ID3D11Buffer> buffer;
    ComPtr<ID3D11ShaderResourceView> source;
    if (!Require(make(colors.data(), buffer, source), "create BGRA8 scene") ||
        !CheckScene(device, ctx, *source.Get(), 4, 2, colors))
        return false;
    std::array<unsigned, 8> packed{}, displayed{};
    for (unsigned i = 0; i < colors.size(); ++i) {
        // The upper half is legacy depth, not alpha or a second color.
        const auto c = colors[i].Color();
        const unsigned pixel = ((unsigned(c.r) >> 3) << 11) | ((unsigned(c.g) >> 2) << 5) | (unsigned(c.b) >> 3);
        packed[i] = (0x1234u << 16) | pixel;
        const unsigned r = (pixel >> 11) & 31u, g = (pixel >> 5) & 63u, b = pixel & 31u;
        displayed[i] =
            0xff000000u | (((r << 3) | (r >> 2)) << 16) | (((g << 2) | (g >> 4)) << 8) | ((b << 3) | (b >> 2));
    }
    source.Reset();
    buffer.Reset();
    if (!Require(make(packed.data(), buffer, source), "create 565 scene")) return false;
    Dx11FrameRenderer renderer;
    if (!Require(SUCCEEDED(renderer.Initialize(device)), "legacy renderer initialization") ||
        !Output(device, ctx, renderer, *source.Get(), 4, 2, displayed, 4, 2, FrameSceneColor::RGB565))
        return false;
    if (!CheckReflection(device, ctx, renderer)) return false;
    std::puts("PASS production frame SRV -> BGRA8: 565 compatibility, RGB888 low bits, opaque output, 2x/smooth "
              "scaling, daylight and reflection sampling");
    return true;
}
} // namespace YR::Display::FrameProbe888
