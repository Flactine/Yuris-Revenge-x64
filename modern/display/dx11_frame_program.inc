// SPDX-License-Identifier: GPL-3.0-or-later
#include "dx11_bloom_color_shader.inc"
#include "dx11_color_shader.inc"
#include "dx11_world_ink.inc"
R"(
#if defined(DRY_SCENE) || defined(MOTION_SCENE)
#define SPRITE_SCENE 1
#endif
#ifdef SPRITE_SCENE
StructuredBuffer<uint> packedScene : register(t0);
Texture2D<float4> bloomImage : register(t1);
)"
#include "dx11_emission_shader.inc"
R"(
StructuredBuffer<uint2> emissionMask : register(t2);
Texture2D<uint> bloomVisibility : register(t3);
StructuredBuffer<uint> waterPlane : register(t4);
Texture2D<float4> groundField : register(t5);
StructuredBuffer<uint> reflectionRows : register(t6);
SamplerState groundWrap : register(s0);
SamplerState bloomClamp : register(s1);
cbuffer BloomParameters : register(b1) {
    uint4 bloomWorld;
    float bloomIntensity; float bloomExposure; uint bloomDebug; uint bloomEnabled;
    uint hasBloomVisibility; uint waterEnabled; int2 waterOrigin;
    float waterTime; float waveStrength; float reflectionStrength; uint daylight;
    float relief; float occlusion; float cloudStrength; float cloudTime;
    float2 sunRay; float sunlight; uint hasMotionInk;
    uint4 bloomBounds;
};
#else
Texture2D<float> frame : register(t0);
#endif
cbuffer FrameViewport : register(b0) {
    uint2 frameSize;
    uint2 viewportOrigin;
    uint2 viewportSize;
    uint2 logicalSize;
    uint2 worldOrigin;
    uint2 worldSize;
    uint2 sourceWorldSize;
    uint2 outside;
    uint2 cropOrigin;
    uint2 cropSize;
    uint shift;
    uint panelWidth;
    uint panelHeight;
#ifdef HUD_LAYER
    uint backdropOpacity;
#else
    uint smoothDownscale;
#endif
    uint2 imageOrigin;
    uint2 imageSize;
    int2 shake;
    uint sceneColorFormat; uint frameReserved;
};
// A sliding steel insert. Texture coordinates follow the leading rail, so
// revealing another column never stretches the visible part of the plate.
float4 Steel(uint x, uint y) {
    uint edge = min(x, panelWidth - 1u - x);
    if (edge == 0u) return float4(16, 20, 29, 255) / 255.0;
    if (edge == 1u) return float4(158, 169, 186, 255) / 255.0;
    float scale = 168.0 / float(panelWidth);
    float u = edge * scale;
    float v = (y - min(y, panelHeight)) * scale;
    float row = v % 112.0;
    float seam = min(row, 112.0 - row);
    float grain = frac(floor(v) * 0.618 + floor(u * 0.08) * 0.071);
    float light = 0.15 + grain * 0.023 + 0.085 * saturate(1.0 - u / 65.0);
    if (u < 8.0) light = 0.22 + 0.42 * saturate(1.0 - abs(u - 4.0) / 3.0);
    else if (u < 10.0 || seam < 1.0) light = 0.045;
    else if (u < 11.0 || row < 2.0) light = 0.36;
    else if (u > 28.0 && u < 76.0 && abs(row - 56.0) < 12.0)
        light = (row % 6.0) < 3.0 ? 0.055 : 0.26;
    float2 bolt = float2(u - 17.0, seam - 8.0);
    if (dot(bolt, bolt) < 7.0) light = bolt.y < 0 ? 0.43 : 0.08;
    return float4(light * float3(0.87, 0.95, 1.10), 1);
}
struct Vertex {
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};
Vertex VS(uint id : SV_VertexID) {
    Vertex output;
    output.uv = float2((id << 1) & 2, id & 2);
    output.position = float4(output.uv.x * 2 - 1, 1 - output.uv.y * 2, 0, 1);
    return output;
}
#ifdef SPRITE_SCENE
#ifdef MOTION_SCENE
StructuredBuffer<uint> motionMap : register(t7);
StructuredBuffer<uint> motionColor : register(t8);
StructuredBuffer<uint> motionWater : register(t9);
StructuredBuffer<uint2> motionLight : register(t10);
StructuredBuffer<uint> motionMirrors : register(t11);
StructuredBuffer<uint> motionReceivers : register(t12);
StructuredBuffer<uint> motionInk : register(t13);

