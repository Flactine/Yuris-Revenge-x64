// SPDX-License-Identifier: GPL-3.0-or-later
// Synthetic provider only. Also exercise the shipped include in the test.
#include "../../game/extensions/render_pass.inc"

[numthreads(8,8,1)]
void Main(uint3 id : SV_DispatchThreadID) {
#if defined(LOCAL_PIXELS) || defined(REGIONAL_PIXELS)
    uint2 p = YR_SourcePixel(id);
#else
    uint2 p = id.xy;
#endif
    if (any(p >= YR_Size)) return;
    uint s = YR_Load(p);
    if (!YR_Visible(s)) {
        // An unconditional write may never cover the status, UI or shroud.
        YR_Output[p.y*YR_Size.x+p.x] = 0xffff00ffu;
        return;
    }
    uint g = YR_GroundAt(p);
    float3 c = YR_ColorAt(p,s) * 0.3 + float3(0.12,0.22,0.31);
    c += float3(YR_Surface(s)*0.04, YR_GroundSurface(g)*0.06, YR_Words[0].x/255.);
    c += 0.27*YR_ShadowedLight(p) + YR_LightOcclusion(p);
#ifndef LOCAL_PIXELS
    // Sample across two 16x8 pages. One moving unit affects untouched bins.
    if (p.x >= 32u && YR_Surface(YR_Load(p-uint2(32,0))) == YR_RECEIVER_SPRITE)
        c = float3(1,0,0);
#endif
    // Missing writes on newly uncovered terrain must not inherit old ink.
    if (YR_Surface(s) == YR_RECEIVER_SPRITE && (p.x & 1u)) return;
    YR_Write(p,float4(c,0.68));
}
