// SPDX-License-Identifier: GPL-3.0-or-later
#include "vxl_benchmark.h"
#include "voxel_bake.h"
#include "voxel_pose.h"
#include <string>
#include "dx11_voxel_raster.h"
#include "raster_program.h"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <bit>
#include <cstring>
#include <list>
#include <new>
#include <unordered_map>
#include <utility>

namespace YR::Display {
namespace {

using Microsoft::WRL::ComPtr;

constexpr unsigned paletteSize = 32 * 256;
constexpr unsigned normalsSize = 256;
constexpr unsigned lightingBytes = normalsSize + paletteSize;
constexpr unsigned atlasEnd = lightingBytes + sizeof(voxelLightNormals);
static_assert(lightingBytes == 8448);
constexpr unsigned maxRawBytes = 32 * 1024 * 1024;
static_assert(maxRawBytes <= Dx11VoxelRaster::MaxResidentModelBytes);

constexpr unsigned AlignRawBytes(unsigned bytes)
{
    return (bytes + 3u) & ~3u;
}

using ModelSample = std::array<std::uint32_t, 4>;

ModelSample SampleModel(std::span<const std::uint8_t> bytes)
{
    ModelSample sample{};
    const auto wordBytes = (std::min)(bytes.size(), sizeof(sample[0]));
    const auto last = bytes.size() - wordBytes;
    for (unsigned i = 0; i < sample.size(); ++i) {
        std::memcpy(&sample[i], bytes.data() + last * i / (sample.size() - 1), wordBytes);
    }
    return sample;
}

#ifndef YR_PRECOMPILED_RASTER
constexpr char lightingShader[] = R"(
ByteAddressBuffer lightingTables : register(t1);
uint Byte(ByteAddressBuffer data, uint offset) {
    return (data.Load(offset & ~3u) >> ((offset & 3u) * 8)) & 255u;
}

uint ShadeIndex(uint color, uint normal, uint shade, uint normalOffset, float3 incident, float4 gloss) {
    uint base = Byte(lightingTables, 256u + shade * 256u + color);
    [branch] if (normalOffset != 0u && base != 0u) {
        float3 n = asfloat(lightingTables.Load3(normalOffset + normal * 12u));
        float spec = saturate(dot(n, gloss.xyz));
        spec *= spec;
        spec *= spec;
        spec *= spec;
        uint extra = uint(clamp(min(dot(n, incident), 8.0) + spec*spec*gloss.w*9.0 + 0.5, 0.0, 12.0));
        uint lit = Byte(lightingTables, 256u + min(31u, shade + extra) * 256u + color);
        // The original palette controls silhouette coverage and shadow exclusion.
        if (lit != 0u) return lit;
    }
    return base;
}

)";
constexpr char shader[] = R"(
cbuffer Projection : register(b0) {
    uint xCount, yCount, zCount, byteCount;
    uint startTable, endTable, columnData, slot;
    uint origin, stepX, stepY, stepZ;
    int startIndex, strideX, strideY;
    uint flags;
    uint4 crop;
    float3 incident;
    uint normalOffset;
    float4 gloss;
};

ByteAddressBuffer packed : register(t0);
RWStructuredBuffer<uint> projected : register(u0);

uint LitIndex(uint color, uint normal) {
    return ShadeIndex(color, normal, min(Byte(lightingTables, normal), 31u), normalOffset, incident, gloss);
}

uint ModelWord(ByteAddressBuffer model, uint offset) {
    uint aligned = offset & ~3u;
    uint shift = (offset & 3u) * 8;
    uint low = model.Load(aligned);
    if (shift == 0) return low;
    return (low >> shift) | (model.Load(aligned + 4) << (32 - shift));
}

uint Word(uint offset) { return ModelWord(packed, offset); }

// An ordered depth bake stores the winning color, normal, 1-based layer
// and Z. Each pixel can now be shaded independently, even at x=255.
struct DepthLight {
    float3 direction;
    uint offset;
    float4 highlight;
};
cbuffer DepthLights : register(b1) {
    uint planeOffset, planeSlot, planeLit, planeReserved;
    DepthLight lights[64];
};
[numthreads(64, 1, 1)]
void ResolveDepth(uint pixel : SV_DispatchThreadID) {
    uint sampleValue = packed.Load(planeOffset + 4u * pixel);
    uint color = sampleValue & 255u;
    uint layer = (sampleValue >> 16) & 255u;
    if (planeLit && layer) {
        DepthLight l = lights[layer - 1u];
        if (l.offset != 0xffffffffu) {
            uint normal = (sampleValue >> 8) & 255u;
            color = ShadeIndex(color, normal, min(Byte(lightingTables, normal), 31u),
                               l.offset, l.direction, l.highlight);
        }
    }
    projected[planeSlot * 65536u + pixel] = ((sampleValue >> 16) & 0xff00u) | color;
}

// The legacy span skip multiplies the two 16-bit components independently.
// The additions between runs, columns and rows carry from X into Y.
uint SkipStep(uint count, uint dz) {
    return (((dz >> 16) * count) << 16) | (((dz & 65535u) * count) & 65535u);
}

// Each column writes its own masks. Row owners consume set bits in
// column/run order. UseBuffer can lower a neighbor's Z, so a per-pixel
// max is incorrect. A write at x=255 may cross rows: serialize only
// that tile, retaining the same ordered GPU events.
groupshared uint events[2048];
groupshared uint rowBits[4096];
groupshared uint lengths[64];
groupshared uint crossesRow;

void ApplyDepth(uint eventValue) {
    uint pixel = eventValue >> 16;
    uint address = slot * 65536u + pixel;
    uint value = eventValue & 65535u;
    if ((value >> 8) > (projected[address] >> 8)) {
        projected[address] = value;
        if (pixel < 65535u) projected[address + 1] = value;
    }
}

void DecodeDepth(uint lane, uint firstWord, uint worker) {
    bool reverse = (flags & 1u) != 0;
    uint voxelBytes = (flags & 128u) ? 1u : 2u;
    uint3 delta = uint3(stepZ, stepZ >> 16, crop.w);
    uint stored = 0;
    uint y = lane / xCount;
    uint x = lane % xCount;
    uint column = uint(startIndex + int(x) * strideX + int(y) * strideY);
    int first = asint(Word(startTable + 4 * column));
    int last = asint(Word(endTable + 4 * column));
    if (first < 0 || last < first || uint(last) >= byteCount - columnData) return;
    uint cursor = columnData + uint(reverse ? last : first);
    uint bytesLeft = uint(last - first + 1);
    uint depthLeft = zCount;
    uint3 pos = uint3(origin, origin >> 16, crop.x)
        + x * uint3(stepX, stepX >> 16, crop.y) + y * uint3(stepY, stepY >> 16, crop.z);
    [loop] while (bytesLeft >= 3 && depthLeft > 0) {
        uint count = Byte(packed, cursor + (reverse ? 0u : 1u));
        uint runBytes = count * voxelBytes + 3;
        if (runBytes > bytesLeft) break;
        uint skip = Byte(packed, reverse ? cursor - runBytes + 1 : cursor);
        if (skip + count > depthLeft || skip + count == 0) break;
        if (!reverse) pos += delta * skip;
        [loop] for (uint i = 0; i < count; ++i) {
            uint3 xyz = (pos >> 8) & 255u;
            uint pixel = xyz.y * 256u + xyz.x;
            uint source = reverse ? cursor - (i + 1) * voxelBytes : cursor + 2 + i * voxelBytes;
            uint color = Byte(packed, source);
            if ((flags & 2u) != 0) {
                color = LitIndex(color, Byte(packed, source + 1));
            }
            events[firstWord * 32u + stored] = (pixel << 16) | (xyz.z << 8) | color;
            uint word = firstWord + (stored >> 5);
            rowBits[word * 64u + (xyz.y & 63u)] |= 1u << (stored & 31u);
            if (xyz.x == 255u) InterlockedOr(crossesRow, 1u);
            ++stored;
            pos += delta;
        }
        if (reverse) pos += delta * skip;
        cursor = reverse ? cursor - runBytes : cursor + runBytes;
        bytesLeft -= runBytes;
        depthLeft -= skip + count;
    }
    lengths[worker] = stored;
}

[numthreads(64, 1, 1)]
void ProjectDepth(uint worker : SV_GroupIndex) {
    uint firstLane = flags >> 8;
    uint endLane = min(xCount * yCount, firstLane + 512u);
    uint words = (zCount + 31u) / 32u;
    uint columns = 64u / words;
    [loop] for (uint start = firstLane; start < endLane; start += columns) {
        uint active = min(columns, endLane - start);
        if (worker == 0u) crossesRow = 0u;
        lengths[worker] = 0;
        [loop] for (uint k = 0; k < active * words; ++k) rowBits[k * 64u + worker] = 0;
        GroupMemoryBarrierWithGroupSync();
        if (worker < active) DecodeDepth(start + worker, worker * words, worker);
        GroupMemoryBarrierWithGroupSync();
        if (crossesRow) {
            if (worker == 0u) {
                [loop] for (uint col = 0; col < active; ++col)
                    [loop] for (uint j = 0; j < lengths[col]; ++j)
                        ApplyDepth(events[col * words * 32u + j]);
            }
        } else {
            [loop] for (uint word = 0; word < active * words; ++word) {
                uint bits = rowBits[word * 64u + worker];
                [loop] while (bits != 0u) {
                    ApplyDepth(events[word * 32u + firstbitlow(bits)]);
                    bits &= bits - 1u;
                }
            }
        }
        AllMemoryBarrierWithGroupSync();
    }
}

struct ColumnParams {
    uint xCount, yCount, zCount, byteCount;
    uint startTable, endTable, columnData, slot;
    uint origin, stepX, stepY, stepZ;
    int startIndex, strideX, strideY;
    uint flags;
    uint4 crop;
    float3 incident;
    uint normalOffset;
    float4 gloss;
};

struct ColumnJob {
    ColumnParams params;
    uint4 shades[16];
};
cbuffer ColumnBatch : register(b3) { ColumnJob grouped[4]; };
ByteAddressBuffer models[4] : register(t2);

// The single-model shader specializes job 4 away. Grouped jobs use
// disjoint output crops and independent transforms and normal tables.
void ProjectColumns(uint lane, ByteAddressBuffer model, ColumnParams p, uint job) {
    if (lane >= p.xCount * p.yCount) return;
    uint y = lane / p.xCount;
    uint x = lane % p.xCount;
    uint column = uint(p.startIndex + int(x) * p.strideX + int(y) * p.strideY);
    int first = asint(ModelWord(model, p.startTable + 4 * column));
    int last = asint(ModelWord(model, p.endTable + 4 * column));
    if (first < 0 || last < first || uint(last) >= p.byteCount - p.columnData) return;

    bool reverse = (p.flags & 1u) != 0;
    uint voxelBytes = (p.flags & 128u) ? 1u : 2u;
    uint cursor = p.columnData + uint(reverse ? last : first);
    uint bytesLeft = uint(last - first + 1);
    uint depthLeft = p.zCount;
    uint position = p.origin + x * p.stepX + y * p.stepY;
    uint order = (p.flags >> 8) + lane * p.zCount + 1;
    while (bytesLeft >= 3 && depthLeft > 0) {
        uint count = Byte(model, cursor + (reverse ? 0u : 1u));
        uint runBytes = count * voxelBytes + 3;
        if (runBytes > bytesLeft) break;
        uint skip = Byte(model, reverse ? cursor - runBytes + 1 : cursor);
        if (skip + count > depthLeft) break;
        if (!reverse && skip < p.zCount) position += SkipStep(skip, p.stepZ);

        for (uint index = 0; index < count; ++index) {
            uint source = reverse ? cursor - (index + 1) * voxelBytes : cursor + 2 + index * voxelBytes;
            uint color = Byte(model, source);
            if ((p.flags & 2u) != 0) {
                uint normal = Byte(model, source + 1);
                if (job == 4u) {
                    color = LitIndex(color, normal);
                } else {
                    uint word = grouped[job].shades[normal / 16u][normal / 4u % 4u];
                    uint shade = (word >> (8u * (normal % 4u))) & 255u;
                    color = ShadeIndex(color, normal, min(shade, 31u), p.normalOffset, p.incident, p.gloss);
                }
            }
            uint2 xy = uint2((position >> 8) & 255u, position >> 24);
            uint orderedColor = (order++ << 8) | color;
            position += p.stepZ;
            if ((p.flags & 4u) != 0 && any(xy - p.crop.xy >= p.crop.zw)) continue;
            // One packed atomic preserves the original last writer when columns
            // project over the same pixel. Zero is also a possible palette index.
            // Cropped batch misses share one plane. In this mode slot is
            // the first texel of this crop, not a full plane number.
            uint at = (p.flags & 32u) ? p.slot + (xy.y - p.crop.y) * p.crop.z + (xy.x - p.crop.x)
                                    : p.slot * 65536u + xy.y * 256u + xy.x;
            InterlockedMax(projected[at], orderedColor);
        }
        if (reverse && skip < p.zCount) position += SkipStep(skip, p.stepZ);
        cursor = reverse ? cursor - runBytes : cursor + runBytes;
        bytesLeft -= runBytes;
        depthLeft -= skip + count;
    }
}

[numthreads(64, 1, 1)]
void ProjectGroup(uint3 id : SV_DispatchThreadID) {
    // SM5 needs literal resource indices. The choice is uniform per group.
    [branch] if (id.y == 0) ProjectColumns(id.x, models[0], grouped[0].params, 0);
    else if (id.y == 1) ProjectColumns(id.x, models[1], grouped[1].params, 1);
    else if (id.y == 2) ProjectColumns(id.x, models[2], grouped[2].params, 2);
    else ProjectColumns(id.x, models[3], grouped[3].params, 3);
}

[numthreads(64, 1, 1)]
void Project(uint3 dispatch : SV_DispatchThreadID) {
    uint lane = dispatch.x;
    if ((flags & 16u) != 0) {
        if (lane >= xCount * yCount || Word(4 * lane) == 0xffffffffu) return;
        uint2 cell = uint2(lane % xCount, lane / xCount);
        // Two independent wrapping 8.8 components. Unlike the body, a
        // carry out of X must never advance Y.
        uint2 xy = (uint2(origin, origin >> 16)
            + cell.x * uint2(stepX, stepX >> 16)
            + cell.y * uint2(stepY, stepY >> 16)) >> 8 & 255u;
        uint index = xy.y * 256 + xy.x;
        uint2 sampleXY = uint2(int2(xy) + int2(strideX, strideY)) & 65535u;
        uint sampleAt = sampleXY.y * 256 + sampleXY.x;
        [unroll] for (uint k = 0; k < 2; ++k) {
            if (index + k >= 65536u) continue;
            uint visible = 1u;
            if ((flags & 32u) && sampleAt + k < 65536u)
                visible = (projected[uint(startIndex) * 65536 + sampleAt + k] & 255u) == 0u;
            InterlockedMax(projected[slot * 65536 + index + k], ((lane + 1u) << 8) | visible);
        }
        return;
    }
    // A later layer must win even if the accumulated order needs more
    // than 24 bits. Keep all indices, including explicit zero overwrites.
    if ((flags & 8u) != 0) {
        if (flags & 256u) {
            // One dispatch for a sparse set of planes. Reject whole rows
            // of groups before touching memory. Only a spare can reach 128.
            uint plane = dispatch.y;
            uint4 masks = uint4(xCount, yCount, zCount, byteCount);
            if (plane == 128u || (masks[(plane >> 5) & 3u] & (1u << (plane & 31u)))) {
                [unroll] for (uint i = 0; i < 65536u; i += 4096u)
                    projected[plane * 65536u + lane + i] = 0;
            }
        } else {
            projected[slot * 65536 + lane] &= (flags & 64u) ? 0u : 255u;
        }
        return;
    }
    ColumnParams p = {xCount, yCount, zCount, byteCount, startTable, endTable, columnData, slot,
        origin, stepX, stepY, stepZ, startIndex, strideX, strideY, flags, crop, incident, normalOffset, gloss};
    ProjectColumns(lane, packed, p, 4u);
}
)";

