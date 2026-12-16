// SPDX-License-Identifier: GPL-3.0-or-later
#include "dx11_frame_renderer.h"
#include "gpu_path_trace.h"

#include <d3dcompiler.h>

#include <algorithm>
#include <bit>
#include <limits>
#include <utility>

namespace YR::Display {
namespace {

using Microsoft::WRL::ComPtr;

constexpr char FrameShader[] = R"(
#ifdef SPRITE_SCENE
StructuredBuffer<uint> packedScene : register(t0);
#else
Texture2D<float> frame : register(t0);
#endif
cbuffer FrameViewport : register(b0) {
    uint2 frameSize;
    uint2 viewportOrigin;
    uint2 viewportSize;
    uint2 logicalSize;
    uint2 worldOrigin;
    uint2 worldSize;
    uint2 sourceWorldSize;
    uint2 outside;
    uint2 cropOrigin;
    uint2 cropSize;
    uint shift;
    uint panelWidth;
    uint panelHeight;
#ifdef HUD_LAYER
    uint backdropOpacity;
#else
    uint smoothDownscale;
#endif
};
// A sliding steel insert. Texture coordinates follow the leading rail, so
// revealing another column never stretches the visible part of the plate.
float4 Steel(uint x, uint y) {
    uint edge = min(x, panelWidth - 1u - x);
    if (edge == 0u) return float4(16, 20, 29, 255) / 255.0;
    if (edge == 1u) return float4(158, 169, 186, 255) / 255.0;
    float scale = 168.0 / float(panelWidth);
    float u = edge * scale;
    float v = (y - min(y, panelHeight)) * scale;
    float row = v % 112.0;
    float seam = min(row, 112.0 - row);
    float grain = frac(floor(v) * 0.618 + floor(u * 0.08) * 0.071);
    float light = 0.15 + grain * 0.023 + 0.085 * saturate(1.0 - u / 65.0);
    if (u < 8.0) light = 0.22 + 0.42 * saturate(1.0 - abs(u - 4.0) / 3.0);
    else if (u < 10.0 || seam < 1.0) light = 0.045;
    else if (u < 11.0 || row < 2.0) light = 0.36;
    else if (u > 28.0 && u < 76.0 && abs(row - 56.0) < 12.0)
        light = (row % 6.0) < 3.0 ? 0.055 : 0.26;
    float2 bolt = float2(u - 17.0, seam - 8.0);
    if (dot(bolt, bolt) < 7.0) light = bolt.y < 0 ? 0.43 : 0.08;
    return float4(light * float3(0.87, 0.95, 1.10), 1);
}
struct Vertex {
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};
Vertex VS(uint id : SV_VertexID) {
    Vertex output;
    output.uv = float2((id << 1) & 2, id & 2);
    output.position = float4(output.uv.x * 2 - 1, 1 - output.uv.y * 2, 0, 1);
    return output;
}
uint LoadPixel(uint2 pixel) {
#ifdef SPRITE_SCENE
    return packedScene[pixel.y * frameSize.x + pixel.x];
#else
    return (uint)(frame.Load(int3(pixel, 0)) * 65535.0f + 0.5f);
#endif
}
float3 Unpack565(uint color) {
    uint red = (color >> 11) & 31u;
    uint green = (color >> 5) & 63u;
    uint blue = color & 31u;
    return float3((red << 3) | (red >> 2), (green << 2) | (green >> 4),
        (blue << 3) | (blue >> 2)) / 255.0f;
}
float4 PS(Vertex input) : SV_TARGET {
    // Match the exact pixel-center mapping used by UI cutouts and sprite
    // scenes. Hardware point samplers round differently near texel edges.
    uint2 pixel = uint2(input.position.xy) - viewportOrigin;
    if (any(logicalSize != viewportSize))
        pixel = ((pixel * 2u + 1u) * logicalSize) / (viewportSize * 2u);
#ifdef HUD_LAYER
    pixel -= worldOrigin;
    pixel.x -= cropOrigin.x;
    pixel.y += cropOrigin.y;
    if (any(pixel >= worldSize)) discard;
    uint color = LoadPixel(pixel);
    // Opt-in text layers rasterize onto black, so antialiased edges don't
    // pick up the magenta key. Ordinary keyed layers remain unchanged.
    if (backdropOpacity) {
        if (!color) return float4(0, 0, 0, float(backdropOpacity) / 100.0f);
    } else if (color == 0xf81fu) discard;
#else
    // Match both integer steps of pointer picking, including letterboxing.
    // The bottom bar and either sidebar are translated, never zoomed.
    [branch] if (worldSize.x != 0u) {
        uint2 p = pixel - worldOrigin;
        if (p.x < worldSize.x && pixel.y >= worldOrigin.y) {
            if (p.y < worldSize.y) {
                p.x += shift;
                [branch] if (p.x >= worldSize.x) return Steel(p.x - worldSize.x, p.y);
                uint2 source = cropOrigin + ((p * 2u + 1u) * cropSize) / (worldSize * 2u);
                if (any(source - outside / 2u >= sourceWorldSize - outside)) return float4(0, 0, 0, 1);
                [branch] if (smoothDownscale) {
                    // At most 2:1. Blend after unpacking RGB565 and keep all
                    // taps within the map and crop, including odd black bars.
                    uint2 lo = max(cropOrigin, outside / 2u);
                    uint2 hi = min(cropOrigin + cropSize, sourceWorldSize - outside + outside / 2u) - 1u;
                    float2 pos = clamp(float2(cropOrigin) + (float2(p) + 0.5f) *
                        float2(cropSize) / float2(worldSize) - 0.5f, float2(lo), float2(hi));
                    uint2 a = worldOrigin + uint2(pos);
                    uint2 b = min(a + 1u, worldOrigin + hi);
                    float2 f = frac(pos);
                    float3 top = lerp(Unpack565(LoadPixel(a)), Unpack565(LoadPixel(uint2(b.x, a.y))), f.x);
                    float3 bottom = lerp(Unpack565(LoadPixel(uint2(a.x, b.y))), Unpack565(LoadPixel(b)), f.x);
                    return float4(lerp(top, bottom, f.y), 1.0f);
                }
                pixel = worldOrigin + source;
            }
            else
                pixel.y = worldOrigin.y + sourceWorldSize.y + (p.y - worldSize.y);
        } else if (pixel.x >= worldOrigin.x + worldSize.x) {
            pixel.x += max(sourceWorldSize.x, worldSize.x) - worldSize.x;
        }
    }
    uint color = LoadPixel(pixel);
#endif
#ifdef HUD_LAYER
    // HUD texture dimensions come from worldSize, so frameSize.x is free.
    return float4(Unpack565(color), float(frameSize.x) / 1000.0f);
#else
    return float4(Unpack565(color), 1.0f);
#endif
}
)";

struct SceneViewportConstants {
    UINT sceneWidth;
    UINT sceneHeight;
    UINT left;
    UINT top;
    UINT width;
    UINT height;
    UINT logicalWidth, logicalHeight;
    UINT worldX, worldY;
    UINT worldWidth, worldHeight;
    UINT sourceWorldWidth, sourceWorldHeight;
    UINT outsideX, outsideY;
    UINT cropX, cropY, cropWidth, cropHeight;
    UINT shift, panelWidth, panelHeight, passOption; // HUD backdrop opacity or world downsampling
};

static_assert(sizeof(SceneViewportConstants) == 96);

HRESULT CompileShader(const char* entry, const char* target, ID3DBlob** shader)
{
    return D3DCompile(FrameShader, sizeof(FrameShader) - 1, "DX11 frame", nullptr, nullptr,
        entry, target, D3DCOMPILE_ENABLE_STRICTNESS, 0, shader, nullptr);
}

D3D11_VIEWPORT FitViewport(UINT width, UINT height, UINT sourceWidth, UINT sourceHeight)
{
    UINT scaledWidth = width;
    UINT scaledHeight = height;
    if (std::uint64_t(width) * sourceHeight > std::uint64_t(height) * sourceWidth) {
        scaledWidth = (std::max)(1u, static_cast<UINT>(std::uint64_t(height) * sourceWidth / sourceHeight));
    } else {
        scaledHeight = (std::max)(1u, static_cast<UINT>(std::uint64_t(width) * sourceHeight / sourceWidth));
    }
    return {float((width - scaledWidth) / 2), float((height - scaledHeight) / 2),
        float(scaledWidth), float(scaledHeight), 0.0f, 1.0f};
}

void PrepareDraw(ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
    UINT clientWidth, UINT clientHeight, UINT width, UINT height, const BattlePresentation& layout,
    ID3D11Buffer* dimensions, ID3D11VertexShader* vertex)
{
    const bool battle = layout.Matches(width, height);
    const UINT logicalWidth = battle ? UINT(layout.logical.cx) : width;
    const UINT logicalHeight = battle ? UINT(layout.logical.cy) : height;
    const auto viewport = FitViewport(clientWidth, clientHeight, logicalWidth, logicalHeight);
    SceneViewportConstants constants{width, height,
        UINT(viewport.TopLeftX), UINT(viewport.TopLeftY), UINT(viewport.Width), UINT(viewport.Height),
        logicalWidth, logicalHeight};
    if (battle) {
        const auto& d = layout.logicalWorld;
        const auto& s = layout.sourceWorld;
        constants.worldX = d.left;
        constants.worldY = d.top;
        constants.worldWidth = d.right - d.left;
        constants.worldHeight = d.bottom - d.top;
        if (layout.shift <= layout.panelWidth && layout.panelWidth < constants.worldWidth) {
            constants.shift = layout.shift;
            constants.panelWidth = layout.panelWidth;
            constants.panelHeight = layout.panelHeight;
        }
        constants.sourceWorldWidth = s.right - s.left;
        constants.sourceWorldHeight = s.bottom - s.top;
        constants.outsideX = layout.outside.cx;
        constants.outsideY = layout.outside.cy;
        const auto& crop = layout.crop;
        constants.cropX = crop.left;
        constants.cropY = crop.top;
        constants.cropWidth = crop.right ? crop.right - crop.left : constants.sourceWorldWidth;
        constants.cropHeight = crop.bottom ? crop.bottom - crop.top : constants.sourceWorldHeight;
        constants.passOption = layout.smoothDownscale && constants.cropWidth * 2 >= constants.worldWidth * 3;
    }
    context.UpdateSubresource(dimensions, 0, nullptr, &constants, 0, 0);
    constexpr float black[] = {0.0f, 0.0f, 0.0f, 1.0f};
    context.ClearRenderTargetView(&target, black);
    ID3D11RenderTargetView* output = &target;
    context.OMSetRenderTargets(1, &output, nullptr);
    context.RSSetViewports(1, &viewport);
    context.IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context.VSSetShader(vertex, nullptr, 0);
}

} // namespace

