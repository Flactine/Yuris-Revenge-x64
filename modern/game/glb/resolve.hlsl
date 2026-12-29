// SPDX-License-Identifier: GPL-3.0-or-later
// Each slice includes a cleared margin. Out-of-range loads return zero.
Texture2DArray<uint4> body : register(t0);
Texture2DArray<uint4> turret : register(t1);
Texture2DArray<uint4> barrel : register(t2);
#include "lighting.inc"
Texture2D<uint> ramps : register(t3);
RWBuffer<uint> outputWords : register(u0);
RWBuffer<uint> coverage : register(u1);
cbuffer Bounds : register(b0) {
    int4 origin01;
    int4 origin2Image;
    uint width, height, shadowStart, castShadow;
    float2 sun;
    uint hasTurret, hasBarrel;
    uint4 slices;
    float4 light, halfway;
};

uint4 closer(uint4 a, uint4 b)
{
    return b.y && (!a.y || asfloat(b.x)>asfloat(a.x)) ? b : a;
}

uint2 resolvePixel(uint pixel)
{
    int2 xy=int2(pixel%width,pixel/width)+origin2Image.zw;
    uint4 colors=0;
    uint3 sum=0, lamp=0;
    uint gain=0;
    uint ordinary=0;
    uint count=0;
    [unroll] for (int i=0;i<4;++i) {
        int2 offset=int2(i&1,i>>1);
        int2 sampleXY=2*xy+offset;
        uint4 q=body.Load(int4(sampleXY-origin01.xy,slices.x,0));
        if (hasTurret) q=closer(q,turret.Load(int4(sampleXY-origin01.zw,slices.y,0)));
        if (hasBarrel) q=closer(q,barrel.Load(int4(sampleXY-origin2Image.xy,slices.z,0)));
        if (q.y) {
            int shade=glbShade((q.y>>16)&255,q.y>>24,(q.y>>8)&255,
                light.x,light.y,light.z,halfway.x,halfway.y,halfway.z);
            colors[i]=ramps.Load(int3(shade,q.y&255,0));
            if (colors[i]<16 || colors[i]>31) {
                uint3 rgb=(q.z>>uint3(16,8,0))&255u;
                sum+=min(255u,(rgb*(368u+27u*uint(shade))+400u)/800u+uint(max(0,shade-22))*4u);
                ++ordinary;
            }
            if (q.w&0xffffffu) {
                lamp+=(q.w>>uint3(16,8,0))&255u;
                gain=max(gain,q.w>>24);
            }
            ++count;
            if (castShadow) {
                float2 p=xy+.25+.5*offset;
                precise float h=max(0.f,.5f*asfloat(q.x)-.8660254f*p.y);
                precise float2 ground=p+sun*h;
                int2 target=int2(floor(ground))-origin2Image.zw+32;
                if (all(uint2(target)<uint2(width+64,height+64)))
                    InterlockedOr(coverage[target.y*(width+64)+target.x],1u);
            }
        }
    }
    if (count<2) return 0;
    uint best=0, result=0;
    [unroll] for (int k=0;k<4;++k) {
        uint c=colors[k];
        uint matches=uint(colors.x==c)+uint(colors.y==c)+uint(colors.z==c)+uint(colors.w==c);
        if (c && matches>best) { best=matches; result=c; }
    }
    uint3 lit=(sum+ordinary/2u)/max(1u,ordinary);
    lamp=(lamp+2u)/4u;
    return uint2((result<<24)|(lit.r<<16)|(lit.g<<8)|lit.b,
                 (gain<<24)|(lamp.r<<16)|(lamp.g<<8)|lamp.b);
}

// Keep the original fallback index and the independent true-color pixel together.
[numthreads(64,1,1)]
void Resolve(uint3 tid:SV_DispatchThreadID)
{
    if (tid.x>=width*height) return;
    uint at=tid.x*(1u+slices.w);
    uint2 pixel=resolvePixel(tid.x);
    outputWords[at]=pixel.x;
    if (slices.w) outputWords[at+1]=pixel.y;
}

// Read only the original mask. Added pixels must never seed more coverage.
[numthreads(64,1,1)]
void Shadow(uint3 tid:SV_DispatchThreadID)
{
    uint base=tid.x*4, packed=0, pitch=width+64, rows=height+64;
    if (base>=pitch*rows) return;
    [unroll] for (uint j=0;j<4;++j) {
        uint pos=base+j;
        if (pos<pitch*rows) {
            uint x=pos%pitch,y=pos/pitch,c=coverage[pos];
            if (!c && x && x+1<pitch && y && y+1<rows &&
                ((coverage[pos-1]&coverage[pos+1]) || (coverage[pos-pitch]&coverage[pos+pitch])))
                c=2;
            packed|=c<<(8*j);
        }
    }
    outputWords[shadowStart+tid.x]=packed;
}