#endif

struct Constants {
    std::uint32_t xCount, yCount, zCount, byteCount;
    std::uint32_t startTable, endTable, columnData, slot;
    std::uint32_t origin, stepX, stepY, stepZ;
    std::int32_t startIndex, strideX, strideY;
    std::uint32_t flags;
    std::uint32_t sourceX, sourceY, width, height;
    VoxelIncidentLight incident;
    unsigned normalOffset;
    VoxelGloss gloss;
};
static_assert(sizeof(Constants) == 112);

// VXL transforms follow the painter's traversal, which can reverse any
// model axis. Undo that sign and remove per-axis voxel scaling before
// taking the dot product with the original model-space normals.
template<class Params, class Layer>
void SetIncident(Params& params, const Layer& layer, VoxelIncidentLight light, VoxelGloss gloss)
{
    if (!layer.normalType || layer.normalType > 4 || layer.colorOnly) return;
    const auto component = [&](unsigned xy, unsigned depth, bool reversed) {
        const float x = float(std::int16_t(xy)), y = float(std::int16_t(xy >> 16));
        const float z = float(std::int16_t(depth));
        const float length = std::sqrt(x*x + y*y + z*z);
        const auto project = [&](float dot) { return length > 0 ? (reversed ? -dot : dot) / length : 0.f; };
        return std::pair{project(light.x*x + light.y*y + light.z*z),
                         project(gloss.x*x + gloss.y*y + gloss.z*z)};
    };
    const auto x = component(layer.stepX, layer.depth.stepX, layer.strideX < 0);
    const auto y = component(layer.stepY, layer.depth.stepY, layer.strideY < 0);
    const auto z = component(layer.stepZ, layer.depth.stepZ, layer.reverse);
    params.incident = {x.first, y.first, z.first};
    params.gloss = {x.second, y.second, z.second, gloss.strength};
    params.normalOffset = lightingBytes + (layer.normalType - 1u) * 256u * 12u;
}

#ifndef YR_PRECOMPILED_RASTER
constexpr char composeShader[] = R"(
struct Part {
    uint4 crop;
    uint4 dest;
};
cbuffer Composite : register(b0) {
    Part parts[3];
    uint4 bounds;
    uint count, slot;
    uint radius, padding;
    uint4 translation[32];
};
RWStructuredBuffer<uint> outputImage : register(u0);
RWStructuredBuffer<uint> layers : register(u1);

struct BakedPart {
    uint4 rect;
    uint offset, lit;
    uint2 reserved;
    float3 light;
    uint normalBase;
    float4 halfVector;
    uint4 shades[16];
};
cbuffer Bake : register(b1) {
    BakedPart baked[3];
};
ByteAddressBuffer poseAtlas[8] : register(t2);

// Shader model 5.0 requires literal resource indices. Each part addresses
// a single 16 MiB block. Unallocated blocks are never selected.
uint PoseTexel(uint at) {
    uint address = (at & 0x3fffffu) * 4;
    [branch] switch (at >> 22) {
        case 0: return poseAtlas[0].Load(address);
        case 1: return poseAtlas[1].Load(address);
        case 2: return poseAtlas[2].Load(address);
        case 3: return poseAtlas[3].Load(address);
        case 4: return poseAtlas[4].Load(address);
        case 5: return poseAtlas[5].Load(address);
        case 6: return poseAtlas[6].Load(address);
        default: return poseAtlas[7].Load(address);
    }
}

uint ReadBaked(uint i, uint2 source) {
    uint2 local = source - baked[i].rect.xy;
    if (any(local >= baked[i].rect.zw)) return 0;
    uint at = baked[i].offset + local.y * baked[i].rect.z + local.x;
    uint value = PoseTexel(at);
    if (!(value & 0xff0000u)) return 0;
    uint color = value & 255u;
    if (!baked[i].lit) return color;
    uint normal = (value >> 8) & 255u;
    uint word = baked[i].shades[normal / 16][normal / 4 % 4];
    uint shade = (word >> ((normal % 4) * 8)) & 255u;
    return ShadeIndex(color, normal, min(shade, 31u), baked[i].normalBase, baked[i].light, baked[i].halfVector);
}

void ComposeParts(uint3 thread, bool useAtlas) {
    if (any(thread.xy >= bounds.zw)) return;
    uint2 pixel = bounds.xy + thread.xy;
    uint latest = 0;
    for (uint i = 0; i < count; ++i) {
        Part part = parts[i];
        uint2 local = pixel - part.dest.xy;
        if (any(local >= part.crop.zw)) continue;
        uint2 source = local + part.crop.xy;
        uint at = i * 65536 + source.y * 256 + source.x;
        uint index;
        [branch] if (useAtlas && part.dest.w) {
            index = ReadBaked(i, source);
        } else {
            index = layers[at] & 255u;
            layers[at] = 0;
        }
        if (index) latest = index + part.dest.z;
    }
    // Empty pixels in the rectangle must erase old indices, even if
    // translation[0] is nonzero. BatchPixel and BlurTile do the same.
    uint word = translation[latest / 16][latest / 4 % 4];
    outputImage[slot * 65536 + pixel.y * 256 + pixel.x] = latest ? (word >> ((latest % 4) * 8)) & 255u : 0u;
}

[numthreads(8, 8, 1)]
void Compose(uint3 thread : SV_DispatchThreadID) { ComposeParts(thread, false); }

[numthreads(8, 8, 1)]
void ComposeBaked(uint3 thread : SV_DispatchThreadID) { ComposeParts(thread, true); }

// Each group owns a 16x16 output tile plus a three-pixel read halo.
// Neighbouring groups share source pixels, so keep scratch read-only.
groupshared uint maskTile[22 * 22];
groupshared uint horizontal[22 * 16];

void BlurTile(uint2 origin, uint3 tid, uint lane, uint4 area, uint r, uint targetSlot) {
    GroupMemoryBarrierWithGroupSync();
    for (uint h = lane; h < 22*16; h += 256) {
        uint at = (h / 16)*22 + (h % 16) + 3;
        uint sum = maskTile[at] * (r + 1);
        [unroll] for (uint dx = 1; dx <= 3; ++dx)
            sum += (maskTile[at-dx] + maskTile[at+dx]) * (max(r+1,dx)-dx);
        horizontal[h] = sum;
    }
    GroupMemoryBarrierWithGroupSync();
    uint2 dest = origin + tid.xy;
    if (any(dest >= area.xy + area.zw)) return;
    uint center = lane + 3*16;
    uint alpha = horizontal[center] * (r+1);
    [unroll] for (uint dy = 1; dy <= 3; ++dy)
        alpha += (horizontal[center-dy*16] + horizontal[center+dy*16]) * (max(r+1,dy)-dy);
    uint side = r+1;
    uint divisor = side*side*side*side;
    outputImage[targetSlot*65536 + dest.y*256 + dest.x] = (alpha + divisor/2)/divisor;
}

void FilterParts(uint3 group, uint3 tid, uint lane, bool useAtlas) {
    uint2 origin = bounds.xy + group.xy * 16;
    for (uint k = lane; k < 22*22; k += 256) {
        uint2 pixel = origin + uint2(k % 22, k / 22) - 3u;
        uint latest = 0;
        for (uint i = 0; i < count; ++i) {
            Part part = parts[i];
            uint2 local = pixel - part.dest.xy;
            if (all(local < part.crop.zw)) {
                uint2 p = local + part.crop.xy;
                uint index;
                [branch] if (useAtlas && part.dest.w) index = ReadBaked(i, p);
                else index = layers[i * 65536 + p.y * 256 + p.x] & 255u;
                if (index) latest = index + part.dest.z;
            }
        }
        uint word = translation[latest / 16][latest / 4 % 4];
        maskTile[k] = latest ? (word >> ((latest % 4) * 8)) & 255u : 0u;
    }
    BlurTile(origin, tid, lane, bounds, radius, slot);
}

[numthreads(16, 16, 1)]
void ComposeShadow(uint3 group : SV_GroupID, uint3 tid : SV_GroupThreadID, uint lane : SV_GroupIndex) {
    FilterParts(group, tid, lane, false);
}

[numthreads(16, 16, 1)]
void ComposeBakedShadow(uint3 group : SV_GroupID, uint3 tid : SV_GroupThreadID, uint lane : SV_GroupIndex) {
    FilterParts(group, tid, lane, true);
}

