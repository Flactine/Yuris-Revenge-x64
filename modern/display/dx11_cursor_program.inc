// SPDX-License-Identifier: GPL-3.0-or-later
#include "dx11_color_shader.inc"
R"(
Texture2D<uint> indices : register(t0);
cbuffer CursorConstants : register(b0) {
    uint2 logical;
    uint2 origin;
    uint2 extent;
    int2 cursor;
#ifdef CURSOR_RGB888
    uint4 palette[64];
#else
    uint4 palette[32];
#endif
};
float4 PS(float4 position : SV_POSITION) : SV_TARGET {
    uint2 pixel = uint2(position.xy) - origin;
    int2 local = int2(((2u * pixel + 1u) * logical) / (2u * extent)) - cursor;
    uint index = indices.Load(int3(local, 0));
    if (index == 0u) discard;
#ifdef CURSOR_RGB888
    return float4(float3(UnpackBGRA8(palette[index >> 2][index & 3u]).rgb) / 255.0f, 1.0f);
#else
    uint pair = palette[index >> 3][(index >> 1) & 3u];
    uint color = pair >> ((index & 1u) * 16u);
    return float4(Unpack565(color), 1.0f);
#endif
}
)"
