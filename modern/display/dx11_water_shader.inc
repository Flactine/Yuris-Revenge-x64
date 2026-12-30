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

// Only dry pixels of mixed shore art are banks. Hulls, fog, HUD and
// viewport edges must not make a moving strip of white foam.
float BankNear(uint2 at, uint distance) {
    uint2 lo = max(at, bloomWorld.xy + distance) - distance;
    uint2 hi = min(at + distance, bloomWorld.zw - 1u);
    uint4 i = uint4(lo.x, hi.x, at.x, at.x) + frameSize.x * uint4(at.y, at.y, lo.y, hi.y);
    uint4 tags = uint4(waterPlane[i.x], waterPlane[i.y], waterPlane[i.z], waterPlane[i.w]);
    return any(tags == 0x40000000u) ? 1.0 : 0.0;
}

float3 ReflectedColor(uint2 src, uint tag) {
    [branch] if (tag & 0x08000000u)
        return UnpackFramePixel(reflectionRows[src.y * frameSize.x + src.x]);
    return UnpackFramePixel(LoadPixel(src));
}

// Sample only a still-valid reflection on visible water. Never
// borrow the color of an intervening land, shroud or UI pixel.
float3 WallNeighbor(int2 at, float3 fallback, uint kind) {
    if (at.x < int(bloomWorld.x) || at.x >= int(bloomWorld.z)) return fallback;
    uint i = at.y * frameSize.x + at.x;
    uint row = reflectionRows[i];
    [branch] if (row > bloomWorld.y && row <= bloomWorld.w && (waterPlane[i] & 0x80000000u)) {
        uint2 src = uint2(at.x, row - 1u);
        uint source = waterPlane[src.y * frameSize.x + src.x];
        if ((source & 0xff0000u) && (source & 0xf3000000u) == kind && (source & 65535u) == uint(at.y) + 1u)
            return ReflectedColor(src, source);
    }
    return fallback;
}

float3 ApplyWater(float3 base, float2 pixel, uint2 at, uint tag) {
    float2 p = pixel + float2(waterOrigin);
    float3 swell = WaterBand(float2(p.x * 0.016, p.y * 0.039 + p.x * 0.008) + waterTime * float2(0.17,-0.28));
    float3 wind = WaterBand(float2(p.x * 0.063, p.y * 0.18 - p.x * 0.038)
        + swell.xy * 0.74 + waterTime * float2(-0.41,-0.82));
    float3 fine = WaterBand(float2(p.x * 0.143, p.y * 0.37 + p.x * 0.064)
        + wind.xy * 0.38 + waterTime * float2(0.61,-1.19));
    float2 slope = swell.yz * 0.52 + wind.yz * 0.65 + fine.yz * 0.25;
    slope += (float2(tag & 255u, (tag >> 8) & 255u) - 128) / 64;
    float light = saturate(max(base.b, base.g) * 2.6);
    float3 color = lerp(base, dot(base, float3(0.24, 0.64, 0.12)).xxx, 0.12 * saturate(waveStrength));
    [branch] if (tag & 0x40000000u) {
        float bank = 0.45 * BankNear(at, 1u) + 0.35 * BankNear(at, 3u) + 0.20 * BankNear(at, 6u);
        // A continuous coastline should catch passing crests, not trace
        // every pixel of the mask with a permanent bright outline.
        float foam = smoothstep(0.68, 1.32, 0.78 * bank + 0.90 * swell.x + 0.64 * wind.x + 0.28 * fine.x);
        color += bank * light * waveStrength * (float3(0.008,0.046,0.040) + 0.115 * foam);
    }
    [branch] if (reflectionStrength > 0) {
        float2 distortion = slope * waveStrength * float2(2.6,1.5);
        int2 sampleAt = int2(at) + int2(round(clamp(distortion, -5, 5)));
        [branch] if (all(sampleAt >= int2(bloomWorld.xy)) && all(sampleAt < int2(bloomWorld.zw))) {
            uint i = sampleAt.y * frameSize.x + sampleAt.x;
            uint row = reflectionRows[i];
            // A mirrored VXL carries its own native color in the row slot.
            // Test the final receiver again after shroud, scenery and HUD.
            [branch] if ((row & 0x40000000u) && (waterPlane[i] & 0x80000000u)) {
                float3 reflected = UnpackFramePixel(row);
                color = lerp(color, reflected * float3(0.78,0.87,0.97), reflectionStrength * max(light, 0.55));
            } else if (row > bloomWorld.y && row <= bloomWorld.w && (waterPlane[i] & 0x80000000u)) {
                uint2 src = uint2(sampleAt.x, row - 1u);
                // Reject world occlusion. UI covering a donor retains its
                // original color, while UI covering water still masks the effect.
                uint source = waterPlane[src.y * frameSize.x + src.x];
                if ((source & 65535u) == uint(sampleAt.y) + 1u && !(source & 0xf0000000u)) {
                    float fade = light * saturate(1 - (sampleAt.y - float(src.y)) / 448.0);
                    float3 reflected = ReflectedColor(src, source);
                    [branch] if (source & 0xff0000u) {
                        uint kind = source & 0x03000000u;
                        bool swimmer = kind == 0x02000000u;
                        // A swimmer exposes only a few rows, a hull tens of
                        // rows. Scale the same shipyard falloff to each size.
                        float d = (float((source >> 16) & 255u) - 1.0) * (swimmer ? 11.0 : (kind ? 2.0 : 1.0));
                        // Fade before the silhouette breaks up. Strong waves
                        // shorten the tail without erasing the contact edge.
                        float limit = 132.0 - 20.0 * waveStrength;
                        float bend = dot(distortion, distortion) * smoothstep(20.0, 64.0, d);
                        // Replace the unit fade rather than attenuating the
                        // same reflection twice, particularly in dark water.
                        fade = max(light, 0.8) * (1 - smoothstep(28.0, limit, d)) * (1 - smoothstep(4.0, 20.0, bend));
                        if (swimmer) fade *= 0.65;
                        [branch] if (d > 16 && fade > 0) {
                            float3 sides = WallNeighbor(sampleAt - int2(1,0), reflected, kind)
                                         + WallNeighbor(sampleAt + int2(1,0), reflected, kind);
                            reflected = lerp(reflected, sides * 0.5, 0.5 * smoothstep(16.0, 48.0, d));
                        }
                    }
                    color = lerp(color, reflected * float3(0.78,0.87,0.97), reflectionStrength * fade);
                }
            }
        }
    }
    float crest = smoothstep(0.36, 1.08, slope.y + wind.x * 0.49 - abs(slope.x) * 0.28);
    float glint = 0.26 * crest * crest + 0.052 * slope.y + 0.034 * fine.x;
    float foamLine = float((tag >> 16) & 255u) / 255.0;
    glint += foamLine * (0.38 + 0.22 * fine.x);
    return saturate(color * (1 + waveStrength * (swell.x * 0.48 + wind.x * 0.26))
        + float3(0.76,0.90,1) * glint * waveStrength * light);
}
#endif
)"
