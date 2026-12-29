// SPDX-License-Identifier: GPL-3.0-or-later
cbuffer Pose : register(b0) {
    float4 u, v, w, rect;
};
Buffer<uint> materials : register(t0);
struct Output {
    float4 clip : SV_Position;
    float3 normal : NORMAL;
    float4 tangent : TEXCOORD2;
    float3 uvDepth : TEXCOORD0;
    nointerpolation uint material : TEXCOORD1;
};
float3 direction(uint code)
{
    return float3((code>>uint3(0,10,20))&1023u)-511.f;
}
Output VS(float3 pos : POSITION, float3 normal : NORMAL, float2 uv : TEXCOORD,
          uint material : MATERIAL, uint vertex : SV_VertexID)
{
    float4 p=float4(pos,1);
    float2 screen=(float2(dot(u,p),-dot(v,p))-rect.xy)*rect.zw;
    float depth=dot(w,p);
    Output o;
    o.clip=float4(2*screen.x-1,1-2*screen.y,0.5+depth/32768,1);
    o.normal=float3(dot(u.xyz,normal),dot(v.xyz,normal),dot(w.xyz,normal));
    o.uvDepth=float3(uv,depth);
    o.material=material;
    o.tangent=0;
    [branch] if (material&0x80000000u) {
        uint code=materials[materials[(material&0x7fffffffu)+14]+vertex];
        if (code) {
            float3 t=direction(code);
            float signView=dot(cross(u.xyz,v.xyz),w.xyz)<0 ? -1.f : 1.f;
            o.tangent=float4(dot(u.xyz,t),dot(v.xyz,t),dot(w.xyz,t),code&0x80000000u ? -signView : signView);
        }
    }
    return o;
}
uint address(float x, uint width, uint mode)
{
    if (mode==1) x=saturate(x);
    else if (mode==2) x=1-abs(2*frac(.5*x)-1);
    else x=frac(x);
    return min(width-1,uint(x*width));
}
uint sampleMap(uint descriptor, float2 uv, uint fallback)
{
    uint base=materials[descriptor];
    uint value=fallback;
    [branch] if (base!=0u) {
        uint width=materials[descriptor+1],height=materials[descriptor+2],wrap=materials[descriptor+3];
        value=materials[base+address(uv.x,width,wrap&3)+width*address(uv.y,height,wrap>>2)];
    }
    return value;
}
uint4 PS(Output i) : SV_Target
{
    uint at=i.material&0x7fffffffu;
    uint packed=materials[at];
    uint albedo=sampleMap(at+1,i.uvDepth.xy,(materials[at+9]<<8)|(packed&255));
    uint mr=sampleMap(at+5,i.uvDepth.xy,(packed>>8)&255u);
    uint emission=0;
    [branch] if (packed&0x10000u) emission=sampleMap(at+16,i.uvDepth.xy,materials[at+15]);
    float3 normal=i.normal;
    [branch] if (abs(i.tangent.w)>.5f && dot(normal,normal)>1.e-12f) {
        uint code=sampleMap(at+10,i.uvDepth.xy,0);
        float3 axis=normalize(normal);
        float3 t=i.tangent.xyz-axis*dot(i.tangent.xyz,axis);
        if (code && dot(t,t)>1.e-10f) {
            t=normalize(t);
            float3 local=direction(code);
            normal=t*local.x+cross(axis,t)*(i.tangent.w<0 ? -local.y : local.y)+axis*local.z;
        }
    }
    float3 n=normal/max(1.e-10,dot(abs(normal),float3(1,1,1)));
    float2 oct=n.z>=0 ? n.xy : (1-abs(n.yx))*float2(n.x>=0 ? 1 : -1,n.y>=0 ? 1 : -1);
    uint2 code=uint2(saturate(.5+.5*oct)*254+.5);
    return uint4(asuint(i.uvDepth.z),(albedo&255)|(mr<<8)|(code.x<<16)|(code.y<<24),albedo>>8,emission);
}
