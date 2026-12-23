// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "raster_program.h"
#if !defined(YR_PRECOMPILED_RASTER) || defined(YR_SMAA_CHECK)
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
    // SMAA 1x luma detection at exact texel centers. Interior guarantees
    // the entire two-texel stencil lies inside the fitted battlefield.
    const float3 luma = float3(0.2126, 0.7152, 0.0722);
    int3 at = int3(p.xy, 0);
    float center = dot(scene.Load(at).rgb, luma);
    float2 adjacent = float2(dot(scene.Load(at, int2(-1,0)).rgb, luma),
                         dot(scene.Load(at, int2(0,-1)).rgb, luma));
    float2 delta = abs(center - adjacent);
    float2 edgesHere = step(SMAA_THRESHOLD, delta);
    [branch] if (!any(edgesHere)) discard;
    float2 opposite = float2(dot(scene.Load(at, int2(1,0)).rgb, luma),
                             dot(scene.Load(at, int2(0,1)).rgb, luma));
    float2 outer = float2(dot(scene.Load(at, int2(-2,0)).rgb, luma),
                          dot(scene.Load(at, int2(0,-2)).rgb, luma));
    float2 contrast = max(delta, max(abs(center-opposite), abs(adjacent-outer)));
    edgesHere *= step(max(contrast.x,contrast.y), SMAA_LOCAL_CONTRAST_ADAPTATION_FACTOR * delta);
    if (!any(edgesHere)) discard;
    return edgesHere;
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
    // Unfiltered weights at the right, bottom and current pixel. Only
    // the actual subpixel blend requires bilinear filtering.
    int3 at = int3(p.xy, 0);
    float2 local = weights.Load(at).xz;
    float2 horizontal = float2(weights.Load(at, int2(1,0)).a, local.y);
    float2 vertical = float2(weights.Load(at, int2(0,1)).g, local.x);
    float h = max(horizontal.x,horizontal.y);
    float v = max(vertical.x,vertical.y);
    [branch] if (max(h,v) == 0) return scene.Load(at);
    float2 pair = h > v ? horizontal : vertical;
    float2 axis = h > v ? float2(metrics.x,0) : float2(0,metrics.y);
    float2 uv = p.xy * metrics.xy;
    float2 weight = pair / (pair.x + pair.y);
    return weight.x * SMAASampleLevelZero(scene, mad(axis,pair.x,uv)) +
           weight.y * SMAASampleLevelZero(scene, mad(-axis,pair.y,uv));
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
