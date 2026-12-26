// SPDX-License-Identifier: GPL-3.0-or-later
// HLSL interface for yr.render.pass ABI 1. Compile offline for cs_5_0.
// Use [numthreads(8,8,1)], dispatch IDs in SOURCE pixels. Each thread
// writes only its own index. No sample, including a neighbor, if !YR_Visible.
#ifndef YR_RENDER_PASS_INC
#define YR_RENDER_PASS_INC
cbuffer YR_Frame : register(b0) {
    uint YR_FrameBytes, YR_Tick;
    uint2 YR_Scenario;
    uint YR_DeviceBytes, YR_Capabilities;
    uint2 YR_DeviceGeneration;
    uint2 YR_Size, YR_First;
    uint2 YR_Last;
    int2 YR_Origin;
    uint2 YR_Screen;
    uint YR_NativeEffects, YR_DaylightRGB;
    float2 YR_SunRay;
    float YR_Sunlight, YR_CloudSeconds;
};
cbuffer YR_Parameters : register(b1) {
    uint4 YR_Words[8];
};
StructuredBuffer<uint> YR_Input : register(t0);
RWStructuredBuffer<uint> YR_Output : register(u0);

static const uint YR_RECEIVER_NONE = 0u, YR_RECEIVER_LAND = 1u, YR_RECEIVER_SOIL = 2u;
static const uint YR_RECEIVER_SHORE = 3u, YR_RECEIVER_WATER = 4u, YR_RECEIVER_COASTAL_WATER = 5u;
static const uint YR_RECEIVER_SPRITE = 6u, YR_RECEIVER_VOXEL = 7u, YR_RECEIVER_BUILDING = 8u;
static const uint YR_RENDER_WATER = 1u, YR_RENDER_GROUND = 2u, YR_RENDER_CLOUDS = 4u, YR_RENDER_DAYLIGHT = 8u;

uint YR_Load(uint2 p) {
    if (any(p < YR_First) || any(p >= YR_Last)) return 0;
    return YR_Input[p.y * YR_Size.x + p.x];
}
uint YR_Surface(uint sampleValue) { return (sampleValue >> 16u) & 15u; }
// A real zero is distinct from -1 (no geometry). Terrain uses cell levels
// and the TMP ramp enum. Building samples are YRD1 units above the local base.
int YR_TerrainLevel(uint s) { return (s & 0x80000000u) ? int((s >> 25u) & 63u) : -1; }
int YR_TerrainRamp(uint s) { return (s & 0x80000000u) ? int((s >> 20u) & 31u) : -1; }
int YR_BuildingHeight(uint s) {
    return YR_Surface(s) == YR_RECEIVER_BUILDING ? int((s >> 20u) & 255u) - 1 : -1;
}
bool YR_Visible(uint sampleValue) { return YR_Surface(sampleValue) != 0u; }
// RGB intensity of the local lights that actually reached this receiver,
// after native falloff, before applying albedo. No light positions are shared.
// No auxiliary plane when no pass requests lighting.
float3 YR_LocalLight(uint2 p) {
    if (any(p < YR_First) || any(p >= YR_Last)) return 0;
    uint words, stride;
    YR_Input.GetDimensions(words, stride);
    uint pixels = YR_Size.x * YR_Size.y;
    if (words != 2u * pixels) return 0;
    uint rgb = YR_Input[pixels + p.y * YR_Size.x + p.x];
    return float3((rgb >> uint3(20,10,0)) & 1023u) / 256.0;
}
float3 YR_Color(uint sampleValue) {
    return float3((sampleValue >> uint3(11, 5, 0)) & uint3(31, 63, 31)) / float3(31, 63, 31);
}
// Straight alpha over the visible RGB565 source in display space. Untouched
// output is transparent. The host masks and resolves even unguarded writes.
void YR_Write(uint2 p, float4 color) {
    if (any(p < YR_First) || any(p >= YR_Last)) return;
    uint4 c = uint4(saturate(color) * 255.0 + 0.5);
    YR_Output[p.y * YR_Size.x + p.x] = (c.w << 24) | (c.x << 16) | (c.y << 8) | c.z;
}
#endif