uint PagePixel(uint2 at) {
    // A bin can straddle the radar or shroud. Outside the authorized
    // rectangle retain the pixel from the last complete native scene.
    if (any(at < bloomWorld.xy) || any(at >= bloomWorld.zw)) return 0xffffffffu;
    uint page = motionMap[(at.y >> 3u) * ((frameSize.x + 15u) >> 4u) + (at.x >> 4u)];
    if (!page || (hasBloomVisibility && !bloomVisibility.Load(int3(at, 0)))) return 0xffffffffu;
    return (page - 1u) * 128u + (at.y & 7u) * 16u + (at.x & 15u);
}
uint MaterialAt(uint i) {
    uint slot = PagePixel(uint2(i % frameSize.x, i / frameSize.x));
    [branch] if (slot != 0xffffffffu) return motionWater[slot];
    return waterPlane[i];
}
uint2 EmissionAt(uint2 at) {
    uint slot = PagePixel(at);
    [branch] if (slot != 0xffffffffu) return motionLight[slot];
    return emissionMask[at.y * frameSize.x + at.x];
}
uint MirrorAt(uint i) {
    uint count, stride;
    motionMirrors.GetDimensions(count, stride);
    uint nativeRow = reflectionRows[i];
    // Hull colors and HUD-preserved donors occupy the row slot too.
    // Never use those packed pixels as addresses in the motion page table.
    if (!count || nativeRow > frameSize.y) return nativeRow;
    uint key = i + 1u;
    uint mask = (count >> 1u) - 1u;
    uint slot = (key * 0x9e3779b9u) & mask;
    [loop] for (uint n = 0u; n < 6u; ++n) {
        uint at = ((slot + n) & mask) * 2u;
        uint result = motionMirrors[at];
        if (!result) break;
        if (result == key) {
            uint row = motionMirrors[at + 1u];
            // The old mirror can have a nearer, unaffected source.
            if (nativeRow > row) {
                uint tag = MaterialAt((nativeRow - 1u) * frameSize.x + i % frameSize.x);
                if ((tag & 65535u) == i / frameSize.x + 1u && !(tag & 0xc0000000u))
                    return nativeRow;
            }
            return row;
        }
    }
    return nativeRow;
}
#else
uint MaterialAt(uint i) { return waterPlane[i]; }
uint2 EmissionAt(uint2 at) { return emissionMask[at.y * frameSize.x + at.x]; }
uint MirrorAt(uint i) { return reflectionRows[i]; }
#endif
#endif
uint LoadPixel(uint2 pixel) {
#ifdef MOTION_SCENE
    uint slot = PagePixel(pixel);
    [branch] if (hasMotionInk) {
        // Neighbour-dependent effects can also change OUTSIDE the pages.
        // Fold the exact native resolve into the host's normal colour lookup.
        uint i = pixel.y * frameSize.x + pixel.x;
        uint base = slot != 0xffffffffu ? motionColor[slot] : packedScene[i];
        return (motionReceivers[i] >> 16u) ? WorldInk(base, motionInk[i], sceneColorFormat == 1u) : base;
    }
    [branch] if (slot != 0xffffffffu) return motionColor[slot];
#endif
#ifdef SPRITE_SCENE
    return packedScene[pixel.y * frameSize.x + pixel.x];
#else
    return (uint)(frame.Load(int3(pixel, 0)) * 65535.0f + 0.5f);
#endif
}
// Keep ordinary frame/HUD programs and existing packed scene callers in 565.
float3 UnpackFramePixel(uint pixel) {
#ifdef SPRITE_SCENE
    [branch] if (sceneColorFormat == 1u) return float3(UnpackBGRA8(pixel).rgb) / 255.0f;
#endif
    return Unpack565(pixel);
}
)"
#include "dx11_water_shader.inc"
R"(
#ifdef SPRITE_SCENE
// Count material boundaries only. Cleared tags (sprites, shroud) and
// reflection sources must not create a light halo around moving objects.
float FlatNeighbours(uint2 at, uint2 radius) {
    uint2 lo = max(at, bloomWorld.xy + radius) - radius;
    uint2 hi = min(at + radius, bloomWorld.zw - 1u);
    uint4 i = uint4(lo.x,hi.x,at.x,at.x) + frameSize.x * uint4(at.y,at.y,lo.y,hi.y);
    uint4 tags = uint4(MaterialAt(i.x),MaterialAt(i.y),MaterialAt(i.z),MaterialAt(i.w));
    bool4 flat = ((tags & 0xe0010000u) == 0x20000000u) | ((tags & 0xc0000000u) != 0u);
    return dot(float4(flat),float4(1,1,1,1));
}
float3 SurfaceDetail(float3 color, float2 pixel, uint2 at, uint tag) {
    // Undo the 30 degree projection. Camera movement and zoom cannot
    // slide the relief under the map. Apply before emissive light.
    float2 world = (pixel + float2(waterOrigin)) * float2(1,2);
    [branch] if (relief > 0 || occlusion > 0) {
        [branch] if ((tag & 0xe0010000u) == 0x20010000u) {
            float weight = 1;
            [branch] if (tag & 0x00020000u) {
                // With the 2:1 diamond these straddle an edge at distances
                // 1, 2, 5 and 8. Feather inward without shading roads or ice.
                float nearFlat = FlatNeighbours(at,uint2(1,1));
                float farFlat = FlatNeighbours(at,uint2(5,4));
                weight = saturate(1 - nearFlat*0.32 - farFlat*0.18);
            }
            float3 field = groundField.SampleLevel(groundWrap, world/2048, 0).rgb;
            float2 slope = (field.xy*255-128)/140;
            float3 n = normalize(float3(-slope,1));
            float3 l = normalize(float3(-sunRay,1));
            // Keep steep slopes from crushing the same hollow twice.
            float light = (dot(n,l)-l.z)*relief*lerp(0.45,1.24,sunlight);
            float shade = light - occlusion*field.z*0.62;
            color *= 1 + weight*shade/(1 + 2.35*abs(shade));
        }
    }
    [branch] if (cloudStrength > 0) {
        float2 uv = (world + float2(48,-24)*cloudTime)/4096;
        float cloud = groundField.SampleLevel(groundWrap,uv,0).a;
        color *= 1 - cloudStrength * smoothstep(0.34,0.82,cloud)*float3(0.20,0.18,0.15);
    }
    return color;
}
#endif
float3 CompositeBloom(float3 color, float2 pixel) {
#ifdef SPRITE_SCENE
    [branch] if (any(pixel < bloomWorld.xy) || any(pixel >= bloomWorld.zw)) return color;
    uint2 at = min(uint2(pixel + 0.5), frameSize - 1);
    bool ground = relief > 0 || occlusion > 0;
    uint tag = 0;
#ifdef DRY_SCENE
    [branch] if (ground) tag = MaterialAt(at.y * frameSize.x + at.x);
#else
    [branch] if (waterEnabled || ground) tag = MaterialAt(at.y * frameSize.x + at.x);
    [branch] if (waterEnabled && (tag & 0x80000000u)) color = ApplyWater(color, pixel, at, tag);
#endif
    [branch] if (ground || cloudStrength > 0) color = SurfaceDetail(color, pixel, at, tag);
    if (daylight != 0u)
        color *= float3(daylight >> 16, (daylight >> 8) & 255u, daylight & 255u) / 255.0;
    // Outside the filter footprint halo and min(source, halo) are both
    // zero. Preserve water, daylight and surface detail computed above.
    [branch] if (bloomEnabled && all(pixel >= bloomBounds.xy) && all(pixel < bloomBounds.zw)) {
        float4 source = UnpackEmission(EmissionAt(at));
        float visibility = 1 - source.a;
        [branch] if (visibility <= 0) return color;
        [branch] if (hasBloomVisibility) {
            [branch] if (bloomVisibility.Load(int3(at, 0)) == 0u)
                return bloomDebug ? float3(0, 0, 0) : color;
        }
        uint w, h;
        bloomImage.GetDimensions(w, h);
        float2 uv = (pixel + 0.5) * 0.5 / float2(w, h);
        float3 halo = max(0, bloomImage.SampleLevel(bloomClamp, uv, 0).rgb);
        float3 core = min(max(source.rgb, 0) * 0.15, halo * 0.5);
        float3 glow = (halo + core) * bloomIntensity;
        float3 sceneLinear = BloomDecode(color);
        if (bloomDebug) {
            float3 energy = bloomDebug == 1 ? source.rgb : glow;
            return lerp(color, BloomEncode(BloomTone(max(energy, 0) * bloomExposure)), visibility);
        }
        [branch] if (!any(glow > 0) && bloomExposure == 1) return color;
        float3 hdr = sceneLinear / max(1 - sceneLinear, 1.0 / 65504.0);
        float3 base = BloomTone(hdr * bloomExposure);
        float3 mapped = base + (1 - base) * BloomTone(glow * bloomExposure);
        return lerp(color, BloomEncode(mapped), visibility);
    }
#endif
    return color;
}
float4 OutputScene(float3 color, float2 pixel) {
    float3 composed = CompositeBloom(color, pixel);
#ifdef SPRITE_SCENE
    // Round only after all effects. Some hardware converts a near-half
    // channel to the other neighbor during the final UNORM write.
    [branch] if (sceneColorFormat == 1u)
        composed = floor(saturate(composed) * 255.0f + 0.5f) / 255.0f;
#endif
    return float4(composed, 1.0f);
}
float4 PS(Vertex input) : SV_TARGET {
    // Match the exact pixel-center mapping used by UI cutouts and sprite
    // scenes. Hardware point samplers round differently near texel edges.
    uint2 pixel = uint2(input.position.xy) - viewportOrigin;
    if (any(logicalSize != viewportSize))
        pixel = ((pixel * 2u + 1u) * logicalSize) / (viewportSize * 2u);
#ifdef HUD_LAYER
    pixel -= worldOrigin;
    pixel.x -= cropOrigin.x;
    pixel.y += cropOrigin.y;
    if (any(pixel >= worldSize)) discard;
    uint color = LoadPixel(pixel);
    // Opt-in text layers rasterize onto black, so antialiased edges don't
    // pick up the magenta key. Ordinary keyed layers remain unchanged.
    if (frameSize.y != 0u) {
        bool outline = false;
        if (cropSize.x) {
            float radius = float(cropSize.x);
            float2 delta = max(radius - float2(min(pixel,worldSize-1u-pixel)) - 0.5f, 0.0f);
            float d = dot(delta,delta);
            if (d > radius*radius) discard;
            outline = d > (radius-1.0f)*(radius-1.0f);
            if (outline) color = cropSize.y;
        }
        uint rgb = frameSize.y;
        float3 bg = float3((rgb >> 16) & 255u, (rgb >> 8) & 255u, rgb & 255u) / 255.0f;
        float bgAlpha = float(backdropOpacity) / 100.0f;
        [branch] if (frameReserved != 0u) {
            uint mask = outline ? 255u : LoadPixel(pixel + uint2(worldSize.x, 0));
            // Untouched pixels (mask > 255) are keyed background or opaque
            // bitmap art. Glyphs retain unassociated ink, including magenta.
            if (mask > 255u && color == 0xf81fu) return float4(bg, bgAlpha);
            float coverage = min(mask, 255u) / 255.0f;
            float3 ink = color == cropSize.y ?
                float3((frameReserved >> 16) & 255u, (frameReserved >> 8) & 255u, frameReserved & 255u) / 255.0f :
                Unpack565(color);
            // Return straight alpha for the HUD blend state. The backing only
            // contributes on the uncovered fraction, even during fades.
            float fg = coverage * float(frameSize.x) / 1000.0f;
            float back = (1.0f - coverage) * bgAlpha;
            return float4((ink * fg + bg * back) / max(fg + back, 1e-8f), fg + back);
        }
        if (color == 0xf81fu) return float4(bg, bgAlpha);
    } else if (backdropOpacity) {
        if (!color) return float4(0, 0, 0, float(backdropOpacity) / 100.0f);
    } else if (color == 0xf81fu) discard;
#else
    // Match both integer steps of pointer picking, including letterboxing.
    // The bottom bar and either sidebar are translated, never zoomed.
    [branch] if (worldSize.x != 0u) {
        uint2 p = pixel - worldOrigin;
        if (p.x < worldSize.x && pixel.y >= worldOrigin.y) {
            if (p.y < worldSize.y) {
                p.x += shift;
                [branch] if (p.x >= worldSize.x) return Steel(p.x - worldSize.x, p.y);
                p -= imageOrigin;
                // Preserve fixed letterboxing. Unsigned underflow clips the
                // opposite edge as well, before any texture/buffer address.
                uint2 original = p;
                p -= uint2(shake);
                if (any(max(original, p) >= imageSize)) return float4(0, 0, 0, 1);
                uint2 source = cropOrigin + p;
                [branch] if (any(cropSize != imageSize))
                    source = cropOrigin + ((p * 2u + 1u) * cropSize) / (imageSize * 2u);
                if (any(source - outside / 2u >= sourceWorldSize - outside)) return float4(0, 0, 0, 1);
                [branch] if (smoothDownscale) {
                    // At most 2:1. Blend after decoding the scene format; keep all
                    // taps within the map and crop, including odd black bars.
                    uint2 lo = max(cropOrigin, outside / 2u);
                    uint2 hi = min(cropOrigin + cropSize, sourceWorldSize - outside + outside / 2u) - 1u;
                    float2 pos = clamp(float2(cropOrigin) + (float2(p) + 0.5f) *
                        float2(cropSize) / float2(imageSize) - 0.5f, float2(lo), float2(hi));
                    uint2 a = worldOrigin + uint2(pos);
                    uint2 b = min(a + 1u, worldOrigin + hi);
                    float2 f = frac(pos);
                    float3 top = lerp(UnpackFramePixel(LoadPixel(a)), UnpackFramePixel(LoadPixel(uint2(b.x, a.y))), f.x);
                    float3 bottom = lerp(UnpackFramePixel(LoadPixel(uint2(a.x, b.y))), UnpackFramePixel(LoadPixel(b)), f.x);
                    return OutputScene(lerp(top, bottom, f.y), float2(worldOrigin) + pos);
                }
                pixel = worldOrigin + source;
            }
            else
                pixel.y = worldOrigin.y + sourceWorldSize.y + (p.y - worldSize.y);
        } else if (pixel.x >= worldOrigin.x + worldSize.x) {
            pixel.x += max(sourceWorldSize.x, worldSize.x) - worldSize.x;
        }
    }
    uint color = LoadPixel(pixel);
#endif
#ifdef HUD_LAYER
    // HUD texture dimensions come from worldSize, so frameSize.x is free.
    return float4(Unpack565(color), float(frameSize.x) / 1000.0f);
#else
    return OutputScene(UnpackFramePixel(color), float2(pixel));
#endif
}
)"
