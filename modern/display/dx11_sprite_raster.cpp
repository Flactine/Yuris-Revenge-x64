// SPDX-License-Identifier: GPL-3.0-or-later
#include "vxl_benchmark.h"
#include "vxl_benchmark_gpu.h"
#include "dx11_sprite_raster.h"
#include "motion_bins.h"
#include "rle_blend.h"
#include "scene_color.h"
#include "voxel_pose.h"
#include "voxel_settings.h"
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
#include "../game/frame_cost.h"
#endif
#include "raster_program.h"
#include "display_program.h"
#include "dx11_visible_world.h"
#include "dx11_surface_normals.h"
#include "raster_bins.h"
#include "raster_preparation.h"
#include "dx11_effect_line.h"
#include "gpu_path_trace.h"
#include "raster_upload_trace.h"
#include "dx11_scene_effects.h"
#include "dx11_scene_effect_shader.h"
#include "dx11_chrono_shader.h"
#include "dx11_radar.h"
#include "bloom_settings.h"
#include "local_lights.h"
#include "../terrain/dx11_tile_shader.h"

#include <bit>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include <d3d11.h>
#include <d3d11_1.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <limits>
#include <new>
#include <type_traits>
#include <utility>

namespace YR::Display {
namespace {

using Microsoft::WRL::ComPtr;

using RasterBins::BinWidth;
using RasterBins::CommandBin;
using RasterBins::RasterWork;
constexpr UINT FineSpan = 4;
static_assert(BinWidth % FineSpan == 0);
constexpr UINT GroupWidth = 8;
using RasterBins::GroupHeight;

#ifndef YR_PRECOMPILED_RASTER
constexpr char SpriteShader[] = R"(
struct Command {
    int x;
    int y;
    int width;
    int height;
    uint firstRow;
    uint shadeOffset;
    uint paletteOffset;
    int baseZ;
    uint tint;
    uint mode;
    uint depthWrite;
    uint voxelSlot;
    uint voxelX;
    uint voxelY;
    float emission;
    uint emissionPaletteOffset;
    uint lightOffset;
    uint lightStride;
};

static const uint ShadowMode = 1u;
static const uint TerrainMode = 2u;
static const uint TerrainDepthMode = 3u;
static const uint SpotlightMode = 4u;
static const uint VoxelMode = 5u;
static const uint TerrainExtraMode = 6u;
static const uint TerrainExtraDepthMode = 7u;
static const uint Blend25Mode = 8u;
static const uint Blend50Mode = 9u;
static const uint Blend75Mode = 10u;
static const uint SparkMode = 11u;
static const uint GlyphMode = 12u;
static const uint GlyphAlphaMode = 24u;
static const uint ExtensionArgbMode = 25u;
static const uint IndexedMode = 13u;
static const uint SolidMode = 14u;
static const uint Warp25Mode = 15u;
static const uint Warp25UnlitMode = 18u;
static const uint MaskedLineMode = 21u;
static const uint HudImageMode = 22u;
static const uint HudShadeMode = 23u;
static const uint RadarAlarmMode = 0x404u;
static const uint WhiteBlendMode = 0x405u;
static const uint WaterWakeMode = 0x406u;
static const uint LocalLightMode = 0x407u;
static const uint ParametricLineMode = 0x300u;
static const uint MidpointEllipseMode = 0x301u;
static const uint PingPongGradientMode = 0x307u;

struct Row {
    uint rleOffset;
    uint rleSize;
    uint depthOffset;
    int baseZ;
    int leadSkip;
    uint firstColumn;
    uint pixelCount;
};
cbuffer Batch : register(b0) {
    uint width;
    uint height;
    uint binsX;
    uint byteCount;
    uint tableCount;
    uint nativePlanes;
    uint commandBegin;
    uint commandEnd;
    uint2 threadOrigin;
    uint initializeScene;
    uint voxelBase;
    uint4 keepColor;
    float bloomMaximum; float night; uint worldEnd; uint lampDaylight;
    uint terrainRows, terrainBytes, terrainTables, terrainReuse;
    uint4 terrainDirty[2];
};

StructuredBuffer<uint> alphas : register(t0);
StructuredBuffer<Command> commands : register(t1);
StructuredBuffer<Row> rows : register(t2);
ByteAddressBuffer spriteBytes : register(t3);
StructuredBuffer<uint> tables : register(t4);
StructuredBuffer<uint2> bins : register(t5);
Buffer<uint> binIndices : register(t6);
StructuredBuffer<uint> projected : register(t7);
Texture2D<uint> baseColor : register(t8);
Texture2D<uint> baseDepth : register(t9);
Texture2D<uint> baseAlpha : register(t10);
StructuredBuffer<uint> warpSamples : register(t11);
StructuredBuffer<uint> sceneForWarp : register(t12);
StructuredBuffer<uint> radarGround : register(t13);
StructuredBuffer<uint> radarDots : register(t14);
RWStructuredBuffer<uint> colorDepth : register(u0);
#if defined(YR_INDEXED_888) || defined(YR_TERRAIN_888)
StructuredBuffer<uint> source888 : register(t17);
#define result888 receivers
#endif
// u7 is the native 888 page or a set of contiguous planes. Its first N
// words remain the native-color destination in either high-color variant.
RWStructuredBuffer<uint> receivers : register(u7);
StructuredBuffer<uint> surfaceNormals : register(t20);
#ifdef YR_MOTION_TILES
static uint motionBias = 0;
// The TMP history is not bound during a detached page replay.
uint ReceiverPitch() { return terrainBytes; }
#else
uint ReceiverPitch() { return width*height; }
#endif
uint Receiver(uint offset) { return offset + ((nativePlanes & 16384u) ? ReceiverPitch() : 0u); }
uint Ground(uint offset) { return Receiver(offset) + ((nativePlanes & 2048u) ? 2u : 1u)*ReceiverPitch(); }
// A replayable native scene keeps two public shadow words separate from
// the original strongest contributions. Sparse pages hold just raw inputs.
uint LightPair(uint offset) { return Ground(offset) + ((nativePlanes & 65536u) ? 4u : 2u)*ReceiverPitch(); }
void ResetLights(uint offset) {
    uint pixels = ReceiverPitch();
    if (nativePlanes & 2048u) receivers[Receiver(offset)+pixels] = 0u;
    if (nativePlanes & 8192u) {
        uint at = LightPair(offset);
        receivers[at] = 0u;
        receivers[at + 2u*pixels] = 0u;
    }
}
uint SurfaceNormal(Command cmd, uint offset) {
    if (!(nativePlanes & 32768u)) return 0u;
#ifdef YR_MOTION_TILES
    offset += motionBias;
#endif
    uint2 xy = uint2(offset%width,offset/width) - uint2(cmd.x,cmd.y) + uint2(cmd.voxelX,cmd.voxelY);
    [unroll] for (uint k = 3; k > 0; --k) {
        uint at = cmd.voxelSlot*9u + 3u*(k-1u);
        uint base = surfaceNormals[at];
        [branch] if (base) {
            uint2 pos = xy - ((surfaceNormals[at+1] >> uint2(0,16)) & 65535u);
            uint rect = surfaceNormals[at+2];
            uint2 size = (rect >> uint2(0,9)) & 511u;
            [branch] if (all(pos < size)) {
                uint n = surfaceNormals[base+pos.y*(rect>>18)+pos.x];
                if (n) return (n & 0x80000000u) ? n | (k << 24u) : 0u;
            }
        }
    }
    return 0u;
}
#ifdef YR_INDEXED_888
StructuredBuffer<uint> warpSamples888 : register(t18);
// The terrain pass releases u6 before directional shadows use it.
// The compatibility sunPlane already carries the max opacity and stamp.
RWStructuredBuffer<uint> original888 : register(u6);
#endif
RWStructuredBuffer<uint> warpSnapshot : register(u1);
RWStructuredBuffer<uint2> emissionPlane : register(u2);
// Each pixel is owned by its ordinary raster thread. Bits 31/30 indicate
// water/coast, low bytes hold biased wave slopes or the mirror target row + 1.
// For mirrored buildings bits 16..23 hold the projected reach + 1.
// Bit 28 temporarily identifies a visible mobile source, bit 27 saves its
// pre-overlay color. Neither is a terrain, bank or water classification.
RWStructuredBuffer<uint> waterPlane : register(u3);
// Optional scatter target for the frontmost reflected row. No UAV on open water.
RWStructuredBuffer<uint> reflectionRows : register(u5);
// Per receiver: original RGB565, 9-bit max alpha and 7-bit generation.
// Span ownership already serializes overlapping writes, even across passes.
RWStructuredBuffer<uint> sunPlane : register(u4);
// Only active for an admitted display extension. Never infer world ownership
// from a nonblack pixel or a plausible Z. Untagged base pixels stay protected.
void BlockReceiver(uint offset) {
    if (worldEnd) receivers[Receiver(offset)] = 0u;
}
)"
#include "dx11_bloom_color_shader.inc"
#include "dx11_emission_shader.inc"
R"(
float3 EmissionEnergy(uint color, float strength, bool building, uint detailed) {
    float3 rgb = float3((color >> 11) & 31u, (color >> 5) & 63u, color & 31u) / float3(31, 63, 31);
#ifdef YR_INDEXED_888
    // Zero denotes a legacy-only light. Valid black is opaque 0xff000000.
    if (detailed) rgb = float3((detailed >> uint3(16, 8, 0)) & 255u) / 255.0;
#endif
    float3 radiance = BloomDecode(rgb);
    if (building) {
        strength *= smoothstep(0.55, 0.85, max(radiance.r, max(radiance.g, radiance.b)));
        // Keep the original warm lamp colour. Reject neutral snow, white
        // metal, and saturated red or green paint without a second mask.
        if (night > 0) {
            float warm = smoothstep(0.54, 0.80, rgb.g) * smoothstep(0.18, 0.42, rgb.r - rgb.b)
                * smoothstep(-0.08, 0.0, rgb.r - rgb.g);
            strength *= 1.0 + 1.5 * night * warm;
        }
    }
    return BloomLimit(radiance * strength, bloomMaximum);
}
void Emission(uint offset, uint color, float strength, float transmission, bool building = false, uint detailed = 0u) {
    if (nativePlanes & 8u) {
        // An opaque overwrite has no dependency on the previous HDR pixel.
        float3 energy = 0;
        [branch] if (transmission > 0) energy = UnpackEmission(emissionPlane[offset]).rgb * transmission;
        [branch] if (strength > 0) energy += EmissionEnergy(color, strength, building, detailed);
        emissionPlane[offset] = PackEmission(float4(energy, 0));
    }
}
// An overlay masks water at its destination but is not a world occluder.
// A donor is dry, so its own receiver slot is otherwise unused. Freeze its
// color once before the UI overwrites it. The high bit wins against any
// concurrent row scatter and cannot be mistaken for a valid screen row.
void CoverWater(uint offset) {
    if (!(nativePlanes & 16u)) return;
#ifdef YR_MOTION_TILES
    // Sparse pages have a mirror hash, not a per-pixel saved-color plane.
    // Mask the covered donor instead of storing color over a hash bucket.
    waterPlane[offset] = 0u;
#else
    uint tag = waterPlane[offset];
    if (!(nativePlanes & 32u) || !tag || (tag & 0xe0000000u)) {
        waterPlane[offset] = 0u;
    } else if (!(tag & 0x08000000u)) {
#ifdef YR_INDEXED_888
        uint color = result888[offset] & 0x00ffffffu;
#else
        uint color = colorDepth[offset] & 65535u;
#endif
        uint ignored;
        InterlockedExchange(reflectionRows[offset], color | 0x80000000u, ignored);
        waterPlane[offset] = tag | 0x08000000u;
    }
#endif
}

void BlockBloom(uint offset, float transmission, bool covered = false) {
    BlockReceiver(offset);
    if (!covered && (nativePlanes & 16u)) waterPlane[offset] = 0;
    if (nativePlanes & 8u) {
        float4 blocked = float4(0, 0, 0, 1);
        [branch] if (transmission > 0) {
            float4 previous = UnpackEmission(emissionPlane[offset]);
            blocked = float4(previous.rgb * transmission, 1 - (1 - previous.a) * transmission);
        }
        emissionPlane[offset] = PackEmission(blocked);
    }
}

#ifdef YR_MOTION_TILES
// Each group owns exactly one 16x8 native command bin. Its UAV page is
// dense; depth tests, alpha reads and illumination use world coordinates.
StructuredBuffer<uint4> motionLists : register(t21);
StructuredBuffer<int2> motionOffsets : register(t22);
StructuredBuffer<uint4> voxelCrops : register(t23);
StructuredBuffer<uint> savedIndices : register(t24);

// One group per outgoing VXL slot. Pack four adjacent palette indices per
// word. The unioned crop includes the shadow taps and stays inside 256x256.
[numthreads(64, 1, 1)]
void KeepMotionVoxels(uint3 group : SV_GroupID, uint lane : SV_GroupIndex) {
    uint4 crop = voxelCrops[voxelBase + group.x];
    // Re-entering an earlier range cannot change its projections. Copy each
    // slot at most once, even if successive windows partially overlap.
    if (!crop.y || (crop.z >> 16u) != threadOrigin.x) return;
    uint src = group.x * 65536u + crop.x;
    for (uint i = lane; i < crop.y * (crop.z & 65535u); i += 64u) {
        uint at = src + (i / crop.y) * 256u + (i % crop.y) * 4u;
        uint4 ink = uint4(projected[at], projected[at+1u], projected[at+2u], projected[at+3u]) & 255u;
        warpSnapshot[crop.w + i] = ink.x | (ink.y << 8u) | (ink.z << 16u) | (ink.w << 24u);
    }
}
void AddMirror(uint pixel, uint row) {
    // Only sparse reflected destinations are writable. The full-resolution
    // native mirror remains read-only. A crowded bucket omits a glint.
    uint key = pixel + 1u;
    uint slot = (key * 0x9e3779b9u) & terrainRows;
    [allow_uav_condition] for (uint n = 0u; n < 6u; ++n) {
        uint at = ((slot + n) & terrainRows) * 2u;
        uint prior;
        InterlockedCompareExchange(reflectionRows[at], 0u, key, prior);
        if (!prior || prior == key) {
            InterlockedMax(reflectionRows[at + 1u], row);
            break;
        }
    }
}
#endif
uint SceneAlpha(uint offset) {
#ifdef YR_MOTION_TILES
    offset += motionBias;
#endif
    if (nativePlanes & 4u) return 127u;
    if (nativePlanes & 1u) return baseAlpha.Load(int3(offset % width, offset / width, 0));
    return alphas[offset];
}

)"
#include "dx11_effect_line_shader.inc"
R"(
// SM5 has no int64. For t <= rx*ry < 2^20, split t² exactly into
// 1024*high + low. The validated derivative bound keeps both sums signed.
int2 EllipseSquare(int t) {
    const int rem = t & 1023;
    return int2((t >> 10) * (t + rem), rem * rem);
}

void DrawEllipse(Command command, uint row, uint first, uint limit, uint scanline) {
    const Row radii = rows[command.firstRow];
    const int rx = int(radii.firstColumn), ry = int(radii.pixelCount);
    const int dy = abs(int(row) - asint(command.shadeOffset));
    const bool steep = command.paletteOffset != 0u;
    const int a = steep ? ry : rx;
    const int2 base = EllipseSquare(dy * rx) - EllipseSquare(rx * ry);
    for (uint column = first; column < limit; ++column) {
        const int dx = abs(int(column - uint(command.x)) - command.baseZ);
        const int2 diff = base + EllipseSquare(dx * ry);
        const int j = steep ? dx : dy;
        const int halfStep = j * a * a;
        const int lo = diff.y + ((a * a) >> 2);
        // F(i,j) < 0 <= F(i,j+1), with equality rounding inward.
        if (diff.x + ((lo - halfStep) >> 10) < 0 && diff.x + ((lo + halfStep) >> 10) >= 0) {
            const uint offset = scanline + column;
            CoverWater(offset);
            colorDepth[offset] = (colorDepth[offset] & 0xffff0000u) | command.tint;
#ifdef YR_INDEXED_888
            result888[offset] = Promote565(command.tint);
#endif
            BlockBloom(offset, 0, true);
        }
    }
}

void DrawIntegerLine(Command command, uint row, uint firstX, uint end, uint scanline) {
    const uint x = uint(command.x);
    const bool alarm = command.mode == RadarAlarmMode;
    const Row slope = rows[command.firstRow];
    const uint dx = uint(command.width) - 1u, dy = uint(command.height) - 1u;
    const bool steep = alarm ? dy >= dx : (command.paletteOffset & 1u) != 0u;
    const bool up = alarm ? command.baseZ != 0 : (command.paletteOffset & 2u) != 0u;
    const bool onZero = (command.paletteOffset & 4u) != 0u;
    const uint v = up ? dy - row : row;
    const uint minor = alarm ? min(dx, dy) : slope.firstColumn;
    const uint major = alarm ? max(1u, max(dx, dy)) : slope.pixelCount;
    // Gradient lines step on delta > 0, with both endpoints included.
    const uint remainder = alarm ? (major - 1u) / 2u : uint(command.baseZ);
    uint left = max(x, firstX);
    uint right = end;
    // One column on a steep line. Otherwise invert the integer step
    // formula at the two row boundaries, visiting only covered pixels.
    if (steep && minor != 0u) {
        const uint column = x + (v * minor + remainder) / major;
        left = max(left, column);
        right = min(right, column + 1u);
    } else if (minor != 0u) {
        if (v != 0u) left = max(left, x + (v * major - remainder + minor - 1u) / minor);
        if (v + 1u < uint(command.height))
            right = min(right, x + ((v + 1u) * major - remainder + minor - 1u) / minor);
    }
    if (command.mode == PingPongGradientMode) {
        if (left >= right) return;
        precise float phase = asfloat(command.shadeOffset);
        precise float rate = asfloat(slope.depthOffset);
        if (onZero) rate = -rate;
        const float3 a = float3((command.tint >> uint3(16, 8, 0)) & 255u);
        const float3 b = float3((uint(slope.baseZ) >> uint3(16, 8, 0)) & 255u);
        // At most one block prefix, shared by every covered column of the span.
        const uint skip = steep ? v : left - x;
        const uint count = skip + right - left;
        for (uint i = 0u; i < count; ++i) {
            if (i >= skip) {
                precise float3 rgb = a * (1.0f - phase) + b * phase;
                const uint offset = scanline + left + i - skip;
                CoverWater(offset);
                colorDepth[offset] = (colorDepth[offset] & 0xffff0000u) | PackLine565(int3(clamp(rgb, 0.0f, 255.0f)));
#ifdef YR_INDEXED_888
                result888[offset] = OpaqueBGRA8(uint3(clamp(rgb, 0.0f, 255.0f)));
#endif
                BlockBloom(offset, 0, true);
            }
            phase += rate;
            if ((phase < 0.0f && rate < 0.0f) || (phase > 1.0f && rate > 0.0f)) {
                phase = saturate(phase);
                rate = -rate;
            }
        }
        return;
    }
    for (uint column = left; column < right; ++column) {
        const uint step = steep ? v : column - x;
        uint ink = command.tint;
#ifdef YR_INDEXED_888
        uint ink888 = Promote565(ink);
#endif
        if (alarm) {
            if (step * 4u >= slope.rleSize) return;
            const float3 from = float3((command.shadeOffset >> uint3(16, 8, 0)) & 255u);
            const float3 to = float3((command.paletteOffset >> uint3(16, 8, 0)) & 255u);
            const float t = asfloat(spriteBytes.Load(slope.rleOffset + step * 4u));
            precise float3 gradient = from * (1.0f - t) + to * t;
            const uint3 rgb = uint3(clamp(gradient, 0.0f, 255.0f));
            ink = ((rgb.r >> 3u) << 11u) | ((rgb.g >> 2u) << 5u) | (rgb.b >> 3u);
#ifdef YR_INDEXED_888
            ink888 = OpaqueBGRA8(rgb);
#endif
        } else {
            if ((command.shadeOffset & (1u << (step & 15u))) == 0u) continue;
            if (command.mode == MaskedLineMode) {
                if ((SceneAlpha(scanline + column) == 0u) != onZero) continue;
            }
        }
        const uint offset = scanline + column;
        CoverWater(offset);
        colorDepth[offset] = (colorDepth[offset] & 0xffff0000u) | ink;
#ifdef YR_INDEXED_888
        result888[offset] = ink888;
#endif
        BlockBloom(offset, 0, true);
    }
}

uint ReadByte(uint index) {
    return (spriteBytes.Load(index & ~3u) >> ((index & 3u) * 8u)) & 255u;
}

uint Brighten565(uint pixel, uint mask, uint flags) {
    bool dim = (flags & 1u) != 0u;
    uint factor = dim ? 256u - mask : 256u + mask;
    uint3 limit = uint3(31u, 63u, 31u);
    uint3 rgb = (pixel >> uint3(11u, 5u, 0u)) & limit;
    uint3 scaled = min(limit, (rgb * factor) >> 8u);
    // DisableColor takes precedence over individual channel switches.
    uint keep = dim ? 0u : flags;
    uint red = (keep & 2u) ? rgb.x : scaled.x;
    uint green = (keep & 4u) ? rgb.y : scaled.y;
    uint blue = (keep & 8u) ? rgb.z : scaled.z;
    return (red << 11u) | (green << 5u) | blue;
}

uint ShadeSun(uint pixel, uint alpha) {
    uint3 masks = uint3(0xf800u,0x07e0u,31u);
    uint3 rgb = (((pixel & masks) * (256u-alpha)) >> 8u) & masks;
    return rgb.x | rgb.y | rgb.z;
}

uint RleHalf565(uint a, uint b) {
    return (a | b) - (((a ^ b) & 0xf7deu) >> 1u);
}

uint Blend565(uint source, uint background, uint blendMode, uint mask) {
    // The high word can hold depth or material data, not a second color.
    source &= 65535u;
    background &= 65535u;
    mask &= 65535u;
    if (mask == 0xf7deu) {
        uint mid = RleHalf565(source, background);
        return blendMode == Blend50Mode ? mid : RleHalf565(mid, blendMode == Blend25Mode ? source : background);
    }
    // Classic blitters truncate each input before weighting.
    uint shift = blendMode == Blend50Mode ? 1u : 2u;
    uint src = (source >> shift) & mask;
    uint dst = (background >> shift) & mask;
    uint color = src + dst;
    if (blendMode == Blend25Mode) color += 2u * src;
    if (blendMode == Blend75Mode) color += 2u * dst;
    return color & 65535u;
}

bool CompositePixel(Command command, uint id, uint offset, uint index, int z, uint warpIndex, bool ordered,
    uint reload, bool hidden, uint edgeAlpha, bool resolved = false) {
    if (index == 0u) return true;
    uint packed;
    [branch] if (hidden) packed = warpSnapshot[offset];
    else packed = colorDepth[offset];
    // CPU surface access has already resolved this opaque SHP into the
    // base. Respect subsequent CPU edits, occlusion and the original Z mode.
    bool lightOnly = !ordered && command.voxelX == 0xffffffffu && command.voxelSlot == 0xffffffffu &&
        (command.mode == 0u || command.mode == IndexedMode);
    if (lightOnly && command.depthWrite != 0u) {
        if (z != int(packed >> 16)) return true;
    } else if (!resolved && z >= int(packed >> 16)) return true;

    uint color;
    uint facadeHeight = 0u;
#ifdef YR_INDEXED_888
    uint sample888 = 0u;
#endif
    uint emissionColor = 0, emission888 = 0u;
    float emissionVisibility = 1;
    [branch] if (command.emission > 0 && (nativePlanes & 1u))
        emissionVisibility = SceneAlpha(offset) > 0u ? 1 : 0;
    float shadowTransmission = 0.5;
    if (command.mode == ShadowMode) {
        color = ((packed & 65535u) >> 1) & command.tint;
#ifdef YR_INDEXED_888
        // Cropped ordered runs may address discarded edge slots that
        // exist only in the legacy byte-alias scratch buffer.
        uint receiver888 = 0u;
        [branch] if (!hidden) receiver888 = result888[offset];
        sample888 = MixScene8(0u, receiver888, 128u);
#endif
        if (command.tint >> 16) {
            uint opacity = (min(256u,(command.tint >> 16)&511u)*index+127u)/255u;
            if (!opacity) return true;
            uint base = packed & 65535u;
            uint previous = 0u;
            [branch] if (!hidden && (nativePlanes & 128u)) {
                uint prior = sunPlane[offset];
                uint generation = nativePlanes & 0xfe000000u;
                uint alpha = (prior >> 16) & 511u;
                if ((prior & 0xfe000000u) == generation && ShadeSun(prior,alpha) == base) {
                    previous = alpha;
                    if (previous >= opacity) return true;
                    base = prior & 65535u;
#ifdef YR_INDEXED_888
                    receiver888 = original888[offset];
                } else {
                    original888[offset] = receiver888;
#endif
                }
                sunPlane[offset] = base | (opacity << 16) | generation;
            }
            shadowTransmission = float(256u-opacity)/float(256u-previous);
            color = ShadeSun(base,opacity);
#ifdef YR_INDEXED_888
            sample888 = MixScene8(receiver888, 0u, opacity);
#endif
        }
    } else {
        bool rgbPlane = (command.lightStride & 0xc0000000u) == 0x40000000u;
        bool hasLamp = rgbPlane && (command.lightStride & 0x10000000u);
        bool directRGB = rgbPlane && (index < 16u || index > 31u);
        uint tableIndex = directRGB ? (command.lightStride >> 20u) & 255u : index;
        if (command.mode < Warp25UnlitMode && command.shadeOffset != 0xffffffffu) {
            uint alpha;
            [branch] if (hidden) alpha = spriteBytes.Load(edgeAlpha);
            else alpha = SceneAlpha(offset);
            if (alpha >= 256u) return command.mode >= Warp25Mode;
            tableIndex |= tables[command.shadeOffset + alpha];
            emissionVisibility *= alpha > 0u ? 1 : 0;
        }
        if (tableIndex >= tableCount - command.paletteOffset) return false;
        uint source = tables[command.paletteOffset + tableIndex];
#ifdef YR_INDEXED_888
        // HUD palettes are owned at the same offsets, even when captured
        // independently and appended after the tactical draw list.
        bool hud = command.shadeOffset == 0xffffffffu && command.baseZ == -1 && !command.depthWrite &&
            (command.mode == 0u || command.mode == IndexedMode ||
             (command.mode >= Blend25Mode && command.mode <= Blend75Mode));
        sample888 = source888[command.paletteOffset + tableIndex];
        // Snapshot emission before the facade gain or translucent blend.
        // Buildings can have a separate neutral, ungraded lamp palette.
        [branch] if (!hud && (nativePlanes & 8u) && command.emission > 0) {
            emission888 = sample888;
            [branch] if (command.emissionPaletteOffset != 0xffffffffu)
                emission888 = source888[(command.emissionPaletteOffset & 0x7fffffffu) + index];
        }
#endif
        emissionColor = command.emissionPaletteOffset == 0xffffffffu ? source :
            tables[(command.emissionPaletteOffset & 0x7fffffffu) + index];
        // Only opaque samples that survived Z testing receive directional
        // light. Keep the authored emission and selection tint independent.
        uint row = warpIndex / uint(command.width);
        uint pos = command.lightOffset + row*(command.lightStride & 4095u)
                 + (hasLamp ? 8u : 4u)*(warpIndex-row*uint(command.width));
        [branch] if (directRGB) {
            uint3 rgb = uint3(ReadByte(pos+2u),ReadByte(pos+1u),ReadByte(pos));
            uint level = max(1u,(command.lightStride >> 12u)&255u);
            uint3 limit = uint3(31,63,31);
            uint3 lit = min(limit,(rgb*((source >> uint3(11,5,0)) & limit)+level/2u)/level);
            source = (lit.x<<11u) | (lit.y<<5u) | lit.z;
#ifdef YR_INDEXED_888
            uint3 full = (rgb*UnpackBGRA8(sample888).rgb+level/2u)/level;
            sample888 = OpaqueBGRA8(min(255u,full));
#endif
        } else if (command.lightStride && !rgbPlane) {
            uint y = warpIndex/uint(command.width);
            uint step = 1u + (command.lightStride >> 31u);
            uint at = command.lightOffset + y*(step == 2u ? command.lightStride & 8191u : command.lightStride)
                + (warpIndex-y*uint(command.width))*step;
            uint gain = step == 2u && (command.lightStride & 32768u) ? 128u : ReadByte(at);
            [branch] if (step == 2u && (nativePlanes & 1024u)) facadeHeight = ReadByte(at + 1u);
            uint3 limit = uint3(31,63,31);
            uint3 rgb = (source >> uint3(11,5,0)) & limit;
            rgb = min(limit, (rgb*gain+64u)>>7u);
            source = (rgb.x<<11u) | (rgb.y<<5u) | rgb.z;
#ifdef YR_INDEXED_888
            uint3 detailed = UnpackBGRA8(sample888).rgb;
            sample888 = OpaqueBGRA8(min(255u, (detailed * gain + 64u) >> 7u));
#endif
        }
        // Interleaved GLB radiance is independent of the shaded base and player ramp.
        // A dark texel must never turn the whole hull or its selection tint into a bloom source.
        [branch] if (hasLamp) {
            uint3 lamp = uint3(ReadByte(pos+6u),ReadByte(pos+5u),ReadByte(pos+4u));
            if (emissionVisibility==0) lamp=0;
            uint3 range565 = uint3(31,63,31);
            uint3 base565 = (source >> uint3(11,5,0)) & range565;
            // The final frame pass multiplies the entire surface by daylight.
            // Undo that attenuation for the lamp only, even when bloom is off.
            uint3 core=lamp;
            [branch] if (lampDaylight && any(lamp)) {
                uint3 tint=max(1u,(lampDaylight>>uint3(16,8,0))&255u);
                core=min(255u,(lamp*255u+tint/2u)/tint);
            }
            base565 += ((range565-base565)*core+127u)/255u;
            source = (base565.x<<11u) | (base565.y<<5u) | base565.z;
            uint3 light565 = (lamp*range565+127u)/255u;
            emissionColor = (light565.x<<11u) | (light565.y<<5u) | light565.z;
            emissionVisibility *= float(ReadByte(pos+7u))*(1.0/16.0);
#ifdef YR_INDEXED_888
            uint3 base888 = UnpackBGRA8(sample888).rgb;
            sample888 = OpaqueBGRA8(base888+((255u-base888)*core+127u)/255u);
            emission888 = OpaqueBGRA8(lamp);
#endif
        }
        uint blendMode = command.mode;
        uint background = packed & 65535u;
        if (command.mode >= Warp25Mode) {
            blendMode = Blend25Mode + (command.mode - Warp25Mode) % 3u;
            background = ordered ? (colorDepth[warpIndex] & 65535u) : (warpSamples[warpIndex] & 65535u);
        }
        if (blendMode >= Blend25Mode && blendMode <= Blend75Mode) {
            color = Blend565(source, background, blendMode, command.tint);
#ifdef YR_INDEXED_888
            uint behind = 0u;
            // Ordered warp reads the live scene in token order. A regular
            // warp uses its pre-dispatch snapshot, never the live output.
            [branch] if (!hidden) {
                [branch] if (command.mode >= Warp25Mode)
                    behind = ordered ? result888[warpIndex] : warpSamples888[warpIndex];
                else behind = result888[offset];
            }
            sample888 = MixScene8(sample888, behind, (blendMode - Blend25Mode + 1u) * 64u);
#endif
        } else {
            color = source | (command.tint & 65535u);
#ifdef YR_INDEXED_888
            // OR the displayed mask into the full-precision source, never
            // the reflection or wake metadata carried in the upper half.
            if (command.tint & 65535u) {
                sample888 |= Promote565(command.tint);
                if (emission888 && !hasLamp) emission888 |= Promote565(command.tint);
            }
#endif
            if (!hasLamp) emissionColor |= command.tint & 65535u;
        }
    }

    // A matching CPU pixel still owns its reflection, bloom and weather
    // receiver on retained frames. Never cover a newer CPU edit.
    if (lightOnly && (color & 65535u) != (packed & 65535u)) return true;

    // For an in-place Z byte, the test saw the old color but the depth
    // store uses the signed byte of the newly written color.
    if (ordered && reload < 2u) {
        int value = int((color >> (reload * 8u)) & 255u);
        z = command.baseZ - (value >= 128 ? value - 256 : value);
    }
    uint nextDepth = (resolved || command.depthWrite != 0u) ? (uint(z) << 16) : (packed & 0xffff0000u);
    if (hidden) warpSnapshot[offset] = color;
    else {
        // Match Is_Hud_Art even when a following primitive prevents
        // RasterizeHud from batching this icon with the terminal HUD.
        bool overlay = command.shadeOffset == 0xffffffffu && command.baseZ == -1 && command.depthWrite == 0u &&
            (command.mode == 0u || command.mode == IndexedMode ||
                (command.mode >= Blend25Mode && command.mode <= Blend75Mode));
        if (overlay) CoverWater(offset);
        if (!lightOnly) {
            colorDepth[offset] = nextDepth | (color & 65535u);
#ifdef YR_INDEXED_888
            result888[offset] = sample888;
#endif
            if ((nativePlanes & 128u) && (command.mode != ShadowMode || !(command.tint >> 16)))
                sunPlane[offset] = 0u;
        }
        [branch] if ((nativePlanes & 16u) && command.mode != ShadowMode && !overlay) {
            uint tag = 0;
            [branch] if ((nativePlanes & 32u) && (command.tint & 0x80000000u) && (command.tint >> 16) != 0xd100u &&
                    (command.mode == 0u || command.mode == IndexedMode || command.mode == VoxelMode ||
                        (command.mode >= Blend25Mode && command.mode <= Blend75Mode))) {
                if (command.tint & 0x40000000u) {
                    // Resolve depth, attachments and any later occluders before
                    // finding contact. Keep the original index class, independent
                    // of player color, fog, lighting and the final RGB format.
                    uint kind = (index >= 16u && index < 32u) ? 1u :
                                (index >= 192u && index <= 199u) ? 2u : 0u;
                    if (SceneAlpha(offset) > 0u) tag = 0x10000000u | (id << 2u) | kind;
                } else {
                    uint worldOffset = offset;
#ifdef YR_MOTION_TILES
                    worldOffset += motionBias;
#endif
                    int y = int(worldOffset / width);
                    int distance = command.y + int((command.tint >> 16) & 32767u) - y;
                    int wall = 224, shift = 0;
                    uint buildingHeight = 0;
                    // Each wall column meets the water on its own edge of the
                    // isometric foundation. Do not fold the roof into the lake.
                    if (!ordered && command.voxelSlot == 0xffffffffu && (command.voxelY >> 24)) {
                        int tip = asint(command.voxelY << 20) >> 20;
                        int dx = int(worldOffset - uint(y) * width) - command.x - tip;
                        int cells = int((command.voxelY >> (dx < 0 ? 12 : 18)) & 63u);
                        int rise = min(abs(2 * dx + 1) / 4, cells * 15);
                        distance -= rise;
                        // A crane SHP may repaint the sloping hull. Its lower
                        // pixels must follow precisely the same V as the body.
                        if (cells && distance >= 30) {
                            int inset = int(command.voxelY >> 28) * 2;
                            if (inset) distance += rise - inset;
                            else shift = min((distance - 30) * 2 / 3, 2 * max(0, 15 - rise));
                        }
                        // Compression shortens the projection, not its visible
                        // range. Measure the fade on the water, after the shift.
                        wall = min(132 + shift, 15 * int((command.voxelY >> 24) & 15u));
                        buildingHeight = uint(distance - shift + 1) << 16;
                    }
                    int mirror = y + 2 * distance + 1 - shift;
                    if (distance >= 0 && distance < wall && mirror < int(height) && SceneAlpha(offset) > 0) {
                        tag = (uint(mirror) + 1u) | buildingHeight;
#ifdef YR_MOTION_TILES
                        AddMirror(worldOffset + uint(mirror - y) * width, uint(y) + 1u);
#else
                        InterlockedMax(reflectionRows[offset + uint(mirror - y) * width], uint(y) + 1u);
#endif
                    }
                }
            }
            waterPlane[offset] = tag;
        }
        // A directional mask only attenuates the existing receiver, including
        // one submitted after the world boundary. Clearing its tag here would
        // punch a hole in rain/snow grading. Never re-enable a blocked pixel.
        bool keepReceiver = command.mode == ShadowMode && (id < worldEnd || (command.tint >> 16) != 0u);
        [branch] if (worldEnd && !keepReceiver) {
            // Only opaque winning bodies can replace a receiver. Transparent
            // effects, HUD art and foreground sprites are not solid surfaces.
            bool body = command.mode == 0u || command.mode == IndexedMode || command.mode == VoxelMode;
            // A materialized body passed both the depth and RGB565 checks
            // above. Restore its surface identity without painting it twice.
            bool visible = id < worldEnd && body && command.shadeOffset != 0xffffffffu;
            [branch] if (visible) {
                uint alpha = SceneAlpha(offset);
                visible = alpha >= 127u && alpha < 256u;
            }
            uint sampleKind = facadeHeight ? 8u | (facadeHeight << 4u) : (command.mode == VoxelMode ? 7u : 6u);
            [branch] if (visible && (nativePlanes & 4096u)) {
                uint at = Ground(offset);
                if (!command.lightStride && command.mode != VoxelMode && (command.lightOffset & 0xc0000000u) == 0x40000000u) {
                    receivers[at] = (receivers[at] & 0x00ffffffu) | (command.lightOffset & 0x7f000000u);
                    sampleKind = 9u;
                }
                uint detail = facadeHeight ? ((command.lightStride >> 16u) & 32767u) |
                    (((command.lightStride >> 13u) & 3u) << 15u) : 0u;
                [branch] if (command.mode == VoxelMode) detail = SurfaceNormal(command, offset);
                receivers[at + ReceiverPitch()] = detail;
            }
            receivers[Receiver(offset)] = visible ? sampleKind : 0u;
            ResetLights(offset);
        }
        float transmission = command.mode == ShadowMode ? shadowTransmission :
            command.mode == Blend25Mode ? 0.25 : command.mode == Blend50Mode ? 0.5 : command.mode == Blend75Mode ? 0.75 : 0;
        bool building = command.emissionPaletteOffset != 0xffffffffu && (command.emissionPaletteOffset & 0x80000000u) != 0;
        Emission(offset, emissionColor, command.emission * emissionVisibility * (1 - transmission), transmission, building, emission888);
        if (command.shadeOffset == 0xffffffffu && command.baseZ == -1 && command.depthWrite == 0u)
            BlockBloom(offset, 0, overlay);
    }
    return true;
}

