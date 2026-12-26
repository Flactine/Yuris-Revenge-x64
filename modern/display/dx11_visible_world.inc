// SPDX-License-Identifier: GPL-3.0-or-later
R"(
// The stage sees only the visible colour and receiver-specific samples.
// Before filtering u0 is the raster coverage plane. After the last blend
// that same storage is an independent colour/Z view for the native compositor.
cbuffer World : register(b0) {
    uint4 header;
    uint4 device;
    uint2 extent;
    uint2 first;
    uint2 last;
    int2 origin;
    uint4 effects;
    float4 sunlight;
};
StructuredBuffer<uint> original : register(t0);
StructuredBuffer<uint> overlay : register(t1);
RWStructuredBuffer<uint> result : register(u0);

[numthreads(8, 8, 1)]
void Filter(uint2 p : SV_DispatchThreadID) {
    if (any(p >= extent)) return;
    uint i = p.x + p.y * extent.x;
    uint kind = result[i];
    bool visible = kind && all(p >= first) && all(p < last);
    result[i] = visible ? (kind << 16) | (original[i] & 65535u) : 0u;
    uint words, stride;
    result.GetDimensions(words, stride);
    uint pixels = extent.x * extent.y;
    [branch] if (!visible && words > pixels) result[pixels + i] = 0u;
}

[numthreads(8, 8, 1)]
void Resolve(uint2 p : SV_DispatchThreadID) {
    if (any(p >= extent)) return;
    uint i = p.x + p.y * extent.x;
    uint packed = result[i];
#ifdef LAST_PASS
    // A later pass may leave a pixel transparent. Preserve earlier colour
    // there while restoring the native sort depth, never the receiver class.
    uint base = original[i];
    if (packed >> 16u) base = (base & 0xffff0000u) | (packed & 65535u);
#else
    uint base = packed;
#endif
    uint ink = overlay[i];
    uint a = ink >> 24u;
    if ((packed >> 16u) && a) {
        uint3 rgb = (ink >> uint3(16, 8, 0)) & 255u;
        uint3 limits = uint3(31, 63, 31);
        uint3 before = (packed >> uint3(11, 5, 0)) & limits;
        uint3 outRGB = (before * (255u - a) * 255u + rgb * limits * a + 32512u) / 65025u;
        base = (base & 0xffff0000u) | (outRGB.r << 11) | (outRGB.g << 5) | outRGB.b;
    }
    result[i] = base;
}
)"