HRESULT Dx11FrameRenderer::Initialize(ID3D11Device& device)
{
    ComPtr<ID3DBlob> vertex;
    HRESULT result = CompileShader("VS", "vs_4_0", vertex.GetAddressOf());
    if (FAILED(result)) return result;
    result = device.CreateVertexShader(vertex->GetBufferPointer(), vertex->GetBufferSize(),
        nullptr, vertexShader.GetAddressOf());
    if (FAILED(result)) return result;

    ComPtr<ID3DBlob> pixel;
    result = CompileShader("PS", "ps_4_0", pixel.GetAddressOf());
    if (FAILED(result)) return result;
    result = device.CreatePixelShader(pixel->GetBufferPointer(), pixel->GetBufferSize(),
        nullptr, pixelShader.GetAddressOf());
    if (FAILED(result)) return result;

    constexpr D3D_SHADER_MACRO hudDefines[] = {{"HUD_LAYER", "1"}, {nullptr, nullptr}};
    result = D3DCompile(FrameShader, sizeof(FrameShader) - 1, "DX11 battle HUD",
        hudDefines, nullptr, "PS", "ps_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0,
        pixel.ReleaseAndGetAddressOf(), nullptr);
    if (FAILED(result)) return result;
    result = device.CreatePixelShader(pixel->GetBufferPointer(), pixel->GetBufferSize(),
        nullptr, hudShader.GetAddressOf());
    if (FAILED(result)) return result;

    D3D11_BLEND_DESC blend{};
    auto& rt = blend.RenderTarget[0];
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_SRC_ALPHA;
    rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ONE;
    rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    result = device.CreateBlendState(&blend, hudBlend.GetAddressOf());
    if (FAILED(result)) return result;

    D3D11_BUFFER_DESC viewportDesc{};
    viewportDesc.ByteWidth = sizeof(SceneViewportConstants);
    viewportDesc.Usage = D3D11_USAGE_DEFAULT;
    viewportDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    result = device.CreateBuffer(&viewportDesc, nullptr, spriteDimensions.GetAddressOf());
    if (FAILED(result)) return result;

    // The normal presenter supports feature level 10. The indexed scene shader
    // is optional, so failure here leaves the software frame presenter active.
    if (device.GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0) {
        ComPtr<ID3DBlob> spriteCode;
        ComPtr<ID3D11PixelShader> spriteShader;
        constexpr D3D_SHADER_MACRO spriteDefines[] = {{"SPRITE_SCENE", "1"}, {nullptr, nullptr}};
        if (SUCCEEDED(D3DCompile(FrameShader, sizeof(FrameShader) - 1, "DX11 sprite scene",
                spriteDefines, nullptr, "PS", "ps_5_0", D3DCOMPILE_ENABLE_STRICTNESS, 0,
                spriteCode.GetAddressOf(), nullptr))
            && SUCCEEDED(device.CreatePixelShader(spriteCode->GetBufferPointer(),
                spriteCode->GetBufferSize(), nullptr, spriteShader.GetAddressOf()))) {
            spritePixelShader = std::move(spriteShader);
        }
    }
    return S_OK;
}

