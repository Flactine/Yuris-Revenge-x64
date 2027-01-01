// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dx11_voxel_raster.h"
#include <cstring>

// Store the winning sample before lighting. Offline validation and the
// opt-in DX11 atlas share this decoder. No model or tile is serialized.
namespace YR::Display::VoxelBake {

struct Texel {
    std::uint8_t color{}, normal{}, layer{}, z{}; // 0 = unwritten, layers 1..64
};
static_assert(sizeof(Texel) == 4);

struct Tile {
    VoxelModelHandle model;
    VoxelLayerTransform first{};
    VoxelExtraLayers extra;
    unsigned left{}, top{}, width{}, height{};
    std::size_t offset{};

    bool Matches(const VoxelProjectionPart& part) const
    {
        const auto* source = part.layer.SourceModel();
        return source && *source == model && first == VoxelLayerTransform::From(part.layer)
            && std::ranges::equal(extra.View(), part.extra.View());
    }
};

inline std::uint8_t Shade(const Texel& pixel, const VoxelProjectionPart& part)
{
    if (!pixel.layer || pixel.layer > 1 + part.extra.count) return 0;
    const auto& light = part.layer;
    if (!light.lighting || (pixel.layer == 1 ? light.colorOnly : part.extra.View()[pixel.layer-2].colorOnly))
        return pixel.color;
    const unsigned shade = (std::min)(31u, unsigned(light.normalShades[pixel.normal]));
    return light.palette[shade * 256 + pixel.color];
}

// Plane coordinates stay in the original 256x256 space. Cropping takes
// place after resolving ALL layers, including writes outside the SHP crop.
class Workspace {
    static constexpr unsigned W = Dx11VoxelRaster::Width;
    std::vector<Texel> plane = std::vector<Texel>(Dx11VoxelRaster::Pixels);
    unsigned left{}, top{}, right{}, bottom{};

    void Store(unsigned at, Texel value)
    {
        plane[at] = value;
        const unsigned x = at % W, y = at / W;
        left = (std::min)(left, x);
        top = (std::min)(top, y);
        right = (std::max)(right, x + 1);
        bottom = (std::max)(bottom, y + 1);
    }

    // Decode each ordered column once. A later accepted UseBuffer write
    // can lower its neighbor's Z, so these events cannot be sorted by Z.
    bool Layer(const VoxelProjectionInput& in, std::uint8_t layer)
    {
        if (!Is_Valid_Voxel_Projection(in) || !in.parts.empty() || in.shadow) return false;
        const auto word = [&](unsigned table, unsigned index) {
            std::int32_t value;
            std::memcpy(&value, in.bytes.data() + table + index * 4, 4);
            return value;
        };
        const auto data = in.bytes.subspan(in.columnData);
        const auto& dz = in.depth;
        const unsigned stride = in.colorOnly ? 1u : 2u;
        for (unsigned y = 0; y < in.yCount; ++y) {
            for (unsigned x = 0; x < in.xCount; ++x) {
                const unsigned column = in.startIndex + x * in.strideX + y * in.strideY;
                const int first = word(in.startTable, column), last = word(in.endTable, column);
                if (first == -1 && last == -1) continue;
                if (first < 0 || last < first || unsigned(last) >= data.size()) return false;
                auto runs = data.subspan(first, last - first + 1);
                unsigned xy = in.origin + x * in.stepX + y * in.stepY;
                unsigned row = (in.origin >> 16) + x * (in.stepX >> 16) + y * (in.stepY >> 16);
                unsigned z = dz.origin + x * dz.stepX + y * dz.stepY;
                const auto advance = [&](unsigned n) {
                    if (n == in.zCount) return;
                    // Legacy skip deltas multiply X and Y independently.
                    xy += (in.stepZ * n & 65535u) | ((in.stepZ & 0xffff0000u) * n);
                    row += (in.stepZ >> 16) * n;
                    z += dz.stepZ * n;
                };
                unsigned remaining = in.zCount;
                while (!runs.empty() && remaining) {
                    if (runs.size() < 3) return false;
                    const unsigned count = in.reverse ? runs.back() : runs[1];
                    const unsigned size = 3 + stride * count;
                    if (size > runs.size()) return false;
                    const auto run = in.reverse ? runs.last(size) : runs.first(size);
                    const unsigned skip = run.front();
                    if (skip + count > remaining || (dz.enabled && !skip && !count)) return false;
                    if (!in.reverse) advance(skip);
                    for (unsigned i = 0; i < count; ++i) {
                        const unsigned sample = 2 + stride * (in.reverse ? count - 1 - i : i);
                        const auto normal = in.colorOnly ? std::uint8_t{} : run[sample + 1];
                        const auto level = dz.enabled ? std::uint8_t(z >> 8) : std::uint8_t{};
                        const unsigned at = ((dz.enabled ? row : xy >> 16) & 0xff00u) | ((xy >> 8) & 255u);
                        if (!dz.enabled || level > plane[at].z) {
                            const Texel pixel{run[sample], normal, layer, level};
                            Store(at, pixel);
                            if (dz.enabled && at + 1 < plane.size()) Store(at + 1, pixel);
                        }
                        xy += in.stepZ;
                        row += in.stepZ >> 16;
                        z += dz.stepZ;
                    }
                    if (in.reverse) advance(skip);
                    remaining -= skip + count;
                    runs = in.reverse ? runs.first(runs.size() - size) : runs.subspan(size);
                }
            }
        }
        return true;
    }

public:
    // Use the same ordered neighbor writes for the full depth plane and
    // cropped atlas. The returned span lives only until the next bake.
    std::span<const Texel> BakePlane(const VoxelProjectionInput& first, const VoxelExtraLayers& extra)
    {
        if (!first.SourceModel() || extra.count > VoxelExtraLayers::Max ||
            extra.View().size() != extra.count) return {};
        std::ranges::fill(plane, Texel{});
        left = top = W;
        right = bottom = 0;
        if (!Layer(first, 1)) return {};
        std::uint8_t id = 1;
        for (const auto& transform : extra.View()) {
            if (transform.depth.enabled != first.depth.enabled ||
                !Layer(transform.View(first), ++id)) return {};
        }
        return plane;
    }

