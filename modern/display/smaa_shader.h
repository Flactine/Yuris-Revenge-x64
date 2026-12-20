// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "raster_program.h"
#ifndef YR_PRECOMPILED_RASTER
namespace YR::Display {
namespace {
constexpr char SmaaSource[] = R"(
#define SMAA_HLSL_4 1
#define SMAA_PRESET_MEDIUM 1
cbuffer AAView : register(b0) { float4 metrics; float4 world; };
#define SMAA_RT_METRICS metrics
)"
#include "smaa/SMAA.inc"
R"(
Texture2D scene : register(t0);
Texture2D edges : register(t1);
Texture2D areas : register(t2);
Texture2D distances : register(t3);
Texture2D weights : register(t4);
bool Interior(float2 p) {
    return all(p >= world.xy + 2) && all(p < world.zw - 2);
}
float2 Detect(float4 p : SV_POSITION) : SV_TARGET {
    if (!Interior(p.xy)) discard;
    float2 uv = p.xy * metrics.xy;
    float4 offsets[3];
    SMAAEdgeDetectionVS(uv, offsets);
    return SMAALumaEdgeDetectionPS(uv, offsets, scene);
}
float4 Search(float4 p : SV_POSITION) : SV_TARGET {
    float2 uv = p.xy * metrics.xy;
    float2 xy;
    float4 offsets[3];
    SMAABlendingWeightCalculationVS(uv, xy, offsets);
    return SMAABlendingWeightCalculationPS(uv, xy, offsets, edges, areas, distances, 0);
}
float4 Blend(float4 p : SV_POSITION) : SV_TARGET {
    if (!Interior(p.xy)) return scene.Load(int3(p.xy,0));
    float2 uv = p.xy * metrics.xy;
    float4 offset;
    SMAANeighborhoodBlendingVS(uv, offset);
    return SMAANeighborhoodBlendingPS(uv, offset, scene, weights);
}
)";
}

inline bool CompileSmaaProgram(const char* name, ID3DBlob** shader)
{
    Microsoft::WRL::ComPtr<ID3DBlob> error;
    const auto hr = D3DCompile(SmaaSource,sizeof(SmaaSource)-1,"SMAA",nullptr,nullptr,name,"ps_5_0",
        D3DCOMPILE_ENABLE_STRICTNESS,0,shader,&error);
    if (FAILED(hr) && error) std::fputs(static_cast<const char*>(error->GetBufferPointer()),stderr);
    return SUCCEEDED(hr);
}
} // namespace YR::Display
#endif
