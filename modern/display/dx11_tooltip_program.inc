// SPDX-License-Identifier: GPL-3.0-or-later
// A fixed separable approximation keeps cost independent of BlurSize. Clamp
// to the copied rectangle, not the larger texture retained between tooltips.
R"(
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
)"