HRESULT Dx11FrameRenderer::Upload(ID3D11Device& device, ID3D11DeviceContext& context,
    Rgb565FrameView frame, FrameDamage damage, UINT* uploadedPixels)
{
    if (uploadedPixels) *uploadedPixels = 0;
    const auto rowBytes = std::size_t(frame.width) * sizeof(std::uint16_t);
    if (!frame.pixels || !frame.width || !frame.height || frame.pitch < rowBytes
        || frame.width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION
        || frame.height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION
        || (frame.height > 1 && frame.pitch > ((std::numeric_limits<std::size_t>::max)() - rowBytes)
            / (frame.height - 1))) {
        return E_INVALIDARG;
    }

    const auto address = reinterpret_cast<std::uintptr_t>(frame.pixels);
    const bool resized = frameWidth != frame.width || frameHeight != frame.height;
    const bool replaced = resized || sourceAddress != address || sourcePitch != frame.pitch;
    if (!replaced && !damage.edges) {
        Trace_Gpu_Path("base", "redraw");
        return S_OK;
    }
    if (resized) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = frame.width;
        desc.Height = frame.height;
        desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_R16_UNORM;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;

        ComPtr<ID3D11Texture2D> texture;
        HRESULT result = device.CreateTexture2D(&desc, nullptr, texture.GetAddressOf());
        if (FAILED(result)) {
            // Clearing is optional. Retain the original upload-only path.
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            result = device.CreateTexture2D(&desc, nullptr, texture.ReleaseAndGetAddressOf());
            if (FAILED(result)) return result;
        }
        ComPtr<ID3D11ShaderResourceView> view;
        result = device.CreateShaderResourceView(texture.Get(), nullptr, view.GetAddressOf());
        if (FAILED(result)) return result;

        frameClear.Reset();
        if (desc.BindFlags & D3D11_BIND_RENDER_TARGET)
            device.CreateRenderTargetView(texture.Get(), nullptr, frameClear.GetAddressOf());
        frameTexture = std::move(texture);
        frameView = std::move(view);
        frameWidth = frame.width;
        frameHeight = frame.height;
    }

    // A previous draw may still bind this texture as an input.
    ID3D11ShaderResourceView* unbind = nullptr;
    context.PSSetShaderResources(0, 1, &unbind);
    const auto valid = [&](RECT r) {
        return r.left < r.right && r.top < r.bottom &&
            UINT(r.right) <= frame.width && UINT(r.bottom) <= frame.height;
    };
    const auto first = damage.First(), second = FrameDamage{damage.second}.First();
    // Validate both before writing either. A new or invalid base always
    // takes one complete transfer, independent of the pending rectangles.
    const bool partial = !replaced && valid(first) && (!damage.second || valid(second));
    const auto upload = [&](RECT r) {
        const D3D11_BOX box{UINT(r.left), UINT(r.top), 0, UINT(r.right), UINT(r.bottom), 1};
        const auto* source = static_cast<const std::byte*>(frame.pixels) +
            frame.pitch * box.top + sizeof(std::uint16_t) * box.left;
        const UINT bytes = (box.right - box.left) * sizeof(std::uint16_t);
        const auto pitch = box.bottom == box.top + 1 ? bytes : frame.pitch;
        if (pitch <= (std::numeric_limits<UINT>::max)()) {
            context.UpdateSubresource(frameTexture.Get(), 0, partial ? &box : nullptr, source, static_cast<UINT>(pitch), 0);
        } else {
            // The frame's size_t pitch can exceed the UINT accepted by D3D11.
            for (UINT y = box.top; y < box.bottom; ++y) {
                const D3D11_BOX row{box.left, y, 0, box.right, y + 1, 1};
                context.UpdateSubresource(frameTexture.Get(), 0, &row, source + pitch * (y - box.top), bytes, 0);
            }
        }
        return (box.right - box.left) * (box.bottom - box.top);
    };
    const bool clear = !replaced && frameClear && damage.Is_Black()
        && damage.edges == FrameDamage::Black(frame.width, frame.height).edges;
    UINT pixels = 0;
    if (clear) {
        constexpr float black[4]{};
        context.ClearRenderTargetView(frameClear.Get(), black);
    } else {
        pixels = upload(partial ? first : RECT{0, 0, LONG(frame.width), LONG(frame.height)});
        if (partial && damage.second) pixels += upload(second);
    }
    if (uploadedPixels) *uploadedPixels = pixels;
    const auto result = device.GetDeviceRemovedReason();
    sourceAddress = SUCCEEDED(result) ? address : 0;
    sourcePitch = frame.pitch;
    Trace_Gpu_Path("base", replaced ? "surface" : clear ? "clear" : partial ? "region" : "unknown",
        0, pixels, result);
    return result;
}

