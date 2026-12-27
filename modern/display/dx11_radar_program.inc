// SPDX-License-Identifier: GPL-3.0-or-later
R"(
ByteAddressBuffer footprints : register(t0);
RWStructuredBuffer<uint> ground : register(u0);
cbuffer Patch : register(b0) {
    uint2 origin;
    uint2 extent;
    uint pitch;
    uint stride;
    float2 stepSize;
    float inverseArea;
    uint3 unused;
};

uint ReadChannel(uint pos) {
    return (footprints.Load(pos & ~3u) >> ((pos & 3u) * 8u)) & 255u;
}

[numthreads(8, 8, 1)]
void FilterRadar(uint3 tid : SV_DispatchThreadID) {
    if (any(tid.xy >= extent)) return;
    uint2 xy = tid.xy + origin;
    uint i = xy.y * pitch + xy.x;
    uint pos = i * stride * 4u;
    float4 edges = asfloat(footprints.Load4(pos));
    uint size = footprints.Load(pos + 16u);
    uint nx = size & 65535u, ny = size >> 16;
    if (nx > 1024u || ny > 1024u || nx * ny * 3u > (stride - 5u) * 4u) return;
    pos += 20u;
    precise float3 sum = 0;
    for (uint y = 0u; y < ny; ++y) {
        float wy = ny == 1u ? stepSize.y : y == 0u ? edges.z : y + 1u == ny ? edges.w : 1.0f;
        for (uint x = 0u; x < nx; ++x) {
            float wx = nx == 1u ? stepSize.x : x == 0u ? edges.x : x + 1u == nx ? edges.y : 1.0f;
            precise float weight = wx * wy * inverseArea;
            sum += float3(ReadChannel(pos), ReadChannel(pos+1u), ReadChannel(pos+2u)) * weight;
            pos += 3u;
        }
    }
    // The legacy +0.5 is double precision. Compare the fractional part to
    // avoid rounding a value just below a half up during float addition.
    uint3 rgb = min(uint3(sum) + uint3(frac(sum) >= 0.5f), 255u);
    // Cache the filtered RGB triple in the existing word, like House/Flash.
    // A later draw may select either output without rebuilding dirty tiles.
    ground[i] = (rgb.r << 16u) | (rgb.g << 8u) | rgb.b;
}
)"
