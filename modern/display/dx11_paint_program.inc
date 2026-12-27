// SPDX-License-Identifier: GPL-3.0-or-later
#include "dx11_color_shader.inc"
R"(
Buffer<uint> src : register(t0);
Texture2D<uint> released : register(t1);
cbuffer Geometry : register(b0) {
    uint2 logical, extent;
    uint2 origin;
    uint plane, first;
    int4 drop, tip, maskBounds;
};
struct Vertex {
    float4 position : SV_POSITION;
    nointerpolation int4 bounds : TEXCOORD0;
    nointerpolation uint4 image : TEXCOORD1;
    nointerpolation uint4 style : TEXCOORD2;
};
Vertex VS(uint vertex : SV_VertexID, uint instance : SV_InstanceID) {
    Vertex o;
    uint i = 7 + 12 * (instance + first);
    o.bounds = int4(src[i], src[i+1], src[i+2], src[i+3]);
    o.image = uint4(src[i+4], src[0] + src[i+5], src[i+6], src[i+7]);
    o.style = uint4(src[i+8], src[i+9], src[i+10], src[i+11]);
    bool right = vertex == 1 || vertex == 4 || vertex == 5;
    bool bottom = vertex == 2 || vertex == 3 || vertex == 5;
    int2 corner = int2(right ? o.bounds.z : o.bounds.x, bottom ? o.bounds.w : o.bounds.y);
    uint2 edge = uint2(clamp(corner, int2(0,0), int2(logical)));
    uint2 target = (2u * edge * extent + logical - 1u) / (2u * logical);
    o.position = float4(float2(target) / float2(extent) * float2(2,-2) + float2(-1,1), 0, 1);
    return o;
}
bool Inside(int2 p, int4 r) { return all(p >= r.xy) && all(p < r.zw); }
uint ByteAt(uint address) { return (src[address >> 2] >> ((address & 3u) * 8u)) & 255u; }
uint Tint(uint pixel, uint color, uint alpha) {
    uint3 mask = uint3(0xf800,0x07e0,0x001f);
    uint3 result = ((((pixel & mask) * (255u - alpha))
        + ((color & mask) * alpha)) >> 8) & mask;
    return result.r | result.g | result.b;
}
float4 PS(Vertex v) : SV_TARGET {
    uint2 client = uint2(v.position.xy) - origin;
    int2 p = int2(((client * 2u + 1u) * logical) / (2u * extent));
    if ((plane == 0 && Inside(p,drop)) || (plane < 2 && Inside(p,tip))) discard;
    uint2 q = uint2(p - v.bounds.xy);
    uint2 size = uint2(v.bounds.zw - v.bounds.xy);
    uint color = v.style.x;
    float opacity = 1.0f;
    if (v.image.x == 10) {
        opacity = ByteAt(v.image.y + v.image.z * q.y + q.x + v.image.w) / 255.0f;
    } else if (v.image.x == 1) {
        uint x = q.x + v.image.w;
        uint bits = ByteAt(v.image.y + v.image.z * q.y + (x >> 3));
        if (!(bits & (128u >> (x & 7u)))) discard;
    } else if (v.image.x == 2 || v.image.x == 3 || (v.image.x >= 5 && v.image.x <= 7)) {
        uint2 wh = v.style.yz;
        uint2 xy = v.image.x != 3 ? q * wh / size : (q + (max(size, wh) - size) / 2u) % wh;
        if (v.image.x == 5) {
            xy = q * uint2(v.image.w & 65535u, v.image.w >> 16) / size;
            if (any(xy >= wh)) discard;
        }
        uint address = v.image.y + xy.y * v.image.z + 2u * xy.x;
        color = ByteAt(address) | (ByteAt(address + 1u) << 8);
        if (v.image.x <= 3 && color == v.style.w) discard;
        if (v.image.x != 5 && v.image.w != 0) color = Tint(color,v.style.x,v.image.w - 1u);
        if (v.image.x == 6) {
            uint2 d = size - q - 1u;
            uint i = min(min(q.x,q.y),min(d.x,d.y));
            uint light = v.style.w & 256u ? 0u : 65535u;
            uint alpha = v.style.w & 255u;
            if (i < 2) {
                if (q.y == i && d.x > i) color = Tint(color,light,alpha);
                if (d.y == i) color = Tint(color,65535u - light,alpha);
                if (q.x == i && q.y > i) color = Tint(color,light,alpha);
                if (d.x == i && d.y > i) color = Tint(color,65535u - light,alpha);
            }
        } else if (v.image.x == 7) {
            if (v.style.w > 1) color = Tint(color,0,v.image.w - 1u);
            if (v.style.w > 2) color = Tint(color,0,v.image.w - 1u);
        }
    } else if (v.image.x == 9) {
        if (q.y < 3u || q.y >= 9u) {
            uint under = v.style.w;
            if (under == 0xffffffffu) {
                uint address = v.image.y + q.y * v.image.z + 2u * q.x;
                under = ByteAt(address) | (ByteAt(address + 1u) << 8);
                if (v.image.w != 0) under = Tint(under,0,v.image.w - 1u);
            }
            color = Tint(under,color,((255u * (q.x + 1u)) / 32u) & 255u);
        }
    } else if (v.image.x == 8) {
        [branch] if (maskBounds.z) {
            int2 m = p - maskBounds.xy;
            if (released.Load(int3(m.x >> 4, m.y, 0)) & (65536u << (m.x & 15))) discard;
        }
        uint index = ByteAt(v.image.y + q.y * v.image.z + q.x);
        if (!index) discard;
        const uint count = src[6];
        [branch] if (v.style.x && v.style.x <= count && count - v.style.x >= 255u) {
            uint original = src[(src[0] >> 2) - count + v.style.x - 1u + index];
            uint3 channels = UnpackBGRA8(original).rgb;
            if (src[1] && Inside(p,int4(src[2],src[3],src[4],src[5])))
                channels = (channels * (256u - src[1]) + 128u) >> 8;
            return float4(float3(channels) / 255.0f, 1.0f);
        }
        uint address = v.image.y - v.image.w + index * 2u;
        color = ByteAt(address) | (ByteAt(address + 1u) << 8);
    } else if (v.image.x == 4) {
        uint2 d = size - q - 1u;
        uint i = min(min(q.x,q.y),min(d.x,d.y));
        if (i >= 2 || (q.y == i && q.x >= v.image.z && q.x < v.image.w && d.x > i)) discard;
        if ((q.x == i && d.y == i) || (q.y == i && d.x == i)) color = v.style.z;
        else color = ((q.x == i || q.y == i) == (i == 0)) ? v.style.x : v.style.y;
    }
    uint3 rgb = uint3(color >> 11, (color >> 5) & 63u, color & 31u);
    if (src[1] && Inside(p,int4(src[2],src[3],src[4],src[5]))) rgb = (rgb * (256u - src[1])) >> 8;
    rgb = (rgb << uint3(3,2,3)) | (rgb >> uint3(2,4,2));
    return float4(float3(rgb) / 255.0f, opacity);
}
)"
