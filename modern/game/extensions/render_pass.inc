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
// b2 and t1/t2 are optional. Their presence is negotiated via inputs,
// never infer a resource from the device's maximum capabilities.
cbuffer YR_RenderLayout : register(b2) {
    uint YR_InputBase, YR_LayerBase, YR_ShadowBase, YR_Options;
};
StructuredBuffer<uint> YR_Layers : register(t1);
StructuredBuffer<uint> YR_FullColor : register(t2);

// For YR_RENDER_PIXEL_LOCAL or YR_RENDER_REGIONAL. b2 sets the bit on
// sparse replays only. The original frame, device and world origin do not
// change. t3 contains just a public source origin per active 16x8 page.
StructuredBuffer<uint> YR_PageOrigins : register(t3);
uint2 YR_SourcePixel(uint3 id) {
    uint2 pixel = id.xy;
    [branch] if (YR_Options & (1024u | 2048u)) {
        uint xy = YR_PageOrigins[id.z];
        pixel += uint2(xy & 65535u, xy >> 16u);
    }
    return pixel;
}

static const uint YR_RECEIVER_NONE = 0u, YR_RECEIVER_LAND = 1u, YR_RECEIVER_SOIL = 2u;
static const uint YR_RECEIVER_SHORE = 3u, YR_RECEIVER_WATER = 4u, YR_RECEIVER_COASTAL_WATER = 5u;
static const uint YR_RECEIVER_SPRITE = 6u, YR_RECEIVER_VOXEL = 7u, YR_RECEIVER_BUILDING = 8u;
static const uint YR_RECEIVER_BRIDGE = 9u;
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
uint YR_Theater() { return (YR_NativeEffects >> 8u) & 255u; }
bool YR_HasFullColor() { return YR_InputBase != 0u; }
float3 YR_ColorAt(uint2 p, uint s) {
    if (!YR_Visible(s) || any(p < YR_First) || any(p >= YR_Last)) return 0;
    if (!YR_HasFullColor()) return YR_Color(s);
    uint rgb = YR_FullColor[p.y * YR_Size.x + p.x];
    return float3((rgb >> uint3(16,8,0)) & 255u) / 255.0;
}
uint YR_LayerWord(uint2 p, uint plane) {
    if (!YR_LayerBase || any(p < YR_First) || any(p >= YR_Last) ||
        plane >= (YR_ShadowBase ? 4u : 2u)) return 0;
    return YR_Layers[(plane * YR_Size.y + p.y) * YR_Size.x + p.x];
}
// Static ground survives a visible vehicle, building or bridge. Neither
// plane contains an occluded object's data or raw tactical sorting depth.
uint YR_GroundAt(uint2 p) { return YR_LayerWord(p, 0u); }
uint YR_GroundSurface(uint g) { return g & 15u; }
int YR_GroundLevel(uint g) { return (g & 32768u) ? int((g >> 9) & 63u) : -1; }
int YR_GroundRamp(uint g) { return (g & 32768u) ? int((g >> 4) & 31u) : -1; }
int YR_GroundType(uint g) { return YR_GroundSurface(g) != 0u ? int((g >> 16) & 255u) : -1; }
int YR_BridgeLevel(uint g) { return (g & 0x40000000u) ? int((g >> 24) & 63u) : -1; }
uint YR_SurfaceDetail(uint2 p) { return YR_LayerWord(p, 1u); }
uint YR_FacadeTag(uint d) { return (d & 0x80000000u) ? 0u : (d & 32767u); }
// 0 = main image, 1 = bib/foundation, 2 = aligned active animation.
// This reports an authored sample only, never inferred moving geometry.
int YR_FacadeLayer(uint d) { return YR_FacadeTag(d) ? int((d >> 15u) & 3u) : -1; }
// HVA-transformed normal in view coordinates (+X right, +Y down, +Z
// towards the observer). Missing or neutral samples return the zero vector.
float3 YR_VoxelNormal(uint d) {
    if (!(d & 0x80000000u)) return 0;
    float3 n = float3((d >> uint3(0,8,16)) & 255u) - 128.0;
    return n * rsqrt(max(1.0, dot(n,n)));
}
uint YR_VoxelPart(uint d) { return (d & 0x80000000u) ? (d >> 24) & 127u : 0u; }
float3 YR_ShadowedLight(uint2 p) {
    float3 value = 0;
    if (YR_ShadowBase) value = float3((YR_LayerWord(p,2u) >> uint3(20,10,0)) & 1023u) / 256.0;
    else value = YR_LocalLight(p);
    return value;
}
// Fraction of native local-light energy removed by visible blockers.
// Only use this to adjust the local response, never as a global multiplier.
float YR_LightOcclusion(uint2 p) { return (YR_LayerWord(p,3u) & 255u) / 255.0; }
// Straight alpha over the visible source in display space. Untouched
// output is transparent. The host masks and resolves even unguarded writes.
void YR_Write(uint2 p, float4 color) {
    if (any(p < YR_First) || any(p >= YR_Last)) return;
    uint4 c = uint4(saturate(color) * 255.0 + 0.5);
    YR_Output[p.y * YR_Size.x + p.x] = (c.w << 24) | (c.x << 16) | (c.y << 8) | c.z;
}
#endif