// Each slice writes an independent ordered composite. Shadow and body
// groups may share a dispatch, but never a filter tile or an output slot.
struct BatchPart {
    Part shape;
    uint4 rect;
    uint offset, lit;
    uint2 reserved;
    float3 light;
    uint normalBase;
    float4 halfVector;
};
struct Job {
    uint4 area;
    uint numParts, targetSlot, filterRadius, remap;
    BatchPart items[3];
};
cbuffer Batch : register(b2) {
    Job jobs[16];
    uint4 tables[1280];
};
uint Lookup(uint start, uint index) {
    uint word = tables[start + index / 16][index / 4 % 4];
    return (word >> ((index % 4) * 8)) & 255u;
}
uint BatchPixel(uint job, uint2 pixel) {
    // Opaque, last nonzero shaded index wins. Stop before reading covered
    // parts. A remap to zero still hides the underlying index.
    for (uint i = jobs[job].numParts; i > 0; --i) {
        BatchPart item = jobs[job].items[i - 1];
        uint2 pos = pixel - item.shape.dest.xy;
        if (any(pos >= item.shape.crop.zw)) continue;
        [branch] if (item.lit == 2u) {
            // Project already evaluated the normal, incident light and gloss.
            uint index = layers[item.offset + pos.y * item.shape.crop.z + pos.x] & 255u;
            if (index) return Lookup(jobs[job].remap, index + item.shape.dest.z);
            continue; // A transparent turret texel exposes the hull below it.
        }
        uint2 local = pos + item.shape.crop.xy - item.rect.xy;
        if (any(local >= item.rect.zw)) continue;
        uint value = PoseTexel(item.offset + local.y * item.rect.z + local.x);
        if (!(value & 0xff0000u)) continue;
        uint color = value & 255u;
        if (item.lit) {
            uint n = (value >> 8) & 255u;
            uint shade = Lookup(item.shape.dest.w, n);
            color = ShadeIndex(color, n, min(shade, 31u), item.normalBase, item.light, item.halfVector);
        }
        if (color) return Lookup(jobs[job].remap, color + item.shape.dest.z);
    }
    return 0;
}
[numthreads(16, 16, 1)]
void ComposeBatch(uint3 group : SV_GroupID, uint3 tid : SV_GroupThreadID, uint lane : SV_GroupIndex) {
    uint job = group.z;
    uint4 area = jobs[job].area;
    if (any(group.xy * 16 >= area.zw)) return;
    uint2 origin = area.xy + group.xy * 16;
    uint targetSlot = jobs[job].targetSlot;
    uint r = jobs[job].filterRadius;
    if (!r) {
        uint2 dest = origin + tid.xy;
        if (all(dest < area.xy + area.zw))
            outputImage[targetSlot * 65536 + dest.y * 256 + dest.x] = BatchPixel(job, dest);
        return;
    }
    for (uint k = lane; k < 22*22; k += 256)
        maskTile[k] = BatchPixel(job, origin + uint2(k % 22, k / 22) - 3u);
    BlurTile(origin, tid, lane, area, r, targetSlot);
}
)";

#endif

struct CompositeConstants {
    struct Part {
        unsigned sourceX, sourceY, width, height;
        unsigned destX, destY, translationBase, baked;
    };
    Part parts[Dx11VoxelRaster::MaxParts];
    unsigned left, top, width, height;
    unsigned count, slot, radius, padding;
    std::uint8_t translation[512];
};
static_assert(sizeof(CompositeConstants) == 640);

bool IsValidLayer(const VoxelProjectionInput& input)
{
    if (!input.xCount || input.xCount > 255 || !input.yCount || input.yCount > 255
        || !input.zCount || input.zCount > 255 || input.bytes.empty()
        || input.bytes.size() > maxRawBytes
        || input.columnData > input.bytes.size()
        || (input.lighting && (input.normalShades.size() != normalsSize || input.palette.size() != paletteSize))) return false;

    const auto columns = static_cast<int>(input.xCount * input.yCount);
    if (input.startIndex < 0 || input.startIndex >= columns || input.strideX < -columns
        || input.strideX > columns || input.strideY < -columns || input.strideY > columns) return false;

    const int xShift = static_cast<int>(input.xCount - 1) * input.strideX;
    const int yShift = static_cast<int>(input.yCount - 1) * input.strideY;
    const int first = input.startIndex + (std::min)(0, xShift) + (std::min)(0, yShift);
    const int last = input.startIndex + (std::max)(0, xShift) + (std::max)(0, yShift);
    const auto tableBytes = static_cast<unsigned>(columns) * 4u;
    return first >= 0 && last < columns
        && input.startTable <= input.bytes.size() && tableBytes <= input.bytes.size() - input.startTable
        && input.endTable <= input.bytes.size() && tableBytes <= input.bytes.size() - input.endTable;
}

unsigned LayerVolume(const VoxelProjectionInput& layer)
{
    return layer.xCount * layer.yCount * layer.zCount;
}

} // namespace

#ifndef YR_PRECOMPILED_RASTER
bool CompileVoxelProgram(const char* entry, ID3DBlob** code)
{
    std::string source(lightingShader);
    source += std::string_view(entry).starts_with("Compose") ? composeShader : shader;
    return CompileRasterProgram(source, entry, code);
}
#endif

bool Is_Valid_Voxel_Projection(const VoxelProjectionInput& input, unsigned* layers)
{
    if (input.shadowRadius > 3 || (input.shadowRadius && input.indexTranslation.empty())) return false;
    if (layers) *layers = 1;
    if (input.shadow) {
        const auto& s = *input.shadow;
        return !input.lighting && input.parts.empty() && input.indexTranslation.empty() && input.bytes.empty()
            && s.columns && s.columns <= 255 && s.rows && s.rows <= 255
            && s.endOffsets.size() == 4 * s.columns * s.rows
            && (!s.contour || (!s.contour->shadow && !s.contour->indexTranslation.empty()
                && Is_Valid_Voxel_Projection(*s.contour)));
    }
    if (input.parts.empty()) return input.indexTranslation.empty() && IsValidLayer(input);
    if (input.parts.size() > Dx11VoxelRaster::MaxParts
        || input.lighting || !input.bytes.empty() || !input.normalShades.empty() || !input.palette.empty()) return false;
    if (input.indexTranslation.empty()) {
        const auto& part = input.parts.front();
        if (input.parts.size() != 1 || part.sourceX || part.sourceY || part.destX || part.destY
            || part.width != Dx11VoxelRaster::Width || part.height != Dx11VoxelRaster::Height) return false;
    } else if (input.indexTranslation.size() != 256 && input.indexTranslation.size() != 512) return false;
    const auto fits = [](unsigned x, unsigned y, unsigned width, unsigned height) {
        return width && height && x < Dx11VoxelRaster::Width && y < Dx11VoxelRaster::Height
            && width <= Dx11VoxelRaster::Width - x && height <= Dx11VoxelRaster::Height - y;
    };
    unsigned count = static_cast<unsigned>(input.parts.size());
    for (const auto& part : input.parts) {
        if (part.layer.shadow || !part.layer.parts.empty() || !part.layer.indexTranslation.empty() || !IsValidLayer(part.layer)
            || !fits(part.sourceX, part.sourceY, part.width, part.height)
            || !fits(part.destX, part.destY, part.width, part.height)) return false;
        if (part.remapIndex && input.indexTranslation.size() != 512) return false;
        if (part.extra.count > VoxelExtraLayers::Max) return false;
        if (part.extra.count) {
            if (part.extra.View().size() != part.extra.count) return false;
            for (const auto& transform : part.extra.View()) {
                const auto layer = transform.View(part.layer);
                if (layer.depth.enabled != part.layer.depth.enabled || !IsValidLayer(layer)) return false;
            }
            count += part.extra.count;
        }
    }
    if (layers) *layers = count;
    return true;
}

static void Replay_Layer(const VoxelProjectionInput& input,
    std::span<std::uint8_t, Dx11VoxelRaster::Pixels> pixels, bool clear = true)
{
    // One shared Z plane for all layers of this part, reset on the first
    // layer only. Software replay runs synchronously on the caller's thread.
    static thread_local std::array<std::uint8_t, Dx11VoxelRaster::Pixels> depth;
    const auto& dz = input.depth;
    const int voxelBytes = input.colorOnly ? 1 : 2;
    if (clear) {
        std::ranges::fill(pixels, 0);
        if (dz.enabled) depth.fill(0);
    }

    const auto word = [&](unsigned offset) {
        // Column table offsets need not be four-byte aligned.
        std::int32_t value;
        std::memcpy(&value, input.bytes.data() + offset, sizeof(value));
        return value;
    };
    const auto advance = [&](unsigned skip) {
        return (((input.stepZ >> 16) * skip) << 16) | ((input.stepZ * skip) & 65535u);
    };
    const auto* data = input.bytes.data() + input.columnData;
    for (unsigned y = 0; y < input.yCount; ++y) {
        for (unsigned x = 0; x < input.xCount; ++x) {
            const auto column = input.startIndex + static_cast<int>(x) * input.strideX
                + static_cast<int>(y) * input.strideY;
            const auto first = word(input.startTable + 4 * column);
            const auto last = word(input.endTable + 4 * column);
            if (first < 0 || last < first || static_cast<unsigned>(last) >= input.bytes.size() - input.columnData) continue;

            int cursor = input.reverse ? last : first;
            int remainingBytes = last - first + 1;
            int remainingDepth = static_cast<int>(input.zCount);
            unsigned position = input.origin + x * input.stepX + y * input.stepY;
            unsigned v = (input.origin >> 16) + x * (input.stepX >> 16) + y * (input.stepY >> 16);
            unsigned z = dz.origin + x * dz.stepX + y * dz.stepY;
            while (remainingBytes >= 3 && remainingDepth > 0) {
                const int count = data[cursor + (input.reverse ? 0 : 1)];
                const int bytes = count * voxelBytes + 3;
                if (bytes > remainingBytes) break;
                const int skip = data[input.reverse ? cursor - bytes + 1 : cursor];
                if (skip + count > remainingDepth || (dz.enabled && skip + count == 0)) break;
                if (!input.reverse && skip < static_cast<int>(input.zCount)) {
                    position += advance(skip);
                    v += (input.stepZ >> 16) * skip;
                    z += dz.stepZ * skip;
                }
                for (int index = 0; index < count; ++index) {
                    const int offset = input.reverse ? cursor - (index + 1) * voxelBytes : cursor + 2 + index * voxelBytes;
                    unsigned color = data[offset];
                    if (input.lighting && !input.colorOnly) {
                        const unsigned shade = (std::min)(static_cast<unsigned>(input.normalShades[data[offset + 1]]), 31u);
                        color = input.palette[shade * 256 + color];
                    }
                    if (dz.enabled) {
                        const unsigned at = (v & 0xff00u) | ((position >> 8) & 255u);
                        const auto level = static_cast<std::uint8_t>(z >> 8);
                        if (level > depth[at]) {
                            depth[at] = level;
                            pixels[at] = static_cast<std::uint8_t>(color);
                            if (at + 1 < depth.size()) {
                                depth[at + 1] = level;
                                pixels[at + 1] = static_cast<std::uint8_t>(color);
                            }
                        }
                        v += input.stepZ >> 16;
                        z += dz.stepZ;
                    } else {
                        pixels[((position >> 16) & 0xff00u) | ((position >> 8) & 255u)] = static_cast<std::uint8_t>(color);
                    }
                    position += input.stepZ;
                }
                if (input.reverse && skip < static_cast<int>(input.zCount)) {
                    position += advance(skip);
                    v += (input.stepZ >> 16) * skip;
                    z += dz.stepZ * skip;
                }
                cursor += input.reverse ? -bytes : bytes;
                remainingDepth -= skip + count;
                remainingBytes -= bytes;
            }
        }
    }
}

static void Replay_Part(const VoxelProjectionPart& part,
    std::span<std::uint8_t, Dx11VoxelRaster::Pixels> pixels)
{
    Replay_Layer(part.layer, pixels);
    for (const auto& transform : part.extra.View()) Replay_Layer(transform.View(part.layer), pixels, false);
}

static void Replay_Shadow(const VoxelShadowProjection& s,
    std::span<std::uint8_t, Dx11VoxelRaster::Pixels> pixels)
{
    std::array<std::uint8_t, Dx11VoxelRaster::Pixels> contour;
    if (s.contour) Replay_Voxel_Projection(*s.contour, contour);
    std::ranges::fill(pixels, 0);
    // Only for CPU consumers and device failure. Visit each VXL column
    // once in original order, preserving the linear second-pixel write.
    for (unsigned y = 0; y < s.rows; ++y) {
        for (unsigned x = 0; x < s.columns; ++x) {
            std::uint32_t end;
            std::memcpy(&end, s.endOffsets.data() + 4 * (y * s.columns + x), 4);
            if (end == 0xffffffffu) continue;
            const unsigned u = ((s.origin + x * s.stepX + y * s.stepY) >> 8) & 255u;
            const unsigned v = (((s.origin >> 16) + x * (s.stepX >> 16) + y * (s.stepY >> 16)) >> 8) & 255u;
            const unsigned at = v * 256 + u;
            const unsigned sample = ((v + s.top) & 65535u) * 256 + ((u + s.left) & 65535u);
            pixels[at] = !s.contour || sample >= contour.size() || !contour[sample];
            if (at + 1 < pixels.size()) pixels[at + 1] = !s.contour || sample + 1 >= contour.size() || !contour[sample + 1];
        }
    }
}

