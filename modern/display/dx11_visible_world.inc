// SPDX-License-Identifier: GPL-3.0-or-later
R"(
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
cbuffer Layout : register(b2) {
    uint inputBase, layerBase, shadowBase, options;
};
StructuredBuffer<uint> original : register(t0);
StructuredBuffer<uint> overlay : register(t1);
StructuredBuffer<uint> original888 : register(t2);
RWStructuredBuffer<uint> result : register(u0);

[numthreads(8, 8, 1)]
void Filter(uint2 p : SV_DispatchThreadID) {
    if (any(p >= extent)) return;
    uint i = p.x + p.y * extent.x;
    uint pixels = extent.x * extent.y;
    uint kind = result[inputBase + i];
    bool visible = kind && all(p >= first) && all(p < last);
    result[inputBase + i] = visible ? (kind << 16) | (original[i] & 65535u) : 0u;
    if (visible) return;
    if (inputBase) result[i] = 0u;
    if (options & 32u) result[inputBase + pixels + i] = 0u;
    if (layerBase) {
        result[layerBase + i] = 0u;
        result[layerBase + pixels + i] = 0u;
    }
}

// The coverage/geometry pass must have finished on every tile. Read only
// its masked, immutable ranges. Never sample the native sort/depth plane.
float ReceiverHeight(uint i, uint pixels) {
    uint tag = result[inputBase+i] >> 16u;
    uint g = result[layerBase+i];
    int level = (g & 0x40000000u) ? int((g >> 24u) & 63u) :
        (g & 32768u) ? int((g >> 9u) & 63u) : 0;
    float body = (tag & 15u) == 8u ? float((tag >> 4u) & 255u) - 1.0 : 0.0;
    return 15.0 * level + max(body, 0.0);
}
float Blocked(uint2 p, uint source, uint i, uint pixels) {
    int2 q = int2(asint(source << 16) >> 16, asint(source) >> 16);
    if (any(q < int2(first)) || any(q >= int2(last))) return 0;
    uint end = uint(q.y)*extent.x + uint(q.x);
    if (!(result[inputBase+end] >> 16u)) return 0;
    float2 delta = float2(q) - float2(p);
    float distance = max(abs(delta.x), abs(delta.y));
    uint steps = min(12u, uint(ceil(distance / 3.0)));
    if (steps < 2u) return 0;
    float h0 = ReceiverHeight(i, pixels) + 1.5;
    float h1 = ReceiverHeight(end, pixels) + 6.0;
    float obstruction = 0;
    [loop] for (uint s = 1; s < steps; ++s) {
        float t = float(s) / float(steps);
        uint2 m = uint2(round(float2(p) + delta*t));
        uint j = m.y*extent.x + m.x;
        // Unknown intervals cannot be used to infer a hidden blocker.
        if (!(result[inputBase+j] >> 16u)) return 0;
        float rise = ReceiverHeight(j, pixels) - lerp(h0, h1, t);
        obstruction = max(obstruction, saturate((rise - 1.0) / (4.0 + 0.025*distance)));
    }
    return obstruction * 0.88;
}
uint3 Decode(uint rgb) { return (rgb >> uint3(20,10,0)) & 1023u; }

// Only the two strongest individual contributions require a trace. The
// tail still contributes as usual. All private source coordinates stay on
// the GPU. Replace the first pair with the two published output words.
[numthreads(8,8,1)]
void Shadow(uint2 p : SV_DispatchThreadID) {
    if (any(p >= extent)) return;
    uint pixels = extent.x * extent.y;
    uint i = p.y*extent.x + p.x;
    uint at = shadowBase + i;
    uint3 energy = Decode(result[inputBase + pixels + i]);
    uint3 reduced = energy;
    uint loss = 0;
    [branch] if (any(energy)) {
        float3 cut = 0;
        [unroll] for (uint k = 0; k < 2; ++k) {
            uint slot = at + 2*k*pixels;
            uint rgb = result[slot];
            [branch] if (rgb) cut += Decode(rgb) * Blocked(p, result[slot+pixels], i, pixels);
        }
        reduced -= min(energy, uint3(cut+0.5));
        loss = uint(255.0 * (1.0 - float(reduced.x+reduced.y+reduced.z) /
            float(energy.x+energy.y+energy.z)) + 0.5);
    }
    result[at] = (reduced.r << 20) | (reduced.g << 10) | reduced.b;
    result[at + pixels] = loss;
}

[numthreads(8, 8, 1)]
void Resolve(uint2 p : SV_DispatchThreadID) {
    if (any(p >= extent)) return;
    uint i = p.x + p.y * extent.x;
    uint packed = result[inputBase + i];
    bool eligible = (packed >> 16u) != 0u;
#ifdef LAST_PASS
    uint base = original[i];
    if (eligible) base = (base & 0xffff0000u) | (packed & 65535u);
    if (inputBase && !eligible) result[i] = original888[i];
#else
    uint base = packed;
#endif
    uint ink = overlay[i];
    uint a = ink >> 24u;
    if (eligible && a) {
        uint3 rgb = (ink >> uint3(16, 8, 0)) & 255u;
        uint3 limits = uint3(31, 63, 31);
        uint3 before = (packed >> uint3(11, 5, 0)) & limits;
        uint3 outRGB = (before * (255u - a) * 255u + rgb * limits * a + 32512u) / 65025u;
        base = (base & 0xffff0000u) | (outRGB.r << 11) | (outRGB.g << 5) | outRGB.b;
        if (inputBase) {
            uint hi = result[i];
            uint3 full = (hi >> uint3(16,8,0)) & 255u;
            full = (full * (255u-a) + rgb*a + 127u) / 255u;
            result[i] = (hi & 0xff000000u) | (full.r<<16) | (full.g<<8) | full.b;
        }
    }
    result[inputBase + i] = base;
}
)"
