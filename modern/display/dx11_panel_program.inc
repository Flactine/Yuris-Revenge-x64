// SPDX-License-Identifier: GPL-3.0-or-later
R"(
StructuredBuffer<uint> pixels : register(t0);
cbuffer Geometry : register(b0) {
    uint2 logical, origin, extent;
    int2 topLeft;
    int4 cover[2];
    uint width;
};
bool Inside(int2 p, int4 rect) { return all(p >= rect.xy) && all(p < rect.zw); }
float4 PS(float4 position : SV_POSITION) : SV_TARGET {
    uint2 client = uint2(position.xy) - origin;
    int2 p = int2(((client * 2u + 1u) * logical) / (extent * 2u));
    if (Inside(p, cover[0]) || Inside(p, cover[1])) discard;
    uint2 local = uint2(p - topLeft);
    uint word = pixels[local.y * width + local.x];
    if (word > 65535u) discard;
    uint3 rgb = uint3(word >> 11, (word >> 5) & 63u, word & 31u);
    rgb = (rgb << uint3(3, 2, 3)) | (rgb >> uint3(2, 4, 2));
    return float4(float3(rgb) / 255.0f, 1);
}
)"