bool Composite(Command command, uint id, uint offset, uint index, int z, uint warpIndex, bool ordered, uint reload) {
    return CompositePixel(command, id, offset, index, z, warpIndex, ordered, reload, false, 0u);
}

static const uint WaveMode = 1024u;
static const uint RippleMode = 1025u;
bool IsSceneEffect(uint mode) { return mode == WaveMode || mode == RippleMode; }
uint CaptureEffect(Command cmd, uint2 pos, out uint detailed);

[numthreads(8, 8, 1)]
#ifdef YR_INDEXED_888
void CaptureWarp888(uint3 thread : SV_DispatchThreadID, uint lane : SV_GroupIndex) {
#else
void CaptureWarp(uint3 thread : SV_DispatchThreadID, uint lane : SV_GroupIndex) {
#endif
    const Command command = commands[commandBegin];
    if (command.mode < Warp25Mode) {
        // Cropped ordered RLE shares this UAV. One flat dispatch initializes
        // the discarded slots, including transparent and Z-rejected pixels.
        uint slot = (thread.x / 8u) * 64u + lane;
        if (slot < threadOrigin.y)
            warpSnapshot[slot] = spriteBytes.Load(threadOrigin.x + 8u * slot);
        return;
    }
    const uint columns = uint(command.width);
    if (thread.x >= columns || thread.y >= uint(command.height)) return;
    const uint dst = thread.y * columns + thread.x;
    uint detailed;
    if (IsSceneEffect(command.mode)) {
        warpSnapshot[dst] = CaptureEffect(command, thread.xy, detailed);
    } else {
        uint distance = rows[command.firstRow + thread.y].firstColumn;
        uint offset = (uint(command.y) + thread.y) * width + uint(command.x) + thread.x + distance;
        warpSnapshot[dst] = sceneForWarp[offset];
#ifdef YR_INDEXED_888
        detailed = result888[offset];
#endif
    }
#ifdef YR_INDEXED_888
    // The 565/Z scene is read through t12 during capture, freeing u0 for
    // the bounded full-color snapshot. Resolve reads it through t18.
    colorDepth[dst] = detailed;
#endif
}

#ifdef YR_INDEXED_888
// UI masks use coverage / 255. Keep both endpoints exact, including
// transparent text over scene colors which cannot be represented in 565.
uint MixCoverage8(uint foreground, uint background, uint coverage) {
    uint a = min(255u, coverage);
    uint3 src = UnpackBGRA8(foreground).rgb;
    uint3 dst = UnpackBGRA8(background).rgb;
    return OpaqueBGRA8((src * a + dst * (255u - a) + 127u) / 255u);
}
uint Brighten8(uint pixel, uint mask, uint flags) {
    bool dim = (flags & 1u) != 0u;
    uint3 rgb = UnpackBGRA8(pixel).rgb;
    uint3 scaled = min(255u, (rgb * (dim ? 256u - mask : 256u + mask)) >> 8u);
    uint keep = dim ? 0u : flags;
    return OpaqueBGRA8(uint3((keep & 2u) ? rgb.r : scaled.r,
        (keep & 4u) ? rgb.g : scaled.g, (keep & 8u) ? rgb.b : scaled.b));
}
#endif

void DrawDirect(Command command, Row data, uint row, uint firstX, uint end, uint scanline) {
    const uint x = uint(command.x);
    for (uint column = max(x, firstX); column < end; ++column) {
        uint offset = scanline + column;
        uint packed = colorDepth[offset];
        uint color, spark888 = 0u, coverage = 0u;
        if (command.mode == SparkMode) {
            uint alpha = SceneAlpha(offset);
            if (alpha == 0u || command.baseZ >= int(packed >> 16)) continue;
            uint3 rgb = (command.tint >> uint3(16, 8, 0)) & 255u;
            if (alpha < 127u) rgb = (rgb * alpha) >> 7u;
            color = ((rgb.x >> 3u) << 11u) | ((rgb.y >> 2u) << 5u) | (rgb.z >> 3u);
#ifdef YR_INDEXED_888
            spark888 = OpaqueBGRA8(rgb);
            result888[offset] = spark888;
#endif
        } else if (command.mode == WhiteBlendMode) {
            uint3 limits = uint3(31, 63, 31);
            uint3 rgb = (packed >> uint3(11, 5, 0)) & limits;
            rgb += ((limits - rgb) * command.tint) >> 8;
            color = (rgb.r << 11) | (rgb.g << 5) | rgb.b;
#ifdef YR_INDEXED_888
            result888[offset] = MixScene8(result888[offset], 0xffffffffu, command.tint);
#endif
        } else if (command.mode == SolidMode) {
            CoverWater(offset);
            color = command.tint;
#ifdef YR_INDEXED_888
            uint ink888 = Promote565(color);
            result888[offset] = command.shadeOffset ?
                MixCoverage8(ink888, result888[offset], command.shadeOffset - 1u) : ink888;
#endif
            if (command.shadeOffset != 0u) {
                // The original RGB565 blend weights sum to 255, then divide by 256.
                uint weight = command.shadeOffset - 1u;
                uint3 mask = uint3(0xf800u, 0x07e0u, 0x001fu);
                uint3 channels = ((color & mask) * weight + (packed & mask) * (255u - weight)) >> 8u;
                channels &= mask;
                color = channels.x | channels.y | channels.z;
            }
        } else if (command.mode == HudShadeMode) {
            CoverWater(offset);
            uint3 masks = uint3(0xf800u, 0x07e0u, 0x001fu);
            uint3 result = (((packed & masks) * command.tint) >> 8u) & masks;
            color = result.x | result.y | result.z;
#ifdef YR_INDEXED_888
            result888[offset] = MixCoverage8(result888[offset], 0u, command.tint);
#endif
        } else if (command.mode == HudImageMode) {
            uint sourceX = column - x;
            if (command.paletteOffset != 0u)
                sourceX = (sourceX * command.shadeOffset + uint(command.baseZ)) / command.paletteOffset;
            uint address = data.rleOffset + sourceX * 2u;
            color = ReadByte(address) | (ReadByte(address + 1u) << 8u);
            if (command.tint != 0u && color == 0u) continue;
            CoverWater(offset);
#ifdef YR_INDEXED_888
            [branch] if (data.firstColumn)
                result888[offset] = spriteBytes.Load(data.rleOffset + data.firstColumn + sourceX * 4u);
            else result888[offset] = Promote565(color);
#endif
        } else if (command.mode == GlyphAlphaMode || command.mode == ExtensionArgbMode) {
            // Extension tiles carry straight alpha and independent ink per
            // pixel. Preserve full precision on the optional RGB888 plane.
            uint3 shift = uint3(11, 5, 0), mask = uint3(31, 63, 31);
            uint3 ink;
            uint src = 0u;
            [branch] if (command.mode == ExtensionArgbMode) {
                src = spriteBytes.Load(data.rleOffset + (column - x) * 4u);
                coverage = src >> 24u;
                ink = (src >> uint3(19, 10, 3)) & mask;
            } else {
                coverage = ReadByte(data.rleOffset + column - x);
                ink = (command.tint >> shift) & mask;
#ifdef YR_INDEXED_888
                src = Promote565(command.tint);
#endif
            }
            if (!coverage) continue;
            CoverWater(offset);
            uint3 under = (packed >> shift) & mask;
            uint3 rgb = (ink * coverage + under * (255u - coverage) + 127u) / 255u;
            color = (rgb.x << 11u) | (rgb.y << 5u) | rgb.z;
#ifdef YR_INDEXED_888
            result888[offset] = MixCoverage8(src, result888[offset], coverage);
#endif
        } else if (command.mode == GlyphMode) {
            uint bit = uint(data.leadSkip) + (column - x);
            if ((ReadByte(data.rleOffset + (bit >> 3u)) & (128u >> (bit & 7u))) == 0u) continue;
            CoverWater(offset);
            color = command.tint;
#ifdef YR_INDEXED_888
            result888[offset] = Promote565(color);
#endif
        } else {
            uint mask = ReadByte(data.rleOffset + (column - x));
            if (mask == 0u) continue;
            color = Brighten565(packed, mask, command.tint);
#ifdef YR_INDEXED_888
            result888[offset] = Brighten8(result888[offset], mask, command.tint);
#endif
        }
        if (command.mode == SpotlightMode || command.mode == SparkMode) BlockReceiver(offset);
        if (command.mode == SparkMode) {
            if (nativePlanes & 16u) waterPlane[offset] = 0;
            Emission(offset, color, command.emission, 0, false, spark888);
        }
        else if (command.mode == SolidMode || command.mode == HudImageMode || command.mode == GlyphMode)
            BlockBloom(offset, command.mode == SolidMode && command.shadeOffset ? (256.0 - command.shadeOffset) / 256.0 : 0, true);
        else if (command.mode == HudShadeMode) BlockBloom(offset, command.tint / 256.0, true);
        else if (coverage) BlockBloom(offset, 1.0 - coverage / 255.0, true);
        else if (command.mode == WhiteBlendMode) BlockBloom(offset, (256.0 - command.tint) / 256.0);
        colorDepth[offset] = (packed & 0xffff0000u) | color;
    }

}

// Store a signed 2D slope in the existing water tag. Contributions are
// ordered by the normal command bins; no scatter or extra frame history.
void DisturbWater(uint offset, float2 delta, float age, float reach) {
    uint tag = waterPlane[offset];
    if ((tag & 0x80000000u) == 0) return;
    delta.y *= 2;
    float radius = length(delta);
    float slope;
    if (reach > 0) {
        // A steep leading front and a weaker returning slope. The second
        // crest separates as the wave travels, then both dissolve into wind.
        float spread = lerp(4, reach - 8, age);
        float2 u = (radius - spread * float2(1, 0.68)) / (3.5 + reach * 0.035);
        float2 edge = saturate(1 - u * u);
        if (!any(edge)) return;
        float energy = (0.48 + reach * 0.008) * (1 - smoothstep(0.1, 1, age));
        slope = dot(u * edge * edge, float2(4.8, 2.6)) * energy;
        uint foam = uint(round(255 * saturate(dot(edge * edge, float2(0.48,0.20)) * energy)));
        tag = (tag & 0xff00ffffu) | (max((tag >> 16) & 255u, foam) << 16);
    } else {
        float u = (radius - (6 + 26 * age)) * 0.13;
        float edge = saturate(1 - u * u);
        if (edge <= 0) return;
        slope = 3.6 * u * edge * edge * (1 - age);
    }
    float2 prior = (float2(tag & 255u, (tag >> 8) & 255u) - 128) / 64;
    float2 impulse = delta / max(radius, 1.0) * slope;
    uint2 packed = uint2(round(clamp(64 * (prior + impulse) + 128, 1, 255)));
    waterPlane[offset] = (tag & 0xffff0000u) | packed.x | (packed.y << 8);
}

// In the tactical Z convention the flat-ground reference is scroll - y.
// Recover the receiver's relative height from that gradient. It's a depth
// proxy for SHPs, not an exact mesh. Keep RGB565 and Z in the same UAV.
void Illuminate(Command cmd, uint column, uint y, uint offset) {
    float2 a = float2(asint(cmd.shadeOffset << 16) >> 16, asint(cmd.shadeOffset) >> 16);
    float2 b = float2(asint(cmd.paletteOffset << 16) >> 16, asint(cmd.paletteOffset) >> 16);
    float2 p = float2(column,y);
    float2 segment = b - a;
    bool cone = cmd.lightOffset == 0x20000000u;
    // Unit headlights have a finite length in world space. The screen's
    // vertical axis is foreshortened by the isometric camera.
    float2 axis = cone ? segment * float2(1,4) : segment;
    float t = saturate(dot(p-a,axis) / max(1.0,dot(segment,axis)));
    if (cone && (t <= 0 || t >= 1)) return;
    float2 delta = p - (a + t*segment);
    float radius = float(cmd.firstRow);
    if (dot(delta,delta) >= radius*radius || SceneAlpha(offset) == 0u) return;
    uint packed = colorDepth[offset];
    uint color = packed & 65535u;
    if (color == 0u) return;
    uint depth = packed >> 16;
    int z0 = int(asuint(cmd.baseZ) & 65535u);
    int z1 = int(asuint(cmd.baseZ) >> 16);
    int dz = ((z1-z0+32768) & 65535)-32768;
    int reference = z0 + int(round(t*dz)) - int(y);
    float rise = depth == 65535u ? 0.0 : float(((reference-int(depth)+32768) & 65535)-32768);
    // Fade across raised surfaces without letting screen-overlapping cliffs
    // light up at full strength. Flat ground follows the 2:1 diamond.
    float along = delta.y + clamp(rise, -radius, radius) * 0.55;
    float d2 = delta.x*delta.x + 3.4*along*along + 0.85*rise*rise;
    float falloff = saturate(1.0 - d2/(radius*radius));
    [branch] if (cone) {
        if (depth == 65535u || abs(rise) > 12) return;
        float spread = radius * lerp(0.32, 1.0, t);
        float width2 = delta.x*delta.x + 4*delta.y*delta.y + 2*rise*rise;
        falloff = saturate(1.0 - width2/(spread*spread))
            * smoothstep(0,0.12,t) * (1-smoothstep(0.22,1,t));
    }
    if (falloff <= 0) return;
    float3 levels = float3(31,63,31);
    float3 rgb = float3(color >> 11, (color >> 5) & 63u, color & 31u) / levels;
    float3 tint = float3(cmd.tint >> 16, (cmd.tint >> 8) & 255u, cmd.tint & 255u) / 255.0;
    // Reflect local light according to the surface colour. Saturating the
    // response preserves detail under overlapping explosions.
    float3 light = tint * (cmd.emission * falloff * falloff);
    // Accumulate only the contribution already evaluated for this pixel.
    // The worker owns the whole per-pixel command list. No light list,
    // command bounds, source coordinates or hidden pixels cross the ABI.
    [branch] if (nativePlanes & 2048u) {
        uint pixels = ReceiverPitch();
        uint i = pixels + Receiver(offset);
        uint3 prior = (receivers[i] >> uint3(20,10,0)) & 1023u;
        uint3 contribution = min(1023u, uint3(light*256.0 + 0.5));
        uint3 sum = min(uint3(1023u,1023u,1023u), prior + contribution);
        receivers[i] = (sum.r << 20) | (sum.g << 10) | sum.b;
        [branch] if (nativePlanes & 8192u) {
            // Keep only the two strongest point/nearest segment samples.
            uint top = LightPair(offset);
            uint second = top + 2u*pixels;
            uint score = contribution.r + contribution.g + contribution.b;
            uint3 other = (receivers[second] >> uint3(20,10,0)) & 1023u;
            if (score > other.r + other.g + other.b) {
                uint first = receivers[top];
                uint3 best = (first >> uint3(20,10,0)) & 1023u;
                uint slot = second;
                if (score > best.r + best.g + best.b) {
                    receivers[second] = first;
                    receivers[second+pixels] = first ? receivers[top+pixels] : 0u;
                    slot = top;
                }
                uint2 q = asuint(int2(round(a+t*segment)));
                receivers[slot] = (contribution.r << 20) | (contribution.g << 10) | contribution.b;
                receivers[slot+pixels] = (q.x & 65535u) | (q.y << 16u);
            }
        }
    }
    float3 lit = rgb + (1.0-rgb) * (0.12 + 0.88*rgb) * light / (1.0 + 0.55*light);
    uint3 outRGB = uint3(saturate(lit)*levels + 0.5);
    colorDepth[offset] = (packed & 0xffff0000u) | (outRGB.r << 11) | (outRGB.g << 5) | outRGB.b;
#ifdef YR_INDEXED_888
    float3 hi = float3(UnpackBGRA8(result888[offset]).rgb) / 255.0;
    float3 lit8 = hi + (1.0-hi) * (0.12 + 0.88*hi) * light / (1.0 + 0.55*light);
    result888[offset] = OpaqueBGRA8(uint3(saturate(lit8)*255.0 + 0.5));
#endif
}

uint VoxelIndex(uint source) {
#ifdef YR_MOTION_TILES
    // A motion address names the global slot, not the final window's slot.
    uint slot = source >> 16u;
    [branch] if (slot - voxelBase >= terrainTables) {
        uint4 crop = voxelCrops[slot];
        uint at = (source & 65535u) - crop.x;
        uint packed = savedIndices[crop.w + (at >> 8u) * crop.y + ((at >> 2u) & 63u)];
        return (packed >> ((at & 3u) * 8u)) & 255u;
    }
    source -= voxelBase * 65536u;
#endif
    return projected[source] & 255u;
}

// Projected VXL retains its live HVA pose. Sample only this 256x256
// slot, including when the visible rectangle is clipped at the screen.
uint SunVoxel(uint source, int radius) {
    int2 p = int2(source & 255u,(source >> 8) & 255u);
    uint sum = 0;
    [loop] for (int j=-radius; j<=radius; ++j) {
        [loop] for (int i=-radius; i<=radius; ++i) {
            if (all(uint2(p+int2(i,j))<256u))
                sum += VoxelIndex(source+j*256+i)*uint((radius+1-abs(i))*(radius+1-abs(j)));
        }
    }
    uint side = uint(radius+1);
    uint divisor = side*side*side*side;
    return (sum+divisor/2u)/divisor;
}

// Terminal unlit indexed art and monochrome glyphs never write Z.
// The first non-transparent sample in reverse order owns this pixel.
// No later scene command can consult the sun accumulator.
[numthreads(16, 8, 1)]
#ifdef YR_INDEXED_888
void RasterizeHud888(uint3 thread : SV_DispatchThreadID) {
#else
void RasterizeHud(uint3 thread : SV_DispatchThreadID) {
#endif
    uint2 p = thread.xy + threadOrigin;
    if (p.x >= width || p.y >= height) return;
    uint2 bin = bins[(p.y / 8u) * binsX + p.x / 16u];
    uint offset = p.y * width + p.x;
    [loop] for (uint i = bin.y; i > 0; --i) {
        uint id = binIndices[bin.x + i - 1u];
        if (id < commandBegin) break;
        Command cmd = commands[id];
        uint2 local = p - uint2(cmd.x, cmd.y);
        if (local.x >= uint(cmd.width) || local.y >= uint(cmd.height)) continue;
        Row data = rows[cmd.firstRow + local.y];
        uint color = cmd.tint;
        if (cmd.mode == GlyphMode) {
            uint bit = uint(data.leadSkip) + local.x;
            if (!(ReadByte(data.rleOffset + (bit >> 3u)) & (128u >> (bit & 7u)))) continue;
            CoverWater(offset);
#ifdef YR_INDEXED_888
            result888[offset] = Promote565(color);
#endif
        } else {
            uint index = ReadByte(data.rleOffset + local.x);
            if (!index || data.baseZ >= int(colorDepth[offset] >> 16)) continue;
            CoverWater(offset);
#ifdef YR_INDEXED_888
            uint rgb = source888[cmd.paletteOffset + index];
            result888[offset] = (color & 65535u) ? rgb | Promote565(color) : rgb;
#endif
            color |= tables[cmd.paletteOffset + index];
        }
        colorDepth[offset] = (colorDepth[offset] & 0xffff0000u) | (color & 65535u);
        BlockBloom(offset, 0, true);
        break;
    }
}

// Each 16 x 8 group owns one bin. Only opaque bodies and projected
// shadows that never change Z are admitted. A body replaces colour, sun,
// water and emission. Reflection scatter is excluded by the CPU.
[numthreads(16, 8, 1)]
#ifdef YR_INDEXED_888
void RasterizeVehicles888(uint3 thread : SV_DispatchThreadID) {
#else
void RasterizeVehicles(uint3 thread : SV_DispatchThreadID) {
#endif

    uint2 p = thread.xy + threadOrigin;
    if (p.x >= width || p.y >= height) return;
    uint2 bin = bins[(p.y / 8u) * binsX + p.x / 16u];
    // A spread formation shares bins with terrain and UI. Reject whole
    // groups outside this ordered run before fetching per-pixel depth.
    if (!bin.y) return;
    if (binIndices[bin.x + bin.y - 1u] < commandBegin || binIndices[bin.x] >= commandEnd) return;
    uint offset = p.y * width + p.x;
    int depth = int(colorDepth[offset] >> 16);
    uint start = bin.x + bin.y;
    uint shadowBegin = start, shadowEnd = 0;
    // Bins contain the entire scene, including earlier and later passes.
    // Walk back to the last visible body, skipping empty and occluded texels.
    uint body = 0, sampleIndex = 0;
    int bodyZ = 0;
    [loop] while (start > bin.x) {
        uint id = binIndices[start - 1];
        if (id < commandBegin) break;
        --start;
        if (id >= commandEnd) continue;
        Command cmd = commands[id];
        uint2 local = p - uint2(cmd.x, cmd.y);
        if (local.x >= uint(cmd.width) || local.y >= uint(cmd.height)) continue;
        if (cmd.mode == ShadowMode) {
            shadowBegin = start;
            shadowEnd = max(shadowEnd, start + 1u);
            continue;
        }
        int z = rows[cmd.firstRow + local.y].baseZ;
        if (z >= depth) continue;
        uint at = (cmd.voxelSlot - voxelBase) * 65536u + (cmd.voxelY + local.y) * 256u + cmd.voxelX + local.x;
        uint index = projected[at] & 255u;
        if (!index) continue;
        body = id;
        sampleIndex = index;
        bodyZ = z;
        break;
    }
    if (sampleIndex) Composite(commands[body], body, offset, sampleIndex, bodyZ, 0, false, 2u);
    // Retain painter order and integer rounding for overlapping penumbrae.
    [loop] for (uint j = shadowBegin; j < shadowEnd; ++j) {
        Command cmd = commands[binIndices[j]];
        if (cmd.mode != ShadowMode) continue;
        uint2 local = p - uint2(cmd.x, cmd.y);
        if (local.x >= uint(cmd.width) || local.y >= uint(cmd.height)) continue;
        Row data = rows[cmd.firstRow + local.y];
        int z = data.baseZ;
        if (data.pixelCount && data.depthOffset != 0xffffffffu)
            z -= int(ReadByte(data.depthOffset + local.x));
        if (z >= depth) continue;
        uint at = (cmd.voxelSlot - voxelBase) * 65536u + (cmd.voxelY + local.y) * 256u + cmd.voxelX + local.x;
        uint radius = (cmd.tint >> 25) & 3u;
        uint index;
        [branch] if (radius) index = SunVoxel(at,int(radius));
        else index = projected[at] & 255u;

        if (index) Composite(cmd, binIndices[j], offset, index, z, 0, false, 2u);
    }
}

// Keep cropping, transparent skip overshoot and signed Z alignment
// identical between the general rasterizer and the opaque SHP path.
bool SeekSprite(Row data, uint x, uint keptBegin, out uint cursor, out uint decodedX, out uint column) {
    decodedX = column = 0;
    cursor = data.rleOffset;
    uint rleEnd = cursor + data.rleSize;
    int remaining = data.leadSkip;
    while (remaining > 0) {
        if (cursor == rleEnd) return false;
        if (ReadByte(cursor++) != 0u) {
            --remaining;
        } else {
            if (cursor == rleEnd) return false;
            remaining -= int(ReadByte(cursor++));
        }
    }

    // Match Skip_Leading_Pixels: leftover transparency advances the target
    // planes. The signed Z shape still begins at its clipped origin.
    decodedX = x + uint(-remaining);
    column = decodedX;
    // Skip opaque prefixes in aligned blocks. A zero byte starts a run:
    // resume token decoding there, including runs crossing the clip edge.
    [loop] while (column + 16u <= keptBegin && rleEnd - cursor >= 16u) {
        if ((cursor & 3u) == 0u) {
            uint4 chunk = spriteBytes.Load4(cursor);
            if (!any((chunk - 0x01010101u) & ~chunk & 0x80808080u)) {
                column += 16u;
                cursor += 16u;
                continue;
            }
        }
        if (ReadByte(cursor++) == 0u) column += ReadByte(cursor++);
        else ++column;
    }
    return true;
}

// Resolve four adjacent SHP pixels in registers before fetching colours.
// Earlier opaque samples may still supply Z to a later non-writer.
// A blend run uses the same decoder and strict Z test. Resolve each
// surviving layer in command order, with one final colour/Z store per lane.
[numthreads(8, 8, 1)]
#ifdef SHP_BLEND
#ifdef YR_INDEXED_888
void RasterizeBlends888(uint3 thread : SV_DispatchThreadID) {
#else
void RasterizeBlends(uint3 thread : SV_DispatchThreadID) {
#endif

#else
#ifdef YR_INDEXED_888
void RasterizeSprites888(uint3 thread : SV_DispatchThreadID) {
#else
void RasterizeSprites(uint3 thread : SV_DispatchThreadID) {
#endif

#endif
    uint2 p = thread.xy + threadOrigin;
    p.x *= 4u;
    if (p.x >= width || p.y >= height) return;
    uint limit = min(p.x + 4u, width);
    uint scanline = p.y * width;
    uint2 bin = bins[(p.y / 8u) * binsX + p.x / 16u];
    uint4 depth = 0, winners = 0, indices = 0;
    uint4 colors = 0;
#if defined(SHP_BLEND) && defined(YR_INDEXED_888)
    uint4 highColors = 0;
#endif
    [unroll] for (uint lane = 0; lane < 4u; ++lane) {
        if (p.x + lane < limit) {
            uint packed = colorDepth[scanline + p.x + lane];
            depth[lane] = packed >> 16;
            colors[lane] = packed & 65535u;
#if defined(SHP_BLEND) && defined(YR_INDEXED_888)
            highColors[lane] = result888[scanline + p.x + lane];
#endif
        }
    }

    [loop] for (uint i = 0; i < bin.y; ++i) {
        uint id = binIndices[bin.x + i];
        if (id < commandBegin) continue;
        if (id >= commandEnd) break;
        Command cmd = commands[id];
        uint row = p.y - uint(cmd.y);
        uint x = uint(cmd.x);
        uint end = min(x + uint(cmd.width), limit);
        if (row >= uint(cmd.height) || x >= limit || end <= p.x) continue;
        Row data = rows[cmd.firstRow + row];
        uint column = max(x, p.x);
        uint cut = 0, cursor = 0, decodedX = 0;
#ifdef SHP_BLEND
        bool raw = data.pixelCount != 0u;
#else
        bool raw = cmd.mode == IndexedMode;
#endif
        // No lane can pass strict Z. For signed depth shapes the nearest
        // possible sample is baseZ - 127, even across clipped RLE runs.
        int nearest = raw || data.depthOffset == 0xffffffffu ? data.baseZ : cmd.baseZ - 127;
        if (all(int4(depth) <= nearest)) continue;
        uint rleEnd = data.rleOffset + data.rleSize;
        if (!raw) {
            cut = data.depthOffset != 0xffffffffu ? data.firstColumn : 0u;
            uint keptBegin = column + cut;
            if (!SeekSprite(data, x, keptBegin, cursor, decodedX, column)) break;
        }
        [loop] while (column < end + cut) {
            uint index;
            if (raw) {
                index = ReadByte(data.rleOffset + column - x);
            } else {
                if (cursor >= rleEnd) break;
                index = ReadByte(cursor++);
                if (!index) {
                    if (cursor >= rleEnd) break;
                    column += ReadByte(cursor++);
                    continue;
                }
            }
            uint dest = column - cut;
            if (index && dest >= p.x && column >= cut) {
                int z = data.baseZ;
                if (!raw && data.depthOffset != 0xffffffffu) {
                    int dz = int(ReadByte(data.depthOffset + column - decodedX));
                    z = cmd.baseZ - (dz >= 128 ? dz - 256 : dz);
                }
                uint lane = dest - p.x;
                bool4 visible = (lane == uint4(0,1,2,3)) && (z < int4(depth));
                indices = visible ? index : indices;
#ifdef SHP_BLEND
                if (z < int(depth[lane])) {
                    uint at = scanline + dest;
                    uint lookup = index;
                    uint alpha = 127u;
                    if (cmd.shadeOffset != 0xffffffffu) {
                        alpha = SceneAlpha(at);
                        if (alpha >= 256u) return;
                        lookup |= tables[cmd.shadeOffset + alpha];
                    } else if (cmd.emission > 0 && (nativePlanes & 1u)) alpha = SceneAlpha(at);
                    if (lookup >= tableCount - cmd.paletteOffset) return;
                    uint source = tables[cmd.paletteOffset + lookup];
                    colors = visible ? Blend565(source, colors[lane], cmd.mode, cmd.tint) : colors;
#ifdef YR_INDEXED_888
                    uint sourceColor = source888[cmd.paletteOffset + lookup];
                    highColors = visible ? MixScene8(sourceColor, highColors[lane],
                        (cmd.mode - Blend25Mode + 1u) * 64u) : highColors;
#endif
                    [branch] if (nativePlanes & 8u) {
                        float t = cmd.mode == Blend25Mode ? 0.25 : cmd.mode == Blend50Mode ? 0.5 : 0.75;
                        uint pal = cmd.emissionPaletteOffset;
                        uint glow = pal == 0xffffffffu ? source : tables[(pal & 0x7fffffffu) + index];
                        uint highGlow = 0;
#ifdef YR_INDEXED_888
                        [branch] if (cmd.emission > 0)
                            highGlow = pal == 0xffffffffu ? sourceColor : source888[(pal & 0x7fffffffu) + index];
#endif
                        Emission(at, glow, alpha ? cmd.emission * (1 - t) : 0, t,
                            pal != 0xffffffffu && (pal & 0x80000000u) != 0, highGlow);
                    }
                }
#else
                winners = visible ? id : winners;
#endif
                if (cmd.depthWrite) depth = visible ? (uint(z) & 65535u) : depth;
            }
            ++column;
        }
    }
    [unroll] for (uint k = 0; k < 4u; ++k) {
        if (!indices[k]) continue;
#ifdef SHP_BLEND
        uint offset = scanline + p.x + k;
        BlockReceiver(offset);
        colorDepth[offset] = (depth[k] << 16) | colors[k];
#ifdef YR_INDEXED_888
        result888[offset] = highColors[k];
#endif
        if (nativePlanes & 128u) sunPlane[offset] = 0u;
        if (nativePlanes & 16u) waterPlane[offset] = 0u;
#else
        Command winner = commands[winners[k]];
        uint light = (p.y - uint(winner.y)) * uint(winner.width) + p.x + k - uint(winner.x);
        CompositePixel(winner, winners[k], scanline + p.x + k, indices[k], int(depth[k]), light, false, 2u, false, 0u, true);
#endif
    }
}

uint NativeColor(uint column, uint y, uint scanline) {
    uint color;
    [branch] if (y >= keepColor.y && y < keepColor.w &&
            column >= keepColor.x && column < keepColor.z)
        color = colorDepth[scanline + column] & 65535u;
    else
        color = baseColor.Load(int3(column, y, 0));
    return color;
}

uint NativePixel(uint column, uint y, uint scanline) {
    uint depth = (nativePlanes & 2u) ? 65535u : baseDepth.Load(int3(column, y, 0));
    return NativeColor(column, y, scanline) | (depth << 16);
}

// CPU-resolved TMPs normally need exact RGB565 equality. A selection
// overlay can also resolve a directional shadow on any visible tile. Accept
// exactly that recorded receiver and shade, never a similar-looking HUD edit.
bool TerrainMatches(Row data, uint pixel, uint tile, uint packed) {
    if ((packed & 65535u) == tile) return true;
    if (data.leadSkip >= 0) return false;
    uint previous = spriteBytes.Load((~uint(data.leadSkip) + pixel) * 4u);
    uint opacity = previous >> 16;
    return opacity && opacity <= 256u && (previous & 65535u) == tile &&
        (packed & 65535u) == ShadeSun(tile, opacity);
}

uint TerrainTag(Command command, Row data, uint pixel, uint tile, bool isTerrainExtra) {
    // Original TMP texels, before lighting, quantization, or shroud. A
    // constant shore needs no bit lookup. Both raster paths share the tag.
    uint water = command.tint >> 24;
    [branch] if (water != 0u) {
        bool sampleWater = water == 2u;
        [branch] if (water == 3u) {
            uint bit = ~uint(data.baseZ) + pixel;
            sampleWater = (spriteBytes.Load((bit >> 5) * 4u) & (1u << (bit & 31u))) != 0u;
        }
        return sampleWater ? 0xc0008080u : 0x40000000u;
    }
    // Fallback for unregistered art, including foreign foundation palettes.
    uint r = (tile >> 11) & 31u, g = (tile >> 6) & 31u, b = tile & 31u;
    uint material = command.tint >> 16;
    bool coast = material == 10u || material == 7u || material == 8u || (isTerrainExtra && material == 9u);
    bool wet = b > r + 2u && g > r && b + 3u >= g;
    uint tag = coast ? (wet ? 0xc0008080u : 0x40000000u) : (material == 9u ? 0x80008080u : 0u);
    // Distinguish flat TMP from an occluding sprite (zero).
    // The low word must never match a reflected row.
    if (!tag && (nativePlanes & (64u | 256u))) {
        bool soil = !isTerrainExtra && (material == 0u || material == 13u || material == 14u);
        // A TMP edge advances two columns per scanline. Only
        // its outer eight columns can meet the filter below.
        bool edge = min(pixel, data.pixelCount-1u-pixel) < 8u;
        tag = 0x20000000u | (soil ? 0x00010000u : 0u) | (edge ? 0x00020000u : 0u);
    }
    return tag;
}

// Match render_api.h. Reuse the compressed TMP history without adding a
// second material cache. Extra dry tags must not change the native water view.
void StoreTerrain(uint offset, uint alpha, uint tag, bool world, uint geometry) {
    if (worldEnd) {
        uint kind = (tag & 0x80000000u) ? ((tag & 0x40000000u) ? 5u : 4u) :
            (tag & 0x40000000u) ? 3u : (tag & 0x20000000u) ? ((tag & 0x10000u) ? 2u : 1u) : 0u;
        if ((nativePlanes & 512u) && kind) kind |= geometry & 0xfff0u;
        bool revealed = world && alpha >= 127u && alpha < 256u;
        receivers[Receiver(offset)] = revealed ? kind : 0u;
        if (nativePlanes & 4096u) {
            uint at = Ground(offset);
            receivers[at] = revealed && kind ? kind | (geometry & 0x00ff0000u) : 0u;
            receivers[at + ReceiverPitch()] = 0u;
        }
        ResetLights(offset);
    }
    if (nativePlanes & 16u) {
        if (!(nativePlanes & 64u) && (tag & 0x20000000u)) tag = 0u;
        waterPlane[offset] = alpha ? tag : 0u;
    }
}

#ifndef YR_INDEXED_888
// Opaque TMP replaces RGB. Untouched pixels read the current base. A
// material-only test against native RGB is never memoized.
#ifdef YR_TERRAIN_888
// Cache the winning table address, not a copy of the resolved high color.
// The active table supplies even a new tint with identical packed RGB565.
RWStructuredBuffer<uint3> terrainHistory : register(u6);
void FinishTerrain888(uint x, uint y, uint offset, uint packed, bool painted, uint address) {
    if (painted) result888[offset] = source888[address];
    else if (!(initializeScene & 2u) || x < keepColor.x || x >= keepColor.z ||
            y < keepColor.y || y >= keepColor.w)
        result888[offset] = Promote565(packed);
}
#else
RWStructuredBuffer<uint2> terrainHistory : register(u6);
#endif
static const uint TerrainUntouched = 0x2000u;
static const uint TerrainTransient = 0x4000u;

// Only TMP tags enter this cache, before wake or mirror writes. Their low
// word is always the neutral slope for wet pixels and zero otherwise.
uint PackTerrainTag(uint tag) {
    return ((tag >> 21u) & 0x700u) | ((tag >> 5u) & 0x1800u);
}
uint ExpandTerrainTag(uint meta) {
    uint tag = ((meta & 0x700u) << 21u) | ((meta & 0x1800u) << 5u);
    return (tag & 0x80000000u) ? tag | 0x8080u : tag;
}

// One worker per pixel of a 16x8 bin. Fold the native restore and the
// uninterrupted TMP prefix into registers, including overlapping cliffs.
// This full-frame dispatch initializes every material pixel, including
// untouched and shrouded pixels. Emission is cleared separately.
[numthreads(16, 8, 1)]
#ifdef YR_TERRAIN_888
void RasterizeTerrain888(uint3 thread : SV_DispatchThreadID) {
    uint address = 0;
#else
void RasterizeTerrain(uint3 thread : SV_DispatchThreadID) {
#endif
    uint x = thread.x, y = thread.y;
    if (x >= width || y >= height) return;
    uint scanline = y * width;
    uint nativeZ = ((nativePlanes & 2u) ? 65535u : baseDepth.Load(int3(x, y, 0))) << 16;
    uint alpha = (nativePlanes & 4u) ? 127u : baseAlpha.Load(int3(x, y, 0));
    uint offset = scanline + x;
    uint key = nativeZ | alpha;
    // Each bit covers 16 x 16 thread groups. Ordinary replays never consult
    // the mask. A new overlapping TMP command invalidates the whole block.
    bool replay = terrainReuse == 2u;
    [branch] if (terrainReuse == 3u) {
        uint block = (y >> 7u) * ((width + 255u) >> 8u) + (x >> 8u);
        replay = (terrainDirty[block >> 7u][(block >> 5u) & 3u] & (1u << (block & 31u))) == 0;
    }
    [branch] if (replay) {
#ifdef YR_TERRAIN_888
        uint3 old = terrainHistory[offset];
#else
        uint2 old = terrainHistory[offset];
#endif
        [branch] if ((old.x & (0xffff00ffu | TerrainTransient)) == key && alpha < 256u) {
            // A matching opaque tile already owns color and depth. Only
            // uncovered pixels still need the current base or retained HUD.
            uint restored = old.y;
            [branch] if (old.x & TerrainUntouched) restored = nativeZ | NativeColor(x, y, scanline);
            colorDepth[offset] = restored;
#ifdef YR_TERRAIN_888
            FinishTerrain888(x, y, offset, restored, !(old.x & TerrainUntouched), old.z);
#endif
            // u1 is scratch outside the exclusive terrain dispatch. Its
            // optional companion plane follows exactly the same dirty blocks.
            uint recovered = 0u;
            [branch] if (nativePlanes & 512u) recovered = warpSnapshot[offset];
            if (nativePlanes & (16u | 256u)) StoreTerrain(offset, alpha, ExpandTerrainTag(old.x), true, recovered);
            return;
        }
    }
    uint packed = nativeZ | NativeColor(x, y, scanline);
    bool stable = alpha < 256u;
    bool painted = false;
    uint tag = 0u, geometry = 0u;
    uint2 bin = bins[(y / 8u) * binsX + x / 16u];
    for (uint i = 0; i < bin.y; ++i) {
        uint id = binIndices[bin.x + i];
        if (id >= commandEnd) break;
        Command cmd = commands[id];
        uint row = y - uint(cmd.y);
        if (row >= uint(cmd.height)) continue;
        // A retained command can still refer to transient rows or palette
        // entries. Only memoize the exact dependencies read by this pixel.
        stable = stable && cmd.firstRow + row < terrainRows;
        Row data = rows[cmd.firstRow + row];
        uint pixel = x - uint(cmd.x) - data.firstColumn;
        if (pixel >= data.pixelCount) continue;
        bool extra = cmd.mode == TerrainExtraMode || cmd.mode == TerrainExtraDepthMode;
        bool writesZ = cmd.mode == TerrainDepthMode || cmd.mode == TerrainExtraDepthMode;
        stable = stable && data.rleOffset + pixel < terrainBytes;
        uint index = ReadByte(data.rleOffset + pixel);
        if (extra && !index) continue;
        if (alpha >= 256u) break;
        uint lookup = index | tables[cmd.shadeOffset + alpha];
        if (lookup >= tableCount - cmd.paletteOffset) { stable = false; break; }
        stable = stable && cmd.shadeOffset + alpha < terrainTables && cmd.paletteOffset + lookup < terrainTables &&
            (!writesZ || data.depthOffset + pixel < terrainBytes);
        uint depth = writesZ ? ReadByte(data.depthOffset + pixel) : 0u;
        uint tile = tables[cmd.paletteOffset + lookup];
        uint z = (uint(cmd.baseZ) + depth) & 65535u;
        if (writesZ && z > (packed >> 16)) continue;
        if (cmd.voxelY == 0xffffffffu) {
            if (!painted && (nativePlanes & (16u | 256u))) stable = false;
            if (!TerrainMatches(data, pixel, tile, packed) || (writesZ && z != (packed >> 16))) continue;
        } else {
            painted = true;
            packed = Terrain_Apply_Pixel(packed, tile, uint(cmd.baseZ), depth, writesZ);
#ifdef YR_TERRAIN_888
            address = cmd.paletteOffset + lookup;
#endif
        }
        if (nativePlanes & (16u | 256u)) {
            if ((cmd.tint >> 24) == 3u)
                stable = stable && ((~uint(data.baseZ) + pixel) >> 3) < terrainBytes;
            tag = TerrainTag(cmd, data, pixel, tile, extra);
            geometry = (extra ? 0u : cmd.lightOffset) | (cmd.tint & 0xff0000u);
        }
    }
    if (terrainReuse) {
        uint meta = key | PackTerrainTag(tag) | (painted ? 0u : TerrainUntouched);
#ifdef YR_TERRAIN_888
        terrainHistory[offset] = uint3(stable ? meta : TerrainTransient, packed, address);
#else
        terrainHistory[offset] = uint2(stable ? meta : TerrainTransient, packed);
#endif
        [branch] if (nativePlanes & 512u) warpSnapshot[offset] = geometry;
    }
#ifdef YR_TERRAIN_888
    FinishTerrain888(x, y, offset, packed, painted, address);
#endif
    colorDepth[offset] = packed;
    if (nativePlanes & (16u | 256u)) StoreTerrain(offset, alpha, tag, true, geometry);
}

#endif

void RasterSpan(uint3 thread, uint spanWidth, bool mixed = false) {
#ifdef YR_MOTION_TILES
    uint4 page = motionLists[thread.z];
    if (!thread.x && !thread.y)
        warpSnapshot[(page.y / 8u) * binsX + page.x / 16u] = thread.z + 1u;
    uint pageRow = thread.z * 128u + thread.y * 16u;
    thread.xy += uint2(page.x / spanWidth, page.y);
#else
    thread.xy += threadOrigin;
#endif
    uint firstX = thread.x * spanWidth;
    if (firstX >= width || thread.y >= height) return;

    uint lastX = min(firstX + spanWidth, width);
#ifdef YR_MOTION_TILES
    uint scanline = pageRow - page.x;
    motionBias = thread.y * width - scanline;
    for (uint clearX = firstX; clearX < lastX; ++clearX) {
        uint local = scanline + clearX;
        if (worldEnd) {
            BlockReceiver(local);
            ResetLights(local);
            if (nativePlanes & 4096u) {
                uint at = Ground(local);
                receivers[at] = 0u;
                receivers[at + ReceiverPitch()] = 0u;
            }
        }
        if (nativePlanes & 128u) sunPlane[local] = 0u;
        if (nativePlanes & 16u) waterPlane[local] = 0u;
        if (nativePlanes & 8u) emissionPlane[local] = 0u;
    }
#else
    uint scanline = thread.y * width;
#endif
    // Each thread owns its entire span, even when its command bin is empty.
    // Restore the new frame under moving sprites before any depth tests.
#ifdef YR_INDEXED_888
    // Restore both formats in the same span. NativePixel sees the same
    // dirty patches, scroll, depth ring and shroud as the compatible pass.
    // A projection atlas switch continues the current scene. Re-expanding
    // packed pixels at that boundary would lose earlier draws' low bits.
    [branch] if (initializeScene != 0u) {
        for (uint column = firstX; column < lastX; ++column) {
            uint offset = scanline + column;
            uint pixel;
            [branch] if (nativePlanes & 1u) {
                pixel = NativePixel(column, thread.y, scanline);
                colorDepth[offset] = pixel;
            } else {
                pixel = colorDepth[offset];
            }
            // Bit 1 requires a successful high-color predecessor on this
            // exact device and allocation. Only the external bar is retained.
            bool retained = (initializeScene & 2u) && thread.y >= keepColor.y && thread.y < keepColor.w &&
                column >= keepColor.x && column < keepColor.z;
            if (!retained) result888[offset] = Promote565(pixel);
        }
    }
#else
    if (!mixed && initializeScene != 0u) {
        for (uint column = firstX; column < lastX; ++column) {
            colorDepth[scanline + column] = NativePixel(column, thread.y, scanline);
        }
    }
#endif
    // Subdivide pixel ownership, never the ordered list of draws per pixel.
    const uint2 bin = bins[(thread.y / 8u) * binsX + thread.x / (16u / spanWidth)];
    uint begin = 0u;
    if (commandBegin != 0u) {
        if (!bin.y || binIndices[bin.x + bin.y - 1u] < commandBegin) return;
        uint end = bin.y;
        while (begin < end) {
            uint middle = (begin + end) >> 1u;
            if (binIndices[bin.x + middle] < commandBegin) begin = middle + 1u;
            else end = middle;
        }
    }
#ifdef YR_MOTION_TILES
    // Merge the sorted moving runs with this bin's immutable static list.
    // Consume ties once. Source-only pixels disappear, and commands entering
    // a new tile are still tested at their exact native drawing ordinal.
    uint nextRun = page.z;
    uint4 run = motionLists[nextRun];
    uint moving = run.x;
    uint original = 0u;
    [loop] while (original < bin.y || nextRun < page.w) {
        uint stored = 0xffffffffu;
        if (original < bin.y) stored = binIndices[bin.x + original];
        uint commandIndex = min(stored, moving);
        if (commandIndex >= commandEnd) break;
        if (stored == commandIndex) ++original;
        Command command = commands[commandIndex];
        int depthDelta = 0;
        if (moving == commandIndex) {
            int2 delta = motionOffsets[run.z];
            command.x += delta.x;
            command.y += delta.y;
            uint phase = (run.w >> ((commandIndex - run.x) * 2u)) & 3u;
            // The raw depth is scroll - screenY + adjustment. The two
            // sloped gradients round it down before stepping the rows.
            depthDelta = phase ? ((int(phase) - 1 - delta.y + 33) / 3 * 3 - 33) : -delta.y;
            if (command.shadeOffset == 0xffffffffu && command.baseZ == -1 && !command.depthWrite)
                depthDelta = 0;
            if (++moving == run.y) {
                ++nextRun;
                moving = 0xffffffffu;
                if (nextRun < page.w) {
                    run = motionLists[nextRun];
                    moving = run.x;
                }
            }
        }
#else
    for (uint i = begin; i < bin.y; ++i) {
        uint commandIndex = binIndices[bin.x + i];
        if (commandIndex >= commandEnd) break;
        const Command command = commands[commandIndex];
        const int depthDelta = 0;
#endif
        uint row = thread.y - uint(command.y);
        uint x = uint(command.x);
        uint end = min(x + uint(command.width), lastX);
        if (row >= uint(command.height) || x >= lastX || end <= firstX) continue;

        // Every drawing branch reaches the same command-loop edge so all
        // UAV stores remain live when the next draw advances.
        const bool depthLine = command.mode == DepthGlowLineMode || command.mode == DepthShadedLineMode ||
            command.mode == TrailLineMode || command.mode == RgbMultiplyingLineMode || command.mode == LaserMode;
        const bool constantRect = command.mode == SolidMode || command.mode == HudShadeMode || command.mode == WhiteBlendMode;
        const bool direct = command.mode == SpotlightMode || command.mode == SparkMode || command.mode == GlyphMode ||
            command.mode == GlyphAlphaMode || command.mode == ExtensionArgbMode || constantRect || command.mode == HudImageMode;
        if (!mixed && command.mode == LocalLightMode) {
            for (uint column = max(firstX, x); column < end; ++column)
                Illuminate(command, column, thread.y, scanline + column);
        } else if (!mixed && command.mode == WaterWakeMode) {
            if (nativePlanes & 16u) {
                for (uint column = max(firstX, x); column < end; ++column)
                    DisturbWater(scanline + column, float2(column, thread.y) -
                        float2(command.baseZ, asint(command.shadeOffset)), command.tint / 255.0, command.paletteOffset);
            }
        } else if (!mixed && command.mode == VoxelMode && (command.tint >> 16) == 0xd000u) {
            // A reflected hull is an image, never a scene draw, even if the
            // reflection UAV was unavailable. A span owns each destination.
            // 0x40 wins over concurrent row scatters, 0x80 is reserved for
            // donors saved by the HUD. Water and dry donors are disjoint.
            [branch] if (nativePlanes & 32u) {
                uint start = (command.voxelSlot - voxelBase) * 65536u +
                    (command.voxelY + row) * 256u + command.voxelX;
                for (uint col = max(x, firstX); col < end; ++col) {
                    uint index = projected[start + (col - x)] & 255u;
                    uint at = scanline + col;
                    if (!index || !(waterPlane[at] & 0x80000000u)) continue;
                    uint alpha = SceneAlpha(at);
                    if (!alpha || alpha >= 256u) continue;
                    if (command.shadeOffset != 0xffffffffu) index |= tables[command.shadeOffset + alpha];
                    if (index >= tableCount - command.paletteOffset) continue;
#ifdef YR_INDEXED_888
                    uint color = (source888[command.paletteOffset + index] | Promote565(command.tint)) & 0x00ffffffu;
#else
                    uint color = (tables[command.paletteOffset + index] | command.tint) & 65535u;
#endif
                    uint ignored;
                    InterlockedExchange(reflectionRows[at], 0x40000000u | color, ignored);
                }
            }
        } else if (!mixed && (direct || IsSceneEffect(command.mode) || command.mode == 0x403u ||
            command.mode == MaskedLineMode || command.mode == ParametricLineMode ||
            command.mode == RadarAlarmMode || command.mode == MidpointEllipseMode ||
            command.mode == PingPongGradientMode || depthLine)) {
            if (IsSceneEffect(command.mode)) {
                for (uint col = max(firstX, x); col < end; ++col) {
                    uint sampleIndex = row * uint(command.width) + col - x;
                    colorDepth[scanline + col] = warpSamples[sampleIndex];
#ifdef YR_INDEXED_888
                    result888[scanline + col] = warpSamples888[sampleIndex];
#endif
                    BlockBloom(scanline + col, 0);
                }
            } else if (command.mode == 0x403u) {
                for (uint column = max(x, firstX); column < end; ++column) {
                    uint index = row * uint(command.width) + column - x;
                    uint state = radarDots[index];
                    uint kind = state >> 24u;
                    // Ground and house samples have 8-bit channels. Fog is
                    // a per-channel shift and flashing inverts the display
                    // bits, both of which commute with the final 565 pack.
                    uint rgb = (kind == 3u || kind == 4u) ? state & 0xffffffu : radarGround[index];
                    if (kind == 1u) rgb = (rgb >> 1u) & 0x7f7f7fu;
                    if (kind == 2u) rgb = 0u;
                    if (kind == 4u) rgb ^= 0xffffffu;
                    uint color = ((rgb >> 8u) & 0xf800u) | ((rgb >> 5u) & 0x7e0u) | ((rgb >> 3u) & 31u);
                    if (kind == 5u) color = state & 65535u; // Explicit legacy ink.
                    BlockReceiver(scanline + column);
                    colorDepth[scanline + column] = (colorDepth[scanline + column] & 0xffff0000u) | color;
#ifdef YR_INDEXED_888
                    result888[scanline + column] = kind == 5u ? Promote565(color) : (0xff000000u | rgb);
#endif
                }
            } else if (direct) {
                const Row directRow = rows[command.firstRow + (constantRect ? 0u : row)];
                if (directRow.rleOffset > byteCount || directRow.rleSize > byteCount - directRow.rleOffset) return;
                DrawDirect(command, directRow, row, firstX, end, scanline);
            } else if (command.mode == LaserMode) DrawLaser(command, row, firstX, end, scanline);
            else if (depthLine) DrawDepthLine(command, row, firstX, end, scanline);
            else if (command.mode == MidpointEllipseMode) DrawEllipse(command, row, max(x, firstX), end, scanline);
            else DrawIntegerLine(command, row, firstX, end, scanline);
        } else {
            const Row data = rows[command.firstRow + row];
            if (data.rleOffset > byteCount || data.rleSize > byteCount - data.rleOffset) return;

            const bool isTerrainExtra = command.mode == TerrainExtraMode || command.mode == TerrainExtraDepthMode;
            const bool writesTerrainZ = command.mode == TerrainDepthMode || command.mode == TerrainExtraDepthMode;
            if (!mixed && (command.mode == TerrainMode || writesTerrainZ || isTerrainExtra)) {
                const uint left = x + data.firstColumn;
                const uint right = min(left + data.pixelCount, lastX);
                for (uint column = max(firstX, left); column < right; ++column) {
                    const uint pixel = column - left;
                    const uint index = ReadByte(data.rleOffset + pixel);
                    if (isTerrainExtra && index == 0u) continue;
                    const uint offset = scanline + column;
                    const uint alpha = SceneAlpha(offset);
                    if (alpha >= 256u) return;
                    const uint tableIndex = index | tables[command.shadeOffset + alpha];
                    if (tableIndex >= tableCount - command.paletteOffset) return;
                    const uint depth = writesTerrainZ ? ReadByte(data.depthOffset + pixel) : 0u;
                    uint before = colorDepth[offset];
                    uint tile = tables[command.paletteOffset + tableIndex];
                    // A dirty rectangle can consume a larger TMP dependency
                    // on the CPU. Its unedited pixels still need terrain
                    // detail. Reject later edits and never repaint the base.
                    bool materialOnly = command.voxelY == 0xffffffffu;
                    if (materialOnly) {
                        if (!TerrainMatches(data, pixel, tile, before) ||
                            (writesTerrainZ && ((uint(command.baseZ) + depth) & 65535u) != (before >> 16))) continue;
                    } else {
                        colorDepth[offset] = Terrain_Apply_Pixel(before, tile, uint(command.baseZ), depth, writesTerrainZ);
#ifdef YR_INDEXED_888
                        if (!writesTerrainZ || ((uint(command.baseZ) + depth) & 65535u) <= (before >> 16))
                            result888[offset] = source888[command.paletteOffset + tableIndex];
#endif
                    }
                    [branch] if ((nativePlanes & (16u | 256u)) &&
                            (!writesTerrainZ || ((uint(command.baseZ) + depth) & 65535u) <= (before >> 16))) {
                        uint tag = TerrainTag(command, data, pixel, tile, isTerrainExtra);
                        StoreTerrain(offset, alpha, tag, commandIndex < worldEnd,
                            (isTerrainExtra ? 0u : command.lightOffset) | (command.tint & 0xff0000u));
                    }
                    if (!materialOnly) Emission(offset, 0, 0, 0);
                }
            } else {
                const bool rawEffect = data.pixelCount != 0u && (command.mode == ShadowMode ||
                    (command.mode >= Blend25Mode && command.mode <= Blend75Mode));
                const bool projectedVoxel = command.voxelSlot != 0xffffffffu;
                if (projectedVoxel || command.mode == IndexedMode || rawEffect) {
                    for (uint column = max(x, firstX); column < end; ++column) {
                        uint index;
                        if (!projectedVoxel) {
                            index = ReadByte(data.rleOffset + (column - x));
                        } else {
                            uint slot = command.voxelSlot;
#ifndef YR_MOTION_TILES
                            slot -= voxelBase;
#endif
                            uint source = slot * 65536u + (command.voxelY + row) * 256u + command.voxelX;
                            source += column - x;
                            uint radius = command.mode == ShadowMode ? ((command.tint >> 25) & 3u) : 0u;
                            [branch] if (radius) {
                                // Skip the entire filter kernel under a nearer surface.
                                int shadowZ = data.baseZ + depthDelta;
                                if (rawEffect && data.depthOffset != 0xffffffffu)
                                    shadowZ -= int(ReadByte(data.depthOffset + column - x));
                                if (shadowZ >= int(colorDepth[scanline + column] >> 16)) continue;
                                index = SunVoxel(source,int(radius));
                            } else index = VoxelIndex(source);
                        }
                        if (index == 0u) continue;
                        int z = data.baseZ + depthDelta;
                        if (rawEffect && data.depthOffset != 0xffffffffu)
                            z -= int(ReadByte(data.depthOffset + column - x));
                        if (!Composite(command, commandIndex, scanline + column, index, z,
                            row * uint(command.width) + column - x, false, 2u)) return;
                    }
                } else {

                    bool hasDepthShape = data.depthOffset != 0xffffffffu;
                    // Panning cuts the previously drawn sprite. Decode in its original
                    // coordinates to preserve Z across a transparent run at either edge.
                    uint cut = hasDepthShape && command.mode < Warp25Mode ? data.firstColumn : 0u;
                    if (hasDepthShape && (data.depthOffset > byteCount || end - x + cut > byteCount - data.depthOffset)) {
                        return;
                    }

                    uint keptBegin = max(firstX, x) + cut;
                    uint rleEnd = data.rleOffset + data.rleSize;
                    uint cursor, decodedX, column;
                    if (!SeekSprite(data, x, keptBegin, cursor, decodedX, column)) return;
                    for (; column < end + cut;) {
                        if (cursor == rleEnd) {
                            return;
                        }
                        uint index = ReadByte(cursor++);
                        if (index == 0u) {
                            if (cursor == rleEnd) {
                                return;
                            }
                            column += ReadByte(cursor++);
                            continue;
                        }
                        if (column >= keptBegin) {
                            int z = data.baseZ + depthDelta;
                            if (hasDepthShape) {
                                int depth = int(ReadByte(data.depthOffset + column - decodedX));
                                if (depth >= 128) depth -= 256;
                                z = command.baseZ + depthDelta - depth;
                            }
                            uint dest = column - cut;
                            if (!Composite(command, commandIndex, scanline + dest, index, z,
                                row * uint(command.width) + dest - x, false, 2u)) return;
                        }
                        ++column;
                    }
                }
            }
        }
    }
}

#ifdef YR_MOTION_TILES
[numthreads(4, 8, 1)]
#ifdef YR_INDEXED_888
void RasterMotion888(uint3 thread : SV_DispatchThreadID) { RasterSpan(thread, 4u); }
#else
void RasterMotion(uint3 thread : SV_DispatchThreadID) { RasterSpan(thread, 4u); }
#endif
#endif

[numthreads(8, 8, 1)]
void Rasterize(uint3 thread : SV_DispatchThreadID) { RasterSpan(thread, 16u); }

#ifdef YR_INDEXED_888
[numthreads(8, 8, 1)]
void Rasterize888(uint3 thread : SV_DispatchThreadID) { RasterSpan(thread, 16u); }
[numthreads(8, 8, 1)]
void RasterizeFine888(uint3 thread : SV_DispatchThreadID) { RasterSpan(thread, 4u); }
#endif

[numthreads(8, 8, 1)]
void RasterizeFine(uint3 thread : SV_DispatchThreadID) { RasterSpan(thread, 4u); }

// Keep interleaved SHP and voxel draws in painter order. Compile out
// initialization, terrain, primitives and effects from the same decoder.
[numthreads(8, 8, 1)]
#ifdef YR_INDEXED_888
void RasterizeMixed888(uint3 thread : SV_DispatchThreadID) { RasterSpan(thread, 4u, true); }
#else
void RasterizeMixed(uint3 thread : SV_DispatchThreadID) { RasterSpan(thread, 4u, true); }
#endif
)";

constexpr char OrderedRleShader[] = R"(
// edge = original width, left cut, top cut, address of the hidden pixels.
// Their consecutive slots omit the entire retained rectangle.
uint OrderedAddress(Command cmd, uint origin, uint4 edge, uint x, uint y, out bool hidden) {
    hidden = y < edge.z || x - edge.y >= uint(cmd.width);
    if (!hidden) return origin + (y - edge.z) * width + x - edge.y;
    uint kept = y < edge.z ? 0u : (y - edge.z + uint(x >= edge.y)) * uint(cmd.width);
    return y * edge.x + x - kept;
}

uint OrderedByte(Command cmd, uint origin, uint4 edge, uint relative, uint saved) {
    uint y = relative / cmd.voxelX;
    uint x = relative % cmd.voxelX;
    [branch] if (y < uint(cmd.height) + edge.z && x < 2u * edge.x) {
        bool hidden;
        uint at = OrderedAddress(cmd, origin, edge, x / 2u, y, hidden);
        uint pixel;
        [branch] if (hidden) pixel = warpSnapshot[at];
        else pixel = colorDepth[at];
        return (pixel >> ((x & 1u) * 8u)) & 255u;
    }
    return ReadByte(saved);
}

// A store can change the very next token, run length, or signed sample.
// Split only at row boundaries. Retain the original origin, extent and
// signed sample stride so later dispatches see all earlier UAV stores.
#ifdef YR_INDEXED_888
#define OrderedRLE OrderedRLE888
#endif
[numthreads(1, 1, 1)]
void OrderedRLE() {
    Command cmd = commands[commandBegin];
    const uint origin = uint(cmd.y) * width + uint(cmd.x);
    uint4 edge = uint4(cmd.width, 0, 0, 0);
    if ((cmd.voxelX & 0x80000000u) != 0u) {
        uint offset = (cmd.voxelX & 0x7fffffffu) * 4u;
        uint4 crop = spriteBytes.Load4(offset);
        cmd.voxelX = crop.x;
        edge = uint4(crop.yzw, offset + 16u);
    }
    const uint endRow = uint(cmd.height) + edge.z;
    const uint resume = edge.z * edge.x + uint(cmd.height) * (edge.x - uint(cmd.width));
    uint cursor = 0u;
    [branch] if (threadOrigin.x != 0u && cmd.mode < Warp25Mode) {
        if (rows[cmd.firstRow + threadOrigin.x - 1u].firstColumn != 0u)
            cursor = warpSnapshot[resume];
    }
    for (uint y = threadOrigin.x; y < threadOrigin.y; ++y) {
        Row data = rows[cmd.firstRow + y];
        const bool liveHeader = cmd.mode < Warp25Mode && data.firstColumn != 0u;
        if (liveHeader) {
            if (cursor > data.firstColumn || data.firstColumn - cursor < data.rleSize + 2u) return;
            data.rleOffset += cursor + 2u;
            data.pixelCount += cursor + 2u;
            data.firstColumn = 0u;
        }
        const uint tokens = data.pixelCount - 0x80000000u;
        const uint depths = cmd.voxelY - 0x80000000u + y * (cmd.voxelX / 2u);
        int skip = data.leadSkip;
        uint x = 0u, sampleIndex = 0u;
        for (uint i = 0; i < data.rleSize && x < edge.x;) {
            uint index = OrderedByte(cmd, origin, edge, tokens + i, data.rleOffset + i);
            ++i;
            uint run = 1u;
            if (index == 0u) {
                if (i == data.rleSize) break;
                run = OrderedByte(cmd, origin, edge, tokens + i, data.rleOffset + i);
                ++i;
            }
            if (skip > 0) {
                skip -= int(run);
                x = uint(max(0, -skip));
                continue;
            }
            if (index != 0u) {
                int z = data.baseZ;
                uint reload = 2u;
                if (data.depthOffset != 0xffffffffu) {
                    uint at = depths + sampleIndex;
                    int value = int(OrderedByte(cmd, origin, edge, at, data.depthOffset + sampleIndex));
                    z -= value >= 128 ? value - 256 : value;
                    reload = at - (y * cmd.voxelX + 2u * x);
                }
                bool hidden;
                uint dest = OrderedAddress(cmd, origin, edge, x, y, hidden);
                if (!CompositePixel(cmd, commandBegin, dest, index, z, dest + data.firstColumn, true, reload,
                        hidden, edge.w + 8u * dest + 4u)) return;
            }
            x += run;
            sampleIndex += run;
        }
        if (liveHeader && y + 1u < endRow) {
            uint low = OrderedByte(cmd, origin, edge, tokens - 2u, data.rleOffset - 2u);
            uint high = OrderedByte(cmd, origin, edge, tokens - 1u, data.rleOffset - 1u);
            cursor += low | (high << 8u);
            // A split carries one word beyond any discarded pixel slots.
            if (y + 1u == threadOrigin.y) warpSnapshot[resume] = cursor;
        }
    }
}
)";

constexpr char ContactShader[] =
#include "dx11_water_contact_shader.inc"
;

#endif

struct BatchConstants {
    unsigned width;
    unsigned height;
    unsigned binsX;
    unsigned byteCount;
    unsigned tableCount;
    unsigned nativePlanes;
    unsigned commandBegin;
    unsigned commandEnd;
    unsigned threadOrigin[2];
    unsigned initializeScene;
    unsigned voxelBase;
    ScenePlaneRect keepColor;
    float bloomMaximum, night;
    UINT worldEnd{}, lampDaylight{};
    UINT terrainRows{}, terrainBytes{}, terrainTables{}, terrainReuse{};
    UINT terrainDirty[8]{};
};

static_assert(sizeof(unsigned) == 4 && sizeof(int) == 4);
static_assert(sizeof(SpriteRasterCommand) == 72);
static_assert(offsetof(SpriteRasterCommand, lightOffset) == 64);
static_assert(offsetof(SpriteRasterCommand, emissionPaletteOffset) == 60);
static_assert(offsetof(SpriteRasterCommand, x) == 0);
static_assert(offsetof(SpriteRasterCommand, y) == 4);
static_assert(offsetof(SpriteRasterCommand, width) == 8);
static_assert(offsetof(SpriteRasterCommand, height) == 12);
static_assert(offsetof(SpriteRasterCommand, firstRow) == 16);
static_assert(offsetof(SpriteRasterCommand, shadeOffset) == 20);
static_assert(offsetof(SpriteRasterCommand, paletteOffset) == 24);
static_assert(offsetof(SpriteRasterCommand, baseZ) == 28);
static_assert(offsetof(SpriteRasterCommand, tint) == 32);
static_assert(offsetof(SpriteRasterCommand, mode) == 36);
static_assert(offsetof(SpriteRasterCommand, depthWrite) == 40);
static_assert(offsetof(SpriteRasterCommand, voxelSlot) == 44);
static_assert(offsetof(SpriteRasterCommand, voxelX) == 48);
static_assert(offsetof(SpriteRasterCommand, voxelY) == 52);
static_assert(offsetof(SpriteRasterRow, rleOffset) == 0);
static_assert(offsetof(SpriteRasterRow, rleSize) == 4);
static_assert(offsetof(SpriteRasterRow, depthOffset) == 8);
static_assert(offsetof(SpriteRasterRow, baseZ) == 12);
static_assert(offsetof(SpriteRasterRow, leadSkip) == 16);
static_assert(offsetof(SpriteRasterRow, firstColumn) == 20);
static_assert(offsetof(SpriteRasterRow, pixelCount) == 24);
static_assert(static_cast<unsigned>(SceneRasterMode::Wave) == 1024);
static_assert(static_cast<unsigned>(SceneRasterMode::Ripple) == 1025);
static_assert(static_cast<unsigned>(SceneRasterMode::Chrono) == 0x402);
static_assert(static_cast<unsigned>(SceneRasterMode::WhiteBlend) == 0x405);
static_assert(static_cast<unsigned>(SceneRasterMode::LitSprite) == 0);
static_assert(static_cast<unsigned>(SceneRasterMode::ShadowSprite) == 1);
static_assert(static_cast<unsigned>(SceneRasterMode::Terrain) == 2);
static_assert(static_cast<unsigned>(SceneRasterMode::TerrainDepth) == 3);
static_assert(static_cast<unsigned>(SceneRasterMode::Spotlight) == 4);
static_assert(static_cast<unsigned>(SceneRasterMode::Voxel) == 5);
static_assert(static_cast<unsigned>(SceneRasterMode::TerrainExtra) == 6);
static_assert(static_cast<unsigned>(SceneRasterMode::TerrainExtraDepth) == 7);
static_assert(static_cast<unsigned>(SceneRasterMode::Blend25) == 8);
static_assert(static_cast<unsigned>(SceneRasterMode::Blend50) == 9);
static_assert(static_cast<unsigned>(SceneRasterMode::Blend75) == 10);
static_assert(static_cast<unsigned>(SceneRasterMode::Spark) == 11);
static_assert(static_cast<unsigned>(SceneRasterMode::GlyphMask) == 12);
static_assert(static_cast<unsigned>(SceneRasterMode::GlyphAlpha) == 24);
static_assert(static_cast<unsigned>(SceneRasterMode::ExtensionArgb) == 25);
static_assert(static_cast<unsigned>(SceneRasterMode::IndexedSprite) == 13);
static_assert(static_cast<unsigned>(SceneRasterMode::Solid) == 14);
static_assert(static_cast<unsigned>(SceneRasterMode::Warp25) == 15);
static_assert(static_cast<unsigned>(SceneRasterMode::Warp50) == 16);
static_assert(static_cast<unsigned>(SceneRasterMode::Warp75) == 17);
static_assert(static_cast<unsigned>(SceneRasterMode::Warp25Unlit) == 18);
static_assert(static_cast<unsigned>(SceneRasterMode::Warp50Unlit) == 19);
static_assert(static_cast<unsigned>(SceneRasterMode::Warp75Unlit) == 20);
static_assert(static_cast<unsigned>(SceneRasterMode::MaskedLine) == 21);
static_assert(static_cast<unsigned>(SceneRasterMode::HudImage) == 22);
static_assert(static_cast<unsigned>(SceneRasterMode::HudShade) == 23);
static_assert(static_cast<unsigned>(SceneRasterMode::ParametricLine) == 0x300);
static_assert(static_cast<unsigned>(SceneRasterMode::MidpointEllipse) == 0x301);
static_assert(static_cast<unsigned>(SceneRasterMode::DepthGlowLine) == 0x302);
static_assert(static_cast<unsigned>(SceneRasterMode::DepthShadedLine) == 0x303);
static_assert(static_cast<unsigned>(SceneRasterMode::TrailLine) == 0x305);
static_assert(static_cast<unsigned>(SceneRasterMode::Laser) == 0x308);
static_assert(static_cast<unsigned>(SceneRasterMode::RgbMultiplyingLine) == 0x306);
static_assert(static_cast<unsigned>(SceneRasterMode::PingPongGradient) == 0x307);
static_assert(static_cast<unsigned>(SceneRasterMode::Radar) == 0x403);
static_assert(static_cast<unsigned>(SceneRasterMode::RadarAlarm) == 0x404);
static_assert(MaskedLineFlags::Steep == 1 && MaskedLineFlags::Up == 2 && MaskedLineFlags::OnZero == 4);
static_assert(sizeof(SpriteRasterRow) == 28);
static_assert(sizeof(BatchConstants) == 128);

UINT RoundUpGroups(UINT count, UINT groupSize)
{
    return (count + groupSize - 1) / groupSize;
}

UINT NextCapacity(UINT available, UINT required, UINT maximum)
{
    if (available >= required) return available;
    const UINT extra = (std::min)(available / 2, maximum - available);
    return (std::max)(available + extra, required);
}

#ifndef YR_MODERN_BUILD
// The offscreen check observes actual uploads and can fail a texture allocation.
thread_local void (*nativeSceneUploadCheck)(unsigned bytes) noexcept = nullptr;
thread_local void (*terrainHistoryCheck)(unsigned mode, unsigned dirty, unsigned resident) noexcept = nullptr;
thread_local void (*terrainStreamUploadCheck)(unsigned bytes) noexcept = nullptr;
thread_local void (*commandUploadCheck)(unsigned bytes) noexcept = nullptr;
thread_local void (*indexUploadCheck)(unsigned bytes) noexcept = nullptr;
thread_local void (*binPreparationCheck)(bool ready) noexcept = nullptr;
thread_local void (*uploadPhaseCheck)(unsigned phase) noexcept = nullptr;
thread_local bool (*nativeSceneAllocationCheck)() noexcept = nullptr;
thread_local HRESULT (*bufferAllocationCheck)(UINT bytes) noexcept = nullptr;
thread_local void (*spanCheck)(UINT pixels) noexcept = nullptr;
#endif

// Optional growth must never be the reason a valid scene falls back.
// Preserve the previous buffer until both the allocation and its views succeed.
bool Create_Batch_Buffer(ID3D11Device& device, D3D11_BUFFER_DESC& desc, UINT required, UINT& capacity,
    ComPtr<ID3D11Buffer>& buffer)
{
    const auto allocate = [&]() {
#ifndef YR_MODERN_BUILD
        if (bufferAllocationCheck) {
            const HRESULT injected = bufferAllocationCheck(desc.ByteWidth);
            if (FAILED(injected)) return injected;
        }
#endif
        return device.CreateBuffer(&desc, nullptr, buffer.ReleaseAndGetAddressOf());
    };
    HRESULT result = allocate();
    if (result == E_OUTOFMEMORY && required < capacity) {
        desc.ByteWidth = (desc.ByteWidth / capacity) * required;
        capacity = required;
        result = allocate();
        Trace_Gpu_Path("resource", "exact_size", 0, 0, result);
    } else if (FAILED(result)) {
        Trace_Gpu_Path("resource", "buffer_failed", 0, 0, result);
    }
    return SUCCEEDED(result);
}

bool IsValidSceneRect(const ScenePlaneRect& rect, UINT width, UINT height)
{
    return rect.left <= rect.right && rect.right <= width
        && rect.top <= rect.bottom && rect.bottom <= height;
}

UINT SceneArea(ScenePlaneRect rect)
{
    return (rect.right - rect.left) * (rect.bottom - rect.top);
}

ScenePlaneRect SceneIntersection(ScenePlaneRect a, ScenePlaneRect b)
{
    const ScenePlaneRect box{(std::max)(a.left, b.left), (std::max)(a.top, b.top),
        (std::min)(a.right, b.right), (std::min)(a.bottom, b.bottom)};
    return box.left < box.right && box.top < box.bottom ? box : ScenePlaneRect{};
}

struct ScenePlane {
    ComPtr<ID3D11Texture2D> texture;
    ComPtr<ID3D11ShaderResourceView> view;
    ComPtr<ID3D11RenderTargetView> target;
    UINT width{}, height{};

    bool Matches(UINT w, UINT h) const
    {
        return width == w && height == h;
    }

    bool Ensure(ID3D11Device& device, UINT w, UINT h, bool clearable = false)
    {
        if (Matches(w, h)) return true;
#ifndef YR_MODERN_BUILD
        if (nativeSceneAllocationCheck && !nativeSceneAllocationCheck()) return false;
#endif
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = w;
        desc.Height = h;
        desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_R16_UINT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (clearable) desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
        ComPtr<ID3D11Texture2D> next;
        ComPtr<ID3D11ShaderResourceView> srv;
        ComPtr<ID3D11RenderTargetView> rtv;
        if (FAILED(device.CreateTexture2D(&desc, nullptr, &next))) {
            // Clearing is optional. Keep the original upload-only texture path.
            desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
            if (!clearable || FAILED(device.CreateTexture2D(&desc, nullptr, &next))) return false;
            clearable = false;
        }
        if (FAILED(device.CreateShaderResourceView(next.Get(), nullptr, &srv))) return false;
        if (clearable) device.CreateRenderTargetView(next.Get(), nullptr, &rtv);
        texture = std::move(next);
        view = std::move(srv);
        target = std::move(rtv);
        width = w;
        height = h;
        return true;
    }

    void Upload(ID3D11DeviceContext& context, const void* pixels, UINT pitch, const ScenePlaneRect& rect)
    {
        if (rect.left == rect.right || rect.top == rect.bottom) return;

        const auto offset = std::size_t(rect.top) * pitch + std::size_t(rect.left) * sizeof(unsigned short);
        const auto* source = static_cast<const std::byte*>(pixels) + offset;
        const D3D11_BOX box{rect.left, rect.top, 0, rect.right, rect.bottom, 1};
        context.UpdateSubresource(texture.Get(), 0, &box, source, pitch, 0);
#ifndef YR_MODERN_BUILD
        if (nativeSceneUploadCheck) {
            nativeSceneUploadCheck((rect.right - rect.left) * (rect.bottom - rect.top) * sizeof(unsigned short));
        }
#endif
    }

    void RestoreDepth(ID3D11DeviceContext& context, ID3D11DeviceContext1* clearContext,
        const NativeScenePlanes& planes, ScenePlaneDamage damage)
    {
        if (!damage.Area()) return;
        constexpr float farZ[4]{65535.0f};
        const UINT stride = width * sizeof(unsigned short);
        if (target && planes.depthContent && !planes.depthContent->Area()) {
            context.ClearRenderTargetView(target.Get(), farZ);
            return;
        }

        const auto restore = [&](ScenePlaneRect box) {
            if (target && clearContext && box.Area() < width * height) {
                // A coalesced box may enclose an unchanged, nearer occluder.
                // Only verify the proposed clear, stopping at the first survivor.
                bool clear = true;
                for (UINT y = box.top; clear && y < box.bottom; ++y) {
                    const auto* row = planes.depth.data() + std::size_t(y) * width;
                    clear = std::all_of(row + box.left, row + box.right, [](unsigned short z) {
                        return z == 0xffffu;
                    });
                }
                if (clear) {
                    const D3D11_RECT rect{LONG(box.left), LONG(box.top), LONG(box.right), LONG(box.bottom)};
                    clearContext->ClearView(target.Get(), farZ, &rect, 1);
                    return;
                }
            }
            Upload(context, planes.depth.data(), stride, box);
        };
        if (damage.patches && damage.patches->SubmitSparse(damage, restore)) return;
        if (target && planes.depthContent) {
            const auto content = *planes.depthContent;
            // Clearing the entire texture requires restoring every surviving
            // sample, including unchanged islands outside the dirty box.
            if (content.Area() < damage.Area() && damage.Area() - content.Area() >= width * height / 2) {
                context.ClearRenderTargetView(target.Get(), farZ);
                Upload(context, planes.depth.data(), stride, content);
                return;
            }
        }
        restore(damage);
    }

    void UploadColor(ID3D11DeviceContext& context, const NativeScenePlanes& planes, ScenePlaneRect box)
    {
        const auto pitch = static_cast<UINT>(planes.pitch);
        if (planes.pausePixels) {
            const auto part = SceneIntersection(box, planes.pauseArea);
            if (part.right) {
                // Source the intersection directly from the packed page. No
                // CPU stitching or duplicate upload of the covered pixels.
                Upload(context, planes.color, pitch, {box.left, box.top, box.right, part.top});
                Upload(context, planes.color, pitch, {box.left, part.bottom, box.right, box.bottom});
                Upload(context, planes.color, pitch, {box.left, part.top, part.left, part.bottom});
                Upload(context, planes.color, pitch, {part.right, part.top, box.right, part.bottom});
                Upload(context, planes.pausePixels, width * sizeof(unsigned short), part);
                return;
            }
        }
        Upload(context, planes.color, pitch, box);
    }

    void RestoreColor(ID3D11DeviceContext& context, ID3D11DeviceContext1* clearContext,
        const NativeScenePlanes& planes, ScenePlaneRect damage)
    {
        const auto pitch = static_cast<UINT>(planes.pitch);
        const auto world = planes.world;
        // Only inspect a full scene or world transfer. A tactical redraw is not evidence
        // of a blank TileSurface: CPU draws and previous terrain can survive.
        const bool full = SceneArea(damage) == width * height;
        const bool wholeWorld = damage.left == world.left && damage.top == world.top
            && damage.right == world.right && damage.bottom == world.bottom;
        if (target && (full || (clearContext && wholeWorld)) && SceneArea(world) > width * height / 2) {
            const auto* first = static_cast<const std::byte*>(planes.color)
                + std::size_t(world.top) * pitch + world.left * sizeof(unsigned short);
            const auto bytes = (world.right - world.left) * sizeof(unsigned short);
            bool solid = !std::memcmp(first, first + sizeof(unsigned short), bytes - sizeof(unsigned short));
            for (UINT y = 1; solid && y < world.bottom - world.top; ++y) {
                solid = !std::memcmp(first, first + std::size_t(y) * pitch, bytes);
            }
            if (solid) {
                unsigned short pixel;
                std::memcpy(&pixel, first, sizeof(pixel));
                const float color[4]{static_cast<float>(pixel)};
                if (!full) {
                    // Preserve resident pixels around a world-only change.
                    const D3D11_RECT box{LONG(world.left), LONG(world.top), LONG(world.right), LONG(world.bottom)};
                    clearContext->ClearView(target.Get(), color, &box, 1);
                    return;
                }
                context.ClearRenderTargetView(target.Get(), color);
                // Outside the world, preserve the exact visible surface with
                // at most four disjoint strips (empty boxes don't issue calls).
                UploadColor(context, planes, {0, 0, width, world.top});
                UploadColor(context, planes, {0, world.bottom, width, height});
                UploadColor(context, planes, {0, world.top, world.left, world.bottom});
                UploadColor(context, planes, {world.right, world.top, width, world.bottom});
                return;
            }
        }
        UploadColor(context, planes, damage);
    }
};

struct InputBuffer {
    ComPtr<ID3D11Buffer> buffer;
    ComPtr<ID3D11ShaderResourceView> srv;
    UINT capacity = 0;

    bool Ensure(ID3D11Device& device, UINT elements, UINT stride, bool raw = false,
        DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN)
    {
        if (elements <= capacity) return true;

        UINT newCapacity = NextCapacity(capacity, elements,
            (std::numeric_limits<UINT>::max)() / stride);
        D3D11_BUFFER_DESC bufferDesc{};
        bufferDesc.ByteWidth = newCapacity * stride;
        bufferDesc.Usage = D3D11_USAGE_DEFAULT;
        bufferDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        if (raw) bufferDesc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
        else if (format == DXGI_FORMAT_UNKNOWN) {
            bufferDesc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
            bufferDesc.StructureByteStride = stride;
        }
        ComPtr<ID3D11Buffer> next;
        if (!Create_Batch_Buffer(device, bufferDesc, elements, newCapacity, next)) return false;

        D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc{};
        viewDesc.Format = raw ? DXGI_FORMAT_R32_TYPELESS : format;
        viewDesc.ViewDimension = raw ? D3D11_SRV_DIMENSION_BUFFEREX : D3D11_SRV_DIMENSION_BUFFER;
        if (raw) {
            viewDesc.BufferEx.NumElements = newCapacity;
            viewDesc.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW;
        } else {
            viewDesc.Buffer.NumElements = newCapacity;
        }

        ComPtr<ID3D11ShaderResourceView> nextView;
        if (FAILED(device.CreateShaderResourceView(next.Get(), &viewDesc, nextView.GetAddressOf()))) {
            return false;
        }
        buffer = std::move(next);
        srv = std::move(nextView);
        capacity = newCapacity;
        return true;
    }
};

void UploadBuffer(ID3D11DeviceContext& context, ID3D11Buffer& buffer, UINT offset,
    const void* data, UINT bytes)
{
    const D3D11_BOX box{offset, 0, 0, offset + bytes, 1, 1};
    context.UpdateSubresource(&buffer, 0, &box, data, 0, 0);
}

// The shader reads uint from both views. Write the final width in the normal
// ordered fill pass, with no repacking, per-bin padding or shader-side unpack.
template<class Index>
struct BinIndices {
    std::vector<Index> cpu;
    InputBuffer gpu;

    bool Ensure(ID3D11Device& device)
    {
        constexpr auto format = sizeof(Index) == 2 ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT;
        return gpu.Ensure(device, static_cast<UINT>(cpu.size()), sizeof(Index), false, format);
    }

    ID3D11ShaderResourceView* Upload(ID3D11DeviceContext& context)
    {
        if (cpu.empty()) return nullptr;
        const auto bytes = static_cast<UINT>(cpu.size() * sizeof(Index));
        UploadBuffer(context, *gpu.buffer.Get(), 0, cpu.data(), bytes);
#ifndef YR_MODERN_BUILD
        if (indexUploadCheck) indexUploadCheck(bytes);
#endif
        return gpu.srv.Get();
    }
};

struct TerrainInput : InputBuffer {
    std::uint64_t id{};
    unsigned retained{};

    bool Reserve(ID3D11Device& device, ID3D11DeviceContext& context, UINT elements, UINT stride,
        std::uint64_t stream, bool raw = false)
    {
        if (elements <= capacity) return true;
        const auto keep = stream && id == stream ? retained : 0;
        ComPtr<ID3D11Buffer> previous;
        if (keep) previous = buffer;
        if (!Ensure(device, elements, stride, raw)) return false;
        if (keep) {
            const D3D11_BOX prefix{0, 0, 0, keep * stride, 1, 1};
            context.CopySubresourceRegion(buffer.Get(), 0, 0, 0, 0, previous.Get(), 0, &prefix);
        } else {
            // A later allocation or projection can still fail before Upload.
            id = 0;
            retained = 0;
        }
        return true;
    }

    template<class T>
    std::size_t Upload(ID3D11DeviceContext& context, std::span<const T> values, std::uint64_t stream, unsigned count,
        unsigned unchanged = 0)
    {
        const auto first = stream && id == stream ? (std::max)(unchanged, (std::min)(retained, count)) : 0;
        const auto tail = values.subspan(first);
        if (!tail.empty()) {
            const auto size = static_cast<UINT>(tail.size_bytes());
            UploadBuffer(context, *buffer.Get(), static_cast<UINT>(first * sizeof(T)), tail.data(), size);
#ifndef YR_MODERN_BUILD
            if constexpr (std::is_same_v<T, SpriteRasterCommand>) {
                if (commandUploadCheck) commandUploadCheck(size);
            } else if (terrainStreamUploadCheck) terrainStreamUploadCheck(size);
#elif defined(YR_X64_DX11)
            if constexpr (std::is_same_v<T, SpriteRasterRow>) FrameCost::Add(FrameCost::RasterRowBytes, size);
#endif
        }
        id = stream;
        retained = count;
        return tail.size_bytes();
    }
};

#include "dx11_raster_uploads.inc"
#include "dx11_radar_gpu.inc"

#ifndef YR_MODERN_BUILD
// Standalone presenter checks observe the bytes actually passed to UpdateSubresource.
thread_local void (*sceneUploadCheck)(bool alpha, unsigned bytes) noexcept = nullptr;
#endif

void UploadScenePlane(ID3D11DeviceContext& context, ID3D11Buffer& buffer,
    std::span<const unsigned> pixels, std::span<unsigned> cached, bool valid, [[maybe_unused]] bool isAlpha)
{
    const auto upload = [&](UINT first, UINT end) {
        const auto changed = pixels.subspan(first, end - first);
        const auto bytes = static_cast<UINT>(changed.size_bytes());
        UploadBuffer(context, buffer, first * sizeof(unsigned), changed.data(), bytes);
        std::copy(changed.begin(), changed.end(), cached.begin() + first);
#ifndef YR_MODERN_BUILD
        if (sceneUploadCheck) sceneUploadCheck(isAlpha, bytes);
#endif
    };

    const auto count = static_cast<UINT>(pixels.size());
    if (!valid) {
        upload(0, count);
        return;
    }

    // Bound the number of updates even when changes are scattered across many rows.
    // Trim unchanged ends and merge touching ranges across chunk boundaries.
    constexpr UINT MaxUpdates = 32;
    constexpr UINT MinChunkPixels = 4096;
    const auto chunk = (std::max)(MinChunkPixels, RoundUpGroups(count, MaxUpdates));
    UINT pendingFirst = 0;
    UINT pendingEnd = 0;
    for (UINT first = 0; first < count; first += chunk) {
        const auto end = (std::min)(first + chunk, count);
        const auto* source = pixels.data() + first;
        const auto* known = cached.data() + first;
        const auto length = end - first;
        if (std::memcmp(source, known, length * sizeof(unsigned)) == 0) continue;

        const auto* changed = std::mismatch(source, source + length, known).first;
        const auto changedEnd = std::mismatch(std::make_reverse_iterator(source + length),
            std::make_reverse_iterator(changed), std::make_reverse_iterator(known + length)).first.base();
        const auto rangeFirst = static_cast<UINT>(changed - pixels.data());
        if (rangeFirst != pendingEnd) {
            if (pendingFirst != pendingEnd) upload(pendingFirst, pendingEnd);
            pendingFirst = rangeFirst;
        }
        pendingEnd = static_cast<UINT>(changedEnd - pixels.data());
    }
    if (pendingFirst != pendingEnd) upload(pendingFirst, pendingEnd);
}

template<class T>
constexpr bool FitsBuffer(std::span<const T> elements)
{
    return elements.size() <= (std::numeric_limits<UINT>::max)() / sizeof(T);
}

// Only one atlas is live. Its slots are relative to the current range in
// the published scene, even if a consumer references earlier slots again.
struct ProjectionRange {
    UINT first{}, count{};

    bool Contains(UINT slot) const { return slot - first < count; }
};

ProjectionRange NextProjections(std::span<const VoxelProjectionInput> inputs, UINT first)
{
    ProjectionRange range{first};
    VoxelWindow window;
    // Size each submitted projection once per range. Shared transforms cost
    // a dispatch each, but only one model snapshot per part (at most three).
    for (const auto& input : inputs.subspan(first)) {
        if (input.parts.size() > Dx11VoxelRaster::MaxParts) break;
        unsigned nextLayers = input.parts.empty() ? 1u : 0u;
        auto nextBytes = input.bytes.size();
        for (const auto& part : input.parts) {
            nextLayers += 1 + part.extra.count;
            nextBytes += part.layer.bytes.size();
        }
        if (!window.Append(nextLayers, nextBytes)) break;
        ++range.count;
    }
    return range;
}

// Find one suitable run during bin construction. A split costs up
// to two extra dispatches, so leave sparse scenes on the original path.
struct SceneWork : RasterWork {
    struct Run {
        UINT begin{}, end{};
        bool sprites{};
        RasterWork area{}, head{};
        UINT interleaved{};
        bool blends{};
    } best{};
    RasterWork tail{};

    struct Candidates {
        Run sprite, vehicle;
    };

    void Consider(Candidates& runs, UINT i, const SpriteRasterCommand& c, bool atlas)
    {
        const bool sprites = (c.mode == SceneRasterMode::LitSprite || c.mode == SceneRasterMode::IndexedSprite) &&
            c.voxelSlot == SpriteRasterCommand::NoVoxel && !c.voxelX && !(c.tint & 0x80000000u) &&
            c.shadeOffset != SpriteRasterCommand::NoShade;
        const bool blends = Is_Blend(c.mode) && c.voxelSlot == SpriteRasterCommand::NoVoxel &&
            !c.voxelX && !c.lightStride && !(c.tint & 0x80000000u) && !(c.Unlit() && c.baseZ == -1);
        const bool vehicle = atlas && c.voxelSlot != SpriteRasterCommand::NoVoxel && !c.depthWrite && !c.lightStride &&
            ((c.mode == SceneRasterMode::Voxel && !(c.tint & 0x80000000u)) ||
                c.mode == SceneRasterMode::ShadowSprite) &&
            !(c.shadeOffset == SpriteRasterCommand::NoShade && c.baseZ == -1);
        // Track SHP separately so a leading voxel cannot swallow a dense
        // sprite run. Mixed runs use forward composition, including SHP Z writes.
        const bool bridge = runs.vehicle.end && (sprites ||
            (c.mode == SceneRasterMode::ShadowSprite && c.voxelSlot == SpriteRasterCommand::NoVoxel));
        if ((!sprites && !blends) || blends != runs.sprite.blends) runs.sprite.end = 0;
        if (!vehicle && !bridge) runs.vehicle.end = 0;
        const auto extend = [&](Run& run, bool isSprite) {
            if (!run.end) run = {i, 0, isSprite, {}, *this};
            run.end = i + 1;
            run.area.Include(c, false);
            if (blends || c.mode == SceneRasterMode::LitSprite) run.area.direct += unsigned(c.width * c.height);
        };
        if (bridge) {
            extend(runs.vehicle, false);
            ++runs.vehicle.interleaved;
        }
        if (sprites || blends || vehicle) {
            auto& candidate = vehicle ? runs.vehicle : runs.sprite;
            extend(candidate, !vehicle);
            candidate.blends = blends;
            const auto& r = candidate.area.bounds;
            // Voxel bodies and casts are cheap to reject per bin even
            // when spread out. RLE sprites still need substantial overdraw.
            const auto extent = std::uint64_t(r.right - r.left) * (r.bottom - r.top);
            const auto count = candidate.end - candidate.begin;
            if (count >= (candidate.sprites ? 8u : 24u) && candidate.interleaved <= count / 2 &&
                candidate.area.direct >= 65536u && candidate.area.direct >= best.area.direct &&
                (candidate.sprites ? candidate.area.direct >= 3 * extent : candidate.area.direct * 3 >= extent)) {
                best = candidate;
                tail = {};
                return;
            }
        }
        if (best.end) tail.Include(c, false);
    }
};

struct ScenePass {
    UINT command;
    SceneWork preceding;
    ProjectionRange projections{}; // Empty for snapshot, antialias and transition passes.
};

RECT CommandRect(const SpriteRasterCommand& command)
{
    return {command.x, command.y, command.x + command.width, command.y + command.height};
}

// The two index buffers and the bin table have exactly one resident layout
// per raster/device. Track only ordinary 16-bit batches, at most 512 KiB.
// No content hashes or pointer identities: ordinals plus exact coverage are
// sufficient even when the tint, pose, depth, row data or draw order changes.
struct ResidentBinLayout {
    using Footprint = RasterBins::Footprint;
    std::unique_ptr<Footprint[]> entries;
    unsigned capacity{}, width{}, height{}, count{};
    unsigned misses{}, cooldown{};

    const Footprint* Candidate(const SpriteRasterInput& input) const noexcept
    {
        return count && input.width == width && input.height == height && input.commands.size() == count
            ? entries.get() : nullptr;
    }

    Footprint* Begin(std::size_t n) noexcept
    {
        // Avoid maintaining a layout every frame on a moving front. Resume
        // sampling after a short run of ordinary serial submissions.
        if (count && ++misses == 3) {
            misses = 0;
            cooldown = 8;
        }
        count = 0; // A later allocation, projection or upload can still fail.
        if (n < 256 || n > 65536) return nullptr;
        if (cooldown) {
            --cooldown;
            return nullptr;
        }
        static const bool enabled = [] {
            char value[2]{};
            return GetEnvironmentVariableA("YR_X64_GPU_BIN_CACHE", value, sizeof value) != 1 || value[0] != '0';
        }();
        if (!enabled) return nullptr;
        if (n > capacity) {
            const auto size = std::bit_ceil(unsigned(n));
            std::unique_ptr<Footprint[]> next(new (std::nothrow) Footprint[size]);
            if (!next) return nullptr; // Binning itself can still succeed.
            entries = std::move(next);
            capacity = size;
        }
        return entries.get();
    }

    void Commit(const SpriteRasterInput& input) noexcept
    {
        width = input.width;
        height = input.height;
        count = static_cast<unsigned>(input.commands.size());
    }
};

bool CanPrepareBins(unsigned width, unsigned height, std::size_t commands, std::size_t rows) noexcept
{
    return width && height && width <= 16384 && height <= 16384
        && commands >= 4096 && commands <= 65536 && rows >= 32768 &&
        RasterBins::Mode() != RasterBins::PreparationMode::Disabled;
}

template<class Index>
bool BuildCommandBins(const SpriteRasterInput& input, std::vector<CommandBin>& bins,
    std::vector<Index>& indices, std::vector<ScenePass>* passes, SceneWork& trailing, ProjectionRange range,
    bool atlas, UINT terrainEnd, UINT hudBegin, bool reuse, RasterBins::Footprint* record,
    RasterBins::Preparation& preparation, MotionProjections* archive)
{
    SceneWork::Candidates candidate{};
    trailing = {};
    if (passes) passes->clear();
    const auto ordered = [&](unsigned i, const SpriteRasterCommand& command) {
        // Record the dispatch boundaries in the existing ordered command walk.
        if (passes && command.voxelSlot != SpriteRasterCommand::NoVoxel && !range.Contains(command.voxelSlot)) {
            range = NextProjections(input.voxels, command.voxelSlot);
            if (!range.count) return false;
            if (archive) archive->Switch(range.first, range.count);
            passes->push_back({i, trailing, range});
            candidate = {};
            trailing = {};
        }
        if (archive && command.voxelSlot != SpriteRasterCommand::NoVoxel)
            archive->Include(command);
        if (passes && (command.Ordered_RLE() || Is_Warp(command.mode) || Is_Scene_Effect(command.mode) ||
            command.mode == SceneRasterMode::DepthAntialiasLine || command.mode == SceneRasterMode::Chrono)) {
            passes->push_back({i, trailing});
            candidate = {};
            trailing = {};
            return true;
        }
        if (i < terrainEnd || i >= hudBegin) return true;
        trailing.Consider(candidate, i, command, atlas);
        trailing.Include(command, !terrainEnd && input.planes.color && (!passes || passes->empty()));
        return true;
    };
    if (!reuse && !preparation.Active())
        return RasterBins::Serial({input.width, input.height}, input.commands, bins, indices, ordered, record);
    if constexpr (std::is_same_v<Index, std::uint16_t>) {
        if (preparation.Active()) preparation.PrepareOutputs(bins, indices, record);
    }
    // Preserve the ordered work on both hits and detached builds. Split points
    // and dispatch bounds depend on more than the covered 16x8 cells.
    for (unsigned i = 0; i < input.commands.size(); ++i)
        if (!ordered(i, input.commands[i])) return false;
    return true;
}

struct OrderedBreak {
    UINT command, row;
};

// The projection kernels overwrite the bounding box of all parts, including
// transparent gaps. This check runs during command validation, before the
// projection inputs themselves have been validated by Project.
bool ReadsCompositeBounds(const SpriteRasterCommand& cmd, const VoxelProjectionInput& input)
{
    if (input.parts.empty() || input.parts.size() > Dx11VoxelRaster::MaxParts) return false;
    // SunVoxel reads outside the crop. Pre-filtered shadows have zero tap radius.
    if (cmd.mode == SceneRasterMode::ShadowSprite && ((cmd.tint >> 25) & 3u)) return false;
    VoxelPose::CompositeRect area;
    for (const auto& part : input.parts) area.Include(part);
    area.Expand(input.shadowRadius);
    return cmd.voxelX >= area.left && cmd.voxelY >= area.top &&
        cmd.voxelX + cmd.width <= area.right && cmd.voxelY + cmd.height <= area.bottom;
}

// One transient rectangle per visible hull or swimmer, shared by all of its
// parts. The index interval distinguishes even coincident or overlapping art.
struct WaterContact {
    ScenePlaneRect bounds;
    UINT first, end;
};
static_assert(sizeof(WaterContact) == 24);

struct SceneEffectsUsed {
    // A resident candidate and a staged layout are mutually exclusive.
    // Preserve the single coverage test in the existing command walk.
    const RasterBins::Footprint* layout{};
    RasterBins::Preparation* preparation{};
    RasterBins::PreparationSchedule* schedule{};
    bool staged{};
    bool boundedVoxelReads = true;
    bool sun{}, wet{}, caster{};
    std::vector<WaterContact> contacts;
    UINT lastContact{};

    bool Contact(const SpriteRasterCommand& command, UINT id)
    {
        if (id >= (1u << 25)) return false;
        const auto owner = command.tint >> 16;
        if (contacts.empty() || owner != lastContact) {
            try {
                contacts.push_back({{}, id, id + 1u});
            } catch (const std::bad_alloc&) {
                return false;
            }
            lastContact = owner;
        }
        auto& item = contacts.back();
        item.end = id + 1u;
        item.bounds.Include({UINT(command.x), UINT(command.y),
            UINT(command.x + command.width), UINT(command.y + command.height)});
        return true;
    }
    ScenePlaneRect emitters{};
    UINT hudCount{};
    RasterWork hud{};
    UINT terrainEnd{};
    std::uint64_t terrainArea{};

    void LayoutMiss(const SpriteRasterInput& input, bool initial = false) noexcept
    {
        layout = nullptr;
        if (!preparation) return;
        if (staged) {
            // The HUD or an ordinal changed after staging. Don't launch a
            // second job for the same paint. Rebuild from validated commands.
            staged = false;
            preparation->Discard();
            ++RasterBins::stagedCounts.changed;
            YR_VXL_ADD(bins_changed, 1);
            Trace_Gpu_Path("world_geometry", "layout_changed", input.commands.size());
            return;
        }
        // A resident miss discovered partway through validation has no proof
        // for the skipped prefix. Only an initial miss can accept a staged job.
        if (initial && input.stagedBins && input.stagedBins->Matches(input.width, input.height, input.commands.size())
            && preparation->Take(*input.stagedBins)) {
            staged = true;
            layout = preparation->Layout();
            return;
        }
        if (schedule && !schedule->TryNext()) {
            Trace_Gpu_Path("prepare_bins", "backoff", input.commands.size());
        } else if (!preparation->Start(RasterBins::SharedPreparation(), input.width, input.height, input.commands)) {
            if (schedule) schedule->Finish(false);
            Trace_Gpu_Path("prepare_bins", "declined", input.commands.size());
        }
    }
};

bool IsValid(const SpriteRasterInput& input, UINT& warpPixels, bool& hasAA, bool& chrono, bool& orderedRle,
    std::vector<OrderedBreak>& breaks, SceneEffectsUsed* effects = nullptr, ColorOutput888* colors = nullptr)
{
    if (!input.width || !input.height
        || input.width > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION
        || input.height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION) return false;

    const auto count = std::size_t(input.width) * input.height;
    const auto& planes = input.planes;
    const auto& stream = planes.terrain;
    if (!IsValidSceneRect(planes.keepColor, input.width, input.height) ||
        (planes.keepColor.Area() && (!planes.color || !planes.changes.previousRevision))) return false;
    if (planes.pausePixels || planes.pauseArea != ScenePlaneRect{}) {
        const auto area = planes.pauseArea;
        if (!planes.pausePixels || !planes.color || !IsValidSceneRect(area, input.width, input.height) ||
            !area.Area() || SceneIntersection(area, planes.world).right ||
            SceneIntersection(area, planes.keepColor).right) return false;
    }
    if (stream.rows > input.rows.size() || stream.words > input.bytes.size() || stream.tables > input.tables.size() ||
        (stream.id && !planes.color) || stream.commands > input.commands.size() ||
        bool(stream.commands) != bool(stream.commandId) || (stream.commandId && !stream.id) ||
        stream.snapshotTables > input.tables.size() || bool(stream.snapshotTables) != bool(stream.tableSnapshotId) ||
        (stream.tableSnapshotId && (!stream.id || stream.snapshotTables <= stream.tables)) ||
        stream.snapshotRows > input.rows.size() || bool(stream.snapshotRows) != bool(stream.rowSnapshotId) ||
        (stream.rowSnapshotId && (!stream.id || stream.snapshotRows <= stream.rows)) ||
        stream.matchingRows > stream.snapshotRows || bool(stream.matchingRows) != bool(stream.previousRowSnapshotId) ||
        (stream.matchingRows && stream.matchingRows <= stream.rows)) return false;
    if (planes.color) {
        if (!input.pixels.empty() || !input.alpha.empty()
            || (planes.depth.empty() ? (planes.depthContent && planes.depthContent->Area()) : planes.depth.size() != count)
            || (planes.depthContent && !IsValidSceneRect(*planes.depthContent, input.width, input.height))
            || !IsValidSceneRect(planes.world, input.width, input.height)
            || (!planes.alpha.empty() && (planes.alphaSource || planes.alpha.size() != count))
            || planes.pitch < input.width * sizeof(unsigned short)
            || planes.pitch > (std::numeric_limits<UINT>::max)()) return false;
        const auto& changes = planes.changes;
        const auto& move = changes.scroll;
        if (move.planes && ((move.planes & ~ScenePlaneScroll::All)
            || !IsValidSceneRect(move.source, input.width, input.height) || !move.source.Area()
            || move.x > input.width - (move.source.right - move.source.left)
            || move.y > input.height - (move.source.bottom - move.source.top))) return false;
        if (changes.revision && changes.previousRevision
            && (!IsValidSceneRect(changes.color, input.width, input.height)
                || !IsValidSceneRect(changes.depth, input.width, input.height)
                || !IsValidSceneRect(changes.alpha, input.width, input.height))) return false;
    } else if (planes.pitch || !planes.depth.empty() || !planes.alpha.empty() || planes.alphaSource || planes.depthContent
        || !IsValidSceneRect(planes.world, 0, 0)
        || input.pixels.size() != count || (!input.alpha.empty() && input.alpha.size() != count)) return false;
    if (!FitsBuffer(input.commands) || !FitsBuffer(input.rows)
        || !FitsBuffer(input.bytes) || !FitsBuffer(input.tables)
        || input.commands.empty() || input.rows.empty()
        || !FitsBuffer(input.voxels)) return false;

    if (effects && !effects->layout) effects->LayoutMiss(input, true);
    bool hasRadar = false;
    const auto byteCount = input.bytes.size_bytes();
    // A full TMP tile often reuses the same rows at many screen positions.
    // Only the row checks below depend solely on this span, width and mask mode.
    // Never carry a proof across submissions, even for the same input address.
    const SpriteRasterCommand* checkedTerrain[64]{};
    const auto* terrainEnd = input.commands.data() + stream.commands;
    const auto validPalette = [&](const SpriteRasterCommand& command) {
        if (command.paletteOffset >= input.tables.size()
            || input.tables.size() - command.paletteOffset < 256) return false;
        if (command.emissionPaletteOffset != SpriteRasterCommand::NoShade &&
            (command.Emission_Table() >= input.tables.size() ||
             input.tables.size() - command.Emission_Table() < 256)) return false;
        if (!command.Unlit() && !Is_Hud_Art(command) && ((!planes.color && input.alpha.empty())
            || command.shadeOffset >= input.tables.size()
            || input.tables.size() - command.shadeOffset < 256)) return false;
        return true;
    };
    for (const auto& command : input.commands) {
        const bool terrain = Is_Terrain(command.mode);
        if (&command < terrainEnd && !terrain) return false;
        const bool ordered = command.Ordered_RLE();
        // Classify the optional full-color output in this existing validation
        // pass. One incompatible command selects 565 for the entire batch.
        if (colors && colors->status == ColorStatus888::Pending) {
            const bool shadow = command.mode == SceneRasterMode::ShadowSprite;
            const bool blend = Is_Blend(command.mode) || Is_Warp(command.mode);
            const bool sprite = command.mode == SceneRasterMode::LitSprite ||
                command.mode == SceneRasterMode::IndexedSprite || command.mode == SceneRasterMode::Voxel;
            // The same word is a material tag, a legacy channel mask or an
            // actual tint depending on the command. Reject unknown encodings.
            const bool hud = Is_Hud_Art(command);
            using Mode = SceneRasterMode;
            const auto mode = command.mode;
            const bool direct = mode == Mode::Solid || mode == Mode::HudShade || mode == Mode::HudImage ||
                mode == Mode::GlyphMask || mode == Mode::GlyphAlpha || mode == Mode::ExtensionArgb || mode == Mode::WhiteBlend ||
                mode == Mode::Spark || mode == Mode::Spotlight || mode == Mode::LocalLight ||
                mode == Mode::WaterWake || mode == Mode::Radar || mode == Mode::RadarAlarm ||
                mode == Mode::MaskedLine || mode == Mode::ParametricLine || mode == Mode::MidpointEllipse ||
                mode == Mode::PingPongGradient || mode == Mode::Chrono || Is_Depth_Line(mode) || Is_Scene_Effect(mode);
            const bool supported = terrain ? !(command.tint & ~SpriteRasterCommand::Tile_Material(255u, TileWaterMask::Mixed)) :
                shadow ? (command.tint == 0x7befu || (command.tint >> 16)) :
                blend ? ((command.tint & 65535u) == RleRoundedMask ||
                    (command.tint & 65535u) == ((mode == Mode::Blend50 || mode == Mode::Warp50 ||
                    mode == Mode::Warp50Unlit) ? 0x7befu : 0x39e7u)) :
                direct || sprite;
            if (!supported) {
                colors->status = ColorStatus888::UnsupportedBatch;
            } else if (!shadow && !direct) {
                const bool light = command.emission > 0 && command.emissionPaletteOffset != SpriteRasterCommand::NoShade;
                if (!colors->tables.Covers((hud || command.Unlit()) ? SpriteRasterCommand::NoShade : command.shadeOffset,
                        command.paletteOffset) ||
                    (light && !colors->tables.Covers(SpriteRasterCommand::NoShade, command.Emission_Table())))
                    colors->status = ColorStatus888::MissingTable;
            }
            if (colors->status != ColorStatus888::Pending) colors->rejectedMode = unsigned(command.mode);
        }
        unsigned walkWidth = command.width, walkHeight = command.height, pitch = command.voxelX, hidden = 0;
        // Fold into the required command validation pass. Match the material
        // and mirror predicates in RasterSpan and CompositePixel.
        if (effects) {
            if (command.mode == SceneRasterMode::ShadowSprite && (command.tint >> 16)) effects->sun = true;
            if (terrain) {
                if (&command == input.commands.data() + effects->terrainEnd) {
                    ++effects->terrainEnd;
                    effects->terrainArea += std::uint64_t(command.width) * command.height;
                }
                if (command.Water_Tile()) effects->wet = true;
            } else if ((command.tint & 0x80000000u) && command.Can_Reflect()) effects->caster = true;
        }
        if (ordered) {
            constexpr unsigned maxSide = D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION;
            if (command.Cropped_RLE()) {
                const auto first = command.Crop_Word();
                if (Is_Warp(command.mode) || first >= input.bytes.size() || input.bytes.size() - first < 4)
                    return false;
                OrderedRleCrop crop;
                std::memcpy(&crop, input.bytes.data() + first, sizeof(crop));
                if (crop.width > maxSide || crop.left > crop.width || walkWidth > crop.width - crop.left
                    || crop.top > maxSide || walkHeight > maxSide - crop.top) return false;
                hidden = crop.Hidden(command);
                if (!hidden || hidden > (OrderedRleCrop::StreamWords - 4) / 2
                    || 2 * hidden > input.bytes.size() - first - 4)
                    return false;
                warpPixels = (std::max)(warpPixels, hidden);
                walkHeight += crop.top;
                walkWidth = crop.width;
                pitch = crop.pitch;
            }
            if ((command.mode != SceneRasterMode::LitSprite && command.mode != SceneRasterMode::ShadowSprite
                    && !Is_Blend(command.mode) && !Is_Warp(command.mode))
                || pitch < 2ull * walkWidth || (pitch & 1) || pitch > 2 * maxSide) return false;
            orderedRle = true;
        }
        const bool depthLine = Is_Depth_Line(command.mode);
        const bool ellipse = command.mode == SceneRasterMode::MidpointEllipse;
        const bool gradient = command.mode == SceneRasterMode::PingPongGradient;
        const bool line = gradient || command.mode == SceneRasterMode::MaskedLine || command.mode == SceneRasterMode::ParametricLine;
        if (!std::isfinite(command.emission) || command.emission < 0 || command.emission > 16 ||
            !RasterBins::InViewport(command, input.width, input.height)) return false;
        // Fold the exact comparison into validation. Stop on the first miss.
        if (effects && effects->layout && *effects->layout++ != RasterBins::Footprint::Of(command))
            effects->LayoutMiss(input);
        if (effects && command.Mobile_Water_Contact() && input.water.enabled && input.water.reflection > 0 &&
            !effects->Contact(command, UINT(&command - input.commands.data()))) return false;
        // Only after validating the extents. Local lights use emission
        // as a gain for the base color only. Blockers cannot create HDR energy.
        if (effects && command.emission > 0 && command.mode != SceneRasterMode::LocalLight)
            effects->emitters.Include({UINT(command.x), UINT(command.y),
                UINT(command.x + command.width), UINT(command.y + command.height)});
        if (command.Has_RGB() && (command.mode!=SceneRasterMode::IndexedSprite ||
            !((command.lightStride>>12)&255u) || !((command.lightStride>>20)&255u) ||
            command.shadeOffset==SpriteRasterCommand::NoShade)) return false;
        if (command.lightStride && (ordered || command.voxelSlot!=SpriteRasterCommand::NoVoxel ||
            (command.mode!=SceneRasterMode::LitSprite && command.mode!=SceneRasterMode::IndexedSprite) ||
            command.Light_Pitch() < std::uint64_t(command.width) * command.Light_Step() ||
            command.lightOffset + command.Light_Bytes() > byteCount))
            return false;
        const auto& kept = planes.keepColor;
        if (unsigned(command.y) < kept.bottom && unsigned(command.y + command.height) > kept.top &&
            unsigned(command.x) < kept.right && unsigned(command.x + command.width) > kept.left) return false;
        // Ordinary tiles, masks and raw rows do not use projections or special passes.
        const bool isIndexed = command.mode == SceneRasterMode::IndexedSprite;
        const bool isImage = command.mode == SceneRasterMode::HudImage;
        const bool isArgb = command.mode == SceneRasterMode::ExtensionArgb;
        const bool isGlyph = command.mode == SceneRasterMode::GlyphMask;
        // Only an opaque suffix can be resolved back-to-front without
        // changing a later blend, projection window or depth consumer.
        if (effects) {
            if (!ordered && (isGlyph || (isIndexed && Is_Hud_Art(command) &&
                    !command.voxelX && !command.lightStride && !(command.tint & 0x80000000u)))) {
                if (!effects->hudCount) effects->hud = {};
                ++effects->hudCount;
                effects->hud.Include(command, false);
            } else effects->hudCount = 0;
        }
        if (terrain || isIndexed || isGlyph || isImage || isArgb ||
            command.mode == SceneRasterMode::GlyphAlpha || command.mode == SceneRasterMode::Spotlight) {
            if (command.voxelSlot != SpriteRasterCommand::NoVoxel || command.firstRow >= input.rows.size()
                || walkHeight > input.rows.size() - command.firstRow || command.depthWrite > 1) return false;
            if (terrain || isIndexed) {
                if (terrain && (command.depthWrite != 0) != Has_Terrain_Depth(command.mode)) return false;
                if (!validPalette(command)) return false;
            } else if (command.depthWrite || (isImage && command.tint > 1) ||
                ((isGlyph || command.mode == SceneRasterMode::GlyphAlpha) && command.tint > 0xffffu)) return false;
            const auto commandRows = input.rows.subspan(command.firstRow, walkHeight);
            if (terrain) {
                auto& prior = checkedTerrain[command.firstRow % std::size(checkedTerrain)];
                if (prior && prior->firstRow == command.firstRow && prior->height == command.height &&
                    prior->width == command.width && prior->mode == command.mode &&
                    prior->Masked_Tile() == command.Masked_Tile()) continue;
                const bool depth = Has_Terrain_Depth(command.mode);
                for (const auto& row : commandRows) {
                    if (!row.pixelCount) continue;
                    if (row.firstColumn >= static_cast<unsigned>(command.width)
                        || row.pixelCount > static_cast<unsigned>(command.width) - row.firstColumn
                        || row.rleOffset >= byteCount || row.pixelCount > byteCount - row.rleOffset
                        || (command.Masked_Tile() && (row.baseZ >= 0 ||
                            std::uint64_t(row.Water_Bit()) + row.pixelCount > std::uint64_t(byteCount) * 8))
                        || (row.leadSkip < 0 && (std::uint64_t(~row.leadSkip) + row.pixelCount) * 4 > byteCount)
                        || (depth && (row.depthOffset >= byteCount
                            || row.pixelCount > byteCount - row.depthOffset))) return false;
                }
                prior = &command;
                continue;
            }
            if (isGlyph) {
                for (const auto& row : commandRows) {
                    if (unsigned(row.leadSkip) > 7 || row.depthOffset != SpriteRasterRow::FlatDepth ||
                        row.rleSize != (unsigned(command.width) + row.leadSkip + 7u) / 8u ||
                        row.rleOffset >= byteCount || row.rleSize > byteCount - row.rleOffset) return false;
                }
                continue;
            }
            if (isArgb && (command.tint || command.baseZ || command.shadeOffset || command.paletteOffset ||
                std::uint64_t(command.width) * 4u > byteCount)) return false;
            const unsigned size = isImage ? Hud_Image_Row_Bytes(command) : unsigned(command.width) * (isArgb ? 4u : 1u);
            if (!size || size > byteCount) return false;
            const auto last = byteCount - size;
            for (const auto& row : commandRows) {
                if (row.rleOffset > last || row.rleSize != size || row.leadSkip != 0 ||
                    row.depthOffset != SpriteRasterRow::FlatDepth) return false;
                if (isArgb && ((row.rleOffset & 3u) || row.firstColumn)) return false;
                if (isImage && row.firstColumn) {
                    const auto start = std::uint64_t(row.rleOffset) + row.firstColumn;
                    if (row.firstColumn < size || (start & 3u) || start + 2ull * size > byteCount) return false;
                }
            }
            continue;
        }
        if (command.mode == SceneRasterMode::LocalLight) {
            if (ordered || command.voxelSlot != SpriteRasterCommand::NoVoxel || command.depthWrite ||
                command.tint > 0xffffffu || !command.firstRow || command.firstRow > LocalLights::MaxRadius ||
                command.emission > 4.f || command.x < int(planes.world.left) || command.y < int(planes.world.top) ||
                command.x + command.width > int(planes.world.right) ||
                command.y + command.height > int(planes.world.bottom)) return false;
            continue;
        }
        if (command.mode == SceneRasterMode::WaterWake) {
            if (ordered || command.voxelSlot != SpriteRasterCommand::NoVoxel || command.depthWrite ||
                command.tint > 255 || command.paletteOffset > WaterImpactMaxRadius) return false;
            if (command.paletteOffset) {
                const int r = int(command.paletteOffset);
                const int cy = int(command.shadeOffset);
                if (r < 16 || command.baseZ < command.x + command.width - 1 - r ||
                    command.baseZ > command.x + r || cy < command.y + command.height - 1 - (r + 1) / 2 ||
                    cy > command.y + (r + 1) / 2) return false;
            } else if (command.width > 80 || command.height > 40 ||
                unsigned(command.baseZ) >= input.width || command.shadeOffset >= input.height) return false;
            continue;
        }
        if (Is_Transition(command.mode)) {
            if (command.firstRow >= input.rows.size() || command.tint > 255 || command.depthWrite ||
                command.voxelSlot != SpriteRasterCommand::NoVoxel) return false;
            if (command.mode == SceneRasterMode::Chrono) {
                const auto& source = input.chrono;
                const auto angle = std::bit_cast<float>(command.shadeOffset);
                if (!source.source || source.sine.size() != 10240 || command.paletteOffset > 1 ||
                    !std::isfinite(angle) || angle < 0 || source.width != unsigned(command.width) ||
                    source.height < unsigned(command.height) || source.height > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
                    return false;
                chrono = true;
            }
            continue;
        }
        if (Is_Scene_Effect(command.mode)) {
            if (!Valid_Scene_Effect(input, command)) return false;
            warpPixels = (std::max)(warpPixels, static_cast<unsigned>(command.width * command.height));
            continue;
        }
        if (command.firstRow >= input.rows.size()) return false;
        if (command.mode == SceneRasterMode::Radar) {
            if (hasRadar || !input.radar || !input.radar->Valid(command.width, command.height) ||
                command.depthWrite || command.voxelSlot != SpriteRasterCommand::NoVoxel) return false;
            hasRadar = true;
            continue;
        }
        if (command.mode == SceneRasterMode::RadarAlarm) {
            const auto& row = input.rows[command.firstRow];
            if (command.depthWrite || command.voxelSlot != SpriteRasterCommand::NoVoxel ||
                command.width > 140 || command.height > 108 || unsigned(command.baseZ) > 1u ||
                command.shadeOffset > 0xffffff || command.paletteOffset > 0xffffff ||
                row.rleSize != 4u * (std::max)(command.width, command.height) || (row.rleOffset & 3u) ||
                row.rleOffset > byteCount || row.rleSize > byteCount - row.rleOffset) return false;
            continue;
        }
        if ((command.mode != SceneRasterMode::Solid && command.mode != SceneRasterMode::HudShade &&
                !line && !ellipse && !depthLine &&
                walkHeight > input.rows.size() - command.firstRow)
            || (!line && !ellipse && !depthLine && command.mode > SceneRasterMode::GlyphAlpha) || command.depthWrite > 1) return false;
        if (depthLine) {
            if (command.mode != SceneRasterMode::DepthGlowLine && !planes.color && input.alpha.empty()) return false;
            if (!Valid_Depth_Line(command, input.rows[command.firstRow])) return false;
            hasAA |= command.mode == SceneRasterMode::DepthAntialiasLine;
            continue;
        }
        if (ellipse) {
            const auto& radii = input.rows[command.firstRow];
            const int rx = radii.firstColumn, ry = radii.pixelCount;
            const int cx = command.baseZ, cy = int(command.shadeOffset);
            if (rx <= 0 || ry <= 0 || rx > 32767 || ry > 32767 ||
                2LL * rx * ry * (std::max)(rx, ry) > INT_MAX ||
                cx > rx || cy > ry || cx < command.width - 1 - rx || cy < command.height - 1 - ry ||
                command.voxelSlot != SpriteRasterCommand::NoVoxel || command.paletteOffset > 1 ||
                command.depthWrite || command.tint > 0xffffu || radii.rleOffset || radii.rleSize) return false;
            continue;
        }
        if (line) {
            const auto& slope = input.rows[command.firstRow];
            const bool steep = command.paletteOffset & MaskedLineFlags::Steep;
            const unsigned steps = steep ? command.height : command.width;
            const unsigned levels = steep ? command.width : command.height;
            const unsigned last = (steps - 1) * slope.firstColumn + command.baseZ;
            if ((command.mode == SceneRasterMode::MaskedLine && !planes.color && input.alpha.empty()) ||
                command.voxelSlot != SpriteRasterCommand::NoVoxel ||
                command.depthWrite || slope.rleOffset || slope.rleSize ||
                (gradient ? (steps > 32 || command.tint > 0xffffffu || unsigned(slope.baseZ) > 0xffffffu ||
                    command.shadeOffset > 0x3f800000u || slope.depthOffset >= 0x7f800000u)
                    : (command.tint > 0xffffu || command.shadeOffset > 0xffffu)) ||
                command.paletteOffset > (command.mode == SceneRasterMode::ParametricLine ? 3u : 7u) ||
                slope.pixelCount > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION || slope.firstColumn > slope.pixelCount ||
                static_cast<unsigned>(command.baseZ) >= slope.pixelCount ||
                last - (levels - 1) * slope.pixelCount >= slope.pixelCount) return false;
            continue;
        }
        if (command.mode == SceneRasterMode::Solid || command.mode == SceneRasterMode::HudShade) {
            const auto& row = input.rows[command.firstRow];
            if (command.mode == SceneRasterMode::Solid && command.shadeOffset > 256u) return false;
            if (command.mode == SceneRasterMode::HudShade && command.tint > 255u) return false;
            if (command.voxelSlot != SpriteRasterCommand::NoVoxel || command.depthWrite ||
                command.tint > 0xffffu || row.rleOffset || row.rleSize) return false;
            continue;
        }
        const bool warp = Is_Warp(command.mode);
        if (warp && command.depthWrite != 0) return false;
        if ((command.mode == SceneRasterMode::LitSprite || Is_Blend(command.mode) || warp ||
            command.mode == SceneRasterMode::Voxel) && !validPalette(command)) return false;
        if (warp && !ordered) warpPixels = (std::max)(warpPixels, static_cast<unsigned>(command.width * command.height));
        if (command.mode == SceneRasterMode::Voxel || (command.voxelSlot != SpriteRasterCommand::NoVoxel
            && !command.Unlit() && (command.mode == SceneRasterMode::ShadowSprite || Is_Blend(command.mode) || warp))) {
            if (command.voxelSlot >= input.voxels.size() || command.depthWrite
                || command.voxelX >= Dx11VoxelRaster::Width || command.voxelY >= Dx11VoxelRaster::Height
                || static_cast<unsigned>(command.width) > Dx11VoxelRaster::Width - command.voxelX
                || static_cast<unsigned>(command.height) > Dx11VoxelRaster::Height - command.voxelY) return false;
            // Raw layers force a clear in Project for their own range only.
            if (effects && effects->boundedVoxelReads && !input.voxels[command.voxelSlot].indexTranslation.empty())
                effects->boundedVoxelReads = ReadsCompositeBounds(command, input.voxels[command.voxelSlot]);
            if (warp) {
                // Validate the sampled address for each projected row before binding the snapshot.
                auto end = std::size_t(command.y) * input.width + command.x + command.width;
                for (const auto& row : input.rows.subspan(command.firstRow, command.height)) {
                    if (row.firstColumn > 3 || end + row.firstColumn > count) return false;
                    end += input.width;
                }
            }
            continue;
        }
        if (command.voxelSlot != SpriteRasterCommand::NoVoxel) return false;
        if (command.mode == SceneRasterMode::Spark) {
            if (command.width != 1 || command.height != 1 || command.depthWrite ||
                (!planes.color && input.alpha.empty()) || input.rows[command.firstRow].rleSize) return false;
            continue;
        }
        const auto commandRows = input.rows.subspan(command.firstRow, walkHeight);
        // Ordinary SHP rows have neither live headers nor warp samples.
        // Select the row format once per command, retaining the raw-effect checks.
        const auto invalidDepth = [&](const SpriteRasterRow& row, unsigned column) {
            return row.depthOffset >= byteCount || walkWidth + column > byteCount - row.depthOffset
                || command.baseZ < (std::numeric_limits<int>::min)() + 127
                || command.baseZ > (std::numeric_limits<int>::max)() - 128;
        };
        if (!ordered && !warp) {
            for (const auto& row : commandRows) {
                if (!row.rleSize || std::uint64_t(row.rleOffset) + row.rleSize > byteCount || row.leadSkip < 0)
                    return false;
                const bool rawEffect = row.pixelCount && (command.mode == SceneRasterMode::ShadowSprite ||
                    Is_Blend(command.mode));
                if (rawEffect && (row.pixelCount != row.rleSize ||
                    (command.depthWrite && command.mode != SceneRasterMode::ShadowSprite) ||
                    row.rleSize != unsigned(command.width) || (row.depthOffset != SpriteRasterRow::FlatDepth &&
                        (command.mode != SceneRasterMode::ShadowSprite || !(command.tint >> 16) || command.depthWrite ||
                         row.baseZ < (std::numeric_limits<int>::min)()+255)) ||
                    row.leadSkip != 0)) return false;
                if (row.depthOffset != SpriteRasterRow::FlatDepth &&
                    (row.firstColumn > 65535u - walkWidth || invalidDepth(row, row.firstColumn))) return false;
            }
            continue;
        }
        const SpriteRasterRow* live = nullptr;
        unsigned remaining = SpriteRasterCommand::OrderedByteLimit;
        auto warpRowEnd = static_cast<std::size_t>(command.y) * input.width + command.x + command.width;
        for (const auto& row : commandRows) {
            if (warp) {
                if (row.firstColumn > 3 || warpRowEnd + row.firstColumn > count) return false;
                warpRowEnd += input.width;
            }
            if (row.rleOffset >= byteCount || !row.rleSize || row.rleSize > byteCount - row.rleOffset
                || row.leadSkip < 0) return false;
            if (ordered) {
                if (row.rleSize > SpriteRasterCommand::OrderedByteLimit
                    || (command.Depth_Origin() && row.depthOffset == SpriteRasterRow::FlatDepth)
                    || (row.depthOffset != SpriteRasterRow::FlatDepth && row.baseZ != command.baseZ)) return false;
                if (live) {
                    if (row.rleOffset != live->rleOffset || row.firstColumn != live->firstColumn
                        || row.pixelCount != live->pixelCount || row.rleSize != live->rleSize
                        || row.leadSkip != live->leadSkip) return false;
                } else if (row.Header_Bytes(command.mode)) {
                    const auto header = row.Live_Offset();
                    const auto written = [&](unsigned byte) {
                        return byte / pitch <= UINT(&row - commandRows.data()) && byte % pitch < 2 * walkWidth;
                    };
                    if ((row.rleOffset & 3u) || row.firstColumn > byteCount - row.rleOffset
                        || row.firstColumn > OrderedRleCrop::StreamWords * 4 || !row.Header_Fits(command.mode, 0)
                        || (walkHeight > 1 && !written(header) && !written(header + 1))) return false;
                    live = &row;
                }
                // Only overflowing commands need storage. Record cuts in this
                // validation pass instead of scanning the row stream again.
                if (row.rleSize > remaining) {
                    if (live) warpPixels = (std::max)(warpPixels, hidden + 1);
                    try {
                        breaks.push_back({UINT(&command - input.commands.data()), UINT(&row - commandRows.data())});
                    } catch (const std::bad_alloc&) {
                        return false;
                    }
                    remaining = SpriteRasterCommand::OrderedByteLimit;
                }
                remaining -= row.rleSize;
            }
            if (row.depthOffset != SpriteRasterRow::FlatDepth && invalidDepth(row, 0)) return false;
        }
    }
    return hasRadar == (input.radar != nullptr);
}

} // namespace

#ifndef YR_PRECOMPILED_RASTER
bool CompileSpriteProgram(const char* entry, ID3DBlob** code)
{
    std::string source;
    try {
        source = TerrainPixelHlsl;
        if (!std::strcmp(entry, "RasterMotion") || !std::strcmp(entry, "RasterMotion888") ||
            !std::strcmp(entry, "KeepMotionVoxels"))
            source += "\n#define YR_MOTION_TILES 1\n";
        if (!std::strcmp(entry, "RasterizeTerrain888")) source += "\n#define YR_TERRAIN_888 1\n";
        if (!std::strcmp(entry, "RasterMotion888") || !std::strcmp(entry, "Rasterize888") || !std::strcmp(entry, "RasterAntialias888") ||
            !std::strcmp(entry, "RasterizeHud888") || !std::strcmp(entry, "RasterizeFine888") ||
            !std::strcmp(entry, "RasterizeSprites888") || !std::strcmp(entry, "RasterizeVehicles888") ||
            !std::strcmp(entry, "RasterizeBlends888") || !std::strcmp(entry, "RasterizeMixed888") ||
            !std::strcmp(entry, "CaptureWarp888") || !std::strcmp(entry, "Chrono888") ||
            !std::strcmp(entry, "OrderedRLE888"))
            source += "\n#define YR_INDEXED_888 1\n";
        // FXC cannot flatten the blend UAV writes into the opaque winner loop.
        if (!std::strcmp(entry, "RasterizeBlends") || !std::strcmp(entry, "RasterizeBlends888"))
            source += "\n#define SHP_BLEND 1\n";
        source += SpriteShader;
        source += SceneEffectShader;
        if (!std::strcmp(entry, "ProjectWaterContacts")) source += ContactShader;
        if (!std::strcmp(entry, "OrderedRLE") || !std::strcmp(entry, "OrderedRLE888")) source += OrderedRleShader;
        if (!std::strcmp(entry, "Chrono") || !std::strcmp(entry, "Chrono888")) source += ChronoShader;
    } catch (const std::bad_alloc&) {
        return false;
    }
    return CompileRasterProgram(source, entry, code);
}
#endif

#ifndef YR_MODERN_BUILD
bool Check_Raster_Input(const SpriteRasterInput& input)
{
    UINT warpPixels = 0;
    bool aa = false, chrono = false, ordered = false;
    std::vector<OrderedBreak> breaks;
    return IsValid(input, warpPixels, aa, chrono, ordered, breaks);
}

void Set_Raster_Span_Check(void (*observe)(UINT) noexcept) noexcept
{
    spanCheck = observe;
}

void Set_Batch_Buffer_Check(HRESULT (*allocate)(UINT) noexcept) noexcept
{
    bufferAllocationCheck = allocate;
}

void Set_Upload_Ready_Check(HRESULT (*poll)(unsigned) noexcept) noexcept
{
    uploadReadyCheck = poll;
}

void Set_Scene_Upload_Check(void (*observer)(bool alpha, unsigned bytes) noexcept) noexcept
{
    sceneUploadCheck = observer;
}

void Set_Native_Scene_Plane_Checks(void (*upload)(unsigned bytes) noexcept, bool (*allocate)() noexcept) noexcept
{
    nativeSceneUploadCheck = upload;
    nativeSceneAllocationCheck = allocate;
}

void Set_Terrain_History_Check(void (*check)(unsigned, unsigned, unsigned) noexcept) noexcept
{
    terrainHistoryCheck = check;
}

void Set_Terrain_Stream_Check(void (*upload)(unsigned bytes) noexcept) noexcept
{
    terrainStreamUploadCheck = upload;
}

void Set_Command_Upload_Check(void (*upload)(unsigned bytes) noexcept) noexcept
{
    commandUploadCheck = upload;
}

void Set_Index_Upload_Check(void (*upload)(unsigned bytes) noexcept) noexcept
{
    indexUploadCheck = upload;
}

void Set_Bin_Preparation_Check(void (*notify)(bool ready) noexcept) noexcept
{
    binPreparationCheck = notify;
}

void Set_Upload_Phase_Check(void (*mark)(unsigned phase) noexcept) noexcept
{
    uploadPhaseCheck = mark;
}
#endif

struct Dx11SpriteRaster::State {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext1> clearContext;
    ComPtr<ID3D11ComputeShader> chronoShader;
    InputBuffer chronoSine;
    ComPtr<ID3D11ComputeShader> shader;
    ComPtr<ID3D11ComputeShader> fineShader;
    ComPtr<ID3D11ComputeShader> terrainShader;
    bool triedTerrain{};
    struct OptionalPass {
        ComPtr<ID3D11ComputeShader> shader;
        bool tried{};
    };
    struct DensePasses {
        OptionalPass vehicles, mixed, sprites, blends;
    } dense[2];
    ComPtr<ID3D11ComputeShader> hudShader;
    bool triedHud{};
    bool triedFineShader = false;
    ComPtr<ID3D11ComputeShader> indexedTerrain, indexedHud, indexedFine;
    bool triedIndexedTerrain{}, triedIndexedHud{}, triedIndexedFine{};
    ComPtr<ID3D11ComputeShader> warpShader;
    ComPtr<ID3D11ComputeShader> antialiasShader;
    ComPtr<ID3D11ComputeShader> orderedRleShader;
    ComPtr<ID3D11ComputeShader> contactShader;
    InputBuffer contactBuffer;
    std::vector<WaterContact> contacts;
    ComPtr<ID3D11UnorderedAccessView> warpOutput;
    ComPtr<ID3D11ShaderResourceView> warpInput;
    UINT warpCapacity = 0;
    std::vector<ScenePass> passes;
    SceneWork trailing{};
    ComPtr<ID3D11Buffer> constants;
    InputBuffer alpha;
    ScenePlane baseColor, baseDepth, baseAlpha;
    ComPtr<ID3D11ShaderResourceView> bloomVisibility;
    ScenePlaneRect emitters{};
    ComPtr<ID3D11Texture2D> scrollScratch;
    bool farDepth = false;
    bool neutralAlpha = false;
    bool externalAlpha = false;
    std::uint64_t completedRevision = 0;
    std::uint64_t nativeSceneRevision = 0;
    RasterUploads uploads;
    InputBuffer bins;
    ResidentBinLayout binLayout;
    RasterBins::PreparationSchedule preparationSchedule;
    BinIndices<std::uint16_t> narrowIndices;
    BinIndices<unsigned> wideIndices;
    std::vector<CommandBin> cpuBins;
    bool narrow = false;
    Dx11VoxelRaster voxels;
    RadarResources radar;
    std::vector<unsigned> cachedPixels;
    std::vector<unsigned> cachedAlpha;
    UINT sceneWidth = 0;
    UINT sceneHeight = 0;
    ComPtr<ID3D11Buffer> sceneBase;
    ComPtr<ID3D11Buffer> colorDepth;
    ComPtr<ID3D11UnorderedAccessView> colorDepthView;
    ComPtr<ID3D11ShaderResourceView> sceneView;
    UINT colorCapacity = 0;
    struct AuxiliaryPlane {
        ComPtr<ID3D11ShaderResourceView> view;
        ComPtr<ID3D11UnorderedAccessView> output;
        UINT capacity = 0;
        bool ready = false;
    } light, water, reflection, sun, overlay;
    struct MotionRaster {
        MotionPublication source{};
        BatchConstants base{};
        ID3D11DeviceContext* immediate{}; // Identity only, never dereferenced.
        ComPtr<ID3D11ShaderResourceView> resources[21];
        ComPtr<ID3D11ComputeShader> shaders[2];
        bool indexed{}, live{};
        std::uint64_t ticket{};
        MotionBins layout;
        MotionProjections archive;
        InputBuffer lists, offsets, crops;
        AuxiliaryPlane indices;
        ComPtr<ID3D11ComputeShader> preserve;
        bool PrepareArchive(State& batch, ID3D11DeviceContext& context);
        void Preserve(State& batch, ID3D11DeviceContext& context, const BatchConstants& constants,
            unsigned window, UINT slots) const;
        AuxiliaryPlane pages, normal, high, water, light, sun, prior, mirrors, origins;

        void Retire() noexcept
        {
            if (source) for (auto& view : resources) view.Reset();
            immediate = nullptr;
            source = {};
            live = false;
            ticket = 0;
        }
        MotionTiles Draw(State& batch, ID3D11DeviceContext& context, SceneMotion frame,
            float fraction, MotionResult& info);
    };
    std::unique_ptr<MotionRaster> motion;
    Dx11WorldPlanes visible;
    std::unique_ptr<Dx11SurfaceNormals> normalCache;
    InputBuffer normalStream;
    std::unique_ptr<Dx11VisibleWorld> extension;
    // The optional indexed pass shares all geometry, projection, Z, binning
    // and the old output. No resources are created by an ordinary 565 draw.
    AuxiliaryPlane indexedColor, indexedOriginal, indexedWarp;
    TableInput indexedTables;
    ComPtr<ID3D11ComputeShader> indexedShader, indexedAntialias, indexedCapture;
    ComPtr<ID3D11ComputeShader> indexedChrono, indexedOrdered;
    std::uint64_t indexedRevision{};
    bool indexedComplete = false;
    bool hasWaves{};
    struct TerrainKey {
        std::uint64_t stream{}, commands{};
        UINT width{}, height{}, end{}, material{}, rows{}, words{}, tables{};
        bool high{};
        unsigned Stride() const { return high ? 12u : 8u; }
        bool operator==(const TerrainKey&) const = default;
    } previousTerrain;

    // The stream identities are append-only within a publication generation.
    // After a camera jump the same pixels may have completely new identities.
    // Compare the actual immutable prefixes then, never their borrowed pointers.
    struct TerrainView {
        TerrainKey key{};
        AuxiliaryPlane plane, geometry;
        std::unique_ptr<unsigned char[]> snapshot;
        unsigned snapshotBytes{};
        std::uint64_t used{};
        bool refresh{};

        unsigned Cost() const { return plane.capacity * key.Stride() + geometry.capacity * 4u + snapshotBytes; }

        bool Matches(const SpriteRasterInput& input, const TerrainKey& next) const
        {
            if (key == next) return true;
            auto renamed = next;
            renamed.stream = key.stream;
            renamed.commands = key.commands;
            if (!snapshot || renamed != key) return false;
            const auto* p = snapshot.get();
            const auto equal = [&](auto data) {
                const auto n = data.size_bytes();
                const bool ok = !n || std::memcmp(p, data.data(), n) == 0;
                p += n;
                return ok;
            };
            return equal(input.commands.first(key.end)) && equal(input.rows.first(key.rows)) &&
                equal(input.bytes.first(key.words)) && equal(input.tables.first(key.tables));
        }

        void Remember(const SpriteRasterInput& input, unsigned bytes)
        {
            if (!bytes) return;
            snapshot.reset(new (std::nothrow) unsigned char[bytes]);
            if (!snapshot) return;
            snapshotBytes = bytes;
            auto* p = snapshot.get();
            const auto copy = [&](auto data) {
                const auto n = data.size_bytes();
                if (n) std::memcpy(p, data.data(), n);
                p += n;
            };
            copy(input.commands.first(key.end));
            copy(input.rows.first(key.rows));
            copy(input.bytes.first(key.words));
            copy(input.tables.first(key.tables));
        }
    };
    static constexpr unsigned TerrainBudget = 128u << 20;
    TerrainView landscapes[8]{};
    TerrainView* activeTerrain{};
    std::uint64_t terrainClock{};
    unsigned terrainBytesUsed{};

    static unsigned SnapshotBytes(const SpriteRasterInput& input, const TerrainKey& key)
    {
        const auto bytes = input.commands.first(key.end).size_bytes() + input.rows.first(key.rows).size_bytes()
            + input.bytes.first(key.words).size_bytes() + input.tables.first(key.tables).size_bytes();
        // Large streams retain the original same-generation fast path only.
        return bytes <= (4u << 20) ? unsigned(bytes) : 0;
    }

    static bool MarkAppendedBlocks(const SpriteRasterInput& input, const TerrainKey& old,
        const TerrainKey& next, BatchConstants& constants)
    {
        if (old.high != next.high || old.stream != next.stream || old.commands != next.commands ||
            old.width != next.width || old.height != next.height || old.material != next.material ||
            old.end >= next.end || next.end - old.end > 256 ||
            old.rows > next.rows || old.words > next.words || old.tables > next.tables) return false;
        const unsigned columns = (next.width + 255) / 256;
        if (columns * ((next.height + 127) / 128) > 256) return false;
        for (const auto& c : input.commands.subspan(old.end, next.end - old.end)) {
            // Valid() has already checked the full destination rectangle.
            for (int y = c.y / 128; y <= (c.y + c.height - 1) / 128; ++y) {
                for (int x = c.x / 256; x <= (c.x + c.width - 1) / 256; ++x) {
                    const unsigned bit = y * columns + x;
                    constants.terrainDirty[bit / 32] |= 1u << (bit % 32);
                }
            }
        }
        return true;
    }

    TerrainView* SelectTerrain(const SpriteRasterInput& input, TerrainKey next, BatchConstants& constants)
    {
        const bool geometry = (next.material & 512u) != 0;
        if (!geometry && (previousTerrain.material & 512u)) {
            // Only on exit from a geometry pass, bounded by the eight LRU slots.
            for (auto& entry : landscapes) if (entry.geometry.capacity) {
                if (activeTerrain == &entry) activeTerrain = nullptr;
                terrainBytesUsed -= entry.Cost();
                entry = {};
            }
        }
        const bool settled = previousTerrain == next;
        previousTerrain = next;
        const unsigned pixels = next.width * next.height;
        if (!next.end || input.planes.terrain.commands != next.end || pixels > 8u * 1024u * 1024u)
            return nullptr;
        if (activeTerrain && activeTerrain->key == next) {
            if (activeTerrain->refresh) {
                // Delay the copy until growth stops. Never retry an allocation
                // failure or evict a second view on the steady-state path.
                activeTerrain->refresh = false;
                const auto bytes = SnapshotBytes(input, next);
                if (bytes <= TerrainBudget - terrainBytesUsed) {
                    activeTerrain->Remember(input, bytes);
                    terrainBytesUsed += activeTerrain->snapshotBytes;
                }
            }
            constants.terrainReuse = 2;
            return activeTerrain;
        }
        // Incremental appends can keep the old pixels outside the touched
        // blocks. The old snapshot no longer describes this plane.
        if (activeTerrain && MarkAppendedBlocks(input, activeTerrain->key, next, constants)) {
            terrainBytesUsed -= activeTerrain->snapshotBytes;
            activeTerrain->snapshot.reset();
            activeTerrain->snapshotBytes = 0;
            activeTerrain->refresh = true;
            activeTerrain->key = next;
            constants.terrainReuse = 3;
            return activeTerrain;
        }
        TerrainView* empty = nullptr;
        TerrainView* oldest = nullptr;
        for (auto& entry : landscapes) {
            if (!entry.used) {
                empty = &entry;
                continue;
            }
            if (entry.Matches(input, next)) {
                entry.key = next;
                entry.used = ++terrainClock;
                constants.terrainReuse = 2;
                return activeTerrain = &entry;
            }
            if (!oldest || entry.used < oldest->used) oldest = &entry;
        }
        // Do not evict a settled view for every step of continuous scrolling.
        if (!settled) return nullptr;
        const unsigned snapshot = SnapshotBytes(input, next);
        // Both layouts share the same eviction budget. A high-color slot
        // also remembers the final immutable palette offset per pixel.
        const unsigned cost = pixels * (next.Stride() + (geometry ? 4u : 0u)) + snapshot;
        if (cost > TerrainBudget) return nullptr;
        // When the byte budget fills before the slot limit, reuse the
        // victim's UAV instead of allocating another one for an empty slot.
        auto* slot = empty && terrainBytesUsed <= TerrainBudget - cost ? empty : oldest;
        activeTerrain = nullptr;
        terrainBytesUsed -= slot->Cost();
        if (slot->plane.capacity != pixels || slot->key.high != next.high) slot->plane = {};
        if (!geometry || slot->geometry.capacity != pixels) slot->geometry = {};
        slot->snapshot.reset();
        slot->snapshotBytes = 0;
        slot->used = 0;
        slot->refresh = false;
        while (terrainBytesUsed > TerrainBudget - cost) {
            TerrainView* victim = nullptr;
            for (auto& entry : landscapes)
                if (entry.used && (!victim || entry.used < victim->used)) victim = &entry;
            terrainBytesUsed -= victim->Cost();
            *victim = {};
        }
        if (!EnsurePlane(slot->plane, pixels, next.Stride()) || (geometry && !EnsurePlane(slot->geometry, pixels, 4))) {
            *slot = {};
            return nullptr; // No history. The raster still writes the current geometry directly.
        }
        slot->key = next;
        slot->Remember(input, snapshot);
        terrainBytesUsed += slot->Cost();
        slot->used = ++terrainClock;
        constants.terrainReuse = 1;
        return activeTerrain = slot;
    }
    unsigned sunGeneration = 0;

    bool EnsurePlane(AuxiliaryPlane& plane, UINT elements, UINT stride)
    {
        if (plane.capacity >= elements) return true;
        if (elements > UINT_MAX / stride) return false;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = elements * stride;
        desc.StructureByteStride = stride;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
        desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        ComPtr<ID3D11Buffer> buffer;
        ComPtr<ID3D11ShaderResourceView> view;
        ComPtr<ID3D11UnorderedAccessView> output;
        if (FAILED(device->CreateBuffer(&desc, nullptr, &buffer)) ||
            FAILED(device->CreateShaderResourceView(buffer.Get(), nullptr, &view)) ||
            FAILED(device->CreateUnorderedAccessView(buffer.Get(), nullptr, &output))) return false;
        plane.view = std::move(view);
        plane.output = std::move(output);
        plane.capacity = elements;
        return true;
    }

    void PrepareIndexed(ID3D11DeviceContext& context, ColorOutput888& colors, UINT pixels, bool directional,
        const TerrainStreamPrefix& stream, UINT warpPixels, UINT frozenPixels, bool& retainColors)
    {
        const auto source = colors.tables.Colors();
        const auto entries = static_cast<UINT>(source.size());
        const auto discard = [&] {
            retainColors = false;
            indexedTables = {};
            indexedColor = {};
            indexedOriginal = {};
            indexedWarp = {};
            indexedRevision = 0;
        };
        // Clear larger retained buffers on a lower budget before attempting
        // smaller replacements. Keep the compatible output live throughout.
        const auto fits = [&](UINT plane, UINT tables, UINT shadows, UINT warp) {
            return (std::size_t(plane) + tables + shadows + warp + frozenPixels) <= colors.byteBudget / sizeof(BGRA8);
        };
        const auto shadows = directional ? pixels : 0u;
        if (!fits(pixels, entries, shadows, warpPixels)) {
            discard();
            colors.status = ColorStatus888::Budget;
            return;
        }
        if (!indexedShader && !CreateRasterProgram<false>(*device.Get(), "Rasterize888", indexedShader.GetAddressOf())) {
            colors.status = ColorStatus888::Shader;
            return;
        }
        const auto capacity = NextCapacity(indexedTables.capacity, entries, UINT_MAX / sizeof(BGRA8));
        if (!fits((std::max)(indexedColor.capacity, pixels), capacity,
                (std::max)(indexedOriginal.capacity, shadows), (std::max)(indexedWarp.capacity, warpPixels))) discard();
        if (!indexedTables.Reserve(*device.Get(), context, entries, stream.id) ||
            !EnsurePlane(indexedColor, pixels, sizeof(BGRA8)) ||
            (directional && !EnsurePlane(indexedOriginal, pixels, sizeof(BGRA8))) ||
            (warpPixels && !EnsurePlane(indexedWarp, warpPixels, sizeof(BGRA8)))) {
            discard();
            colors.status = ColorStatus888::Allocation;
            return;
        }
        // The retained terrain stream is append-only in both table formats.
        // Foreground proof includes the original 888 pixels and range roles.
        // It never relies on a quantized table or the base buffer's history.
        if (indexedRevision != colors.tables.Revision()) {
            colors.uploadedBytes = RasterUploadTrace::Measure<&RasterUploadTrace::high>(
                [&] { return indexedTables.Upload(context, source, stream); });
            indexedRevision = colors.tables.Revision();
        } else {
            indexedTables.id = stream.id;
            indexedTables.retained = (std::min)(stream.tables, entries);
            indexedTables.Remember(stream);
        }
#ifdef YR_ZEP_BENCHMARK
        // Existing capacity metadata only. No D3D query or resource readback.
        if (auto* sample = VxlBench::current) {
            const auto entriesHeld = std::size_t(indexedTables.capacity) + indexedColor.capacity +
                indexedOriginal.capacity + indexedWarp.capacity + frozenPixels;
            sample->color_table_upload_bytes += colors.uploadedBytes;
            sample->color_planes_peak_bytes = (std::max<unsigned long long>)(
                sample->color_planes_peak_bytes, entriesHeld * sizeof(BGRA8));
        }
#endif
    }

    bool Initialize(ID3D11Device& owner, ID3D11DeviceContext& context)
    {
        if (!CreateRasterProgram<false>(owner, "Rasterize", shader.GetAddressOf())) return false;

        D3D11_BUFFER_DESC constantDesc{};
        constantDesc.ByteWidth = sizeof(BatchConstants);
        constantDesc.Usage = D3D11_USAGE_DEFAULT;
        constantDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(owner.CreateBuffer(&constantDesc, nullptr, constants.GetAddressOf()))) return false;
        D3D11_FEATURE_DATA_D3D11_OPTIONS options{};
        if (SUCCEEDED(owner.CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS, &options, sizeof(options))) &&
            options.ClearView) context.QueryInterface(IID_PPV_ARGS(&clearContext));
        device = &owner;
        return true;
    }

    bool ValidFrozenColors(const ChronoView& input) const
    {
        // Validate the optional partner independently. An invalid partner
        // never disables the original rotation or changes its packed bytes.
        if (!input.rgb888 || input.rgb888 == input.source) return false;
        ComPtr<ID3D11Device> owner;
        input.rgb888->GetDevice(&owner);
        D3D11_SHADER_RESOURCE_VIEW_DESC desc{};
        input.rgb888->GetDesc(&desc);
        if (owner.Get() != device.Get() || desc.ViewDimension != D3D11_SRV_DIMENSION_BUFFER ||
            desc.Format != DXGI_FORMAT_UNKNOWN || desc.Buffer.NumElements < input.width * input.height) return false;
        ComPtr<ID3D11Resource> source;
        input.rgb888->GetResource(&source);
        ComPtr<ID3D11Buffer> buffer;
        if (FAILED(source.As(&buffer))) return false;
        D3D11_BUFFER_DESC info{};
        buffer->GetDesc(&info);
        if (info.StructureByteStride != sizeof(BGRA8)) return false;
        // A second SRV of the same buffer can alias an output too.
        const auto aliases = [&](ID3D11ShaderResourceView* other) {
            if (!other) return false;
            ComPtr<ID3D11Resource> target;
            other->GetResource(&target);
            return target.Get() == source.Get();
        };
        return !aliases(input.source) && !aliases(sceneView.Get()) && !aliases(indexedColor.view.Get()) &&
            !aliases(indexedOriginal.view.Get()) && !aliases(indexedWarp.view.Get());
    }

    bool EnsureChrono(ID3D11DeviceContext& context, const ChronoView& input)
    {
        ComPtr<ID3D11Device> owner;
        input.source->GetDevice(&owner);
        D3D11_SHADER_RESOURCE_VIEW_DESC desc{};
        input.source->GetDesc(&desc);
        if (owner.Get() != device.Get() || desc.ViewDimension != D3D11_SRV_DIMENSION_BUFFER ||
            desc.Format != DXGI_FORMAT_UNKNOWN || desc.Buffer.NumElements < input.width * input.height ||
            input.source == sceneView.Get()) return false;
        if (!chronoShader && !CreateRasterProgram<false>(*device.Get(), "Chrono", &chronoShader)) return false;
        if (!chronoSine.buffer) {
            if (!chronoSine.Ensure(*device.Get(), UINT(input.sine.size()), sizeof(float))) return false;
            UploadBuffer(context, *chronoSine.buffer.Get(), 0, input.sine.data(), UINT(input.sine.size_bytes()));
        }
        return true;
    }

    bool EnsureWarpSnapshot(UINT pixels)
    {
        if (pixels <= warpCapacity) return true;
        if (!warpShader && !CreateRasterProgram<false>(*device.Get(), "CaptureWarp", warpShader.GetAddressOf())) return false;

        D3D11_BUFFER_DESC desc{};
        UINT capacity = NextCapacity(warpCapacity, pixels,
            (std::numeric_limits<UINT>::max)() / sizeof(unsigned));
        desc.ByteWidth = capacity * sizeof(unsigned);
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
        desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        desc.StructureByteStride = sizeof(unsigned);
        D3D11_UNORDERED_ACCESS_VIEW_DESC uav{};
        uav.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
        D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        ComPtr<ID3D11Buffer> snapshot;
        ComPtr<ID3D11UnorderedAccessView> output;
        ComPtr<ID3D11ShaderResourceView> input;
        if (!Create_Batch_Buffer(*device.Get(), desc, pixels, capacity, snapshot)) return false;
        uav.Buffer.NumElements = srv.Buffer.NumElements = capacity;
        if (FAILED(device->CreateUnorderedAccessView(snapshot.Get(), &uav, &output))
            || FAILED(device->CreateShaderResourceView(snapshot.Get(), &srv, &input))) return false;
        warpOutput = std::move(output);
        warpInput = std::move(input);
        warpCapacity = capacity;
        return true;
    }

    bool EnsureTarget(UINT elements)
    {
        if (elements <= colorCapacity) return true;

        UINT capacity = NextCapacity(colorCapacity, elements,
            (std::numeric_limits<UINT>::max)() / sizeof(unsigned));
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = capacity * sizeof(unsigned);
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
        desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        desc.StructureByteStride = sizeof(unsigned);

        ComPtr<ID3D11Buffer> nextColor;
        if (!Create_Batch_Buffer(*device.Get(), desc, elements, capacity, nextColor)) return false;

        D3D11_UNORDERED_ACCESS_VIEW_DESC view{};
        view.Format = DXGI_FORMAT_UNKNOWN;
        view.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
        view.Buffer.NumElements = capacity;
        ComPtr<ID3D11UnorderedAccessView> nextView;
        if (FAILED(device->CreateUnorderedAccessView(nextColor.Get(), &view, nextView.GetAddressOf()))) {
            return false;
        }

        D3D11_SHADER_RESOURCE_VIEW_DESC shaderView{};
        shaderView.Format = DXGI_FORMAT_UNKNOWN;
        shaderView.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        shaderView.Buffer.NumElements = capacity;
        ComPtr<ID3D11ShaderResourceView> nextScene;
        if (FAILED(device->CreateShaderResourceView(nextColor.Get(), &shaderView, nextScene.GetAddressOf()))) {
            return false;
        }

        cachedPixels.clear();
        sceneBase.Reset();
        colorDepth = std::move(nextColor);
        colorDepthView = std::move(nextView);
        sceneView = std::move(nextScene);
        colorCapacity = capacity;
        return true;
    }

    bool EnsureInputs(ID3D11DeviceContext& context, const SpriteRasterInput& input, bool split, ProjectionRange range,
        bool atlas, UINT terrainEnd, UINT hudBegin, bool reuse, RasterBins::Footprint* record,
        RasterBins::Preparation& preparation, MotionProjections* archive)
    {
        // Each width owns a lazily allocated buffer pair so crossing the limit
        // repeatedly cannot cause a reallocation every frame.
        narrow = input.commands.size() <= 65536;
        try {
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
            FrameCost::Timer cost(split ? FrameCost::SplitBins : FrameCost::CommandBins);
#endif
            const auto build = [&](auto& indices) {
                return BuildCommandBins(input, cpuBins, indices.cpu, split ? &passes : nullptr, trailing, range,
                    atlas, terrainEnd, hudBegin, reuse, record, preparation, archive);
            };
            const bool ok = narrow ? build(narrowIndices) : build(wideIndices);
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
            cost.Stop();
            if (ok) FrameCost::Binned(split, static_cast<unsigned>(input.commands.size()),
                static_cast<unsigned>(narrow ? narrowIndices.cpu.size() : wideIndices.cpu.size()));
            else FrameCost::Add(FrameCost::BinFailures);
#endif
            if (!ok) return false;
        } catch (const std::bad_alloc&) {
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
            FrameCost::Add(FrameCost::BinFailures);
#endif
            return false;
        }
        const auto elements = input.width * input.height;
        if (!EnsureTarget(elements)) return false;
        const auto alphaCapacity = alpha.capacity;
        if (!alpha.Ensure(*device.Get(), static_cast<UINT>(input.alpha.size()), sizeof(unsigned))) return false;
        if (alpha.capacity != alphaCapacity) cachedAlpha.clear();
        return uploads.Reserve(*device.Get(), context, input)
            && bins.Ensure(*device.Get(), static_cast<UINT>(cpuBins.size()), sizeof(CommandBin))
            && (narrow ? narrowIndices.Ensure(*device.Get()) : wideIndices.Ensure(*device.Get()));
    }

    bool ScrollPlanes(ID3D11DeviceContext& context, const ScenePlaneScroll& move, bool external)
    {
        // CopySubresourceRegion cannot portably overlap one subresource.
        // Reuse one R16 scratch texture for all three planes, allocated on
        // the first pan only. No shader bindings and no CPU readback.
        if (!scrollScratch) {
            D3D11_TEXTURE2D_DESC desc{};
            baseColor.texture->GetDesc(&desc);
            desc.BindFlags = 0;
#ifndef YR_MODERN_BUILD
            if (nativeSceneAllocationCheck && !nativeSceneAllocationCheck()) return false;
#endif
            if (FAILED(device->CreateTexture2D(&desc, nullptr, &scrollScratch))) return false;
        }
        const auto& s = move.source;
        const D3D11_BOX box{s.left, s.top, 0, s.right, s.bottom, 1};
        const auto copy = [&](ScenePlane& plane) {
            context.CopySubresourceRegion(scrollScratch.Get(), 0, s.left, s.top, 0, plane.texture.Get(), 0, &box);
            context.CopySubresourceRegion(plane.texture.Get(), 0, move.x, move.y, 0, scrollScratch.Get(), 0, &box);
        };
        if (move.planes & ScenePlaneScroll::Color) copy(baseColor);
        if ((move.planes & ScenePlaneScroll::Depth) && !farDepth) copy(baseDepth);
        if ((move.planes & ScenePlaneScroll::Alpha) && !external && !externalAlpha && !neutralAlpha) copy(baseAlpha);
        return true;
    }

    bool RestoreNativeScene(ID3D11DeviceContext& context, const SpriteRasterInput& input)
    {
        const bool external = input.planes.alphaSource != nullptr;
        const bool constantAlpha = !external && input.planes.alpha.empty();
        const bool clearDepth = input.planes.depth.empty();
        if (!baseColor.Matches(input.width, input.height)) {
            // Invalidate before replacing any member. A failed resize can leave
            // a mix of texture sizes, and the retry may reuse successful allocations.
            nativeSceneRevision = 0;
            scrollScratch.Reset();
            if (!baseColor.Ensure(*device.Get(), input.width, input.height, true)) return false;
        }
        if (!clearDepth && !baseDepth.Ensure(*device.Get(), input.width, input.height, true)) return false;
        // A shroud source replaces only alpha. Do not discard the two other
        // resident textures if CPU alpha is needed again or allocation fails.
        if (!external && !constantAlpha && !baseAlpha.Ensure(*device.Get(), input.width, input.height, true)) return false;
        const auto& planes = input.planes;
        const auto& changes = planes.changes;
        const ScenePlaneRect full{0, 0, input.width, input.height};
        const UINT stride = input.width * sizeof(unsigned short);
        const bool same = changes.revision && changes.revision == nativeSceneRevision;
        const bool incremental = changes.revision && nativeSceneRevision
            && changes.previousRevision == nativeSceneRevision
            && (same || !changes.scroll.planes || ScrollPlanes(context, changes.scroll, external || constantAlpha));
        if (!same) {
            const auto& color = changes.color;
            if (!incremental || !color.patches || !color.patches->SubmitSparse(color, [&](ScenePlaneRect box) {
                    baseColor.UploadColor(context, planes, box);
                })) {
                baseColor.RestoreColor(context, clearContext.Get(), planes, incremental ? ScenePlaneRect(color) : full);
            }
        }
        // A far plane has no SRV. Rebuild just depth when leaving this mode,
        // including retries that reuse the same color revision.
        if (!clearDepth && (!same || farDepth)) {
            baseDepth.RestoreDepth(context, clearContext.Get(), planes,
                incremental && !farDepth ? changes.depth : ScenePlaneDamage(full));
        }
        farDepth = clearDepth;
        if (!external && !constantAlpha && (!same || externalAlpha || neutralAlpha)) {
            // The first edit after implicit neutral alpha is relative to 127,
            // never to the stale contents of a texture retained across a switch.
            bool delta = incremental && !externalAlpha && !same;
            if (delta && neutralAlpha) {
                if (baseAlpha.target && changes.alpha.Area()) {
                    constexpr float neutral[4]{127.0f};
                    context.ClearRenderTargetView(baseAlpha.target.Get(), neutral);
                } else delta = false;
            }
            const auto damage = delta ? changes.alpha : ScenePlaneDamage(full);
            const auto upload = [&](ScenePlaneRect box) {
                baseAlpha.Upload(context, planes.alpha.data(), stride, box);
                if (Gpu_Path_Output()) {
                    // Report actual submitted boxes, not the enclosing dirty bounds.
                    Trace_Gpu_Path("scene_alpha", !box.Area() ? "retained" : delta ? "update" : "restore",
                        box.Area() ? 1 : 0, box.Area());
                }
            };
            if (!damage.patches || !damage.patches->SubmitSparse(damage, upload)) upload(damage);
        }
        externalAlpha = external;
        neutralAlpha = constantAlpha;
        nativeSceneRevision = changes.revision;
        return true;
    }

    bool RestoreScene(ID3D11DeviceContext& context, const SpriteRasterInput& input)
    {
        if (input.planes.color) return RestoreNativeScene(context, input);
        if (!sceneBase) {
            D3D11_BUFFER_DESC desc{};
            colorDepth->GetDesc(&desc);
            if (FAILED(device->CreateBuffer(&desc, nullptr, &sceneBase))) return false;
        }
        const bool sameDimensions = sceneWidth == input.width && sceneHeight == input.height;
        const bool validBase = sameDimensions && cachedPixels.size() == input.pixels.size();
        const bool validAlpha = sameDimensions && cachedAlpha.size() == input.alpha.size();
        try {
            cachedPixels.resize(input.pixels.size());
            cachedAlpha.resize(input.alpha.size());
        } catch (const std::bad_alloc&) {
            cachedPixels.clear();
            cachedAlpha.clear();
            return false;
        }

        UploadScenePlane(context, *sceneBase.Get(), input.pixels, cachedPixels, validBase, false);
        if (!input.alpha.empty()) {
            UploadScenePlane(context, *alpha.buffer.Get(), input.alpha, cachedAlpha, validAlpha, true);
        }
        sceneWidth = input.width;
        sceneHeight = input.height;

        // Restore the entire active scene in one GPU copy. Commands can disappear or move
        // independently of changes to the uploaded base, and untouched pixels still need the base.
        const D3D11_BOX box{0, 0, 0, static_cast<UINT>(input.pixels.size_bytes()), 1, 1};
        context.CopySubresourceRegion(colorDepth.Get(), 0, 0, 0, 0, sceneBase.Get(), 0, &box);
        nativeSceneRevision = 0;
        return true;
    }
};

#include "dx11_motion_raster.inc"

Dx11SpriteRaster::Dx11SpriteRaster() = default;
Dx11SpriteRaster::~Dx11SpriteRaster() = default;

Dx11SpriteRaster::ExtensionViews Dx11SpriteRaster::Extension_Views() const noexcept
{
    if (!state || !state->visible.ready || !state->extension || !state->extension->Current()) return {};
    const auto& rendered = state->extension->Output(state->visible);
    return {rendered.view.Get(), rendered.high.Get()};
}

void Dx11SpriteRaster::Extension_Presented() noexcept
{
    if (state && state->visible.ready && state->extension) state->extension->Presented();
}

ID3D11ShaderResourceView* Dx11SpriteRaster::Emission_View() const noexcept
{
    return state && state->light.ready ? state->light.view.Get() : nullptr;
}

ScenePlaneRect Dx11SpriteRaster::Emission_Bounds() const noexcept
{
    return state && state->light.ready ? state->emitters : ScenePlaneRect{};
}

ID3D11ShaderResourceView* Dx11SpriteRaster::Reflection_View() const noexcept
{
    return state && state->reflection.ready ? state->reflection.view.Get() : nullptr;
}

bool Dx11SpriteRaster::Has_Waves() const noexcept
{
    return state && state->water.ready && state->hasWaves;
}

ID3D11ShaderResourceView* Dx11SpriteRaster::Water_View() const noexcept
{
    return state && state->water.ready ? state->water.view.Get() : nullptr;
}

ID3D11ShaderResourceView* Dx11SpriteRaster::Bloom_Visibility_View() const noexcept
{
    return state && state->light.ready ? state->bloomVisibility.Get() : nullptr;
}

bool Dx11SpriteRaster::Can_Stage_Bins(unsigned width, unsigned height,
    std::size_t commands, std::size_t rows) const noexcept
{
    return state && CanPrepareBins(width, height, commands, rows)
        && !(state->binLayout.count && state->binLayout.width == width && state->binLayout.height == height
            && state->binLayout.count == commands)
        && state->preparationSchedule.Available();
}

ID3D11ShaderResourceView* Dx11SpriteRaster::Render(ID3D11Device& device, ID3D11DeviceContext& context,
    const SpriteRasterInput& input)
{
    RasterFailure failure;
    return Render_Checked(device, context, input, failure);
}

ID3D11ShaderResourceView* Dx11SpriteRaster::Render_Checked(ID3D11Device& device, ID3D11DeviceContext& context,
    const SpriteRasterInput& input, RasterFailure& failure, ColorOutput888* colors, const BloomSettings* bloom)
{
    // A supplied packet belongs to this attempt even if validation, resident
    // reuse or device checks bypass consumption. Never leave it for a retry.
    struct RetireStagedBins {
        RasterBins::Preparation* packet;
        ~RetireStagedBins() { if (packet) packet->Discard(); }
    } retireStaged{input.stagedBins};
    if (colors) {
        colors->view = nullptr;
        colors->uploadedBytes = 0;
        colors->rejectedMode = ~0u;
        // UploadColor already overlays the remaining ESC menu page on the
        // native base. IsValid rejects overlap with the world or kept bar.
        // Never extend the sidebar retention guarantee to an unknown world.
        const auto& keep = input.planes.keepColor;
        const auto& world = input.planes.world;
        const bool sidebar = world.Area() && (keep.left >= world.right || keep.top >= world.bottom ||
            keep.right <= world.left || keep.bottom <= world.top);
        if (keep.Area() && !sidebar)
            colors->status = ColorStatus888::UnsupportedBatch;
        else colors->status = colors->tables.Matches(input.tables) ?
            ColorStatus888::Pending : ColorStatus888::MissingTable;
    }
    if (state) {
        if (state->motion) state->motion->Retire();
        state->light.ready = state->water.ready = state->reflection.ready = false;
        state->visible.ready = false;
        state->bloomVisibility.Reset();
    }
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    FrameCost::Timer phase(FrameCost::RasterPrepare);
#endif
    failure = RasterFailure::None;
    const auto fail = [&](RasterFailure reason) -> ID3D11ShaderResourceView* {
        failure = reason;
        if (colors) colors->status = ColorStatus888::RenderFailed;
        return nullptr;
    };
    UINT warpPixels = 0;
    bool hasAA = false;
    RasterBins::Preparation preparation;
    SceneEffectsUsed effects;
    if (state && state->device.Get() == &device) {
        effects.layout = state->binLayout.Candidate(input);
        effects.schedule = &state->preparationSchedule;
        effects.contacts.swap(state->contacts);
        effects.contacts.clear();
    }
    if (input.planes.color && CanPrepareBins(input.width, input.height, input.commands.size(), input.rows.size()))
        effects.preparation = &preparation;
    bool chrono = false;
    bool orderedRle = false;
    std::vector<OrderedBreak> breaks;
    if (device.GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0
        || context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE) return fail(RasterFailure::UnsupportedDevice);
    if (!IsValid(input, warpPixels, hasAA, chrono, orderedRle, breaks, &effects, colors)) return fail(RasterFailure::InvalidInput);

    ComPtr<ID3D11Device> contextDevice;
    context.GetDevice(contextDevice.GetAddressOf());
    if (contextDevice.Get() != &device) return fail(RasterFailure::ContextMismatch);

    if (!state || state->device.Get() != &device) {
        std::unique_ptr<State> next(new (std::nothrow) State);
        if (!next) return fail(RasterFailure::Allocation);
        if (!next->Initialize(device, context)) return fail(RasterFailure::Initialization);
        state = std::move(next);
    }
    auto& batch = *state;
    batch.contacts.swap(effects.contacts);
    // A failed dispatch may already have modified the output. The revision
    // of the uploaded input planes is not evidence of a completed render.
    if (input.planes.keepColor.Area() &&
        (batch.completedRevision != input.planes.changes.previousRevision ||
            !batch.baseColor.Matches(input.width, input.height))) return fail(RasterFailure::MissingOutput);
    // A 565-only frame, failed dispatch or discarded allocation must
    // not authorize reuse of an older BGRA8 result on a later resume.
    bool retained888 = input.planes.keepColor.Area() && batch.indexedComplete;
    batch.indexedComplete = false;
    batch.completedRevision = 0;
    YR_VXL_ADD(commands,input.commands.size());
    bool atlas = false;
    if (!input.voxels.empty()) {
        atlas = VoxelSettings::Atlas();
        if (atlas) batch.voxels.Begin_Atlas_Scene(16, 600);
    }
    const auto initial = NextProjections(input.voxels, 0);
    if (hasAA && !batch.antialiasShader &&
        !CreateRasterProgram<false>(device, "RasterAntialias", batch.antialiasShader.GetAddressOf()))
        return fail(RasterFailure::Shader);
    if (chrono && !batch.EnsureChrono(context, input.chrono)) return fail(RasterFailure::Chrono);
    if (orderedRle && !batch.orderedRleShader &&
        !CreateRasterProgram<false>(device, "OrderedRLE", batch.orderedRleShader.GetAddressOf()))
        return fail(RasterFailure::Shader);
    const bool specialPass = orderedRle || chrono;
    const bool multi = initial.count != input.voxels.size();
    const bool split = specialPass || warpPixels || hasAA || multi;
    // A split only pays for broad terrain coverage. Keep sparse updates,
    // non-native replays and shader-creation failures on the combined path.
    UINT terrainEnd = 0;
    // Plan a split only if both paths can execute it. Optional color planes
    // may still fail to allocate after the bin and stream ranges are fixed.
    const bool combined888 = colors && colors->status == ColorStatus888::Pending;
    if (input.planes.color && effects.terrainEnd >= 4 &&
        effects.terrainArea >= input.width * input.height / 2u) {
        if (!batch.triedTerrain) {
            batch.triedTerrain = true;
            CreateRasterProgram<false>(device, "RasterizeTerrain", batch.terrainShader.GetAddressOf());
        }
        if (combined888 && !batch.triedIndexedTerrain) {
            batch.triedIndexedTerrain = true;
            CreateRasterProgram<false>(device, "RasterizeTerrain888", batch.indexedTerrain.GetAddressOf());
        }
        if (batch.terrainShader && (!combined888 || batch.indexedTerrain)) terrainEnd = effects.terrainEnd;
    }
    UINT count = static_cast<UINT>(input.commands.size());
    const auto& hud = effects.hud;
    if (effects.hudCount >= 32 && hud.direct >= 32768 &&
        hud.direct * 2 >= std::uint64_t(hud.bounds.right - hud.bounds.left) * (hud.bounds.bottom - hud.bounds.top)) {
        if (!batch.triedHud) {
            batch.triedHud = true;
            CreateRasterProgram<false>(device, "RasterizeHud", batch.hudShader.GetAddressOf());
        }
        if (combined888 && !batch.triedIndexedHud) {
            batch.triedIndexedHud = true;
            CreateRasterProgram<false>(device, "RasterizeHud888", batch.indexedHud.GetAddressOf());
        }
        if (batch.hudShader && (!combined888 || batch.indexedHud)) count -= effects.hudCount;
    }
    const bool reuseBins = effects.layout && !effects.staged;
    auto* record = reuseBins ? nullptr : batch.binLayout.Begin(input.commands.size());
    // Only collect optional motion metadata for a fully mapped native scene.
    // Failure here never cancels its ordinary render. Reuse the ordered bin
    // walk for VXL crops; the last projection window remains resident.
    const auto& world = input.planes.world;
    const auto& keep = input.planes.keepColor;
    State::MotionRaster* sampler{};
    if (input.motion && input.planes.color && !input.planes.pausePixels && !input.planes.pauseArea.Area() &&
        (!keep.Area() || keep.left >= world.right || keep.right <= world.left ||
            keep.top >= world.bottom || keep.bottom <= world.top) &&
        input.motion.hudBegin <= input.commands.size() && input.motion.worldEnd >= terrainEnd &&
        world == ScenePlaneRect{input.motion.left, input.motion.top, input.motion.right, input.motion.bottom} &&
        world.right <= input.width && world.bottom <= input.height) {
        if (!batch.motion) batch.motion.reset(new (std::nothrow) State::MotionRaster);
        if (batch.motion && batch.motion->archive.Begin(multi ? input.voxels.size() : 0)) {
            sampler = batch.motion.get();
            sampler->layout.barriers.Reset(input.width, input.height);
        }
    }
    if (!batch.EnsureInputs(context, input, split, initial, atlas, terrainEnd, count, reuseBins, record, preparation,
            sampler && multi ? &sampler->archive : nullptr))
        return fail(RasterFailure::Inputs);
    if (!batch.EnsureWarpSnapshot(warpPixels)) return fail(RasterFailure::WarpSnapshot);
    if (input.radar && !batch.radar.Prepare(device, context, *input.radar)) return fail(RasterFailure::Radar);

    const auto project = [&](ProjectionRange range) -> ID3D11ShaderResourceView* {
        try {
#ifdef YR_ZEP_BENCHMARK
            VxlBench::StageScope timing(device,context,VxlBench::Stage::Projection);
#endif
            YR_VXL_ADD(projection_ranges,1);
            YR_VXL_ADD(projection_slots,range.count);
            return batch.voxels.Project(device, context, input.voxels.subspan(range.first, range.count),
                effects.boundedVoxelReads ? Dx11VoxelRaster::Reads::CompositeBounds : Dx11VoxelRaster::Reads::FullSlot);
        } catch (const std::bad_alloc&) {
            return nullptr;
        }
    };
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    phase.Next(FrameCost::RasterProjection);
#endif
    auto* projected = initial.count ? project(initial) : nullptr;
    if (!input.voxels.empty() && !projected) return fail(RasterFailure::Projection);

#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    phase.Next(FrameCost::RasterPlanes);
#endif
    ID3D11ShaderResourceView* externalAlpha = nullptr;
    if (input.planes.alphaSource) {
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
        FrameCost::Timer shroudCost(FrameCost::RasterShroud);
#endif
        externalAlpha = input.planes.alphaSource->Resolve(device, context, input.width, input.height);
        if (!externalAlpha) return fail(RasterFailure::Alpha);
    }
    if (!batch.RestoreScene(context, input)) return fail(RasterFailure::Restore);
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    phase.Next(FrameCost::RasterUpload);
#endif
    const auto& stream = input.planes.terrain;
#ifndef YR_MODERN_BUILD
    if (uploadPhaseCheck) uploadPhaseCheck(0);
#elif defined(YR_X64_DX11)
    FrameCost::Timer uploadPart(FrameCost::RasterUploadCommands);
#endif
    auto& streams = batch.uploads.Active();
    RasterUploadTrace::Measure<&RasterUploadTrace::commands>(
        [&] { return streams.commands.Upload(context, input.commands, stream.commandId, stream.commands); });
#ifndef YR_MODERN_BUILD
    if (uploadPhaseCheck) uploadPhaseCheck(1);
#elif defined(YR_X64_DX11)
    uploadPart.Next(FrameCost::RasterUploadRows);
#endif
    const auto unchanged = streams.rowSnapshotId == stream.rowSnapshotId ? stream.snapshotRows :
        streams.rowSnapshotId == stream.previousRowSnapshotId ? stream.matchingRows : 0u;
    RasterUploadTrace::Measure<&RasterUploadTrace::rows>([&] {
        return streams.rows.Upload(context, input.rows, stream.id, stream.rows, (std::min)(unchanged, streams.snapshotRows));
    });
    streams.rowSnapshotId = stream.rowSnapshotId;
    streams.snapshotRows = stream.snapshotRows;
#ifndef YR_MODERN_BUILD
    if (uploadPhaseCheck) uploadPhaseCheck(2);
#elif defined(YR_X64_DX11)
    uploadPart.Next(FrameCost::RasterUploadArt);
#endif
    RasterUploadTrace::Measure<&RasterUploadTrace::images>(
        [&] { return streams.bytes.Upload(context, input.bytes, stream.id, stream.words); });
    RasterUploadTrace::Measure<&RasterUploadTrace::tables>(
        [&] { return streams.tables.Upload(context, input.tables, stream); });
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    uploadPart.Next(FrameCost::RasterUploadBins);
#endif
    if (preparation.Active()) {
        const bool ready = preparation.Resolve(batch.cpuBins, batch.narrowIndices.cpu) ==
            RasterBins::Preparation::Result::Ready;
        batch.preparationSchedule.Finish(ready);
        Trace_Gpu_Path("prepare_bins", ready ? "ready" : "late", input.commands.size());
        if (effects.staged) {
            if (ready) ++RasterBins::stagedCounts.ready;
            else ++RasterBins::stagedCounts.late;
            YR_VXL_ADD(bins_ready, ready);
            YR_VXL_ADD(bins_late, !ready);
            Trace_Gpu_Path("world_geometry", ready ? "ready" : "late", input.commands.size());
        }
#ifndef YR_MODERN_BUILD
        if (binPreparationCheck) binPreparationCheck(ready);
#endif
    }
    ID3D11ShaderResourceView* indexView = nullptr;
    if (reuseBins) {
        batch.binLayout.misses = 0;
        if (!batch.narrowIndices.cpu.empty()) indexView = batch.narrowIndices.gpu.srv.Get();
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
        FrameCost::Add(FrameCost::BinLayoutHits);
        FrameCost::Add(FrameCost::BinUploadBytesSaved, static_cast<unsigned>(
            batch.cpuBins.size() * sizeof(CommandBin) + batch.narrowIndices.cpu.size() * sizeof(std::uint16_t)));
#endif
    } else {
        RasterUploadTrace::Measure<&RasterUploadTrace::bins>([&] {
            const auto size = batch.cpuBins.size() * sizeof(CommandBin);
            UploadBuffer(context, *batch.bins.buffer.Get(), 0, batch.cpuBins.data(), static_cast<UINT>(size));
            indexView = batch.narrow ? batch.narrowIndices.Upload(context) : batch.wideIndices.Upload(context);
            return size + (batch.narrow ? batch.narrowIndices.cpu.size() * sizeof(std::uint16_t) :
                batch.wideIndices.cpu.size() * sizeof(unsigned));
        });
        if (record) batch.binLayout.Commit(input);
    }
#ifndef YR_MODERN_BUILD
    if (uploadPhaseCheck) uploadPhaseCheck(3);
#elif defined(YR_X64_DX11)
    uploadPart.Stop();
#endif

#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
    phase.Next(FrameCost::RasterDispatch);
#endif
    BatchConstants constants{input.width, input.height,
        RoundUpGroups(input.width, BinWidth), static_cast<UINT>(input.bytes.size_bytes()),
        static_cast<UINT>(input.tables.size()),
        input.planes.color ? 1u | (batch.farDepth ? 2u : 0u) | (batch.neutralAlpha ? 4u : 0u) : 0u, 0, 0, {},
        input.planes.color ? 1u : 0u, 0, input.planes.keepColor,
        bloom ? bloom->maxBrightness : bloomSettings.maxBrightness.load(std::memory_order_relaxed), 0, {}};
    const UINT pixels = input.width * input.height;
    constexpr UINT zero[4]{};
    constants.lampDaylight=input.water.daylight;
    // Restrict both reads and writes to a verified, live tactical mapping.
    // Keep the shader-facing buffer exact: a smaller next frame must never
    // expose the unused tail of an older (possibly different player's) view.
    bool admitted = false;
    const auto* render = input.render;
    if (render && render->count && render->worldEnd && render->worldEnd <= input.commands.size() &&
        terrainEnd <= render->worldEnd && !chrono && !input.planes.pausePixels && input.planes.color &&
        !input.planes.pauseArea.Area() && world.right > world.left && world.bottom > world.top &&
        world.right <= input.width && world.bottom <= input.height &&
        render->frame.width == input.width && render->frame.height == input.height &&
        render->frame.left == world.left && render->frame.top == world.top &&
        render->frame.right == world.right && render->frame.bottom == world.bottom) {
        if (!batch.extension) batch.extension.reset(new (std::nothrow) Dx11VisibleWorld);
        admitted = batch.extension && batch.extension->Begin(device, *render);
        // Legacy passes opt into the exact historical 565 composite. New
        // consumers share the high-color prefix and the native precision.
        if (admitted && !(batch.extension->Inputs() & YR_RENDER_SURFACES) &&
            colors && colors->status == ColorStatus888::Pending) colors->status = ColorStatus888::Composite;
    } else if (batch.extension) {
        batch.extension.reset();
        batch.visible = {};
        batch.overlay = {};
    }
    if (effects.sun) {
        const bool growing = batch.sun.capacity < pixels;
        if (!batch.EnsurePlane(batch.sun, pixels, 4)) return fail(RasterFailure::Allocation);
        // Generation zero is invalid. Clear on allocation or before reusing a
        // stamp. All dispatches of this scene share one generation.
        if (growing || batch.sunGeneration == 127) {
            context.ClearUnorderedAccessViewUint(batch.sun.output.Get(), zero);
            batch.sunGeneration = 0;
        }
        constants.nativePlanes |= 128u | (++batch.sunGeneration << 25);
        context.CSSetUnorderedAccessViews(4, 1, batch.sun.output.GetAddressOf(), nullptr);
    }
    const bool waves = input.water.enabled && effects.wet;
    const bool ground = input.water.surface.Ground();
    const bool water = (waves || ground) && batch.EnsurePlane(batch.water, pixels, 4);
    const bool reflection = water && waves && effects.caster && input.water.reflection > 0 &&
        batch.EnsurePlane(batch.reflection, pixels, 4);
    if (water) {
        constants.nativePlanes |= 16u;
        if (ground) constants.nativePlanes |= 64u;
        if (!terrainEnd) context.ClearUnorderedAccessViewUint(batch.water.output.Get(), zero);
        context.CSSetUnorderedAccessViews(3, 1, batch.water.output.GetAddressOf(), nullptr);
    }
    if (reflection) {
        constants.nativePlanes |= 32u;
        // A hull writes packed colors and a contact uses a separate full-frame
        // resolve. Hold just the movers touching those tiles on the native
        // frame, so sparse replay never interprets either as a row scatter.
        if (sampler) {
            for (const auto& c : input.commands) {
                if ((c.Hull_Image() || c.Mobile_Water_Contact()) && !sampler->layout.barriers.Add(c)) {
                    sampler = nullptr;
                    break;
                }
            }
        }
        context.ClearUnorderedAccessViewUint(batch.reflection.output.Get(), zero);
        context.CSSetUnorderedAccessViews(5, 1, batch.reflection.output.GetAddressOf(), nullptr);
    }
    // With no emitters, neutral exposure and no debug overlay the final
    // compositor returns the scene unchanged. Do not publish a previous
    // frame's mask or build the blur pyramid on these frames.
    const bool needLight = bloom
        ? bloom->enabled && (effects.emitters.right || bloom->exposure != 1.f || bloom->debug)
        : bloomSettings.enabled.load(std::memory_order_relaxed) &&
            (effects.emitters.right || bloomSettings.exposure.load(std::memory_order_relaxed) != 1.f ||
                bloomSettings.debug.load(std::memory_order_relaxed));
    const bool emission = needLight && batch.EnsurePlane(batch.light, pixels, 8);
    if (emission) {
        constants.nativePlanes |= 8u;
        // SunLight::Tint ranges from 245 red at dusk to 95 at night. A zero
        // tint is the ungraded scene (including the noon fast path).
        if (input.water.daylight)
            constants.night = std::clamp((245.f - float(input.water.daylight >> 16)) / 150.f, 0.f, 1.f);
        context.ClearUnorderedAccessViewUint(batch.light.output.Get(), zero);
        context.CSSetUnorderedAccessViews(2, 1, batch.light.output.GetAddressOf(), nullptr);
    }

    // Allocate the compatibility targets first. Optional plane failure must
    // never prevent submission of an otherwise complete RGB565 scene.
    if (colors && colors->status == ColorStatus888::Pending) {
        if (chrono && !batch.ValidFrozenColors(input.chrono))
            colors->status = ColorStatus888::MissingTable;
        else if (chrono && !batch.indexedChrono &&
            !CreateRasterProgram<false>(device, "Chrono888", batch.indexedChrono.GetAddressOf()))
            colors->status = ColorStatus888::Shader;
        else if (orderedRle && !batch.indexedOrdered &&
            !CreateRasterProgram<false>(device, "OrderedRLE888", batch.indexedOrdered.GetAddressOf()))
            colors->status = ColorStatus888::Shader;
        else if (hasAA && !batch.indexedAntialias &&
            !CreateRasterProgram<false>(device, "RasterAntialias888", batch.indexedAntialias.GetAddressOf()))
            colors->status = ColorStatus888::Shader;
        else if (warpPixels && !batch.indexedCapture &&
            !CreateRasterProgram<false>(device, "CaptureWarp888", batch.indexedCapture.GetAddressOf()))
            colors->status = ColorStatus888::Shader;
        else batch.PrepareIndexed(context, *colors, pixels, effects.sun, stream, warpPixels,
            chrono ? input.chrono.width * input.chrono.height : 0u, retained888);
    }
    const bool indexed = colors && colors->status == ColorStatus888::Pending;
    if (sampler && multi && !sampler->PrepareArchive(batch, context)) sampler = nullptr;
    if (admitted) {
        const auto flags = batch.extension->Inputs();
        if (batch.overlay.capacity != pixels) batch.overlay = {};
        if (!sampler || render->worldEnd != input.motion.worldEnd ||
            !batch.extension->PrepareReplay(device, *render, pixels, indexed)) sampler = nullptr;
        const auto ensure = [&](bool keep) {
            return batch.visible.Ensure(device, pixels, flags, indexed, keep) &&
                batch.EnsurePlane(batch.overlay, pixels, 4);
        };
        bool allocated = ensure(sampler != nullptr);
        if (!allocated && sampler) {
            // Optional intermediate views must never displace the native pass.
            batch.extension->DropReplay();
            sampler = nullptr;
            allocated = ensure(false);
        }
        if (allocated) {
            constants.worldEnd = render->worldEnd;
            if (sampler && (flags & YR_RENDER_SHADOWED_LIGHT)) constants.nativePlanes |= 65536u;
            constants.nativePlanes |= 256u;
            if (flags & (YR_RENDER_TILE_GEOMETRY | YR_RENDER_SURFACES)) constants.nativePlanes |= 512u;
            if (flags & YR_RENDER_BUILDING_HEIGHT) constants.nativePlanes |= 1024u;
            if (flags & YR_RENDER_LOCAL_LIGHT) constants.nativePlanes |= 2048u;
            if (flags & YR_RENDER_SURFACES) constants.nativePlanes |= 4096u;
            if (flags & YR_RENDER_SHADOWED_LIGHT) constants.nativePlanes |= 8192u;
            if (indexed) constants.nativePlanes |= 16384u;
            if (!terrainEnd) context.ClearUnorderedAccessViewUint(batch.visible.output.Get(), zero);
            if (indexed && retained888) batch.visible.CopyHigh(context, batch.indexedColor.view.Get(), true);
        } else {
            batch.extension->AllocationFailed();
        }
    }
    ID3D11ShaderResourceView* views[] = {
        input.alpha.empty() ? nullptr : batch.alpha.srv.Get(), streams.commands.srv.Get(), streams.rows.srv.Get(),
        input.bytes.empty() ? nullptr : streams.bytes.srv.Get(),
        input.tables.empty() ? nullptr : streams.tables.srv.Get(),
        batch.bins.srv.Get(), indexView, projected,
        input.planes.color ? batch.baseColor.view.Get() : nullptr,
        input.planes.color && !batch.farDepth ? batch.baseDepth.view.Get() : nullptr,
        externalAlpha ? externalAlpha : (input.planes.color && !batch.neutralAlpha ? batch.baseAlpha.view.Get() : nullptr),
        nullptr, nullptr,
        input.radar ? batch.radar.ground.Get() : nullptr, input.radar ? batch.radar.points.srv.Get() : nullptr,
        chrono ? input.chrono.source : nullptr, chrono ? batch.chronoSine.srv.Get() : nullptr,
    };
    if (constants.nativePlanes & 4096u) {
        if (!input.voxels.empty()) {
            try {
                if (!batch.normalCache) batch.normalCache = std::make_unique<Dx11SurfaceNormals>();
                const auto words = batch.normalCache->Build(input.voxels, render->frame.scenario);
                if (!words.empty() && batch.normalStream.Ensure(device, UINT(words.size()), 4)) {
                    UploadBuffer(context, *batch.normalStream.buffer.Get(), 0, words.data(), UINT(words.size_bytes()));
                    context.CSSetShaderResources(20, 1, batch.normalStream.srv.GetAddressOf());
                    constants.nativePlanes |= 32768u;
                }
            } catch (const std::bad_alloc&) {
                batch.normalCache.reset(); // A missing normal is always neutral.
            }
        }
    } else if (batch.normalCache) {
        batch.normalCache.reset();
        batch.normalStream = {};
    }
    if (emission) batch.bloomVisibility = views[10];
    context.CSSetConstantBuffers(0, 1, batch.constants.GetAddressOf());
    context.CSSetShaderResources(0, ARRAYSIZE(views), views);
    context.CSSetUnorderedAccessViews(0, 1, batch.colorDepthView.GetAddressOf(), nullptr);
    if (constants.worldEnd) context.CSSetUnorderedAccessViews(7, 1, batch.visible.output.GetAddressOf(), nullptr);

    ID3D11UnorderedAccessView* nullUav = nullptr;
    ID3D11ShaderResourceView* nullView = nullptr;
    const RECT full{0, 0, static_cast<LONG>(input.width), static_cast<LONG>(input.height)};
    const State::TerrainKey key{stream.id, stream.commandId, input.width, input.height, terrainEnd,
        constants.nativePlanes & (16u | 64u | 256u | 512u), stream.rows, stream.words, stream.tables, indexed};
    auto* history = batch.SelectTerrain(input, key, constants);
#ifndef YR_MODERN_BUILD
    if (terrainHistoryCheck) {
        unsigned dirty = 0;
        for (auto word : constants.terrainDirty) dirty += std::popcount(word);
        terrainHistoryCheck(constants.terrainReuse, dirty, batch.terrainBytesUsed);
    }
#endif
    if (indexed) {
        constants.initializeScene = retained888 ? 3u : 1u;
        context.CSSetShaderResources(17, 1, batch.indexedTables.srv.GetAddressOf());
        if (!constants.worldEnd) context.CSSetUnorderedAccessViews(7, 1, batch.indexedColor.output.GetAddressOf(), nullptr);
    }
    if (terrainEnd) {
        if (history) {
            constants.terrainRows = stream.rows;
            constants.terrainBytes = stream.words * 4u;
            constants.terrainTables = stream.tables;
            context.CSSetUnorderedAccessViews(6, 1, history->plane.output.GetAddressOf(), nullptr);
            if (history->geometry.capacity)
                context.CSSetUnorderedAccessViews(1, 1, history->geometry.output.GetAddressOf(), nullptr);
            YR_VXL_ADD(terrain_replays, constants.terrainReuse >= 2u ? 1 : 0);
        }
        constants.commandEnd = terrainEnd;
        context.CSSetShader(indexed ? batch.indexedTerrain.Get() : batch.terrainShader.Get(), nullptr, 0);
        context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &constants, 0, 0);
#ifdef YR_ZEP_BENCHMARK
        VxlBench::StageScope timing(device,context,VxlBench::Stage::Terrain);
#endif
#ifndef YR_MODERN_BUILD
        if (spanCheck) spanCheck(2); // Dedicated TMP prefix.
#endif
        YR_VXL_ADD(terrain_dispatch,1);
        YR_VXL_ADD(terrain_draws,terrainEnd);
        context.Dispatch(constants.binsX, RoundUpGroups(input.height, GroupHeight), 1);
        if (history) {
            context.CSSetUnorderedAccessViews(6, 1, &nullUav, nullptr);
            if (history->geometry.capacity) context.CSSetUnorderedAccessViews(1, 1, &nullUav, nullptr);
        }
        constants.initializeScene = 0;
    }
    const auto ordinary = [&](UINT first, UINT last, const RasterWork& work) {
        if (first == last && !constants.initializeScene) return;
        const RECT& area = constants.initializeScene ? full : work.bounds;
        const bool fine = work.Fine(area);
        auto& tried = indexed ? batch.triedIndexedFine : batch.triedFineShader;
        auto& fineShader = indexed ? batch.indexedFine : batch.fineShader;
        if (fine && !tried) {
            tried = true;
            CreateRasterProgram<false>(device, indexed ? "RasterizeFine888" : "RasterizeFine", fineShader.GetAddressOf());
        }
        const bool useFine = fine && fineShader;
#ifndef YR_MODERN_BUILD
        if (spanCheck) spanCheck(useFine ? FineSpan : BinWidth);
#endif
        context.CSSetShader(useFine ? fineShader.Get() :
            (indexed ? batch.indexedShader.Get() : batch.shader.Get()), nullptr, 0);
        const UINT groupPixels = GroupWidth * (useFine ? FineSpan : BinWidth);
        const UINT groupX = area.left / groupPixels;
        const UINT groupY = area.top / GroupHeight;
        constants.commandBegin = first;
        constants.commandEnd = last;
        constants.threadOrigin[0] = groupX * GroupWidth;
        constants.threadOrigin[1] = groupY * GroupHeight;
        context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &constants, 0, 0);
#ifdef YR_ZEP_BENCHMARK
        const bool resolve = last == first + 1 && (Is_Warp(input.commands[first].mode) ||
            Is_Scene_Effect(input.commands[first].mode));
        VxlBench::StageScope timing(device, context, resolve ? VxlBench::Stage::Resolve : VxlBench::Stage::Raster);
#endif
        YR_VXL_ADD(raster_dispatch,1);
        context.Dispatch(RoundUpGroups(area.right, groupPixels) - groupX,
            RoundUpGroups(area.bottom, GroupHeight) - groupY, 1);
        constants.initializeScene = 0;
    };
    const auto dispatch = [&](UINT first, UINT last, const SceneWork& work) {
        const auto& run = work.best;
        if (!run.end) return ordinary(first, last, work);
        auto& passes = batch.dense[indexed];
        auto& pass = run.blends ? passes.blends : run.interleaved ? passes.mixed :
            run.sprites ? passes.sprites : passes.vehicles;
        if (!pass.tried) {
            pass.tried = true;
            const char* name = run.blends ? (indexed ? "RasterizeBlends888" : "RasterizeBlends") :
                run.interleaved ? (indexed ? "RasterizeMixed888" : "RasterizeMixed") :
                run.sprites ? (indexed ? "RasterizeSprites888" : "RasterizeSprites") :
                (indexed ? "RasterizeVehicles888" : "RasterizeVehicles");
            CreateRasterProgram<false>(device, name, pass.shader.GetAddressOf());
        }
        if (!pass.shader) return ordinary(first, last, work);
        ordinary(first, run.begin, run.head);
        const RECT& area = run.area.bounds;
        const bool spans = run.sprites || run.interleaved;
        const UINT threads = spans ? GroupWidth : BinWidth;
        const UINT pixelsPerGroup = spans ? FineSpan * threads : threads;
        const UINT gx = area.left / pixelsPerGroup, gy = area.top / 8u;
        constants.commandBegin = run.begin;
        constants.commandEnd = run.end;
        constants.threadOrigin[0] = gx * threads;
        constants.threadOrigin[1] = gy * 8u;
        context.CSSetShader(pass.shader.Get(), nullptr, 0);
        context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &constants, 0, 0);
#ifndef YR_MODERN_BUILD
        if (spanCheck) spanCheck(run.blends ? 6u : run.interleaved ? 3u : run.sprites ? 0u : 1u);
#endif
        if (run.sprites) {
            YR_VXL_ADD(shp_dispatch,1);
            YR_VXL_ADD(shp_draws,run.end-run.begin);
        } else {
            YR_VXL_ADD(dense_dispatch,1);
            YR_VXL_ADD(dense_draws,run.end-run.begin);
            YR_VXL_ADD(interleaved_draws,run.interleaved);
        }
        {
#ifdef YR_ZEP_BENCHMARK
            VxlBench::StageScope timing(device, context,
                run.sprites ? VxlBench::Stage::Sprites : VxlBench::Stage::Vehicles);
#endif
            context.Dispatch(RoundUpGroups(area.right, pixelsPerGroup) - gx, RoundUpGroups(area.bottom, 8u) - gy, 1);
        }
        ordinary(run.end, last, work.tail);
    };
    bool complete = true;
    // The terrain pass released its history UAV at slot 6.
    if (indexed && effects.sun)
        context.CSSetUnorderedAccessViews(6, 1, batch.indexedOriginal.output.GetAddressOf(), nullptr);
    if (!split) {
        dispatch(terrainEnd, count, batch.trailing);
    } else {
        UINT first = terrainEnd;
        auto cut = breaks.begin();
        UINT residentSlots = initial.count;
        unsigned window = 0;
        for (const auto& pass : batch.passes) {
            const UINT i = pass.command;
            const auto& command = input.commands[i];
            dispatch(first, i, pass.preceding);
            if (pass.projections.count) {
                YR_VXL_ADD(atlas_splits,1);
                if (sampler) sampler->Preserve(batch, context, constants, window++, residentSlots);
                residentSlots = pass.projections.count;
                // Retain the scene UAV contents, unbind the old atlas before
                // projecting into it and restore the scene bindings Project uses.
                context.CSSetShaderResources(7, 1, &nullView);
                context.CSSetUnorderedAccessViews(0, 1, &nullUav, nullptr);
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
                phase.Next(FrameCost::RasterProjection);
#endif
                views[7] = project(pass.projections);
#if defined(YR_MODERN_BUILD) && defined(YR_X64_DX11)
                phase.Next(FrameCost::RasterDispatch);
#endif
                if (!views[7]) {
                    complete = false;
                    break;
                }
                constants.voxelBase = pass.projections.first;
                context.CSSetConstantBuffers(0, 1, batch.constants.GetAddressOf());
                // Atlas blocks alias the sprite rows, bytes, tables, bins
                // and base planes. Restore the complete scene after a split.
                context.CSSetShaderResources(0, ARRAYSIZE(views), views);
                if (indexed) context.CSSetShaderResources(17, 1, batch.indexedTables.srv.GetAddressOf());
                context.CSSetUnorderedAccessViews(0, 1, batch.colorDepthView.GetAddressOf(), nullptr);
                first = i;
                continue;
            }
            // All remaining split passes own a closed screen footprint.
            // Intersect it with a swept actor only at the first sample.
            if (sampler && !sampler->layout.barriers.Add(command)) sampler = nullptr;
            if (command.Ordered_RLE()) {
                YR_VXL_ADD(rle_splits,1);
                constants.commandBegin = i;
                UINT rows = command.height;
                const bool carry = cut != breaks.end() && cut->command == i && !Is_Warp(command.mode)
                    && input.rows[command.firstRow + rows - 1].firstColumn;
                if (command.Cropped_RLE()) {
                    OrderedRleCrop crop;
                    std::memcpy(&crop, input.bytes.data() + command.Crop_Word(), sizeof(crop));
                    rows += crop.top;
                    // At most 16,384 groups under the retained stream bound.
                    // All following row segments reuse these same slots.
                    constants.threadOrigin[0] = (command.Crop_Word() + 4) * 4;
                    constants.threadOrigin[1] = crop.Hidden(command);
                    context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &constants, 0, 0);
                    context.CSSetUnorderedAccessViews(1, 1, batch.warpOutput.GetAddressOf(), nullptr);
                    context.CSSetShader(batch.warpShader.Get(), nullptr, 0);
                    YR_VXL_ADD(effect_dispatch,1);
                    context.Dispatch(RoundUpGroups(constants.threadOrigin[1], GroupWidth * GroupHeight), 1, 1);
                } else if (carry) {
                    context.CSSetUnorderedAccessViews(1, 1, batch.warpOutput.GetAddressOf(), nullptr);
                }
                context.CSSetShader(indexed ? batch.indexedOrdered.Get() : batch.orderedRleShader.Get(), nullptr, 0);
                for (UINT y = 0; y < rows;) {
                    constants.threadOrigin[0] = y;
                    y = cut != breaks.end() && cut->command == i ? (cut++)->row : rows;
                    constants.threadOrigin[1] = y;
                    context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &constants, 0, 0);
                    YR_VXL_ADD(effect_dispatch,1);
                    context.Dispatch(1, 1, 1);
                }
                if (command.Cropped_RLE() || carry) context.CSSetUnorderedAccessViews(1, 1, &nullUav, nullptr);
                first = i + 1;
                continue;
            }
            if (command.mode == SceneRasterMode::DepthAntialiasLine) {
                YR_VXL_ADD(aa_splits,1);
                const auto& slope = input.rows[command.firstRow];
                const bool doubled = slope.firstColumn > slope.pixelCount &&
                    std::abs(slope.baseZ) > slope.leadSkip;
                constants.commandBegin = i;
                context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &constants, 0, 0);
                context.CSSetShader(indexed ? batch.indexedAntialias.Get() : batch.antialiasShader.Get(), nullptr, 0);
                YR_VXL_ADD(effect_dispatch,1);
                context.Dispatch(doubled ? 1u : RoundUpGroups(slope.leadSkip, 64), 1, 1);
                first = i + 1;
                continue;
            }
            if (command.mode == SceneRasterMode::Chrono) {
                YR_VXL_ADD(chrono_splits,1);
                constants.commandBegin = i;
                context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &constants, 0, 0);
                if (indexed) context.CSSetShaderResources(19, 1, &input.chrono.rgb888);
                context.CSSetShader(indexed ? batch.indexedChrono.Get() : batch.chronoShader.Get(), nullptr, 0);
                YR_VXL_ADD(effect_dispatch,1);
                context.Dispatch(RoundUpGroups(command.width, GroupWidth), RoundUpGroups(command.height, GroupHeight), 1);
                if (indexed) context.CSSetShaderResources(19, 1, &nullView);
                first = i + 1;
                continue;
            }
            YR_VXL_ADD(warp_splits,1);
            // A Warp samples the scene after its predecessors. Because the
            // legacy walk is forward and every sample is at or after the
            // current pixel, all those values can be captured before it writes.
            constants.commandBegin = i;
            context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &constants, 0, 0);
            context.CSSetUnorderedAccessViews(0, 1, &nullUav, nullptr);
            context.CSSetShaderResources(12, 1, batch.sceneView.GetAddressOf());
            context.CSSetUnorderedAccessViews(1, 1, batch.warpOutput.GetAddressOf(), nullptr);
            if (indexed) context.CSSetUnorderedAccessViews(0, 1, batch.indexedWarp.output.GetAddressOf(), nullptr);
            context.CSSetShader(indexed ? batch.indexedCapture.Get() : batch.warpShader.Get(), nullptr, 0);
            YR_VXL_ADD(effect_dispatch,1);
            {
#ifdef YR_ZEP_BENCHMARK
                VxlBench::StageScope timing(device, context, VxlBench::Stage::Capture);
#endif
                context.Dispatch(RoundUpGroups(command.width, GroupWidth), RoundUpGroups(command.height, GroupHeight), 1);
            }
            context.CSSetUnorderedAccessViews(1, 1, &nullUav, nullptr);
            context.CSSetShaderResources(12, 1, &nullView);
            if (indexed) {
                context.CSSetUnorderedAccessViews(0, 1, &nullUav, nullptr);
                context.CSSetShaderResources(18, 1, batch.indexedWarp.view.GetAddressOf());
            }
            context.CSSetShaderResources(11, 1, batch.warpInput.GetAddressOf());
            context.CSSetUnorderedAccessViews(0, 1, batch.colorDepthView.GetAddressOf(), nullptr);
            ordinary(i, i + 1, RasterWork{CommandRect(command)});
            context.CSSetShaderResources(11, 1, &nullView);
            if (indexed) context.CSSetShaderResources(18, 1, &nullView);
            first = i + 1;
        }
        if (complete) dispatch(first, count, batch.trailing);
    }
    if (complete && count < input.commands.size()) {
        const auto& area = hud.bounds;
        const UINT gx = area.left / BinWidth, gy = area.top / GroupHeight;
        constants.commandBegin = count;
        constants.commandEnd = static_cast<UINT>(input.commands.size());
        constants.threadOrigin[0] = gx * BinWidth;
        constants.threadOrigin[1] = gy * GroupHeight;
        context.CSSetShader(indexed ? batch.indexedHud.Get() : batch.hudShader.Get(), nullptr, 0);
        context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &constants, 0, 0);
