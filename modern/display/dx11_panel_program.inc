// SPDX-License-Identifier: GPL-3.0-or-later
#include "dx11_color_shader.inc"
R"(
StructuredBuffer<uint> pixels : register(t0);
StructuredBuffer<uint> colors888 : register(t1);
cbuffer Geometry : register(b0) {
    uint2 logical, origin, extent;
    int2 topLeft;
    int4 cover[2];
    uint width; uint hasColors888;
};
bool Inside(int2 p, int4 rect) { return all(p >= rect.xy) && all(p < rect.zw); }
float4 PS(float4 position : SV_POSITION) : SV_TARGET {
    uint2 client = uint2(position.xy) - origin;
    int2 p = int2(((client * 2u + 1u) * logical) / (extent * 2u));
    if (Inside(p, cover[0]) || Inside(p, cover[1])) discard;
    uint2 local = uint2(p - topLeft);
    uint word = pixels[local.y * width + local.x];
    if (word > 65535u) discard;
    [branch] if (hasColors888) return float4(float3(UnpackBGRA8(colors888[local.y*width+local.x]).rgb)/255.0f,1.0f);
    return float4(Unpack565(word), 1.0f);
}
)"
