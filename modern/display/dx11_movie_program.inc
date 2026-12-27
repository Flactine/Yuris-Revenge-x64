// SPDX-License-Identifier: GPL-3.0-or-later
R"(
Texture2D<uint> luma : register(t0);
Texture2D<uint> cb : register(t1);
Texture2D<uint> cr : register(t2);
Texture2D<uint> subtitle : register(t3);
cbuffer Geometry : register(b0) {
    uint2 logical;
    uint2 origin;
    uint2 extent;
    int2 topLeft;
    int4 cover[2];
    uint fullRange;
    uint format;
    uint2 sourceSize;
    uint2 destinationSize;
    uint transparent;
    uint hasOverlay;
    int4 caption;
    int4 overlay[2];
};
bool Inside(int2 p, int4 rect) {
    return all(p >= rect.xy) && all(p < rect.zw);
}
uint3 Movie_Expand565(uint color) {
    uint3 rgb = uint3(color >> 11, (color >> 5) & 63u, color & 31u);
    return (rgb << uint3(3, 2, 3)) | (rgb >> uint3(2, 4, 2));
}
float4 PS(float4 position : SV_POSITION) : SV_TARGET {
    uint2 client = uint2(position.xy) - origin;
    int2 screen = int2(((2u * client + 1u) * logical) / (2u * extent));
    if (Inside(screen, cover[0]) || Inside(screen, cover[1])) discard;
    [branch] if (hasOverlay && (Inside(screen, overlay[0]) || Inside(screen, overlay[1]))) discard;
    uint2 p = uint2(screen - topLeft);
    uint3 rgb;
    bool hole = false;
    [branch] if (format == 0u) {
        uint y = luma.Load(int3(p, 0));
        uint u = cb.Load(int3(p / 2u, 0));
        uint v = cr.Load(int3(p / 2u, 0));
#ifdef MOVIE_RGB888
        rgb = Movie_RGB888(y, u, v, fullRange != 0u);
#else
        rgb = Movie_Expand565(fullRange ? Movie_RGB565_Full(y, u, v, p) : Movie_RGB565(y, u, v, p));
#endif
    } else {
        // DSurface scales with floor(), independently of viewport sampling.
        // t0 holds raw indices or words. t1 holds the unmodified CPL bytes.
        p = (p * sourceSize) / destinationSize;
        uint color = luma.Load(int3(p, 0));
        [branch] if (format == 1u) {
            hole = transparent != 0u && color == 0u;
            uint i = color * 3u;
            uint r = cb.Load(int3(i, 0, 0)) & 63u;
            uint g = cb.Load(int3(i + 1u, 0, 0)) & 63u;
            uint b = cb.Load(int3(i + 2u, 0, 0)) & 63u;
#ifdef MOVIE_RGB888
            const uint3 c = uint3(r, g, b);
            rgb = (c << 2u) | (c >> 4u);
#else
            rgb = Movie_Expand565(((r >> 1u) << 11u) | (g << 5u) | (b >> 1u));
#endif
        } else if (format == 2u) {
#ifdef MOVIE_RGB888
            const uint3 c = uint3(color >> 10u, color >> 5u, color) & 31u;
            rgb = (c << 3u) | (c >> 2u);
#else
            // Match Hicolor_Set_Color_Mode(COLORMODE_565), including G bit 0.
            rgb = Movie_Expand565(((color & 0x7fe0u) << 1u) | (color & 31u));
#endif
        } else {
            rgb = Movie_Expand565(color);
        }
    }
    // Both the colour key and the placement belong to the decoded image,
    // before it is cropped or scaled to the window.
    [branch] if (Inside(int2(p), caption)) {
        uint ink = subtitle.Load(int3(int2(p) - caption.xy, 0));
        if (ink != 0u) {
            rgb = Movie_Expand565(ink);
            hole = false;
        }
    }
    if (hole) discard;
    return float4(float3(rgb) / 255.0f, 1.0f);
}
)"
