// SPDX-License-Identifier: GPL-3.0-or-later
// One depth-free union for every selected opaque part, at 2x resolution.
cbuffer GroundPose : register(b0) {
    float4 u,v,unused,rect;
};
float4 VS(float3 p : POSITION) : SV_Position
{
    precise float2 xy=float2(u.x,v.x)*p.x+float2(u.y,v.y)*p.y+
                      float2(u.z,v.z)*p.z+float2(u.w,v.w);
    xy=round(xy*32.f)/32.f-rect.xy;
    return float4(xy.x/256.f-1.f,1.f-xy.y/256.f,.5f,1.f);
}
uint PS() : SV_Target { return 1; }