bool Dx11FrameRenderer::Draw(ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
    UINT width, UINT height, const BattlePresentation& layout) const
{
    if (!frameView || !width || !height) return false;

    PrepareDraw(context, target, width, height, frameWidth, frameHeight, layout, spriteDimensions.Get(), vertexShader.Get());
    context.PSSetShader(pixelShader.Get(), nullptr, 0);
    auto* input = frameView.Get();
    context.PSSetShaderResources(0, 1, &input);
    context.PSSetConstantBuffers(0, 1, spriteDimensions.GetAddressOf());
    context.Draw(3, 0);
    ID3D11Buffer* nullBuffer = nullptr;
    context.PSSetConstantBuffers(0, 1, &nullBuffer);
    return true;
}

bool Dx11FrameRenderer::Draw_Sprite_Scene(ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
    UINT clientWidth, UINT clientHeight, ID3D11ShaderResourceView& pixels,
    UINT sceneWidth, UINT sceneHeight, const BattlePresentation& layout) const
{
    if (!spritePixelShader || !spriteDimensions || !clientWidth || !clientHeight
        || !sceneWidth || !sceneHeight) return false;

    PrepareDraw(context, target, clientWidth, clientHeight, sceneWidth, sceneHeight, layout, spriteDimensions.Get(), vertexShader.Get());
    context.PSSetShader(spritePixelShader.Get(), nullptr, 0);
    context.PSSetConstantBuffers(0, 1, spriteDimensions.GetAddressOf());
    auto* input = &pixels;
    context.PSSetShaderResources(0, 1, &input);
    context.Draw(3, 0);

    // A subsequent sprite batch writes the same buffer as a compute UAV.
    ID3D11ShaderResourceView* nullView = nullptr;
    context.PSSetShaderResources(0, 1, &nullView);
    ID3D11Buffer* nullBuffer = nullptr;
    context.PSSetConstantBuffers(0, 1, &nullBuffer);
    return true;
}

