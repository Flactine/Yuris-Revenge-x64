// SPDX-License-Identifier: GPL-3.0-or-later
#include "render_pass.inc"

// Diagnostic only. A narrow strip marks visible surfaces, changing colour
// with simulation time. No effect on the rest of the battlefield.
[numthreads(8,8,1)]
void Main(uint3 id : SV_DispatchThreadID) {
    uint2 p = id.xy;
    uint sampleValue = YR_Load(p);
    if (!YR_Visible(sampleValue) || p.y >= YR_First.y + 12u) return;
    float3 color = YR_Surface(sampleValue) >= YR_RECEIVER_SPRITE ?
        float3(1.0, 0.6, 0.1) : float3(0.0, 1.0, 1.0);
    if (YR_TerrainLevel(sampleValue) >= 0 && YR_TerrainRamp(sampleValue) > 0)
        color = float3(0.2, 1.0, 0.2);
    int height = YR_BuildingHeight(sampleValue);
    if (height >= 0) color = float3(1.0, saturate(height / 64.0), 0.6);
    uint detail = YR_SurfaceDetail(p);
    if (YR_FacadeLayer(detail) == 1) color = float3(0.8, 0.7, 0.3);
    if (YR_VoxelPart(detail)) color = YR_VoxelNormal(detail)*0.5 + 0.5;
    if (YR_BridgeLevel(YR_GroundAt(p)) >= 0) color = float3(0.5, 0.8, 0.4);
    float3 local = YR_ShadowedLight(p);
    if (any(local > 0.0)) color = saturate(local);
    YR_Write(p, float4(color, asfloat(YR_Words[0].x)));
}
