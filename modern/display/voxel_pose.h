// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "vxl_benchmark.h"
#include "dx11_voxel_raster.h"
#include <cstring>

namespace YR::Display {

// The scene builder and the DX11 dispatcher must agree on the exact
// residency window. A single oversized composite streams through scratch.
struct VoxelWindow {
    static constexpr std::size_t MaxBytes = 32u * 1024 * 1024;
    unsigned slots{}, layers{};
    std::size_t bytes{};

    bool Append(unsigned count, std::size_t size) {
        if (slots >= Dx11VoxelRaster::MaxSlots) return false;
        if (slots && (layers >= Dx11VoxelRaster::MaxLayers || bytes >= MaxBytes ||
            count > Dx11VoxelRaster::MaxLayers - layers || size > MaxBytes - bytes)) return false;
        ++slots;
        layers += count;
        bytes += size;
        return true;
    }
};

namespace VoxelPose {
// A body and its original shadow alternate in the queue. Keep the latter
// out of the body's direct-mapped hints, including during publication.
constexpr unsigned BodyBuckets = 128;
constexpr unsigned Buckets = BodyBuckets + 32;

// Shared by the scene read check and the composite dispatch. Match the
// legacy Rect::Union growth rule: a part extending the right or bottom
// edge can add one transparent texel there. Do not move the blit anchor.
struct CompositeRect {
    unsigned left = Dx11VoxelRaster::Width, top = Dx11VoxelRaster::Height, right{}, bottom{};

    void Include(const VoxelProjectionPart& p) {
        const unsigned x = p.destX + p.width, y = p.destY + p.height;
        if (x > right) right = x + unsigned(right != 0);
        if (y > bottom) bottom = y + unsigned(bottom != 0);
        left = (std::min)(left, p.destX);
        top = (std::min)(top, p.destY);
    }

    void Expand(unsigned radius) {
        left -= (std::min)(left, radius);
        top -= (std::min)(top, radius);
        right = (std::min)(Dx11VoxelRaster::Width, right + radius);
        bottom = (std::min)(Dx11VoxelRaster::Height, bottom + radius);
    }
};

// A hint, never an identity. Queue indices can be stale after a flush or a
// partial replay. The complete snapshot must still compare equal.
inline unsigned Bucket(const VoxelProjectionInput& in, unsigned radius)
{
    if (const auto* s = in.shadow.get()) {
        const unsigned key = s->origin ^ (s->stepX * 31u + s->stepY) ^ unsigned(s->endOffsets.size());
        return BodyBuckets + ((key * 2654435769u) >> 27);
    }
    const auto& layer = in.parts.empty() ? in : in.parts.front().layer;
    const auto key = layer.origin ^ (layer.stepX * 31u + layer.stepY) ^ unsigned(layer.bytes.size());
    return ((key * 2654435769u) >> 25) ^ (radius * 19u);
}

inline bool SameBytes(std::span<const std::uint8_t> a, std::span<const std::uint8_t> b)
{
    if (a.size() != b.size()) return false;
    YR_VXL_ADD(queue_compare_bytes,a.size());
    return a.empty() || !std::memcmp(a.data(), b.data(), a.size());
}

inline bool SameLayer(const VoxelProjectionInput& a, const VoxelProjectionInput& b)
{
    const auto* left = a.SourceModel();
    const auto* right = b.SourceModel();
    if ((left || right) && (!left || !right || *left != *right)) return false;
    if (a.waterlineX != b.waterlineX || a.waterlineY != b.waterlineY ||
        a.waterlineDirX != b.waterlineDirX || a.waterlineDirY != b.waterlineDirY ||
        a.waterlineLongX != b.waterlineLongX || a.reflectionOnly != b.reflectionOnly) return false;
    return VoxelLayerTransform::From(a) == VoxelLayerTransform::From(b) &&
        a.lighting == b.lighting && (!a.lighting ||
            (SameBytes(a.normalShades, b.normalShades) && SameBytes(a.palette, b.palette))) &&
        (left || SameBytes(a.bytes, b.bytes));
}

inline bool SameLight(VoxelIncidentLight a, VoxelIncidentLight b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

// Compare at most three parts of a validated candidate. Their model spans
// can point to recycled or edited memory, so pointer equality is insufficient.
inline bool SameBody(const VoxelProjectionInput& a, const VoxelProjectionInput& b, unsigned radius)
{
    if (a.shadow || b.shadow || a.shadowRadius != radius || a.parts.size() != b.parts.size() ||
        !SameLight(a.incident, b.incident) || a.gloss != b.gloss ||
        a.waterlineX != b.waterlineX || a.waterlineY != b.waterlineY ||
        a.waterlineDirX != b.waterlineDirX || a.waterlineDirY != b.waterlineDirY ||
        a.waterlineLongX != b.waterlineLongX || a.reflectionOnly != b.reflectionOnly ||
        !SameBytes(a.indexTranslation, b.indexTranslation)) return false;
    if (a.parts.empty()) return SameLayer(a, b);
    for (std::size_t i = 0; i < a.parts.size(); ++i) {
        const auto& p = a.parts[i];
        const auto& q = b.parts[i];
        if (p.sourceX != q.sourceX || p.sourceY != q.sourceY || p.destX != q.destX || p.destY != q.destY ||
            p.width != q.width || p.height != q.height || p.remapIndex != q.remapIndex ||
            !std::ranges::equal(p.extra.View(), q.extra.View()) || !SameLayer(p.layer, q.layer)) return false;
    }
    return true;
}

inline bool Same(const VoxelProjectionInput& a, const VoxelProjectionInput& b, unsigned radius)
{
    if (!a.shadow || !b.shadow) return SameBody(a, b, radius);
    // Only the immutable mask may be shared. Left/top position the excluded
    // contour inside the mask, not the destination of the screen draw.
    if (radius || a.shadowRadius || b.shadowRadius) return false;
    if (a.shadow == b.shadow) return true;
    const auto& x = *a.shadow;
    const auto& y = *b.shadow;
    if (x.origin != y.origin || x.stepX != y.stepX || x.stepY != y.stepY ||
        x.columns != y.columns || x.rows != y.rows || x.left != y.left || x.top != y.top ||
        x.reusable != y.reusable || !SameBytes(x.endOffsets, y.endOffsets)) return false;
    if (x.contour == y.contour) return true;
    return x.contour && y.contour && SameBody(*x.contour, *y.contour, 0);
}
}
}