void Replay_Voxel_Projection(const VoxelProjectionInput& input,
    std::span<std::uint8_t, Dx11VoxelRaster::Pixels> pixels)
{
    if (!Is_Valid_Voxel_Projection(input)) {
        std::ranges::fill(pixels, 0);
        return;
    }
    if (input.shadow) {
        Replay_Shadow(*input.shadow, pixels);
        return;
    }
    if (input.parts.empty()) {
        Replay_Layer(input, pixels);
        return;
    }
    if (input.indexTranslation.empty()) {
        Replay_Part(input.parts.front(), pixels);
        return;
    }

    std::ranges::fill(pixels, 0);
    std::array<std::uint8_t, Dx11VoxelRaster::Pixels> scratch;
    int left = 256, top = 256, right = 0, bottom = 0;
    for (const auto& part : input.parts) {
        left = (std::min)(left, int(part.destX));
        top = (std::min)(top, int(part.destY));
        right = (std::max)(right, int(part.destX + part.width));
        bottom = (std::max)(bottom, int(part.destY + part.height));
        Replay_Part(part, scratch);
        for (unsigned row = 0; row < part.height; ++row) {
            const auto* source = scratch.data() + (part.sourceY + row) * Dx11VoxelRaster::Width + part.sourceX;
            auto* dest = pixels.data() + (part.destY + row) * Dx11VoxelRaster::Width + part.destX;
            for (unsigned x = 0; x < part.width; ++x) {
                if (source[x]) dest[x] = input.indexTranslation[source[x] + (part.remapIndex ? 256 : 0)];
            }
        }
    }
    // Software replay and device recovery use the same integer tent, rounded
    // only once. Limit both passes to the pose and its clipped halo.
    if (const int r = int(input.shadowRadius)) {
        static thread_local std::array<std::uint16_t, Dx11VoxelRaster::Pixels> horizontal;
        const int side = r+1, divisor = side*side*side*side;
        left = (std::max)(0, left-r);
        right = (std::min)(256, right+r);
        for (int y=top; y<bottom; ++y) {
            for (int x=left; x<right; ++x) {
                unsigned sum = 0;
                for (int i=-r; i<=r; ++i)
                    if (unsigned(x+i)<256) sum += pixels[y*256+x+i]*(side-std::abs(i));
                horizontal[y*256+x] = std::uint16_t(sum);
            }
        }
        for (int y=(std::max)(0,top-r); y<(std::min)(256,bottom+r); ++y) {
            for (int x=left; x<right; ++x) {
                unsigned sum = 0;
                for (int j=-r; j<=r; ++j)
                    if (y+j>=top && y+j<bottom) sum += horizontal[(y+j)*256+x]*(side-std::abs(j));
                pixels[y*256+x] = std::uint8_t((sum+divisor/2)/divisor);
            }
        }
    }
}

struct Dx11VoxelRaster::State {
    struct Model {
        ModelSample sample;
        unsigned size;
        VoxelModelHandle source;
        std::unique_ptr<const std::uint8_t[]> bytes; // Unregistered spans only.
        ComPtr<ID3D11ShaderResourceView> view;
        std::uint64_t generation;
    };

    // Only buffered projections cover the complete plane independent of crop.
    // Cache Z and color before remap. The pages own fixed slots so both the
    // bucket chains and the LRU can move entries without moving GPU pixels.
    static constexpr unsigned PoseBytes = Pixels * sizeof(unsigned);
    static constexpr unsigned PosesPerPage = 32, PosePages = 4;
    static_assert(PoseBytes * PosesPerPage * PosePages == 32 * 1024 * 1024);
    struct Pose {
        std::uint64_t model{}, lighting{};
        VoxelGloss gloss{};
        VoxelLayerTransform first{};
        VoxelExtraLayers extra{};
        std::array<std::uint8_t, lightingBytes> colors;
        ID3D11Buffer* buffer{};
        ID3D11ShaderResourceView* view{};
        bool geometry{};
        unsigned offset{}, bucket{};
        Pose *next{}, *older{}, *newer{};
    };
    struct PosePage {
        ComPtr<ID3D11Buffer> buffer;
        ComPtr<ID3D11ShaderResourceView> view;
        std::array<Pose, PosesPerPage> slots;
    };
    std::array<std::unique_ptr<PosePage>, PosePages> posePages;
    std::array<Pose*, 2 * PosePages * PosesPerPage> poseBuckets{};
    Pose *oldest{}, *newest{};
    unsigned usedPoses{}, poseLimit = PosePages * PosesPerPage;
    std::uint64_t nextModel{}, lightingVersion{};

    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11ComputeShader> kernel;
    ComPtr<ID3D11ComputeShader> depthKernel;
    ComPtr<ID3D11ComputeShader> resolveKernel;
    ComPtr<ID3D11Buffer> depthLights;
    std::unique_ptr<VoxelBake::Workspace> depthBake;
    bool triedResolve{};
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11Buffer> lightingBuffer;
    ComPtr<ID3D11ShaderResourceView> lightingView;
    ComPtr<ID3D11UnorderedAccessView> output;
    ComPtr<ID3D11ShaderResourceView> outputView;
    ComPtr<ID3D11ComputeShader> composeKernel, shadowKernel;
    ComPtr<ID3D11Buffer> composeConstants;
    ComPtr<ID3D11UnorderedAccessView> scratch;
    static constexpr unsigned ShadowSlots = 32;
    ComPtr<ID3D11Buffer> shadows;
    std::array<std::weak_ptr<const VoxelShadowProjection>, ShadowSlots> shadowKeys;
    std::list<Model> models; // Most recently dispatched model first.
    // The list pins each generation until eviction. Splicing preserves
    // iterators, so registered models require no sampling, search or memcmp.
    std::unordered_map<const VoxelModel*, std::list<Model>::iterator> resident;
    std::array<std::uint8_t, lightingBytes> lightingData{};
    unsigned modelBytes = 0;
    unsigned outputCapacity = 0;
    bool lightingUploaded = false;
    bool atlasUploaded = false;
#ifdef YR_DX11_VOXEL_CHECK
    std::uint64_t modelUploads = 0;
    std::uint64_t uploadedModelBytes = 0;
    std::uint64_t shadowProjections{}, shadowHits{}, contourReuses{};
    std::uint64_t depthHits{};
#endif

    bool Initialize(ID3D11Device& owner)
    {
        if (!CreateRasterProgram<true>(owner, "Project", kernel.GetAddressOf())) return false;

        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(Constants);
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (FAILED(owner.CreateBuffer(&desc, nullptr, constants.GetAddressOf()))) return false;
        device = &owner;
        return MakeRawBuffer(atlasEnd, nullptr, lightingBuffer)
            && MakeRawView(*lightingBuffer.Get(), atlasEnd, lightingView);
    }

    bool MakeRawBuffer(unsigned size, const std::uint8_t* bytes, ComPtr<ID3D11Buffer>& buffer)
    {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = size;
        desc.Usage = bytes ? D3D11_USAGE_IMMUTABLE : D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
        const D3D11_SUBRESOURCE_DATA initial{bytes, 0, 0};
        return SUCCEEDED(device->CreateBuffer(&desc, bytes ? &initial : nullptr, buffer.GetAddressOf()));
    }

    bool MakeRawView(ID3D11Buffer& buffer, unsigned size, ComPtr<ID3D11ShaderResourceView>& view)
    {
        D3D11_SHADER_RESOURCE_VIEW_DESC desc{};
        desc.Format = DXGI_FORMAT_R32_TYPELESS;
        desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFEREX;
        desc.BufferEx.NumElements = size / 4;
        desc.BufferEx.Flags = D3D11_BUFFEREX_SRV_FLAG_RAW;
        return SUCCEEDED(device->CreateShaderResourceView(&buffer, &desc, view.GetAddressOf()));
    }

    ID3D11ShaderResourceView* ModelView(std::span<const std::uint8_t> bytes, const VoxelModelHandle* source = nullptr)
    {
        const auto size = static_cast<unsigned>(bytes.size());
        ModelSample sample{};
        auto match = models.end();
        if (source) {
            const auto found = resident.find(source->get());
            if (found != resident.end()) match = found->second;
        } else {
            // Mutable or external spans retain the full comparison. Never
            // alias their contents with a registered resource generation.
            sample = SampleModel(bytes);
            match = std::ranges::find_if(models, [&](const Model& model) {
                if (model.source || model.size != size || model.sample != sample) return false;
                YR_VXL_ADD(model_compare_bytes,size);
                return std::memcmp(model.bytes.get(), bytes.data(), size) == 0;
            });
        }
        if (match != models.end()) {
            YR_VXL_ADD(model_hits,1);
            models.splice(models.begin(), models, match);
            return models.front().view.Get();
        }

        YR_VXL_ADD(model_misses,1);
        const auto aligned = AlignRawBytes(size);
        while (models.size() >= MaxResidentModels || modelBytes + aligned > MaxResidentModelBytes) {
            modelBytes -= AlignRawBytes(models.back().size);
            if (models.back().source) resident.erase(models.back().source.get());
            models.pop_back();
        }

        try {
            std::unique_ptr<std::uint8_t[]> snapshot;
            if (!source) {
                snapshot = std::make_unique_for_overwrite<std::uint8_t[]>(aligned);
                std::memcpy(snapshot.get(), bytes.data(), size);
                std::fill_n(snapshot.get() + size, aligned - size, 0);
            }
            ComPtr<ID3D11Buffer> buffer;
            if (!MakeRawBuffer(aligned, source ? bytes.data() : snapshot.get(), buffer)) return nullptr;
            YR_VXL_ADD(model_upload_bytes,aligned);
#ifdef YR_DX11_VOXEL_CHECK
            ++modelUploads;
            uploadedModelBytes += aligned;
#endif
            ComPtr<ID3D11ShaderResourceView> view;
            if (!MakeRawView(*buffer.Get(), aligned, view)) return nullptr;
            models.push_front({sample, size, source ? *source : VoxelModelHandle{},
                std::move(snapshot), std::move(view), ++nextModel});
            if (source) {
                try {
                    resident.emplace(source->get(), models.begin());
                } catch (const std::bad_alloc&) {
                    models.pop_front();
                    return nullptr;
                }
            }
        } catch (const std::bad_alloc&) {
            return nullptr;
        }
        modelBytes += aligned;
        return models.front().view.Get();
    }

    void UpdateLighting(ID3D11DeviceContext& context, const VoxelProjectionInput& input)
    {
        auto* palette = lightingData.data() + normalsSize;
        const bool normalsChanged = !lightingUploaded
            || std::memcmp(lightingData.data(), input.normalShades.data(), normalsSize) != 0;
        const bool paletteChanged = !lightingUploaded || std::memcmp(palette, input.palette.data(), paletteSize) != 0;
        if (!normalsChanged && !paletteChanged) return;
        ++lightingVersion;
        if (normalsChanged) std::memcpy(lightingData.data(), input.normalShades.data(), normalsSize);
        if (paletteChanged) std::memcpy(palette, input.palette.data(), paletteSize);
        const D3D11_BOX changed{normalsChanged ? 0u : normalsSize, 0, 0, paletteChanged ? lightingBytes : normalsSize, 1, 1};
        YR_VXL_ADD(light_upload_bytes,changed.right-changed.left);
        context.UpdateSubresource(lightingBuffer.Get(), 0, &changed, lightingData.data() + changed.left, 0, 0);
        lightingUploaded = true;
    }

    bool MakeProjectionBuffer(unsigned elements, ComPtr<ID3D11UnorderedAccessView>& target,
        ComPtr<ID3D11ShaderResourceView>* targetView)
    {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = elements * sizeof(unsigned);
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
        if (targetView) desc.BindFlags |= D3D11_BIND_SHADER_RESOURCE;
        desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        desc.StructureByteStride = sizeof(unsigned);
        ComPtr<ID3D11Buffer> buffer;
        if (FAILED(device->CreateBuffer(&desc, nullptr, buffer.GetAddressOf()))) return false;

        D3D11_UNORDERED_ACCESS_VIEW_DESC uavDesc{};
        uavDesc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
        uavDesc.Buffer.NumElements = elements;
        ComPtr<ID3D11UnorderedAccessView> uav;
        if (FAILED(device->CreateUnorderedAccessView(buffer.Get(), &uavDesc, uav.GetAddressOf()))) return false;

        if (targetView) {
            D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
            srvDesc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
            srvDesc.Buffer.NumElements = elements;
            ComPtr<ID3D11ShaderResourceView> srv;
            if (FAILED(device->CreateShaderResourceView(buffer.Get(), &srvDesc, srv.GetAddressOf()))) return false;
            *targetView = std::move(srv);
        }
        target = std::move(uav);
        return true;
    }

    bool MakeOutput(unsigned elements)
    {
        if (elements <= outputCapacity) return true;
        // DX11 can retain each replaced UAV while queued frames still use it.
        // Above the old 64-plane ceiling, grow by at most 15 extra planes.
        // Never round up the detached contour beyond the last slot.
        constexpr unsigned step = 16 * Pixels;
        const unsigned capacity = elements > 64 * Pixels && elements <= MaxSlots * Pixels
            ? (elements + step - 1) / step * step : elements;
        if (MakeProjectionBuffer(capacity, output, &outputView)) {
            outputCapacity = capacity;
            return true;
        }
        if (capacity == elements || !MakeProjectionBuffer(elements, output, &outputView)) return false;
        outputCapacity = elements;
        return true;
    }