#ifndef YR_MODERN_BUILD
        if (spanCheck) spanCheck(5); // Terminal indexed HUD.
#endif
#ifdef YR_ZEP_BENCHMARK
        VxlBench::StageScope timing(device, context, VxlBench::Stage::Hud);
#endif
        YR_VXL_ADD(hud_dispatch,1);
        YR_VXL_ADD(hud_draws,effects.hudCount);
        context.Dispatch(RoundUpGroups(area.right, BinWidth) - gx, RoundUpGroups(area.bottom, GroupHeight) - gy, 1);
    }

    // No full-screen search or readback. Dispatch only on wet frames with
    // mobile casters, after depth, CPU materialization, foreground and HUD.
    if (complete && reflection && !batch.contacts.empty()) {
        if (!batch.contactShader)
            CreateRasterProgram<false>(device, "ProjectWaterContacts", batch.contactShader.GetAddressOf());
        const UINT total = UINT(batch.contacts.size());
        if (batch.contactShader && batch.contactBuffer.Ensure(device, total, sizeof(WaterContact))) {
            UploadBuffer(context, *batch.contactBuffer.buffer.Get(), 0, batch.contacts.data(), total * sizeof(WaterContact));
            context.CSSetShaderResources(21, 1, batch.contactBuffer.srv.GetAddressOf());
            context.CSSetShader(batch.contactShader.Get(), nullptr, 0);
            for (UINT first = 0; first < total;) {
                const UINT groups = (std::min)(total - first, UINT(D3D11_CS_DISPATCH_MAX_THREAD_GROUPS_PER_DIMENSION));
                constants.commandBegin = first;
                context.UpdateSubresource(batch.constants.Get(), 0, nullptr, &constants, 0, 0);
                context.Dispatch(groups, 1, 1);
                first += groups;
            }
            context.CSSetShaderResources(21, 1, &nullView);
        }
    }
    if (indexed) {
        context.CSSetUnorderedAccessViews(7, 1, &nullUav, nullptr);
        if (effects.sun) context.CSSetUnorderedAccessViews(6, 1, &nullUav, nullptr);
        context.CSSetShaderResources(17, 1, &nullView);
    }
    ID3D11ShaderResourceView* nullViews[ARRAYSIZE(views)]{};
    ID3D11Buffer* nullBuffer = nullptr;
    context.CSSetUnorderedAccessViews(0, 1, &nullUav, nullptr);
    context.CSSetUnorderedAccessViews(2, 1, &nullUav, nullptr);
    if (water) context.CSSetUnorderedAccessViews(3, 1, &nullUav, nullptr);
    if (effects.sun) context.CSSetUnorderedAccessViews(4, 1, &nullUav, nullptr);
    if (reflection) context.CSSetUnorderedAccessViews(5, 1, &nullUav, nullptr);
    if (constants.worldEnd) context.CSSetUnorderedAccessViews(7, 1, &nullUav, nullptr);
    if (constants.nativePlanes & 32768u) context.CSSetShaderResources(20, 1, &nullView);
    context.CSSetShaderResources(0, ARRAYSIZE(nullViews), nullViews);
    context.CSSetConstantBuffers(0, 1, &nullBuffer);
    context.CSSetShader(nullptr, nullptr, 0);
    // Take references before Submitted can discard a spare upload slot.
    // Motion alone assigns the otherwise unused TMP table-count constant to
    // the final atlas size. Earlier windows use the compact palette indices.
    if (sampler && complete) {
        auto& capture = *sampler;
        capture.source = input.motion;
        capture.immediate = &context;
        capture.base = constants;
        // Compact pages contain only the four raw light words. The private
        // full-frame copy also has two extra words for the traced pair.
        capture.base.nativePlanes &= ~65536u;
        capture.base.keepColor = {};
        capture.base.commandBegin = 0;
        capture.base.voxelBase = capture.archive.resident;
        capture.base.terrainTables = capture.archive.count ? capture.archive.count : UINT_MAX;
        capture.base.threadOrigin[0] = capture.base.threadOrigin[1] = 0;
        capture.base.commandEnd = unsigned(input.commands.size());
        capture.base.initializeScene = 1;
        capture.indexed = indexed;
        static_assert(ARRAYSIZE(views) == 17);
        for (unsigned i = 0; i != ARRAYSIZE(views); ++i) capture.resources[i] = views[i];
        if (indexed) capture.resources[17] = batch.indexedTables.srv;
        if (constants.nativePlanes & 32768u) capture.resources[20] = batch.normalStream.srv;
    }
    batch.uploads.Submitted(device, context);

    if (complete && constants.worldEnd) {
        auto* native888 = indexed ? batch.indexedColor.view.Get() : nullptr;
        if (indexed) batch.visible.CopyHigh(context, native888, false);
        batch.visible.ready = batch.extension->Execute(context, *render, batch.sceneView.Get(),
            batch.visible, native888, batch.overlay.view.Get(), batch.overlay.output.Get());
    }
    if (FAILED(device.GetDeviceRemovedReason())) {
        if (batch.motion) batch.motion->Retire();
        batch.visible.ready = false;
        return fail(RasterFailure::DeviceRemoved);
    }
    if (!complete) return fail(RasterFailure::Projection);
    batch.emitters = effects.emitters;
    batch.light.ready = emission;
    batch.water.ready = water;
    batch.hasWaves = waves;
    batch.reflection.ready = reflection;
    if (indexed) {
        batch.indexedComplete = input.planes.color != nullptr;
        colors->view = batch.indexedColor.view.Get();
        colors->status = ColorStatus888::Ready;
    }
    if (input.planes.color) batch.completedRevision = input.planes.changes.revision;
    return batch.sceneView.Get();
}

} // namespace YR::Display
