// SPDX-License-Identifier: GPL-3.0-or-later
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
RWStructuredBuffer<uint> pixels : register(u0);
cbuffer Region : register(b0) { uint2 size; uint first; uint unused; };

uint ByteAt(uint pos) { return (data[pos >> 2] >> ((pos & 3u) * 8u)) & 255u; }
uint WordAt(uint pos) { return (data[pos >> 2] >> ((pos & 2u) * 8u)) & 65535u; }

[numthreads(8, 8, 1)]
void CS(uint3 id : SV_DispatchThreadID) {
    Op op = ops[first + id.z];
    uint2 p = uint2(op.origin) + id.xy;
    if (any(id.xy >= op.extent) || any(p >= size)) return;
    uint dest = p.y * size.x + p.x;
    uint color = op.ink;
    if (op.kind == 1) {
        if (all(id.xy > 0u) && all(id.xy + 1u < op.extent)) return;
    } else if (op.kind == 2 || op.kind == 6) {
        if (op.kind == 6) color = min(255u, 256u - 8u * min(p.y, size.y - 1u - p.y));
        uint old = pixels[dest];
        uint3 rgb = uint3(old >> 11, (old >> 5) & 63u, old & 31u);
        rgb = (rgb * (255u - color)) >> 8;
        color = (rgb.x << 11) | (rgb.y << 5) | rgb.z;
    } else if (op.kind == 3) {
        uint2 src = id.xy * op.sourceSize / op.extent;
        color = WordAt(op.offset + src.y * op.pitch + src.x * 2u);
        if (color == op.ink) return;
    } else if (op.kind == 4) {
        uint index = ByteAt(op.offset + id.y * op.pitch + id.x);
        if (!index) return;
        color = WordAt(op.palette + index * 2u);
    } else if (op.kind == 7) {
        uint a = ByteAt(op.offset + id.y * op.pitch + op.skip + id.x);
        uint3 shift = uint3(11, 5, 0), mask = uint3(31, 63, 31);
        uint3 under = (pixels[dest] >> shift) & mask;
        uint3 ink = (color >> shift) & mask;
        uint3 rgb = (ink * a + under * (255u - a) + 127u) / 255u;
        color = (rgb.x << 11) | (rgb.y << 5) | rgb.z;
    } else if (op.kind == 5) {
        uint bit = op.skip + id.x;
        if (!(ByteAt(op.offset + id.y * op.pitch + (bit >> 3)) & (128u >> (bit & 7u)))) return;
    }
    pixels[dest] = color;
}
)"