    bool MakeScratch()
    {
        if (scratch) return true;
        ComPtr<ID3D11ComputeShader> kernel;
        if (!CreateRasterProgram<true>(*device.Get(), "Compose", kernel.GetAddressOf())) return false;

        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(CompositeConstants);
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        ComPtr<ID3D11Buffer> params;
        if (FAILED(device->CreateBuffer(&desc, nullptr, params.GetAddressOf()))
            || !MakeProjectionBuffer(MaxParts * Pixels, scratch, nullptr)) return false;
        composeKernel = std::move(kernel);
        composeConstants = std::move(params);
        return true;
    }

    void TouchPose(Pose& pose)
    {
        if (newest == &pose) return;
        if (pose.newer) {
            pose.newer->older = pose.older;
            if (pose.older) pose.older->newer = pose.newer;
            else oldest = pose.newer;
        }
        pose.older = newest;
        pose.newer = nullptr;
        if (newest) newest->newer = &pose;
        else oldest = &pose;
        newest = &pose;
    }

    Pose* ReservePose()
    {
        if (usedPoses < poseLimit) {
            auto& page = posePages[usedPoses / PosesPerPage];
            if (!page) {
                auto next = std::unique_ptr<PosePage>(new (std::nothrow) PosePage);
                constexpr UINT bytes = PosesPerPage * PoseBytes;
                if (next && MakeRawBuffer(bytes, nullptr, next->buffer) &&
                    MakeRawView(*next->buffer.Get(), bytes, next->view))
                    page = std::move(next);
                else
                    poseLimit = usedPoses; // Retain any working pages, or run uncached.
            }
            if (page) {
                const unsigned index = usedPoses++ % PosesPerPage;
                auto& pose = page->slots[index];
                pose.buffer = page->buffer.Get();
                pose.view = page->view.Get();
                pose.offset = index * PoseBytes;
                return &pose;
            }
        }
        if (!oldest) return nullptr;
        auto** link = &poseBuckets[oldest->bucket];
        while (*link != oldest) link = &(*link)->next;
        *link = oldest->next;
        return oldest;
    }

    Pose* FindPose(ID3D11DeviceContext& context, const VoxelProjectionInput& input,
        const VoxelExtraLayers& extra, VoxelGloss gloss, bool geometry, bool& hit)
    {
        // ModelView already verified the entire blob and moved it to the
        // front. Generation numbers do not follow reused pointers on eviction.
        const auto model = models.front().generation;
        // Geometry retains the original color and normal, not the draw's VPL.
        const auto light = !geometry && input.lighting ? lightingVersion : 0;
        if (geometry) gloss = {};
        const auto first = VoxelLayerTransform::From(input);
        unsigned hash = unsigned(model) ^ input.origin ^ (input.stepX * 31u + input.stepY);
        // An animated rotor can be the only moving part. Hashes select a
        // chain only; every transform and all relevant light bytes must match.
        for (const auto& t : extra.View())
            hash = std::rotl(hash, 7) ^ (t.origin + 31u*t.stepX + 101u*t.stepY + t.stepZ);
        hash *= 2654435769u;
        const unsigned bucket = (hash ^ (hash >> 16)) % poseBuckets.size();
        for (auto* p = poseBuckets[bucket]; p; p = p->next) {
            if (p->model != model || p->geometry != geometry || p->first != first || p->gloss != gloss ||
                p->extra.count != extra.count || !std::ranges::equal(p->extra.View(), extra.View())) continue;
            // Another model can upload different lighting between two identical
            // poses. A version change alone does not invalidate the old image.
            if (p->lighting != light) {
                if (!light || !p->lighting || p->colors != lightingData) continue;
                p->lighting = light;
            }
            TouchPose(*p);
            hit = true;
            return p;
        }
        if (!poseLimit) return nullptr;
        std::span<const VoxelBake::Texel> plane;
        if (geometry) {
            plane = depthBake->BakePlane(input, extra);
            if (plane.empty()) return nullptr;
        }
        auto* p = ReservePose();
        if (!p) return nullptr;
        p->geometry = geometry;
        if (geometry) {
            const D3D11_BOX box{p->offset, 0, 0, p->offset + PoseBytes, 1, 1};
            context.UpdateSubresource(p->buffer, 0, &box, plane.data(), 0, 0);
            YR_VXL_ADD(model_upload_bytes,PoseBytes);
        }
        TouchPose(*p);
        p->bucket = bucket;
        p->next = poseBuckets[bucket];
        poseBuckets[bucket] = p;
        p->model = model;
        p->lighting = light;
        if (light) p->colors = lightingData;
        p->gloss = gloss;
        p->first = first;
        p->extra = extra; // Shares the immutable overflow block for 4-64 layers.
        return p;
    }

    void CopyPose(ID3D11DeviceContext& context, const Pose& pose, unsigned slot, bool composite, bool restore)
    {
        constexpr UINT bytes = PoseBytes;
        const UINT stored = pose.offset;
        auto* target = composite ? scratch.Get() : output.Get();
        ComPtr<ID3D11Resource> plane;
        target->GetResource(&plane);
        ID3D11UnorderedAccessView* none = nullptr;
        context.CSSetUnorderedAccessViews(0, 1, &none, nullptr);
        const UINT begin = restore ? stored : slot * bytes;
        const D3D11_BOX box{begin, 0, 0, begin + bytes, 1, 1};
        if (restore) context.CopySubresourceRegion(plane.Get(), 0, slot * bytes, 0, 0, pose.buffer, 0, &box);
        else context.CopySubresourceRegion(pose.buffer, 0, stored, 0, 0, plane.Get(), 0, &box);
        context.CSSetUnorderedAccessViews(0, 1, &target, nullptr);
    }

    void EnsureNormals(ID3D11DeviceContext& context)
    {
        if (!atlasUploaded) {
            const D3D11_BOX box{lightingBytes, 0, 0, atlasEnd, 1, 1};
            YR_VXL_ADD(light_upload_bytes,box.right-box.left);
            context.UpdateSubresource(lightingBuffer.Get(), 0, &box, voxelLightNormals, 0, 0);
            atlasUploaded = true;
        }
    }

    template<class Layer>
    static Constants LayerParams(const VoxelProjectionInput& input, const Layer& layer, unsigned slot,
        unsigned orderBase, VoxelIncidentLight incident, VoxelGloss gloss)
    {
        Constants params{layer.xCount, layer.yCount, layer.zCount, static_cast<unsigned>(input.bytes.size()),
            layer.startTable, layer.endTable, layer.columnData, slot,
            layer.origin, layer.stepX, layer.stepY, layer.stepZ,
            layer.startIndex, layer.strideX, layer.strideY,
            (orderBase << 8) | static_cast<unsigned>(layer.reverse)
                | (layer.colorOnly ? 128u : (static_cast<unsigned>(input.lighting) << 1))};
        if (input.lighting && (incident.Active() || gloss.strength > 0)) SetIncident(params, layer, incident, gloss);
        return params;
    }

    struct DepthLights {
        unsigned offset, slot, lit, reserved;
        struct Layer {
            VoxelIncidentLight incident;
            unsigned normalOffset;
            VoxelGloss gloss;
        } layers[1 + VoxelExtraLayers::Max];
    };
    static_assert(sizeof(DepthLights) == 16 + 64 * 32);

    bool PrepareResolve()
    {
        if (triedResolve) return depthBake != nullptr;
        triedResolve = true;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(DepthLights);
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (!CreateRasterProgram<true>(*device.Get(), "ResolveDepth", resolveKernel.GetAddressOf()) ||
            FAILED(device->CreateBuffer(&desc, nullptr, &depthLights))) return false;
        try { depthBake = std::make_unique<VoxelBake::Workspace>(); }
        catch (const std::bad_alloc&) { return false; }
        return true;
    }

    void ResolveDepth(ID3D11DeviceContext& context, const Pose& pose, unsigned slot, bool lit,
        VoxelIncidentLight incident, VoxelGloss gloss)
    {
        DepthLights params{pose.offset, slot, unsigned(lit), 0, {}};
        if (lit) {
            const bool directional = incident.Active() || gloss.strength > 0;
            unsigned index = 0;
            const auto bind = [&](const VoxelLayerTransform& t) {
                auto& light = params.layers[index++];
                if (t.colorOnly) light.normalOffset = ~0u;
                else if (directional) SetIncident(light, t, incident, gloss);
            };
            bind(pose.first);
            for (const auto& t : pose.extra.View()) bind(t);
        }
        YR_VXL_ADD(constant_upload_bytes,sizeof(params));
        context.UpdateSubresource(depthLights.Get(), 0, nullptr, &params, 0, 0);
        ID3D11ShaderResourceView* sources[]{pose.view, lit ? lightingView.Get() : nullptr};
        context.CSSetShaderResources(0, 2, sources);
        context.CSSetConstantBuffers(1, 1, depthLights.GetAddressOf());
        context.CSSetShader(resolveKernel.Get(), nullptr, 0);
        YR_VXL_ADD(depth_dispatch,1);
        context.Dispatch(Pixels / 64, 1, 1);
        ID3D11ShaderResourceView* empty[2]{};
        ID3D11Buffer* none = nullptr;
        context.CSSetShaderResources(0, 2, empty);
        context.CSSetConstantBuffers(1, 1, &none);
        context.CSSetShader(kernel.Get(), nullptr, 0);
    }

    bool ProjectLayer(ID3D11DeviceContext& context, const VoxelProjectionInput& input, unsigned slot,
        VoxelIncidentLight incident, VoxelGloss gloss, const VoxelExtraLayers& layers = {}, const VoxelProjectionPart* crop = nullptr,
        bool compact = false)
    {
        if (input.depth.enabled && !depthKernel) {
            if (!CreateRasterProgram<true>(*device.Get(), "ProjectDepth", depthKernel.GetAddressOf())) return false;
        }
        auto* model = ModelView(input.bytes, input.SourceModel());
        if (!model) return false;
        if (input.lighting) UpdateLighting(context, input);
        const bool directional = input.lighting && (incident.Active() || gloss.strength > 0);
        if (directional) EnsureNormals(context);
        bool hit = false;
        // Multi-layer UseBuffer poses can reuse visibility across arbitrary
        // lighting. Borrowed bytes and single-layer images retain the old path.
        const bool geometry = input.depth.enabled && layers.count && input.SourceModel() && PrepareResolve();
        auto* pose = input.depth.enabled && (geometry || !incident.Active())
            ? FindPose(context, input, layers, gloss, geometry, hit) : nullptr;
        const auto extra = layers.View();
#ifdef YR_ZEP_BENCHMARK
        if (!pose) YR_VXL_ADD(pose_bypass,1);
        else if (!hit) YR_VXL_ADD(pose_misses,1);
        else YR_VXL_ADD(pose_hits,1);
#endif
#ifdef YR_DX11_VOXEL_CHECK
        if (hit) ++depthHits;
#endif
        if (pose && pose->geometry) {
            ResolveDepth(context, *pose, slot, input.lighting, incident, gloss);
            return true;
        }
        if (hit) {
            CopyPose(context, *pose, slot, crop != nullptr, true);
            return true;
        }
        ID3D11ShaderResourceView* sources[] = {model, input.lighting ? lightingView.Get() : nullptr};
        const auto dispatch = [&](const auto& layer, unsigned orderBase) {
            auto params = LayerParams(input, layer, slot, orderBase, incident, gloss);
            if (layer.depth.enabled) {
                // Reuse the crop constants for the four 8.8 Z components.
                // Cropping before the neighbor writes would change later tests.
                params.sourceX = layer.depth.origin;
                params.sourceY = layer.depth.stepX;
                params.width = layer.depth.stepY;
                params.height = layer.depth.stepZ;
                for (unsigned start = 0; start < layer.xCount * layer.yCount; start += 512) {
                    params.flags = (params.flags & 255u) | (start << 8);
                    YR_VXL_ADD(constant_upload_bytes,sizeof(params));
                    context.UpdateSubresource(constants.Get(), 0, nullptr, &params, 0, 0);
                    YR_VXL_ADD(depth_dispatch,1);
                    context.Dispatch(1, 1, 1);
                }
                return;
            }
            if (crop) {
                params.flags |= 4u | (compact ? 32u : 0u);
                params.sourceX = crop->sourceX;
                params.sourceY = crop->sourceY;
                params.width = crop->width;
                params.height = crop->height;
            }
            YR_VXL_ADD(constant_upload_bytes,sizeof(params));
            context.UpdateSubresource(constants.Get(), 0, nullptr, &params, 0, 0);
            YR_VXL_ADD(column_dispatch,1);
            context.Dispatch((layer.xCount * layer.yCount + 63u) / 64u, 1, 1);
        };
        context.CSSetShaderResources(0, 2, sources);
        if (input.depth.enabled) context.CSSetShader(depthKernel.Get(), nullptr, 0);
        dispatch(input, 0);
        // Keep the same model, lighting, crop and target bound. Index zero
        // overwrites within a part, becoming transparent only when sampled.
        if (!extra.empty()) {
            auto order = LayerVolume(input);
            for (const auto& layer : extra) {
                const auto volume = layer.xCount * layer.yCount * layer.zCount;
                if (!input.depth.enabled && volume > 0xffffffu - order) {
                    // One bounded GPU pass over this plane only at an order
                    // overflow. Every individual 255^3 layer fits by itself.
                    Constants reset{};
                    reset.slot = slot;
                    reset.flags = 8u;
                    YR_VXL_ADD(constant_upload_bytes,sizeof(reset));
                    context.UpdateSubresource(constants.Get(), 0, nullptr, &reset, 0, 0);
                    YR_VXL_ADD(reset_dispatch,1);
                    context.Dispatch(Pixels / 64, 1, 1);
                    order = 0;
                }
                dispatch(layer, order);
                order += volume;
            }
        }
        if (input.depth.enabled) context.CSSetShader(kernel.Get(), nullptr, 0);
        if (pose) CopyPose(context, *pose, slot, crop != nullptr, false);
        ID3D11ShaderResourceView* noSources[2]{};
        context.CSSetShaderResources(0, 2, noSources);
        return true;
    }