HRESULT Dx11FrameRenderer::HudTexture::Update(ID3D11Device& device, ID3D11DeviceContext& context,
    const BattleHud::Layer& layer)
{
    if (revision == layer.revision) return S_OK;
    const RECT& rect = layer.bounds;
    const UINT w = rect.right - rect.left, h = rect.bottom - rect.top;
    if (w > width || h > height) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = (std::max)(width, (w + 63u) & ~63u);
        desc.Height = (std::max)(height, (h + 15u) & ~15u);
        desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_R16_UNORM;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        ComPtr<ID3D11Texture2D> next;
        HRESULT result = device.CreateTexture2D(&desc, nullptr, next.GetAddressOf());
        if (FAILED(result)) return result;
        ComPtr<ID3D11ShaderResourceView> nextView;
        result = device.CreateShaderResourceView(next.Get(), nullptr, nextView.GetAddressOf());
        if (FAILED(result)) return result;
        texture = std::move(next);
        view = std::move(nextView);
        width = desc.Width;
        height = desc.Height;
    }
    const D3D11_BOX box{0, 0, 0, w, h, 1};
    context.UpdateSubresource(texture.Get(), 0, &box, layer.data, layer.pitch, 0);
    revision = layer.revision;
    return S_OK;
}

HRESULT Dx11FrameRenderer::Draw_Battle_Hud(ID3D11Device& device, ID3D11DeviceContext& context,
    ID3D11RenderTargetView& target, UINT clientWidth, UINT clientHeight)
{
    if (!battleHud.mask || !clientWidth || !clientHeight) return S_FALSE;
    const SIZE logical = battlePresentation.logical;
    const auto fit = FitViewport(clientWidth, clientHeight, logical.cx, logical.cy);
    SceneViewportConstants constants{0, 0, UINT(fit.TopLeftX), UINT(fit.TopLeftY),
        UINT(fit.Width), UINT(fit.Height), UINT(logical.cx), UINT(logical.cy)};
    ID3D11RenderTargetView* output = &target;
    context.OMSetRenderTargets(1, &output, nullptr);
    context.OMSetBlendState(nullptr, nullptr, ~0u);
    context.RSSetState(nullptr);
    context.IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context.VSSetShader(vertexShader.Get(), nullptr, 0);
    context.PSSetShader(hudShader.Get(), nullptr, 0);
    context.PSSetConstantBuffers(0, 1, spriteDimensions.GetAddressOf());
    HRESULT status = S_OK;
    // Visit only published layers in painter order. Cursor-only redraws
    // reuse each texture. No full-screen layer or CPU resampling is needed.
    // Presentation overlays are below native messages and tooltips.
    constexpr int first = BattleHud::CinemaTopSlot;
    bool blending = false;
    for (unsigned mask = std::rotr(battleHud.mask, first); mask; mask &= mask - 1) {
        const unsigned index = (std::countr_zero(mask) + first) % 32u;
        const auto& layer = battleHud.layers[index];
        auto& cache = hudTextures[index];
        status = cache.Update(device, context, layer);
        if (FAILED(status)) break;
        const auto& r = layer.bounds;
        constants.worldX = r.left;
        constants.worldY = r.top;
        constants.worldWidth = r.right - r.left;
        constants.worldHeight = r.bottom - r.top;
        constants.cropX = index == BattleHud::DrawerSlot
            ? constants.worldWidth - (std::min)(constants.worldWidth, battlePresentation.drawerWidth) : 0;
        constants.cropY = index == BattleHud::RadarSlot ? battlePresentation.radarLift : 0;
        constants.passOption = layer.backdropOpacity;
        constants.sceneWidth = layer.opacity;
        if (blending != (layer.backdropOpacity || layer.opacity != 1000)) {
            blending = !blending;
            context.OMSetBlendState(blending ? hudBlend.Get() : nullptr, nullptr, ~0u);
        }
        context.UpdateSubresource(spriteDimensions.Get(), 0, nullptr, &constants, 0, 0);
        const UINT x = r.left * constants.width / logical.cx;
        const UINT y = r.top * constants.height / logical.cy;
        const UINT endX = (r.right * constants.width + logical.cx - 1) / logical.cx;
        const UINT endY = (r.bottom * constants.height + logical.cy - 1) / logical.cy;
        const D3D11_VIEWPORT clip{fit.TopLeftX + x, fit.TopLeftY + y, float(endX - x), float(endY - y), 0, 1};
        context.RSSetViewports(1, &clip);
        context.PSSetShaderResources(0, 1, cache.view.GetAddressOf());
        context.Draw(3, 0);
    }
    ID3D11ShaderResourceView* nullView = nullptr;
    context.PSSetShaderResources(0, 1, &nullView);
    ID3D11Buffer* nullBuffer = nullptr;
    context.PSSetConstantBuffers(0, 1, &nullBuffer);
    if (blending) context.OMSetBlendState(nullptr, nullptr, ~0u);
    return status;
}

} // namespace YR::Display
