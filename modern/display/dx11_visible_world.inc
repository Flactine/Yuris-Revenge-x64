// SPDX-License-Identifier: GPL-3.0-or-later
#include "dx11_world_ink.inc"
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
RWStructuredBuffer<uint> detached : register(u1);
RWStructuredBuffer<uint> pageOrigins : register(u2);
StructuredBuffer<uint4> pageList : register(t3);

// Internal only. Each bit represents visible input changes in a 32x32
// block. Stack bits vertically so a long reflection needs very few reads.
uint Columns() { return (extent.x + 31u) >> 5u; }
void MarkChange(uint2 p) {
    uint at = (p.y >> 10u)*Columns() + (p.x >> 5u);
    InterlockedOr(pageOrigins[at], 1u << ((p.y >> 5u) & 31u));
}
void ReplaceVisible(uint i, uint value, inout uint difference) {
    [branch] if (options & 2048u) difference |= result[i] ^ value;
    result[i] = value;
}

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
#ifdef RETAIN_INPUT
            // Never give a program an SRV of the two private source pairs.
            // A later shadow trace needs both unmodified contributions.
            slot += 2u*pixels;
#endif
            uint rgb = result[slot];
            [branch] if (rgb) cut += Decode(rgb) * Blocked(p, result[slot+pixels], i, pixels);
        }
        reduced -= min(energy, uint3(cut+0.5));
        loss = uint(255.0 * (1.0 - float(reduced.x+reduced.y+reduced.z) /
            float(energy.x+energy.y+energy.z)) + 0.5);
    }
    uint pair = (reduced.r << 20) | (reduced.g << 10) | reduced.b;
#ifdef RETAIN_INPUT
    // A blocker inside a page can change a receiver far outside it. Only
    // published irradiance and loss affect the dirty map, never source XY.
    [branch] if (options & 2048u)
        if (pair != result[at] || loss != result[at+pixels]) MarkChange(p);
#endif
    result[at] = pair;
    result[at + pixels] = loss;
}

[numthreads(8,8,1)]
void Resolve(uint2 p : SV_DispatchThreadID) {
    if (any(p >= extent)) return;
    uint i = p.x + p.y * extent.x;
    uint packed = result[inputBase + i];
    bool eligible = (packed >> 16u) != 0u;
    uint ink = eligible ? overlay[i] : 0u;
#if defined(LAST_PASS) || defined(RETAIN_INPUT)
    uint base = original[i];
    if (eligible) base = (base & 0xffff0000u) | (packed & 65535u);
#else
    uint base = packed;
#endif
#ifdef RETAIN_INPUT
    // A sampler may update the filtered input later. Keep the original
    // presentation (including markers and HUD) on an independent resource.
    detached[inputBase + i] = WorldInk(base, ink, false);
    if (inputBase) detached[i] = WorldInk(eligible ? result[i] : original888[i], ink, true);
#else
    result[inputBase + i] = WorldInk(base, ink, false);
    if (inputBase) {
#ifdef LAST_PASS
        if (!eligible) result[i] = original888[i];
#endif
        if (ink >> 24u) result[i] = WorldInk(result[i], ink, true);
    }
#endif
}

// Host-only. Two 8x8 groups own one 16x8 page. The private input planes
// have the same logical layout as a scene, with a compact pixel stride.
// t0 and t1 are unfiltered here. Both are unbound before program dispatch.
[numthreads(8,8,1)]
void PatchWorld(uint3 id : SV_DispatchThreadID) {
    uint2 top = pageList[id.z].xy;
    uint2 p = top + id.xy;
    if ((options & 1024u) && !any(id.xy)) pageOrigins[id.z] = top.x | (top.y << 16u);
    if (any(p < first) || any(p >= last)) return;
    uint pixels = extent.x * extent.y;
    uint i = p.y*extent.x + p.x;
    uint pitch, stride;
    original.GetDimensions(pitch,stride);
    uint j = id.z*128u + id.y*16u + id.x;
    uint tag = j + (inputBase ? pitch : 0u);
    uint kind = overlay[tag];
    bool visible = kind != 0u;
    uint change = 0u;
    ReplaceVisible(inputBase+i, visible ? (kind << 16u) | (original[j] & 65535u) : 0u, change);
    if (inputBase) ReplaceVisible(i, visible ? overlay[j] : 0u, change);
    if (options & 32u) {
        tag += pitch;
        ReplaceVisible(inputBase+pixels+i, visible ? overlay[tag] : 0u, change);
    }
    if (layerBase) {
        tag += pitch;
        ReplaceVisible(layerBase+i, visible ? overlay[tag] : 0u, change);
        ReplaceVisible(layerBase+pixels+i, visible ? overlay[tag+pitch] : 0u, change);
    }
    if (shadowBase) {
        // Four raw words are private. Only Shadow's two filtered words
        // immediately before them are in the public SRV.
        [unroll] for (uint k=0; k<4; ++k)
            result[shadowBase+(2u+k)*pixels+i] = visible ? overlay[tag+(2u+k)*pitch] : 0u;
    }
    if (change) MarkChange(p);
    // Point-local programs leave every untouched native ink pixel intact.
    if (options & 1024u) detached[i] = 0u;
}

cbuffer Footprint : register(b3) { uint reach; };
AppendStructuredBuffer<uint> affected : register(u3);

// Consider each output page once, regardless of how many inputs it shares
// with other pages. The output's declared *read* box is intentionally
// asymmetric (e.g. reflections can read far upwards, not downwards).
[numthreads(8,8,1)]
void GatherWorldPages(uint2 id : SV_DispatchThreadID) {
    uint2 top = id * uint2(16,8);
    uint2 end = top + uint2(15,7);
    if (any(top >= last) || any(end < first)) return;
    uint4 distance = (reach >> uint4(0,8,16,24)) & 255u;
    uint2 a = (max(top, distance.xy) - distance.xy) >> 5u;
    uint2 b = min(end + distance.zw, extent - 1u) >> 5u;
    [loop] for (uint row = a.y >> 5u; row <= (b.y >> 5u); ++row) {
        uint bits = row == (a.y >> 5u) ? (0xffffffffu << (a.y & 31u)) : 0xffffffffu;
        if (row == (b.y >> 5u)) bits &= 0xffffffffu >> (31u - (b.y & 31u));
        [loop] for (uint x = a.x; x <= b.x; ++x) {
            if (original[row * Columns() + x] & bits) {
                affected.Append(top.x | (top.y << 16u));
                return;
            }
        }
    }
}

// Keep the normal transparent-output guarantee even if a shader chooses
// to omit a write on the newly exposed ground. Count stays GPU-resident.
[numthreads(8,8,1)]
void ClearWorldPages(uint3 id : SV_DispatchThreadID) {
    uint xy = original[id.z];
    uint2 p = uint2(xy & 65535u, xy >> 16u) + id.xy;
    if (all(p < extent)) result[p.y * extent.x + p.x] = 0u;
}
)"