    bool ProjectShadow(ID3D11DeviceContext& context, const std::shared_ptr<const VoxelShadowProjection>& shadow,
        unsigned slot, unsigned spare, const VoxelProjectionInput* previous, bool& scratchCleared, bool& spareDirty)
    {
        const auto& s = *shadow;
        const auto key = (reinterpret_cast<std::uintptr_t>(&s) >> 5) % ShadowSlots;
        constexpr unsigned bytes = Pixels * sizeof(unsigned);
        if (s.reusable && !shadows) {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = ShadowSlots * bytes;
            desc.Usage = D3D11_USAGE_DEFAULT;
            // A failed optional cache allocation must not drop the draw.
            device->CreateBuffer(&desc, nullptr, shadows.GetAddressOf());
        }
        const auto transfer = [&](bool store) {
            ComPtr<ID3D11Resource> atlas;
            output->GetResource(atlas.GetAddressOf());
            ID3D11UnorderedAccessView* none = nullptr;
            context.CSSetUnorderedAccessViews(0, 1, &none, nullptr);
            const UINT start = static_cast<UINT>(store ? slot : key) * bytes;
            const D3D11_BOX box{start, 0, 0, start + bytes, 1, 1};
            if (store) context.CopySubresourceRegion(shadows.Get(), 0, UINT(key) * bytes, 0, 0, atlas.Get(), 0, &box);
            else context.CopySubresourceRegion(atlas.Get(), 0, slot * bytes, 0, 0, shadows.Get(), 0, &box);
            context.CSSetUnorderedAccessViews(0, 1, output.GetAddressOf(), nullptr);
        };
        if (s.reusable && shadows && shadowKeys[key].lock() == shadow) {
            transfer(false);
#ifdef YR_DX11_VOXEL_CHECK
            ++shadowHits;
#endif
            return true;
        }

        Constants params{};
        params.slot = slot;
        params.flags = 16u;
        if (s.contour) {
            params.flags |= 32u;
            if (previous && previous->parts.data() == s.contour->parts.data()
                && previous->parts.size() == s.contour->parts.size()
                && previous->indexTranslation.data() == s.contour->indexTranslation.data()) {
                params.startIndex = slot - 1;
#ifdef YR_DX11_VOXEL_CHECK
                ++contourReuses;
#endif
            } else {
                // Crossing a batch or rebuilding on another device. A spare
                // slot receives the original body, including its first turret.
                if (spareDirty) {
                    Constants reset{};
                    reset.slot = spare;
                    reset.flags = 8u | 64u;
                    YR_VXL_ADD(constant_upload_bytes,sizeof(reset));
                    context.UpdateSubresource(constants.Get(), 0, nullptr, &reset, 0, 0);
                    YR_VXL_ADD(reset_dispatch,1);
                    context.Dispatch(Pixels / 64, 1, 1);
                }
                if (!ProjectComposite(context, *s.contour, spare, scratchCleared)) return false;
                spareDirty = true;
                params.startIndex = spare;
            }
        }

        auto* model = ModelView(s.endOffsets);
        if (!model) return false;
        params.origin = s.origin;
        params.stepX = s.stepX;
        params.stepY = s.stepY;
        params.strideX = s.left;
        params.strideY = s.top;
        params.xCount = s.columns;
        params.yCount = s.rows;
        context.CSSetShaderResources(0, 1, &model);
        YR_VXL_ADD(constant_upload_bytes,sizeof(params));
        context.UpdateSubresource(constants.Get(), 0, nullptr, &params, 0, 0);
        YR_VXL_ADD(shadow_dispatch,1);
        context.Dispatch((s.columns * s.rows + 63) / 64, 1, 1);
        ID3D11ShaderResourceView* none = nullptr;
        context.CSSetShaderResources(0, 1, &none);
#ifdef YR_DX11_VOXEL_CHECK
        ++shadowProjections;
#endif
        if (s.reusable && shadows) {
            transfer(true);
            shadowKeys[key] = shadow;
        }
        return true;
    }

    // Fixed GPU offsets survive LRU reordering. The index never pins model
    // storage and the entire cache belongs to the current DX11 device.
    static constexpr unsigned BatchSize = 16;
    struct BatchData {
        struct Job {
            unsigned left, top, width, height;
            unsigned count, slot, radius, remap;
            struct Item {
                CompositeConstants::Part shape;
                std::uint8_t pose[64]; // BakeParams::Part up to shades
            } items[MaxParts];
        } jobs[BatchSize];
        std::uint8_t tables[BatchSize * (512 + MaxParts * normalsSize)];
    };
    static_assert(sizeof(BatchData::Job) == 320 && sizeof(BatchData) == 25600);
    static constexpr unsigned ColumnWidth = 4; // ProjectGroup uses literal SM5 resource indices.
    struct ColumnJob {
        Constants params;
        std::uint8_t shades[normalsSize];
    };
    static_assert(sizeof(ColumnJob) == 368);
    struct Column {
        const VoxelProjectionInput* input;
        const VoxelProjectionPart* part;
        unsigned offset;
    };
    struct Run {
        // References live only until the current Project call drains the run.
        Column columns[BatchSize * MaxParts];
        unsigned pending{};

        unsigned count{}, width{}, height{}, bytes{}, transientPixels{};
        const VoxelProjectionInput* light{};
        bool normals{};
        // One preceding pair of remaps (256/512) and one shade table per
        // part. Constant-time reuse without a per-draw dictionary.
        unsigned last[2 + MaxParts]{};
    };
    struct Atlas {
        BatchData batch;
        ComPtr<ID3D11Buffer> columnConstants;
        ComPtr<ID3D11ComputeShader> columnKernel;
        ComPtr<ID3D11UnorderedAccessView> transient;
        bool transientFailed{};
        static constexpr unsigned SmallPixels = 2048, SmallPages = 1024;
        static constexpr unsigned LargePixels = 16384, LargePages = 128;
        static constexpr unsigned Split = SmallPages * SmallPixels;
        static constexpr unsigned Bytes = (Split + LargePages * LargePixels) * sizeof(VoxelBake::Texel);
        static constexpr unsigned Blocks = 8, BlockPixels = Bytes / sizeof(VoxelBake::Texel);
        static_assert(Bytes == 16 * 1024 * 1024 && Blocks * Bytes == 128 * 1024 * 1024);
        struct Block {
            ComPtr<ID3D11Buffer> buffer;
            ComPtr<ID3D11ShaderResourceView> view;
        };
        Block storage[Blocks];
        ID3D11ShaderResourceView* views[Blocks + 1]{}; // t1 lighting, t2..9 poses
        unsigned allocated{};
        bool full{};
        // A whole projection window can touch at most one page per layer.
        // A lone oversized input has at most MaxParts atlas candidates.
        // Mixed composites can therefore execute without evicting queued pages.
        static_assert(MaxLayers <= (std::min)(SmallPages, LargePages) && MaxParts <= MaxLayers);
        struct Key {
            std::uintptr_t model;
            VoxelLayerTransform transform;
            bool operator==(const Key&) const = default;
        };
        struct Hash {
            std::size_t operator()(const Key& key) const noexcept
            {
                const auto& t = key.transform;
                return (key.model >> 4) ^ (t.origin + 31u * t.stepX + 101u * t.stepY + t.stepZ)
                    ^ (std::size_t(t.depth.origin) << 17) ^ t.startIndex;
            }
        };
        struct Page {
            Key key{};
            std::weak_ptr<const VoxelModel> source;
            unsigned offset{}, left{}, top{}, width{}, height{};
        };
        std::list<Page> compact, large;
        std::unordered_map<Key, std::list<Page>::iterator, Hash> index;
        VoxelBake::Workspace workspace;
        std::vector<VoxelBake::Texel> pixels;
        ComPtr<ID3D11Buffer> constants, batchConstants;
        ComPtr<ID3D11ComputeShader> kernel, filtered, batchKernel;
    };
    struct BakeParams {
        // Matches BatchPixel. Each part selects its own storage.
        static constexpr unsigned Relight = 1, Transient = 2;
        struct Part {
            unsigned left, top, width, height;
            unsigned offset, lit, reserved[2];
            VoxelIncidentLight incident;
            unsigned normalBase;
            VoxelGloss gloss;
            std::uint8_t shades[256];
        };
        Part parts[MaxParts];
    };
    static_assert(sizeof(BakeParams::Part) == 320 && offsetof(BakeParams::Part, shades) == 64);
    std::unique_ptr<Atlas> atlas;
    bool atlasFailed{};
#ifdef YR_DX11_VOXEL_CHECK
    std::uint64_t atlasBakes{}, atlasHits{}, mixedCompositions{}, atlasDispatches{}, columnGroups{}, groupedParts{};
    bool singleColumns{};
#endif

    bool AddBlock(Atlas& a)
    {
        if (a.full || a.allocated == Atlas::Blocks) return false;
        Atlas::Block next;
        if (!MakeRawBuffer(Atlas::Bytes, nullptr, next.buffer) ||
            !MakeRawView(*next.buffer.Get(), Atlas::Bytes, next.view)) {
            a.full = true;
            return false;
        }
        a.storage[a.allocated] = std::move(next);
        a.views[1 + a.allocated] = a.storage[a.allocated].view.Get();
        ++a.allocated;
        YR_VXL_ADD(atlas_alloc_bytes,Atlas::Bytes);
        return true;
    }

    void BindAtlas(ID3D11DeviceContext& context, bool enable)
    {
        ID3D11ShaderResourceView* empty[Atlas::Blocks + 1]{};
        atlas->views[0] = lightingView.Get();
        context.CSSetShaderResources(1, atlas->allocated + 1, enable ? atlas->views : empty);
    }

