// SPDX-License-Identifier: GPL-3.0-or-later
#include "vxl_benchmark.h"
#include "vxl_benchmark_gpu.h"
#include "dx11_frame_renderer.h"
#include "gpu_path_trace.h"

#include <d3dcompiler.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <limits>
#include <utility>
#include "dx11_smaa.inc"

namespace YR::Display {
namespace {

using Microsoft::WRL::ComPtr;

constexpr char FrameShader[] =
#include "dx11_bloom_color_shader.inc"
R"(
#ifdef SPRITE_SCENE
StructuredBuffer<uint> packedScene : register(t0);
Texture2D<float4> bloomImage : register(t1);
)"
#include "dx11_emission_shader.inc"
R"(
StructuredBuffer<uint2> emissionMask : register(t2);
Texture2D<uint> bloomVisibility : register(t3);
StructuredBuffer<uint> waterPlane : register(t4);
Texture2D<float4> groundField : register(t5);
StructuredBuffer<uint> reflectionRows : register(t6);
SamplerState groundWrap : register(s0);
SamplerState bloomClamp : register(s1);
cbuffer BloomParameters : register(b1) {
    uint4 bloomWorld;
    float bloomIntensity; float bloomExposure; uint bloomDebug; uint bloomEnabled;
    uint hasBloomVisibility; uint waterEnabled; int2 waterOrigin;
    float waterTime; float waveStrength; float reflectionStrength; uint daylight;
    float relief; float occlusion; float cloudStrength; float cloudTime;
    float2 sunRay; float sunlight; float pad;
};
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
    uint2 imageOrigin;
    uint2 imageSize;
    int2 shake;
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
)"
#include "dx11_water_shader.inc"
R"(
#ifdef SPRITE_SCENE
// Count material boundaries only. Cleared tags (sprites, shroud) and
// reflection sources must not create a light halo around moving objects.
float FlatNeighbours(uint2 at, uint2 radius) {
    uint2 lo = max(at, bloomWorld.xy + radius) - radius;
    uint2 hi = min(at + radius, bloomWorld.zw - 1u);
    uint4 i = uint4(lo.x,hi.x,at.x,at.x) + frameSize.x * uint4(at.y,at.y,lo.y,hi.y);
    uint4 tags = uint4(waterPlane[i.x],waterPlane[i.y],waterPlane[i.z],waterPlane[i.w]);
    bool4 flat = ((tags & 0xe0010000u) == 0x20000000u) | ((tags & 0xc0000000u) != 0u);
    return dot(float4(flat),float4(1,1,1,1));
}
float3 SurfaceDetail(float3 color, float2 pixel, uint2 at, uint tag) {
    // Undo the 30 degree projection. Camera movement and zoom cannot
    // slide the relief under the map. Apply before emissive light.
    float2 world = (pixel + float2(waterOrigin)) * float2(1,2);
    [branch] if (relief > 0 || occlusion > 0) {
        [branch] if ((tag & 0xe0010000u) == 0x20010000u) {
            float weight = 1;
            [branch] if (tag & 0x00020000u) {
                // With the 2:1 diamond these straddle an edge at distances
                // 1, 2, 5 and 8. Feather inward without shading roads or ice.
                float nearFlat = FlatNeighbours(at,uint2(1,1));
                float farFlat = FlatNeighbours(at,uint2(5,4));
                weight = saturate(1 - nearFlat*0.32 - farFlat*0.18);
            }
            float3 field = groundField.SampleLevel(groundWrap, world/2048, 0).rgb;
            float2 slope = (field.xy*255-128)/140;
            float3 n = normalize(float3(-slope,1));
            float3 l = normalize(float3(-sunRay,1));
            // Keep steep slopes from crushing the same hollow twice.
            float light = (dot(n,l)-l.z)*relief*lerp(0.45,1.24,sunlight);
            float shade = light - occlusion*field.z*0.62;
            color *= 1 + weight*shade/(1 + 2.35*abs(shade));
        }
    }
    [branch] if (cloudStrength > 0) {
        float2 uv = (world + float2(12,-6)*cloudTime)/4096;
        float cloud = groundField.SampleLevel(groundWrap,uv,0).a;
        color *= 1 - cloudStrength * smoothstep(0.34,0.82,cloud)*float3(0.20,0.18,0.15);
    }
    return color;
}
#endif
float3 CompositeBloom(float3 color, float2 pixel) {
#ifdef SPRITE_SCENE
    [branch] if (any(pixel < bloomWorld.xy) || any(pixel >= bloomWorld.zw)) return color;
    uint2 at = min(uint2(pixel + 0.5), frameSize - 1);
    bool ground = relief > 0 || occlusion > 0;
    uint tag = 0;
    [branch] if (waterEnabled || ground) tag = waterPlane[at.y * frameSize.x + at.x];
    [branch] if (waterEnabled && (tag & 0x80000000u)) color = ApplyWater(color, pixel, at, tag);
    [branch] if (ground || cloudStrength > 0) color = SurfaceDetail(color, pixel, at, tag);
    if (daylight != 0u)
        color *= float3(daylight >> 16, (daylight >> 8) & 255u, daylight & 255u) / 255.0;
    [branch] if (bloomEnabled) {
        float4 source = UnpackEmission(emissionMask[at.y * frameSize.x + at.x]);
        float visibility = 1 - source.a;
        [branch] if (visibility <= 0) return color;
        [branch] if (hasBloomVisibility) {
            [branch] if (bloomVisibility.Load(int3(at, 0)) == 0u)
                return bloomDebug ? float3(0, 0, 0) : color;
        }
        uint w, h;
        bloomImage.GetDimensions(w, h);
        float2 uv = (pixel + 0.5) * 0.5 / float2(w, h);
        float3 halo = max(0, bloomImage.SampleLevel(bloomClamp, uv, 0).rgb);
        float3 core = min(max(source.rgb, 0) * 0.15, halo * 0.5);
        float3 glow = (halo + core) * bloomIntensity;
        float3 sceneLinear = BloomDecode(color);
        if (bloomDebug) {
            float3 energy = bloomDebug == 1 ? source.rgb : glow;
            return lerp(color, BloomEncode(BloomTone(max(energy, 0) * bloomExposure)), visibility);
        }
        [branch] if (!any(glow > 0) && bloomExposure == 1) return color;
        float3 hdr = sceneLinear / max(1 - sceneLinear, 1.0 / 65504.0);
        float3 base = BloomTone(hdr * bloomExposure);
        float3 mapped = base + (1 - base) * BloomTone(glow * bloomExposure);
        return lerp(color, BloomEncode(mapped), visibility);
    }
#endif
    return color;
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
    if (frameSize.y != 0u) {
        if (cropSize.x) {
            float radius = float(cropSize.x);
            float2 delta = max(radius - float2(min(pixel,worldSize-1u-pixel)) - 0.5f, 0.0f);
            float d = dot(delta,delta);
            if (d > radius*radius) discard;
            if (d > (radius-1.0f)*(radius-1.0f)) color = cropSize.y;
        }
        // Tooltip uses the ordinary magenta key even with a tinted backing.
        uint rgb = frameSize.y;
        if (color == 0xf81fu)
            return float4(float3((rgb >> 16) & 255u, (rgb >> 8) & 255u, rgb & 255u) / 255.0f,
                          float(backdropOpacity) / 100.0f);
    } else if (backdropOpacity) {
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
                p -= imageOrigin;
                // Preserve fixed letterboxing. Unsigned underflow clips the
                // opposite edge as well, before any texture/buffer address.
                uint2 original = p;
                p -= uint2(shake);
                if (any(max(original, p) >= imageSize)) return float4(0, 0, 0, 1);
                uint2 source = cropOrigin + ((p * 2u + 1u) * cropSize) / (imageSize * 2u);
                if (any(source - outside / 2u >= sourceWorldSize - outside)) return float4(0, 0, 0, 1);
                [branch] if (smoothDownscale) {
                    // At most 2:1. Blend after unpacking RGB565 and keep all
                    // taps within the map and crop, including odd black bars.
                    uint2 lo = max(cropOrigin, outside / 2u);
                    uint2 hi = min(cropOrigin + cropSize, sourceWorldSize - outside + outside / 2u) - 1u;
                    float2 pos = clamp(float2(cropOrigin) + (float2(p) + 0.5f) *
                        float2(cropSize) / float2(imageSize) - 0.5f, float2(lo), float2(hi));
                    uint2 a = worldOrigin + uint2(pos);
                    uint2 b = min(a + 1u, worldOrigin + hi);
                    float2 f = frac(pos);
                    float3 top = lerp(Unpack565(LoadPixel(a)), Unpack565(LoadPixel(uint2(b.x, a.y))), f.x);
                    float3 bottom = lerp(Unpack565(LoadPixel(uint2(a.x, b.y))), Unpack565(LoadPixel(b)), f.x);
                    return float4(CompositeBloom(lerp(top, bottom, f.y), float2(worldOrigin) + pos), 1.0f);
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
    return float4(CompositeBloom(Unpack565(color), float2(pixel)), 1.0f);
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
    UINT imageX, imageY, imageWidth, imageHeight;
    POINT shake;
    UINT padding[2];
};

static_assert(sizeof(SceneViewportConstants) == 128);

// A fixed separable approximation keeps cost independent of BlurSize. Clamp
// to the copied rectangle, not the larger texture retained between tooltips.
constexpr char BlurShader[] = R"(
Texture2D<float4> backdrop : register(t0);
SamplerState linearClamp : register(s0);
cbuffer BlurViewport : register(b0) {
    float2 origin;
    float2 delta;
    float2 extent;
    float2 inverseSize;
};
float3 Fetch(float2 p) {
    return backdrop.SampleLevel(linearClamp, clamp(p, 0.5f, extent - 0.5f) * inverseSize, 0).rgb;
}
float4 Blur(float4 position : SV_POSITION) : SV_TARGET {
    float2 p = position.xy - origin;
    float3 rgb = Fetch(p) * 16.0f
        + (Fetch(p + delta) + Fetch(p - delta)) * 12.0f
        + (Fetch(p + delta * 2) + Fetch(p - delta * 2)) * 8.0f
        + (Fetch(p + delta * 3) + Fetch(p - delta * 3)) * 3.0f
        + Fetch(p + delta * 4) + Fetch(p - delta * 4);
    return float4(rgb / 64.0f, 1.0f);
}
)";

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

SceneViewportConstants PrepareDraw(ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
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
        constants.shake = layout.shake;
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
        const auto& image = layout.image;
        constants.imageWidth = constants.worldWidth;
        constants.imageHeight = constants.worldHeight;
        if (image.left >= 0 && image.top >= 0 && image.right > image.left && image.bottom > image.top &&
            UINT(image.right) <= constants.worldWidth && UINT(image.bottom) <= constants.worldHeight) {
            constants.imageX = image.left;
            constants.imageY = image.top;
            constants.imageWidth = image.right - image.left;
            constants.imageHeight = image.bottom - image.top;
        }
        constants.passOption = layout.smoothDownscale && constants.cropWidth * 2 >= constants.imageWidth * 3;
    }
    context.UpdateSubresource(dimensions, 0, nullptr, &constants, 0, 0);
    constexpr float black[] = {0.0f, 0.0f, 0.0f, 1.0f};
    // The scene and ordinary frame shaders cover the fitted triangle without discard.
    if (constants.width != clientWidth || constants.height != clientHeight)
        context.ClearRenderTargetView(&target, black);
    ID3D11RenderTargetView* output = &target;
    context.OMSetRenderTargets(1, &output, nullptr);
    context.RSSetViewports(1, &viewport);
    context.IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context.VSSetShader(vertex, nullptr, 0);
    return constants;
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
    viewportDesc.ByteWidth = 96;
    device.CreateBuffer(&viewportDesc, nullptr, bloomDimensions.GetAddressOf());
    tooltipBlur.Initialize(device); // Optional. A tint still works without this shader.

    // The normal presenter supports feature level 10. The indexed scene shader
    // is optional, so failure here leaves the software frame presenter active.
    if (device.GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0) {
        D3D11_SAMPLER_DESC clamp{};
        clamp.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        clamp.AddressU = clamp.AddressV = clamp.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        clamp.ComparisonFunc = D3D11_COMPARISON_NEVER;
        clamp.MaxAnisotropy = 1;
        device.CreateSamplerState(&clamp, bloomClamp.GetAddressOf());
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
    YR_VXL_ADD(draws,1);
    context.Draw(3, 0);
    ID3D11Buffer* nullBuffer = nullptr;
    context.PSSetConstantBuffers(0, 1, &nullBuffer);
    return true;
}

bool Dx11FrameRenderer::Draw_Sprite_Scene(ID3D11DeviceContext& context, ID3D11RenderTargetView& target,
    UINT clientWidth, UINT clientHeight, ID3D11ShaderResourceView& pixels,
    UINT sceneWidth, UINT sceneHeight, const BattlePresentation& layout,
    ID3D11ShaderResourceView* bloom, RECT bloomWorld, float bloomIntensity, ID3D11ShaderResourceView* emissionMask,
    float exposure, unsigned debug, ID3D11ShaderResourceView* visibility,
    ID3D11ShaderResourceView* water, WaterView camera, ID3D11ShaderResourceView* reflectionRows) const
{
    if (!spritePixelShader || !spriteDimensions || !clientWidth || !clientHeight
        || !sceneWidth || !sceneHeight) return false;

    const bool aa = camera.surface.smaa && bloomWorld.right > bloomWorld.left && bloomWorld.bottom > bloomWorld.top
        && smaa.Prepare(context,clientWidth,clientHeight);
    const auto viewport = PrepareDraw(context, aa ? *smaa.scene.target.Get() : target, clientWidth, clientHeight,
        sceneWidth, sceneHeight, layout, spriteDimensions.Get(), vertexShader.Get());
    context.PSSetShader(spritePixelShader.Get(), nullptr, 0);
    context.PSSetConstantBuffers(0, 1, spriteDimensions.GetAddressOf());
    auto* input = &pixels;
    context.PSSetShaderResources(0, 1, &input);
    struct SceneEffects {
        UINT world[4]; float intensity, exposure; UINT debug, enabled, visibility, waterEnabled;
        int x, y; float time, waves, reflection; UINT daylight;
        float relief, ao, clouds, clock, rayX, rayY, sunlight, pad;
    };
    static_assert(sizeof(SceneEffects) == 96);
    bool detail = (water && camera.surface.Ground()) || camera.surface.clouds > 0;
    if (detail) {
        if (!ground.attempted) {
            ComPtr<ID3D11Device> device;
            context.GetDevice(&device);
            ground.Prepare(*device.Get());
        }
        detail = ground.field.Get()!=nullptr;
    }
    const SceneEffects parameters{{UINT(bloomWorld.left), UINT(bloomWorld.top), UINT(bloomWorld.right), UINT(bloomWorld.bottom)},
        std::isfinite(bloomIntensity) ? std::clamp(bloomIntensity, 0.0f, 4.0f) : 0,
        std::isfinite(exposure) ? std::clamp(exposure, 0.0f, 8.0f) : 1,
        (std::min)(debug, 2u), bloom && emissionMask && bloomClamp ? 1u : 0u, visibility ? 1u : 0u,
        water && camera.enabled ? 1u : 0u, camera.x, camera.y, camera.time, camera.waves,
        reflectionRows ? camera.reflection : 0.f, camera.daylight,
        detail && water ? camera.surface.relief : 0.f, detail && water ? camera.surface.ao : 0.f,
        detail ? camera.surface.clouds*camera.sunStrength : 0.f, float(camera.tick % 122880u)/60.f,
        camera.rayX, camera.rayY, camera.sunStrength, 0};
    if (bloomDimensions) context.UpdateSubresource(bloomDimensions.Get(), 0, nullptr, &parameters, 0, 0);
    context.PSSetConstantBuffers(1, 1, bloomDimensions.GetAddressOf());
    ID3D11ShaderResourceView* effects[]{bloom, emissionMask, visibility, water,
        detail ? ground.field.Get() : nullptr, reflectionRows};
    const UINT effectCount = reflectionRows ? 6 : (detail ? 5 : 4);
    context.PSSetShaderResources(1, effectCount, effects);
    ID3D11SamplerState* filters[]{detail ? ground.wrap.Get() : nullptr, bloomClamp.Get()};
    const UINT filterCount = bloom ? 2 : (detail ? 1 : 0);
    if (filterCount) context.PSSetSamplers(0, filterCount, filters);
    YR_VXL_ADD(draws,1);
    context.Draw(3, 0);

#ifdef YR_ZEP_BENCHMARK
    VxlBench::ProjectionTiming::MarkOutput(context);
#endif
    // A subsequent sprite batch writes the same buffers as compute UAVs.
    ID3D11ShaderResourceView* emptyViews[7]{};
    context.PSSetShaderResources(0, effectCount + 1, emptyViews);
    ID3D11SamplerState* emptyFilters[2]{};
    if (filterCount) context.PSSetSamplers(0, filterCount, emptyFilters);
    ID3D11Buffer* emptyBuffers[2]{};
    context.PSSetConstantBuffers(0, 2, emptyBuffers);
    if (aa) {
        RECT area = bloomWorld;
        if (viewport.worldWidth) {
            area = {LONG(viewport.worldX), LONG(viewport.worldY),
                LONG(viewport.worldX+viewport.worldWidth-viewport.shift),LONG(viewport.worldY+viewport.worldHeight)};
        }
        const auto x = [&](LONG v){return LONG(viewport.left + UINT(v)*viewport.width/viewport.logicalWidth);};
        const auto y = [&](LONG v){return LONG(viewport.top + UINT(v)*viewport.height/viewport.logicalHeight);};
        smaa.Apply(context,target,{x(area.left),y(area.top),x(area.right),y(area.bottom)},
            viewport.width == clientWidth && viewport.height == clientHeight);
#ifdef YR_ZEP_BENCHMARK
        VxlBench::ProjectionTiming::MarkOutput(context);
#endif
        context.PSSetConstantBuffers(0, 1, emptyBuffers);
    }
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

void Dx11FrameRenderer::TooltipBlur::Initialize(ID3D11Device& device)
{
    ComPtr<ID3DBlob> code;
    if (FAILED(D3DCompile(BlurShader, sizeof(BlurShader) - 1, "DX11 tooltip", nullptr, nullptr,
        "Blur", "ps_4_0", D3DCOMPILE_ENABLE_STRICTNESS, 0, code.GetAddressOf(), nullptr))) return;
    if (FAILED(device.CreatePixelShader(code->GetBufferPointer(), code->GetBufferSize(),
        nullptr, shader.GetAddressOf()))) return;
    D3D11_SAMPLER_DESC desc{};
    desc.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    desc.AddressU = desc.AddressV = desc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    desc.ComparisonFunc = D3D11_COMPARISON_NEVER;
    desc.MaxAnisotropy = 1;
    if (FAILED(device.CreateSamplerState(&desc, sampler.GetAddressOf()))) shader.Reset();
}

bool Dx11FrameRenderer::TooltipBlur::Reserve(ID3D11Device& device, UINT w, UINT h)
{
    if (width >= w && height >= h) return true;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = (w + 63u) & ~63u;
    desc.Height = (h + 31u) & ~31u;
    // Bound the two retained BGRA surfaces together to 16 MiB.
    constexpr UINT maxPixels = 2u * 1024u * 1024u;
    if (desc.Width * desc.Height > maxPixels) return false;
    const auto wide = (std::max)(width, desc.Width), tall = (std::max)(height, desc.Height);
    if (wide * tall <= maxPixels) {
        desc.Width = wide;
        desc.Height = tall;
    }
    desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture2D> next, temporary;
    ComPtr<ID3D11ShaderResourceView> source, filtered;
    ComPtr<ID3D11RenderTargetView> output;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, next.GetAddressOf())) ||
        FAILED(device.CreateShaderResourceView(next.Get(), nullptr, source.GetAddressOf()))) return false;
    desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
    if (FAILED(device.CreateTexture2D(&desc, nullptr, temporary.GetAddressOf())) ||
        FAILED(device.CreateShaderResourceView(temporary.Get(), nullptr, filtered.GetAddressOf())) ||
        FAILED(device.CreateRenderTargetView(temporary.Get(), nullptr, output.GetAddressOf()))) return false;
    snapshot = std::move(next);
    input = std::move(source);
    intermediate = std::move(filtered);
    scratch = std::move(output);
    width = desc.Width;
    height = desc.Height;
    return true;
}

