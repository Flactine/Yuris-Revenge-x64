// SPDX-License-Identifier: GPL-3.0-or-later
#include "dx11_color_shader.inc"
R"(
struct Op {
    int2 origin;
    uint2 extent;
    uint kind, ink, offset, pitch;
    uint2 sourceSize;
    uint palette, skip;
};
StructuredBuffer<Op> ops : register(t0);
StructuredBuffer<uint> data : register(t1);
StructuredBuffer<uint> art888 : register(t2);
RWStructuredBuffer<uint> pixels : register(u0);
RWStructuredBuffer<uint> colors888 : register(u1);
cbuffer Region : register(b0) { uint2 size; uint first; uint colorLimit; };

uint ByteAt(uint pos) { return (data[pos >> 2] >> ((pos & 3u) * 8u)) & 255u; }
uint WordAt(uint pos) { return (data[pos >> 2] >> ((pos & 2u) * 8u)) & 65535u; }

[numthreads(8, 8, 1)]
void CS(uint3 id : SV_DispatchThreadID) {
    Op op = ops[first + id.z];
    uint2 p = uint2(op.origin) + id.xy;
    if (any(id.xy >= op.extent) || any(p >= size)) return;
    uint dest = p.y * size.x + p.x;
    uint color = op.ink;
    uint detailedColor = 0u;
    [branch] if (colorLimit) detailedColor = Promote565(color);
    if (op.kind == 1) {
        if (all(id.xy > 0u) && all(id.xy + 1u < op.extent)) return;
    } else if (op.kind == 2 || op.kind == 6) {
        if (op.kind == 6) color = min(255u, 256u - 8u * min(p.y, size.y - 1u - p.y));
        uint keep888 = 255u-color;
        uint old = pixels[dest];
        uint3 rgb = uint3(old >> 11, (old >> 5) & 63u, old & 31u);
        rgb = (rgb * (255u - color)) >> 8;
        color = (rgb.x << 11) | (rgb.y << 5) | rgb.z;
        [branch] if (colorLimit) {
            uint3 detailed = UnpackBGRA8(colors888[dest]).rgb;
            // The legacy sentinel is not a color receiver. If an old command
            // shades it into a visible word, keep that exact fallback color.
            detailedColor = old>65535u ? Promote565(color) : OpaqueBGRA8((detailed*keep888+128u)>>8u);
        }
    } else if (op.kind == 3) {
        uint2 src = id.xy * op.sourceSize / op.extent;
        color = WordAt(op.offset + src.y * op.pitch + src.x * 2u);
        if (color == op.ink) return;
        [branch] if (colorLimit) {
            const bool valid = op.skip && op.skip <= colorLimit && colorLimit - op.skip >= op.sourceSize.x * op.sourceSize.y;
            detailedColor = valid ? art888[op.skip - 1u + src.y * op.sourceSize.x + src.x] : Promote565(color);
        }
    } else if (op.kind == 4) {
        uint index = ByteAt(op.offset + id.y * op.pitch + id.x);
        if (!index) return;
        color = WordAt(op.palette + index * 2u);
        [branch] if (colorLimit) {
            const bool valid = op.skip && op.skip <= colorLimit && colorLimit - op.skip >= 256u;
            detailedColor = valid ? art888[op.skip - 1u + index] : Promote565(color);
        }
    } else if (op.kind == 7) {
        uint a = ByteAt(op.offset + id.y * op.pitch + op.skip + id.x);
        uint3 shift = uint3(11, 5, 0), mask = uint3(31, 63, 31);
        uint3 under = (pixels[dest] >> shift) & mask;
        uint3 ink = (color >> shift) & mask;
        uint3 rgb = (ink * a + under * (255u - a) + 127u) / 255u;
        color = (rgb.x << 11) | (rgb.y << 5) | rgb.z;
        [branch] if (colorLimit) {
            uint3 fullInk = UnpackBGRA8(Promote565(op.ink)).rgb;
            uint3 fullBack = UnpackBGRA8(colors888[dest]).rgb;
            detailedColor = OpaqueBGRA8((fullInk*a + fullBack*(255u-a)+127u)/255u);
        }
    } else if (op.kind == 5) {
        uint bit = op.skip + id.x;
        if (!(ByteAt(op.offset + id.y * op.pitch + (bit >> 3)) & (128u >> (bit & 7u)))) return;
    }
    pixels[dest] = color;
    [branch] if (colorLimit) colors888[dest] = detailedColor;
}
)"
