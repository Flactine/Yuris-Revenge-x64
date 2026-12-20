// SPDX-License-Identifier: GPL-3.0-or-later
R"(
#ifdef SPRITE_SCENE
// Value and analytic slopes from the same four corners. Independent drift
// across wind bands breaks up long crests without a texture or a time loop.
float3 WaterBand(float2 p) {
    float2 cell = floor(p);
    float2 f = frac(p), u = f * f * (3 - 2 * f);
    uint seed = uint(int(cell.x)) * 0x9e3779b1u + uint(int(cell.y)) * 0x85ebca77u;
    uint4 h = seed + uint4(0u, 0x9e3779b1u, 0x85ebca77u, 0x24234428u);
    h = (h ^ (h >> 16)) * 0x7feb352du;
    h ^= h >> 15;
    float4 v = float4(h & 65535u) / 65535.0;
    float2 a = lerp(v.xz, v.yw, u.x);
    return float3(lerp(a.x, a.y, u.y) - 0.5,
        6 * f * (1 - f) * float2(lerp(v.y-v.x, v.w-v.z, u.y), a.y-a.x));
}

float3 ApplyWater(float3 base, float2 pixel) {
    uint2 at = min(uint2(pixel + 0.5), frameSize - 1);
    [branch] if (waterPlane[at.y * frameSize.x + at.x] != 0xffffffffu) return base;
    float2 p = pixel + float2(waterOrigin);
    float3 swell = WaterBand(float2(p.x * 0.023, p.y * 0.054 + p.x * 0.011) + waterTime * float2(0.26,-0.42));
    float3 wind = WaterBand(float2(p.x * 0.063, p.y * 0.18 - p.x * 0.038)
        + swell.xy * 0.74 + waterTime * float2(-0.41,-0.82));
    float3 fine = WaterBand(float2(p.x * 0.143, p.y * 0.37 + p.x * 0.064)
        + wind.xy * 0.38 + waterTime * float2(0.61,-1.19));
    float2 slope = swell.yz * 0.48 + wind.yz * 0.65 + fine.yz * 0.36;
    float light = saturate(max(base.b, base.g) * 2.6);
    float3 color = base;
    [branch] if (reflectionStrength > 0) {
        int2 sampleAt = int2(at) + int2(round(clamp(slope * waveStrength * float2(2.6,1.5), -5, 5)));
        [branch] if (all(sampleAt >= int2(bloomWorld.xy)) && all(sampleAt < int2(bloomWorld.zw))) {
            uint i = sampleAt.y * frameSize.x + sampleAt.x;
            uint row = waterPlane[frameSize.x * frameSize.y + i];
            [branch] if (row && row > bloomWorld.y && waterPlane[i] == 0xffffffffu) {
                uint2 src = uint2(sampleAt.x, row - 1u);
                // Reject occluded sources, including later HUD and shroud draws.
                if (waterPlane[src.y * frameSize.x + src.x] == uint(sampleAt.y) + 1u) {
                    float fade = saturate(1 - (sampleAt.y - float(src.y)) / 256.0);
                    float3 reflected = Unpack565(LoadPixel(src)) * float3(0.78,0.87,0.97);
                    color = lerp(base, reflected, reflectionStrength * fade * light);
                }
            }
        }
    }
    float crest = smoothstep(0.36, 1.08, slope.y + wind.x * 0.49 - abs(slope.x) * 0.28);
    float glint = 0.26 * crest * crest + 0.052 * slope.y + 0.034 * fine.x;
    return saturate(color * (1 + waveStrength * (swell.x * 0.48 + wind.x * 0.26))
        + float3(0.76,0.90,1) * glint * waveStrength * light);
}
#endif
)"