bool Dx11FrameRenderer::TooltipBlur::Draw(ID3D11Device& device, ID3D11DeviceContext& context,
    ID3D11RenderTargetView& target, ID3D11Buffer& dimensions, const D3D11_VIEWPORT& fit,
    const BattleHud::Layer& layer)
{
    if (!shader || !std::isfinite(layer.backdropBlur)) return false;
    const auto logical = battlePresentation.logical;
    // Invert the HUD shader's integer pixel-center transform exactly. Rounding
    // outward like the foreground (which uses discard) would bleed a pixel.
    auto edge = [](UINT p, UINT scaled, UINT original) {
        return UINT((2ull * p * scaled + original - 1) / (2ull * original));
    };
    const auto& r = layer.bounds;
    const UINT x = edge(r.left, UINT(fit.Width), logical.cx);
    const UINT y = edge(r.top, UINT(fit.Height), logical.cy);
    const UINT w = edge(r.right, UINT(fit.Width), logical.cx) - x;
    const UINT h = edge(r.bottom, UINT(fit.Height), logical.cy) - y;
    if (!w || !h || (w == UINT(fit.Width) && h == UINT(fit.Height))) return false;
    D3D11_RENDER_TARGET_VIEW_DESC desc{};
    target.GetDesc(&desc);
    if (desc.ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2D || desc.Texture2D.MipSlice ||
        desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM || !Reserve(device, w, h)) return false;
    ComPtr<ID3D11Resource> backBuffer;
    target.GetResource(backBuffer.GetAddressOf());
    const UINT left = UINT(fit.TopLeftX) + x, top = UINT(fit.TopLeftY) + y;
    const D3D11_BOX region{left, top, 0, left + w, top + h, 1};
    context.OMSetRenderTargets(1, scratch.GetAddressOf(), nullptr);
    context.OMSetBlendState(nullptr, nullptr, ~0u);
    context.CopySubresourceRegion(snapshot.Get(), 0, 0, 0, 0, backBuffer.Get(), 0, &region);
    context.PSSetShader(shader.Get(), nullptr, 0);
    context.PSSetSamplers(0, 1, sampler.GetAddressOf());
    // Reuse the bound viewport buffer. Two draws over just the visible box
    // read the current scene and all earlier HUD layers, never the new text.
    const float step = (std::min)(layer.backdropBlur, 64.0f) * 0.6f;
    auto pass = [&](float ox, float oy, float dx, float dy, ID3D11ShaderResourceView* source) {
        const D3D11_VIEWPORT clip{ox, oy, float(w), float(h), 0, 1};
        const float params[sizeof(SceneViewportConstants) / sizeof(float)]{
            ox, oy, dx, dy, float(w), float(h), 1.0f / width, 1.0f / height};
        context.UpdateSubresource(&dimensions, 0, nullptr, params, 0, 0);
        context.RSSetViewports(1, &clip);
        context.PSSetShaderResources(0, 1, &source);
        YR_VXL_ADD(draws,1);
        context.Draw(3, 0);
    };
    pass(0, 0, step * fit.Width / logical.cx, 0, input.Get());
    ID3D11RenderTargetView* output = &target;
    context.OMSetRenderTargets(1, &output, nullptr);
    pass(float(left), float(top), 0, step * fit.Height / logical.cy, intermediate.Get());
    ID3D11SamplerState* unbind = nullptr;
    context.PSSetSamplers(0, 1, &unbind);
    return true;
}

HRESULT Dx11FrameRenderer::Draw_Battle_Hud(ID3D11Device& device, ID3D11DeviceContext& context,
    ID3D11RenderTargetView& target, UINT clientWidth, UINT clientHeight)
{
    if (!battleHud.mask || !clientWidth || !clientHeight) return S_FALSE;
    const SIZE logical = battleHud.Logical();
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
        const bool tooltip = index == BattleHud::TooltipSlot;
        constants.sceneHeight = tooltip ? (0x1000000u | layer.backdropRGB) : 0;
        constants.cropWidth = tooltip ? layer.cornerRadius : 0;
        constants.cropHeight = tooltip ? layer.border565 : 0;
        if (tooltip && layer.backdropBlur > 0 && layer.backdropOpacity < 100 &&
            tooltipBlur.Draw(device, context, target, *spriteDimensions.Get(), fit, layer)) {
            blending = false;
            context.PSSetShader(hudShader.Get(), nullptr, 0);
        }
        if (blending != (tooltip || layer.backdropOpacity || layer.opacity != 1000)) {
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
        YR_VXL_ADD(draws,1);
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