    bool Bake(const VoxelProjectionPart& part, std::vector<Texel>& atlas, Tile& tile)
    {
        const auto* source = part.layer.SourceModel();
        if (BakePlane(part.layer, part.extra).empty() || !right) return false;
        const auto width = right - left, height = bottom - top;
        const auto offset = atlas.size();
        atlas.resize(offset + width * height);
        for (unsigned y = 0; y < height; ++y)
            std::copy_n(plane.data() + (top + y) * W + left, width, atlas.data() + offset + y * width);
        tile = {*source, VoxelLayerTransform::From(part.layer), part.extra, left, top, width, height, offset};
        return true;
    }
};

// Resolve lighting at consumption time. The draw supplies the crop,
// placement and painter order, which can change without changing the tile.
inline bool Compose(std::span<const Texel> atlas, std::span<const Tile* const> tiles,
    const VoxelProjectionInput& input, std::span<std::uint8_t, Dx11VoxelRaster::Pixels> output)
{
    if (!Is_Valid_Voxel_Projection(input) || input.shadowRadius || input.indexTranslation.empty() ||
        input.parts.size() != tiles.size() || input.incident.Active() || input.gloss.strength) return false;
    for (unsigned i = 0; i < tiles.size(); ++i) {
        const auto* t = tiles[i];
        if (!t || !t->width || !t->height || !t->Matches(input.parts[i]) || t->offset > atlas.size() || t->left >= 256 || t->top >= 256 ||
            t->width > 256 - t->left || t->height > 256 - t->top ||
            t->width * t->height > atlas.size() - t->offset) return false;
    }
    std::ranges::fill(output, 0);
    for (unsigned i = 0; i < tiles.size(); ++i) {
        const auto& t = *tiles[i];
        const auto& p = input.parts[i];
        const auto endX = (std::min)(p.sourceX + p.width, t.left + t.width);
        const auto endY = (std::min)(p.sourceY + p.height, t.top + t.height);
        for (unsigned y = (std::max)(p.sourceY, t.top); y < endY; ++y) {
            for (unsigned x = (std::max)(p.sourceX, t.left); x < endX; ++x) {
                const auto color = Shade(atlas[t.offset + (y - t.top) * t.width + x - t.left], p);
                if (color) output[(p.destY + y - p.sourceY) * 256 + p.destX + x - p.sourceX] =
                    input.indexTranslation[color + (p.remapIndex ? 256 : 0)];
            }
        }
    }
    return true;
}
}
