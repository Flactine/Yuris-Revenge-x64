// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "vxl_benchmark.h"
#include "vxl_benchmark_gpu.h"
#include "bloom_settings.h"
#include "scene_plane_damage.h"
#include "raster_program.h"
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace YR::Display {

class Dx11Bloom {
    using MicrosoftTexture = Microsoft::WRL::ComPtr<ID3D11Texture2D>;
    struct Level {
        MicrosoftTexture texture;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view;
        Microsoft::WRL::ComPtr<ID3D11UnorderedAccessView> output;
        UINT width{}, height{};
        ScenePlaneRect dirty{};
        bool Ensure(ID3D11Device& device, UINT w, UINT h)
        {
            if (texture && width == w && height == h) return true;
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = w; desc.Height = h;
            desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
            desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
            Level next;
            if (FAILED(device.CreateTexture2D(&desc, nullptr, &next.texture)) ||
                FAILED(device.CreateShaderResourceView(next.texture.Get(), nullptr, &next.view)) ||
                FAILED(device.CreateUnorderedAccessView(next.texture.Get(), nullptr, &next.output))) return false;
            next.width = w; next.height = h;
            next.dirty = {0, 0, w, h}; // Initialize every texel on first use.
            *this = std::move(next);
            return true;
        }
    };
    struct Constants {
        UINT sourceWidth, sourceHeight, width, height;
        UINT left, top, right, bottom;
        float threshold, knee;
        UINT stage, origin;
    };
    // Conservative half-open support, in the destination's texel grid.
    // The Gaussian taps reach +/- 28/9 texels with linear interpolation.
    // The tent reads at most two source texels either side of floor(p/2).
    static ScenePlaneRect Support(ScenePlaneRect r, UINT stage, const Level& dst)
    {
        if (stage <= 1)
            return {r.left / 2, r.top / 2, (r.right + 1) / 2, (r.bottom + 1) / 2};
        const UINT scale = stage == 2 ? 2 : 1;
        const UINT x = stage == 4 ? 0 : 4;
        const UINT y = stage == 3 ? 0 : 4;
        return {(std::max)(scale * r.left, x) - x, (std::max)(scale * r.top, y) - y,
            (std::min)(scale * r.right + x, dst.width), (std::min)(scale * r.bottom + y, dst.height)};
    }
    std::array<Level, 6> down, up;
    ScenePlaneRect compositeBounds{};
    Microsoft::WRL::ComPtr<ID3D11ComputeShader> shader;
    Microsoft::WRL::ComPtr<ID3D11Buffer> constants;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> sampler;
#ifndef YR_PRECOMPILED_RASTER
    static constexpr char Shader[] =
#include "dx11_emission_shader.inc"
R"(
StructuredBuffer<uint2> emission : register(t0);
Texture2D<float4> source : register(t1);
Texture2D<float4> detail : register(t2);
RWTexture2D<float4> output : register(u0);
SamplerState linearClamp : register(s0);
cbuffer Parameters : register(b0) {
    uint2 sourceSize; uint2 size;
    uint4 world;
    float threshold; float knee; uint stage; uint origin;
};
float3 Seed(uint2 p) {
    if (any(p >= sourceSize) || any(p < world.xy) || any(p >= world.zw)) return 0;
    uint2 packed = emission[p.y * sourceSize.x + p.x];
    [branch] if ((packed.x | (packed.y & 65535u)) == 0) return 0;
    float3 c = clamp(UnpackEmission(packed).rgb, 0, 65504);
    float brightness = max(c.r, max(c.g, c.b));
    float soft = clamp(brightness - threshold + knee, 0, 2 * knee);
    soft = soft * soft / max(4 * knee, 0.00001);
    return c * max(soft, brightness - threshold) / max(brightness, 0.00001);
}
[numthreads(8, 8, 1)]
void Bloom(uint3 thread : SV_DispatchThreadID) {
    uint2 p = thread.xy + uint2(origin & 65535u, origin >> 16u);
    if (any(p >= size)) return;
    float3 c;
    if (stage == 0) {
        uint2 q = p * 2;
        c = (Seed(q) + Seed(q + uint2(1,0)) + Seed(q + uint2(0,1)) + Seed(q + 1)) * 0.25;
    } else if (stage == 1) {
        // One linear tap at the shared corner averages a 2x2 block. Clamp
        // repeats the final texel when an odd dimension runs out of pairs.
        c = source.SampleLevel(linearClamp, (float2(p) * 2 + 1) / float2(sourceSize), 0).rgb;
    } else if (stage >= 3) {
        float2 uv = (float2(p) + 0.5) / float2(sourceSize);
        float2 d = (stage == 3 ? float2(1, 0) : float2(0, 1)) / float2(sourceSize);
        c = source.SampleLevel(linearClamp, uv, 0).rgb * (70.0 / 256.0);
        c += (source.SampleLevel(linearClamp, uv + d * (4.0 / 3.0), 0).rgb +
              source.SampleLevel(linearClamp, uv - d * (4.0 / 3.0), 0).rgb) * (84.0 / 256.0);
        c += (source.SampleLevel(linearClamp, uv + d * (28.0 / 9.0), 0).rgb +
              source.SampleLevel(linearClamp, uv - d * (28.0 / 9.0), 0).rgb) * (9.0 / 256.0);
    } else {
        // A [1,2,1]/4 tent on the quarter-texel phases of a 2x upsample
        // gives [1,5,7,3]/16 (even) or [3,7,5,1]/16 (odd) per axis.
        // Pair adjacent weights into linear taps, including at clamped edges.
        float2 odd = float2(p & 1u);
        float2 stepUV = 1.0 / float2(sourceSize);
        float2 lo = (float2(p >> 1u) - 2.0/3.0 + odd * (13.0/15.0)) * stepUV;
        float2 hi = lo + (22.0/15.0) * stepUV;
        float2 weight = (10 - 4 * odd) / 16.0;
        float3 top = lerp(source.SampleLevel(linearClamp, lo, 0).rgb,
            source.SampleLevel(linearClamp, float2(hi.x, lo.y), 0).rgb, weight.x);
        float3 bottom = lerp(source.SampleLevel(linearClamp, float2(lo.x, hi.y), 0).rgb,
            source.SampleLevel(linearClamp, hi, 0).rgb, weight.x);
        c = lerp(top, bottom, weight.y) * 0.65 + detail.Load(int3(p,0)).rgb * 0.35;
    }
    output[p] = float4(clamp(c, 0, 65504), 0);
}
)";
#endif
public:
#ifndef YR_PRECOMPILED_RASTER
    static bool Compile(const char* entry, ID3DBlob** code)
    {
        return CompileRasterProgram(Shader, entry, code);
    }
#endif
    // Only device objects here. Keep resolution-dependent textures lazy.
    bool Initialize(ID3D11Device& device)
    {
        if (shader) return true;
        Microsoft::WRL::ComPtr<ID3D11ComputeShader> next;
#ifdef YR_PRECOMPILED_RASTER
        // First emission often arrives during combat. Never compile HLSL there.
        const auto code = RasterBytecode("Bloom");
        if (code.empty() || FAILED(device.CreateComputeShader(code.data(), code.size(), nullptr, &next))) return false;
#else
        Microsoft::WRL::ComPtr<ID3DBlob> code;
        if (!Compile("Bloom", &code) ||
            FAILED(device.CreateComputeShader(code->GetBufferPointer(), code->GetBufferSize(), nullptr, &next))) return false;
#endif
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(Constants); desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(device.CreateBuffer(&desc, nullptr, constants.ReleaseAndGetAddressOf()))) return false;
        D3D11_SAMPLER_DESC sample{};
        sample.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        sample.AddressU = sample.AddressV = sample.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sample.MaxLOD = D3D11_FLOAT32_MAX;
        if (FAILED(device.CreateSamplerState(&sample, sampler.ReleaseAndGetAddressOf()))) return false;
        shader = std::move(next);
        return true;
    }
    // Scene coordinates, including a conservative bilinear footprint.
    ScenePlaneRect Composite_Bounds() const { return compositeBounds; }

    // The owner discards this processor on device replacement.
    ID3D11ShaderResourceView* Build(ID3D11Device& device, ID3D11DeviceContext& context,
        ID3D11ShaderResourceView& emission, UINT width, UINT height, const RECT& world, BloomSettings settings,
        ScenePlaneRect support = {})
    {
        compositeBounds = {};
        if (!width || !height || !settings.enabled || !Initialize(device)) return nullptr;
#ifdef YR_ZEP_BENCHMARK
        VxlBench::StageScope timing(device,context,VxlBench::Stage::Bloom);
#endif
        // An absent or invalid bound requests the original full-frame path.
        if (support.left >= support.right || support.top >= support.bottom ||
            support.right > width || support.bottom > height) support = {0, 0, width, height};
        const UINT limit = Bloom_Level_Limit(settings.levels);
        UINT count = 0;
        UINT w = width, h = height;
        do {
            w = (w + 1) / 2; h = (h + 1) / 2;
            if (!down[count].Ensure(device, w, h) || !up[count].Ensure(device, w, h)) return nullptr;
            ++count;
        } while (count < limit && (w > 1 || h > 1));
        context.CSSetShader(shader.Get(), nullptr, 0);
        context.CSSetConstantBuffers(0, 1, constants.GetAddressOf());
        context.CSSetSamplers(0, 1, sampler.GetAddressOf());
        const auto dispatch = [&](Level& destination, ID3D11ShaderResourceView* seed,
            ID3D11ShaderResourceView* source, ID3D11ShaderResourceView* detail, UINT sw, UINT sh, UINT stage) {
            support = Support(support, stage, destination);
            // Each coarser level started from the entire detail support,
            // so doubling that support also covers the detail tap.
            // Recompute the previous footprint as well. Outside the new
            // support all inputs there are zero, clearing stale halos without
            // a separate clear. The unvisited region is already zero.
            auto area = support;
            area.Include(destination.dirty);
            destination.dirty = support;
            Constants data{sw, sh, destination.width, destination.height,
                UINT(world.left), UINT(world.top), UINT(world.right), UINT(world.bottom), settings.threshold, settings.knee, stage, area.left | (area.top << 16)};
            context.UpdateSubresource(constants.Get(), 0, nullptr, &data, 0, 0);
            ID3D11ShaderResourceView* inputs[]{seed, source, detail};
            context.CSSetShaderResources(0, 3, inputs);
            context.CSSetUnorderedAccessViews(0, 1, destination.output.GetAddressOf(), nullptr);
            YR_VXL_ADD(bloom_dispatch,1);
            const UINT groupsX = (area.right - area.left + 7) / 8;
            const UINT groupsY = (area.bottom - area.top + 7) / 8;
            YR_VXL_ADD(bloom_groups, groupsX * groupsY);
            YR_VXL_ADD(bloom_full_groups, ((destination.width + 7) / 8) * ((destination.height + 7) / 8));
            context.Dispatch(groupsX, groupsY, 1);
            ID3D11ShaderResourceView* empty[3]{};
            ID3D11UnorderedAccessView* nullOutput = nullptr;
            context.CSSetShaderResources(0, 3, empty);
            context.CSSetUnorderedAccessViews(0, 1, &nullOutput, nullptr);
        };
        dispatch(down[0], &emission, nullptr, nullptr, width, height, 0);
        for (UINT i = 0; i < count; ++i) {
            if (i) dispatch(down[i], nullptr, down[i-1].view.Get(), nullptr, down[i-1].width, down[i-1].height, 1);
            dispatch(up[i], nullptr, down[i].view.Get(), nullptr, down[i].width, down[i].height, 3);
            dispatch(down[i], nullptr, up[i].view.Get(), nullptr, up[i].width, up[i].height, 4);
        }
        Level* result = &down[count-1];
        for (UINT i = count - 1; i > 0; --i) {
            dispatch(up[i-1], nullptr, result->view.Get(), down[i-1].view.Get(), result->width, result->height, 2);
            result = &up[i-1];
        }
        ID3D11Buffer* nullBuffer = nullptr;
        ID3D11SamplerState* nullSampler = nullptr;
        context.CSSetConstantBuffers(0, 1, &nullBuffer);
        context.CSSetSamplers(0, 1, &nullSampler);
        context.CSSetShader(nullptr, nullptr, 0);
        if (FAILED(device.GetDeviceRemovedReason())) return nullptr;
        // The last level is half resolution, rounded up on odd frames.
        // Pad one texel on each side before testing fractional crop positions.
        compositeBounds = {2 * (std::max)(1u, support.left) - 2, 2 * (std::max)(1u, support.top) - 2,
            (std::min)(width, 2 * support.right + 2), (std::min)(height, 2 * support.bottom + 2)};
        return result->view.Get();
    }
};

} // namespace YR::Display
