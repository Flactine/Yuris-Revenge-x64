// SPDX-License-Identifier: GPL-3.0-or-later
#include "dx11_color_shader.inc"
R"(
Texture2D<uint> artwork : register(t0);
Texture2D<uint> background : register(t1);
Texture2D<uint> fieldLeft : register(t2);
Texture2D<uint> fieldCenter : register(t3);
Texture2D<uint> fieldRight : register(t4);
Texture2D<uint> digits : register(t5);
cbuffer MenuGeometry : register(b0) {
    uint2 logical;
    uint2 origin;
    uint2 extent;
    int2 topLeft;
    uint indexed;
    int disabledAlpha;
    int2 gripSize;
    int4 occlusion[2];
    int2 trackSize;
    int gripLeft;
    int backgroundAlpha;
    uint light, shadow, middle;
    int gripWidth;
    int number;
    uint textColor;
    int lineHeight, spacing;
    int2 leftSize, centerSize, rightSize;
    int glyphHeight, fieldWidth;
    int2 textOrigin;
    int firstWidth, secondWidth;
};
cbuffer MenuPalette : register(b1) { uint4 colors[32]; };
cbuffer MenuPalette888 : register(b2) { uint4 colors888[64]; };

bool Inside(int2 pixel, int4 area) {
    return all(pixel >= area.xy) && all(pixel < area.zw);
}

// The second bevel overwrites the right edge of the first one. With no
// readout its width is -1 and its reversed inner line changes two corners.
uint Bevel(int2 p, int w) {
    int h = trackSize.y;
    if (p.y == -2) return p.x == w + 1 ? middle : light;
    if (p.y == h + 1) return (p.x == -2 || (number < 0 && p.x == w - 1)) ? middle : shadow;
    if (p.x == -2) return light;
    if (p.x == w + 1) return shadow;
    if (p.y == -1) return p.x == w ? middle : shadow;
    if (p.y == h) return (p.x == -1 || (number < 0 && p.x == w)) ? middle : light;
    return p.x == -1 ? shadow : light;
}

bool TextPixel(int2 p) {
    int2 q = p - textOrigin;
    if (q.y < 0 || q.y >= glyphHeight || p.y < 0 || p.y > trackSize.y || q.x < 0) return false;
    int digit = number;
    if (q.x >= firstWidth) {
        q.x -= firstWidth + spacing;
        if (q.x < 0 || q.x >= secondWidth) return false;
        digit = 0;
    } else if (number == 10) {
        digit = 1;
    }
    uint bits = digits.Load(int3(q.x >> 3, digit * glyphHeight + q.y, 0));
    return (bits & (128u >> (uint(q.x) & 7u))) != 0u;
}

// SurfaceCache::Draw tiles the middle PCX with a centered source margin.
// Both end caps are opaque blits, with the right cap painted last.
bool FieldPixel(int2 q, out uint color) {
    color = 0;
    if (q.x < 0 || q.x >= fieldWidth || q.y < 0) return false;
    int rightX = q.x - fieldWidth + rightSize.x;
    if (rightX >= 0 && q.y < rightSize.y) {
        color = fieldRight.Load(int3(rightX, q.y, 0));
    } else if (all(q < leftSize)) {
        color = fieldLeft.Load(int3(q, 0));
    } else if (q.y < centerSize.y) {
        int margin = max(centerSize.x - fieldWidth, 0) / 2;
        color = fieldCenter.Load(int3((q.x + margin) % centerSize.x, q.y, 0));
    } else return false;
    return true;
}

float4 PS(float4 position : SV_POSITION) : SV_TARGET {
    uint2 client = uint2(position.xy) - origin;
    int2 pixel = int2(((client * 2u + 1u) * logical) / (2u * extent));
    if (Inside(pixel, occlusion[0]) || Inside(pixel, occlusion[1])) discard;
    uint color;
    int alpha = disabledAlpha;
    if (gripLeft) {
        int2 p = pixel - topLeft - 2;
        int end = trackSize.x - (number >= 0 ? fieldWidth : 0);
        if (p.y >= trackSize.y + 2) {
            if (!FieldPixel(p - int2(end + 1, -1), color)) discard;
            alpha = -1;
        } else if (number >= 0 && p.x >= end) {
            int2 local = p - int2(end + 2, 0);
            alpha = -1;
            if (TextPixel(p)) {
                color = textColor;
            } else if (local.x < 0 || local.x >= fieldWidth - 2 || p.y < 0 || p.y >= trackSize.y) {
                color = Bevel(local, fieldWidth - 2);
            } else if (!FieldPixel(local + 1, color)) {
                color = background.Load(int3(p, 0));
                alpha = backgroundAlpha;
            }
        } else if (p.x < 0 || p.x >= end - (number < 0 ? 1 : 0) || p.y < 0 || p.y >= trackSize.y) {
            color = Bevel(p, end);
            alpha = -1;
        } else if (p.x >= gripLeft && p.x < gripLeft + gripWidth) {
            // Match DSurface's integer source coordinates for scaled PCX art.
            int2 source = p - int2(gripLeft, 0);
            int2 area = int2(gripWidth, trackSize.y);
            if (any(gripSize != area)) source = source * gripSize / area;
            color = artwork.Load(int3(source, 0));
        } else {
            color = background.Load(int3(p, 0));
            alpha = backgroundAlpha;
        }
    } else {
        color = artwork.Load(int3(pixel - topLeft, 0));
        if (indexed) {
            if (!color) discard;
            [branch] if (indexed == 2u) {
                uint original = colors888[color >> 2u][color & 3u];
                return float4(float3(UnpackBGRA8(original).rgb) / 255.0f, 1.0f);
            }
            uint pair = colors[color >> 3][(color >> 1) & 3u];
            color = (pair >> ((color & 1u) * 16u)) & 65535u;
        }
    }
    uint3 rgb = uint3(color >> 11, (color >> 5) & 63u, color & 31u);
    if (alpha >= 0) rgb = (rgb * uint(255 - alpha)) >> 8;
    rgb = (rgb << uint3(3, 2, 3)) | (rgb >> uint3(2, 4, 2));
    return float4(float3(rgb) / 255.0f, 1.0f);
}
)"
