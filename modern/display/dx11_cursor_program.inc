// SPDX-License-Identifier: GPL-3.0-or-later
R"(
Texture2D<uint> indices : register(t0);
cbuffer CursorConstants : register(b0) {
    uint2 logical;
    uint2 origin;
    uint2 extent;
    int2 cursor;
    uint4 palette[32];
};
float4 PS(float4 position : SV_POSITION) : SV_TARGET {
    uint2 pixel = uint2(position.xy) - origin;
    int2 local = int2(((2u * pixel + 1u) * logical) / (2u * extent)) - cursor;
    uint index = indices.Load(int3(local, 0));
    if (index == 0u) discard;
    uint pair = palette[index >> 3][(index >> 1) & 3u];
    uint color = pair >> ((index & 1u) * 16u);
    uint red = (color >> 11) & 31u;
    uint green = (color >> 5) & 63u;
    uint blue = color & 31u;
    uint3 rgb = uint3((red << 3) | (red >> 2), (green << 2) | (green >> 4),
        (blue << 3) | (blue >> 2));
    return float4(float3(rgb) / 255.0f, 1.0f);
}
)"