    bool MakeAtlas()
    {
        auto next = std::make_unique<Atlas>();
        next->index.reserve(Atlas::SmallPages + Atlas::LargePages);
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(BakeParams);
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        if (!CreateRasterProgram<true>(*device.Get(), "ComposeBaked", next->kernel.GetAddressOf())
            || !CreateRasterProgram<true>(*device.Get(), "ComposeBakedShadow", next->filtered.GetAddressOf())
            || FAILED(device->CreateBuffer(&desc, nullptr, &next->constants))
            || !CreateRasterProgram<true>(*device.Get(), "ComposeBatch", next->batchKernel.GetAddressOf())
            || !AddBlock(*next)) return false;
        desc.ByteWidth = sizeof(BatchData);
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(device->CreateBuffer(&desc, nullptr, &next->batchConstants))) return false;
        // This kernel is optional. A missing shader/buffer leaves the
        // compact single-layer path and the regular atlas usable.
        desc.ByteWidth = ColumnWidth * sizeof(ColumnJob);
        if (CreateRasterProgram<true>(*device.Get(), "ProjectGroup", next->columnKernel.GetAddressOf()) &&
            FAILED(device->CreateBuffer(&desc, nullptr, &next->columnConstants))) next->columnKernel.Reset();
        atlas = std::move(next);
        return true;
    }

    bool PreparePage(ID3D11DeviceContext& context, const VoxelProjectionPart& part, BakeBudget& budget,
        BakeParams::Part& params)
    {
        const auto& layer = part.layer;
        const auto& source = *layer.SourceModel();
        const Atlas::Key key{reinterpret_cast<std::uintptr_t>(source.get()), VoxelLayerTransform::From(layer)};
        auto& a = *atlas;
        const auto found = a.index.find(key);
        auto current = found != a.index.end() ? found->second : a.compact.end();
        if (found != a.index.end() && !current->source.expired()) {
            auto& pool = current->offset % Atlas::BlockPixels < Atlas::Split ? a.compact : a.large;
            pool.splice(pool.begin(), pool, current);
            if (!current->width) return false;
            YR_VXL_ADD(baked_hits,1);
#ifdef YR_DX11_VOXEL_CHECK
            ++atlasHits;
#endif
        } else {
            YR_VXL_ADD(baked_misses,1);
            // Keep the old four-attempt worst case for expensive decodes.
            const unsigned cost = LayerVolume(layer) > 128 * 1024 || layer.bytes.size() > 64 * 1024 ? 4 : 1;
            if (budget.remaining < cost) return false;
            budget.remaining -= cost;
            // Charge only new page generation and upload. Reuse remains
            // unlimited. Never interrupt a page or wait for GPU completion.
            struct ChargeBake {
                using Clock = std::chrono::steady_clock;
                BakeBudget& budget;
                Clock::time_point start = Clock::now();
                ~ChargeBake() {
                    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now()-start).count();
                    YR_VXL_ADD(bake_us, us);
                    YR_VXL_ADD(bake_attempts, 1);
                    if (!budget.micros) return;
                    if (us >= budget.micros) {
                        YR_VXL_ADD(bake_limit_hits, 1);
                        budget.remaining = 0;
                    } else budget.micros -= unsigned(us);
                }
            } charge{budget};
            a.pixels.clear();
            VoxelBake::Tile tile;
            const bool valid = a.workspace.Bake(part, a.pixels, tile) && a.pixels.size() <= Atlas::LargePixels;
            if (found != a.index.end()) {
                // A new model at this address may need a different size class.
                auto& old = current->offset % Atlas::BlockPixels < Atlas::Split ? a.compact : a.large;
                old.splice(old.end(), old, current);
                current->key = {};
                a.index.erase(found);
            }
            const bool compact = !valid || a.pixels.size() <= Atlas::SmallPixels;
            auto& pool = compact ? a.compact : a.large;
            const unsigned perBlock = compact ? Atlas::SmallPages : Atlas::LargePages;
            if ((!pool.empty() && !pool.back().key.model)
                || (pool.size() == a.allocated * perBlock && !AddBlock(a))) {
                if (pool.back().key.model) a.index.erase(pool.back().key);
                pool.splice(pool.begin(), pool, std::prev(pool.end()));
            } else {
                const unsigned n = unsigned(pool.size());
                pool.emplace_front();
                pool.front().offset = n / perBlock * Atlas::BlockPixels + (compact ? 0 : Atlas::Split)
                    + n % perBlock * (compact ? Atlas::SmallPixels : Atlas::LargePixels);
            }
            current = pool.begin();
            a.index.emplace(key, current);
            auto& page = *current;
            page.key = key;
            page.source = source;
            page.width = valid ? tile.width : 0;
            if (!valid) return false;
            page.left = tile.left;
            page.top = tile.top;
            page.height = tile.height;
            const UINT begin = page.offset % Atlas::BlockPixels * 4;
            const UINT bytes = UINT(a.pixels.size()) * 4;
            const D3D11_BOX box{begin, 0, 0, begin + bytes, 1, 1};
            context.UpdateSubresource(a.storage[page.offset / Atlas::BlockPixels].buffer.Get(), 0, &box, a.pixels.data(), 0, 0);
            YR_VXL_ADD(baked_upload_bytes,bytes);
#ifdef YR_DX11_VOXEL_CHECK
            ++atlasBakes;
#endif
        }
        const auto& page = *current;
        params.left = page.left;
        params.top = page.top;
        params.width = page.width;
        params.height = page.height;
        params.offset = page.offset;
        return true;
    }

    unsigned PrepareAtlas(ID3D11DeviceContext& context, const VoxelProjectionInput& input,
        BakeBudget& budget, BakeParams& params, const VoxelProjectionInput*& light)
    {
        if (atlasFailed) return 0;
        unsigned mask = 0;
        for (unsigned i = 0; i < input.parts.size(); ++i) {
            const auto& part = input.parts[i];
            const auto& layer = part.layer;
            // Animated multi-layer models still need per-layer light bases.
            // Bound both the encoded spans and worst-case decoded samples.
            // Sparse airships have a large enclosing box but little RLE data.
            if (part.extra.count || !layer.SourceModel() || layer.bytes.size() > 512 * 1024 ||
                LayerVolume(layer) > 2 * 1024 * 1024) continue;
            const bool lit = layer.lighting && !layer.colorOnly;
            if (lit && light && layer.palette.data() != light->palette.data()) continue;
            auto& p = params.parts[i];
            try {
                if (!atlas) {
                    if (!budget.remaining) break;
                    if (!MakeAtlas()) {
                        atlasFailed = true;
                        return 0;
                    }
                }
                if (!PreparePage(context, part, budget, p)) continue;
            } catch (const std::bad_alloc&) {
                atlasFailed = true;
                return 0;
            }
            mask |= 1u << i;
            p.lit = lit;
            if (lit) {
                light = &layer;
                std::memcpy(p.shades, layer.normalShades.data(), normalsSize);
                if (input.incident.Active() || input.gloss.strength > 0) {
                    Constants basis{};
                    SetIncident(basis, layer, input.incident, input.gloss);
                    p.incident = basis.incident;
                    p.normalBase = basis.normalOffset;
                    p.gloss = basis.gloss;
                }
            }
        }
        return mask;
    }

    bool ProjectGroup(ID3D11DeviceContext& context, const Column* jobs, unsigned count,
        const VoxelProjectionInput* light)
    {
        if (count == 1) {
            const auto& j = jobs[0];
            return ProjectLayer(context, j.part->layer, j.offset, j.input->incident, j.input->gloss, {}, j.part, true);
        }
        // A later ModelView can evict an earlier SRV from the resident LRU.
        ComPtr<ID3D11ShaderResourceView> keep[ColumnWidth];
        ID3D11ShaderResourceView* views[1 + ColumnWidth]{light ? lightingView.Get() : nullptr};
        ColumnJob data[ColumnWidth]{};
        unsigned columns = 0;
        bool normals = false;
        for (unsigned i = 0; i < count; ++i) {
            const auto& j = jobs[i];
            const auto& part = *j.part;
            const auto& layer = part.layer;
            keep[i] = ModelView(layer.bytes, layer.SourceModel());
            if (!keep[i]) return false;
            views[i + 1] = keep[i].Get();
            auto& p = data[i].params;
            p = LayerParams(layer, layer, j.offset, 0, j.input->incident, j.input->gloss);
            p.flags |= 4u | 32u;
            p.sourceX = part.sourceX;
            p.sourceY = part.sourceY;
            p.width = part.width;
            p.height = part.height;
            if (layer.lighting) std::memcpy(data[i].shades, layer.normalShades.data(), normalsSize);
            normals |= p.normalOffset != 0;
            columns = (std::max)(columns, layer.xCount * layer.yCount);
        }
        if (light) UpdateLighting(context, *light);
        if (normals) EnsureNormals(context);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        auto* buffer = atlas->columnConstants.Get();
        if (FAILED(context.Map(buffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return false;
        std::memcpy(mapped.pData, data, count * sizeof(ColumnJob));
        context.Unmap(buffer, 0);
        context.CSSetConstantBuffers(3, 1, &buffer);
        context.CSSetShaderResources(1, count + 1, views);
        context.CSSetShader(atlas->columnKernel.Get(), nullptr, 0);
        context.Dispatch((columns + 63) / 64, count, 1);
        YR_VXL_ADD(column_dispatch,1);
        YR_VXL_ADD(pose_bypass,count);
        YR_VXL_ADD(constant_upload_bytes,count * sizeof(ColumnJob));
#ifdef YR_DX11_VOXEL_CHECK
        ++columnGroups;
        groupedParts += count;
#endif
        ID3D11ShaderResourceView* empty[1 + ColumnWidth]{};
        context.CSSetShaderResources(1, count + 1, empty);
        ID3D11Buffer* none{};
        context.CSSetConstantBuffers(3, 1, &none);
        context.CSSetShader(kernel.Get(), nullptr, 0);
        return true;
    }

    bool ProjectCrops(ID3D11DeviceContext& context, const Run& run)
    {
        unsigned width = atlas->columnKernel ? ColumnWidth : 1;
#ifdef YR_DX11_VOXEL_CHECK
        if (singleColumns) width = 1;
#endif
        constexpr unsigned zero[4]{};
        context.ClearUnorderedAccessViewUint(atlas->transient.Get(), zero);
        context.CSSetUnorderedAccessViews(0, 1, atlas->transient.GetAddressOf(), nullptr);
        // The normal-to-shade tables are per part, the VPL is shared.
        for (unsigned first = 0; first < run.pending;) {
            unsigned count = 0;
            const VoxelProjectionInput* light = nullptr;
            while (count < width && first + count < run.pending) {
                const auto& layer = run.columns[first + count].part->layer;
                if (layer.lighting && !layer.colorOnly) {
                    if (light && light->palette.data() != layer.palette.data() &&
                        std::memcmp(light->palette.data(), layer.palette.data(), paletteSize)) break;
                    light = &layer;
                }
                ++count;
            }
            if (!ProjectGroup(context, run.columns + first, count, light)) return false;
            first += count;
        }
        context.CSSetUnorderedAccessViews(0, 1, output.GetAddressOf(), nullptr);
        return true;
    }

    bool FlushBatch(ID3D11DeviceContext& context, Run& run)
    {
        if (!run.count) return true;
        if (run.pending && !ProjectCrops(context, run)) return false;
        auto& a = *atlas;
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context.Map(a.batchConstants.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return false;
        const auto jobBytes = run.count * sizeof(BatchData::Job);
        std::memcpy(mapped.pData, a.batch.jobs, jobBytes);
        std::memcpy(static_cast<std::uint8_t*>(mapped.pData) + offsetof(BatchData, tables),
            a.batch.tables, run.bytes);
        context.Unmap(a.batchConstants.Get(), 0);
        if (run.light) UpdateLighting(context, *run.light);
        if (run.normals) EnsureNormals(context);
        BindAtlas(context, true);
        context.CSSetConstantBuffers(2, 1, a.batchConstants.GetAddressOf());
        if (run.transientPixels) context.CSSetUnorderedAccessViews(1, 1, a.transient.GetAddressOf(), nullptr);
        context.CSSetShader(a.batchKernel.Get(), nullptr, 0);
        context.Dispatch((run.width + 15) / 16, (run.height + 15) / 16, run.count);
        if (run.transientPixels) {
            ID3D11UnorderedAccessView* none = nullptr;
            context.CSSetUnorderedAccessViews(1, 1, &none, nullptr);
        }
        YR_VXL_ADD(constant_upload_bytes,jobBytes + run.bytes);
        YR_VXL_ADD(batch_dispatch,1);
        YR_VXL_ADD(batch_slots,run.count);
#ifdef YR_DX11_VOXEL_CHECK
        ++atlasDispatches;
#endif
        BindAtlas(context, false);
        ID3D11Buffer* none = nullptr;
        context.CSSetConstantBuffers(2, 1, &none);
        context.CSSetShader(kernel.Get(), nullptr, 0);
        run = {};
        return true;
    }

    // Reserve the entire composite before writing its first part. A VPL
    // change can drain the run too, so it must precede all offset assignment.
    bool ReserveBatch(ID3D11DeviceContext& context, Run& run, const VoxelProjectionInput* light, unsigned pixels)
    {
        if (run.count == BatchSize || pixels > Pixels - run.transientPixels ||
            (run.light && light && run.light->palette.data() != light->palette.data() &&
             std::memcmp(run.light->palette.data(), light->palette.data(), paletteSize)))
            return FlushBatch(context, run);
        return true;
    }

    void QueueBatch(Run& run, const CompositeConstants& params, const BakeParams& baked,
        const VoxelProjectionInput* light, std::span<const std::uint8_t> translation)
    {
        if (light) run.light = light;
        auto& data = atlas->batch;
        const auto table = [&](unsigned key, const std::uint8_t* src, unsigned bytes) {
            auto& last = run.last[key];
            if (!last || std::memcmp(data.tables + last - 1, src, bytes)) {
                last = run.bytes + 1;
                std::memcpy(data.tables + run.bytes, src, bytes);
                run.bytes += bytes;
            }
            return (last - 1) / 16;
        };
        auto& job = data.jobs[run.count++];
        job.left = params.left;
        job.top = params.top;
        job.width = params.width;
        job.height = params.height;
        job.slot = params.slot;
        job.count = params.count;
        job.radius = params.radius;
        job.remap = table(translation.size() == 512, translation.data(), unsigned(translation.size()));
        for (unsigned i = 0; i < params.count; ++i) {
            const auto& part = baked.parts[i];
            auto& item = job.items[i];
            item.shape = params.parts[i];
            item.shape.baked = part.lit == BakeParams::Relight ? table(2 + i, part.shades, normalsSize) : 0;
            std::memcpy(item.pose, &part, sizeof(item.pose));
            run.normals |= part.normalBase != 0;
        }
        run.width = (std::max)(run.width, params.width);
        run.height = (std::max)(run.height, params.height);
    }

    static unsigned CompactPixels(const VoxelProjectionInput& input, unsigned mask)
    {
        unsigned pixels = 0;
        for (unsigned i = 0; i < input.parts.size(); ++i) {
            if (mask & (1u << i)) continue;
            const auto& part = input.parts[i];
            // Buffered neighbours and multilayer order resets address a
            // full plane. Leave the entire composite on scratch in that case.
            if (part.extra.count || part.layer.depth.enabled || !part.layer.SourceModel()) return 0;
            pixels += part.width * part.height;
        }
        return pixels <= Pixels ? pixels : 0;
    }

    bool ProjectComposite(ID3D11DeviceContext& context, const VoxelProjectionInput& input, unsigned slot,
        bool& scratchCleared, Run* run = nullptr, BakeBudget* budget = nullptr)
    {
        BakeParams baked{};
        const VoxelProjectionInput* light = nullptr;
        const unsigned mask = budget ? PrepareAtlas(context, input, *budget, baked, light) : 0;
        const bool allBaked = mask == (1u << input.parts.size()) - 1;
        unsigned compact = 0;
        if (!allBaked && budget && run && atlas && !atlasFailed && !atlas->transientFailed) {
            compact = CompactPixels(input, mask);
            if (compact && !atlas->transient && !MakeProjectionBuffer(Pixels, atlas->transient, nullptr)) {
                atlas->transientFailed = true;
                compact = 0;
            }
        }
        const bool batched = allBaked || compact;
        if (batched && !ReserveBatch(context, *run, light, compact)) return false;
        if (!batched) {
            // Scratch is independent of queued atlas jobs, which only write
            // their own final slots. Project flushes before any contour read.
            if (input.shadowRadius && !shadowKernel &&
                !CreateRasterProgram<true>(*device.Get(), "ComposeShadow", shadowKernel.GetAddressOf())) return false;
            if (!MakeScratch()) return false;
        }
        constexpr unsigned clear[4]{};
        auto* scratchTarget = scratch.Get();
        if (!scratchCleared && !batched) {
            context.ClearUnorderedAccessViewUint(scratchTarget, clear);
            scratchCleared = true;
        }
        if (!batched) context.CSSetUnorderedAccessViews(0, 1, &scratchTarget, nullptr);

        CompositeConstants params{};
        params.slot = slot;
        VoxelPose::CompositeRect area;
        for (const auto& part : input.parts) {
            const unsigned cached = (mask >> params.count) & 1u;
            if (!cached && compact) {
                auto& item = baked.parts[params.count];
                item.offset = run->transientPixels;
                item.lit = BakeParams::Transient;
                run->columns[run->pending++] = {&input, &part, item.offset};
                run->transientPixels += part.width * part.height;
            } else if (!cached) {
                if (!ProjectLayer(context, part.layer, params.count, input.incident, input.gloss, part.extra, &part)) return false;
                // Buffered projection may write outside the crop.
                if (part.layer.depth.enabled) scratchCleared = false;
            }
            params.parts[params.count++] = {part.sourceX, part.sourceY, part.width, part.height, part.destX, part.destY,
                part.remapIndex ? 256u : 0u, cached};
            area.Include(part);
        }
        area.Expand(input.shadowRadius);
        params.left = area.left;
        params.top = area.top;
        params.width = area.right - area.left;
        params.height = area.bottom - area.top;
        unsigned tile = 8;
        if (const unsigned r = input.shadowRadius) {
            params.radius = r;
            tile = 16;
            if (!batched) scratchCleared = false;
        }
        if (batched) {
            YR_VXL_ADD(baked_parts,(mask & 1u) + ((mask >> 1) & 1u) + (mask >> 2));
            QueueBatch(*run, params, baked, light, input.indexTranslation);
            return true;
        }

        std::memcpy(params.translation, input.indexTranslation.data(), input.indexTranslation.size());

        ID3D11UnorderedAccessView* targets[]{output.Get(), scratchTarget};
        auto* composeParams = composeConstants.Get();
        context.CSSetUnorderedAccessViews(0, 2, targets, nullptr);
        if (mask) {
            if (light) {
                UpdateLighting(context, *light);
                if (input.incident.Active() || input.gloss.strength > 0) EnsureNormals(context);
            }
            BindAtlas(context, true);
            context.UpdateSubresource(atlas->constants.Get(), 0, nullptr, &baked, 0, 0);
            context.CSSetConstantBuffers(1, 1, atlas->constants.GetAddressOf());
            context.CSSetShader(params.radius ? atlas->filtered.Get() : atlas->kernel.Get(), nullptr, 0);
            YR_VXL_ADD(constant_upload_bytes,sizeof(baked));
            YR_VXL_ADD(baked_parts,(mask & 1u) + ((mask >> 1) & 1u) + (mask >> 2));
            YR_VXL_ADD(baked_mixed,1);
#ifdef YR_DX11_VOXEL_CHECK
            ++mixedCompositions;
#endif
        } else {
            context.CSSetShader(params.radius ? shadowKernel.Get() : composeKernel.Get(), nullptr, 0);
        }
        YR_VXL_ADD(constant_upload_bytes,sizeof(params));
        context.UpdateSubresource(composeParams, 0, nullptr, &params, 0, 0);
        context.CSSetConstantBuffers(0, 1, &composeParams);
#ifdef YR_ZEP_BENCHMARK
        if (params.radius) YR_VXL_ADD(filtered_dispatch,1);
        else YR_VXL_ADD(compose_dispatch,1);
#endif
        context.Dispatch((params.width + tile - 1) / tile, (params.height + tile - 1) / tile, 1);
        if (mask) {
            ID3D11Buffer* noParams{};
            BindAtlas(context, false);
            context.CSSetConstantBuffers(1, 1, &noParams);
        }
        ID3D11UnorderedAccessView* noScratch{};
        context.CSSetUnorderedAccessViews(1, 1, &noScratch, nullptr);
        auto* layerParams = constants.Get();
        context.CSSetConstantBuffers(0, 1, &layerParams);
        context.CSSetShader(kernel.Get(), nullptr, 0);
        return true;
    }
};

Dx11VoxelRaster::Dx11VoxelRaster() = default;
Dx11VoxelRaster::~Dx11VoxelRaster() = default;

#ifdef YR_DX11_VOXEL_CHECK
Dx11VoxelRaster::ResidencyStats Dx11VoxelRaster::Get_Residency_Stats() const
{
    if (!state) return {};
    return {static_cast<unsigned>(state->models.size()), state->modelBytes,
        state->modelUploads, state->uploadedModelBytes,
        state->shadowProjections, state->shadowHits, state->contourReuses, state->depthHits,
        state->atlasBakes, state->atlasHits, state->mixedCompositions, state->atlasDispatches,
        state->columnGroups, state->groupedParts};
}

void Dx11VoxelRaster::Single_Columns_For_Test(bool single)
{
    if (state) state->singleColumns = single;
}
#endif

ID3D11ShaderResourceView* Dx11VoxelRaster::Project(ID3D11Device& device,
    ID3D11DeviceContext& context, std::span<const VoxelProjectionInput> projections, Reads reads)
{
    static_assert(MaxSlots == 128);
    std::uint32_t clearMask[4]{};
    const auto mark = [&](unsigned plane) {
        clearMask[plane >> 5] |= 1u << (plane & 31u);
    };
    unsigned layers = 0;
    bool needsSpare = false;
    const auto valid = [&](const VoxelProjectionInput& input) {
        unsigned count;
        if (!Is_Valid_Voxel_Projection(input, &count)) return false;
        if (input.indexTranslation.empty()) {
            const auto index = unsigned(&input - projections.data());
            mark(index);
            if (input.shadow && input.shadow->contour) {
                // A mask may sample anywhere in the previous slot or
                // reconstruct the contour in a dedicated spare plane.
                if (index) mark(index - 1);
                needsSpare = true;
            }
        }
        layers += count;
        // A single vehicle can have up to three 64-layer parts. It uses one
        // final slot and streams each part into its existing scratch plane.
        return layers <= MaxLayers || projections.size() == 1;
    };
    if (device.GetFeatureLevel() < D3D_FEATURE_LEVEL_11_0
        || context.GetType() != D3D11_DEVICE_CONTEXT_IMMEDIATE || projections.empty()
        || projections.size() > MaxSlots || !std::ranges::all_of(projections, valid)) return nullptr;

    ComPtr<ID3D11Device> contextDevice;
    context.GetDevice(contextDevice.GetAddressOf());
    if (contextDevice.Get() != &device) return nullptr;

    if (state && state->device.Get() != &device) state.reset();
    if (!state) {
        auto next = std::make_unique<State>();
        if (!next->Initialize(device)) return nullptr;
        state = std::move(next);
    }

    const auto spare = static_cast<unsigned>(projections.size());
    if (!state->MakeOutput((spare + unsigned(needsSpare)) * Pixels)) return nullptr;
    const auto planes = spare + unsigned(needsSpare);
    const unsigned dirty = std::popcount(clearMask[0]) + std::popcount(clearMask[1]) +
        std::popcount(clearMask[2]) + std::popcount(clearMask[3]) + unsigned(needsSpare);
    // The UAV keeps its high-water allocation. A tiny tail after a full
    // window should not clear all 32 MiB again.
    const bool full = reads == Reads::FullSlot || dirty * 2 * Pixels >= state->outputCapacity;
    if (full) {
        constexpr unsigned clear[4]{};
        context.ClearUnorderedAccessViewUint(state->output.Get(), clear);
    }
    YR_VXL_ADD(projection_clear_bytes, (full ? state->outputCapacity : dirty * Pixels) * sizeof(unsigned));
    YR_VXL_ADD(projection_skipped_bytes, full ? 0 : (state->outputCapacity - dirty * Pixels) * sizeof(unsigned));
    ID3D11Buffer* constants[] = {state->constants.Get()};
    ID3D11UnorderedAccessView* output[] = {state->output.Get()};
    context.CSSetShader(state->kernel.Get(), nullptr, 0);
    context.CSSetConstantBuffers(0, 1, constants);
    context.CSSetUnorderedAccessViews(0, 1, output, nullptr);

    if (!full && dirty) {
        Constants reset{};
        reset.flags = 8u | 256u;
        if (needsSpare && spare < MaxSlots) mark(spare);
        reset.xCount = clearMask[0];
        reset.yCount = clearMask[1];
        reset.zCount = clearMask[2];
        reset.byteCount = clearMask[3];
        context.UpdateSubresource(state->constants.Get(), 0, nullptr, &reset, 0, 0);
        YR_VXL_ADD(constant_upload_bytes, sizeof(reset));
        YR_VXL_ADD(reset_dispatch, 1);
        context.Dispatch(4096 / 64, planes, 1);
    }

    unsigned slot = 0;
    bool scratchCleared = false, spareDirty = false;
    State::Run run;
    for (const auto& input : projections) {
        // A shadow may read its predecessor's contour from the output UAV.
        if (input.indexTranslation.empty() && !state->FlushBatch(context, run)) break;
        if (input.shadow) {
            if (!state->ProjectShadow(context, input.shadow, slot, spare,
                    slot ? &projections[slot - 1] : nullptr, scratchCleared, spareDirty)) break;
        } else if (input.parts.empty()) {
            if (!state->ProjectLayer(context, input, slot, input.incident, input.gloss)) break;
        } else if (input.indexTranslation.empty()) {
            // One shared VXL and lighting table. Order all layers directly in
            // the final slot, without allocating scratch or dispatching Compose.
            const auto& part = input.parts.front();
            if (!state->ProjectLayer(context, part.layer, slot, input.incident, input.gloss, part.extra)) break;
        } else if (!state->ProjectComposite(context, input, slot, scratchCleared, &run, useAtlas ? &bakeBudget : nullptr)) break;
        ++slot;
    }
    const bool success = slot == projections.size() && state->FlushBatch(context, run);
    ID3D11UnorderedAccessView* noOutput = nullptr;
    ID3D11Buffer* noConstants = nullptr;
    context.CSSetUnorderedAccessViews(0, 1, &noOutput, nullptr);
    context.CSSetConstantBuffers(0, 1, &noConstants);
    context.CSSetShader(nullptr, nullptr, 0);
    return success ? state->outputView.Get() : nullptr;
}

} // namespace YR::Display
