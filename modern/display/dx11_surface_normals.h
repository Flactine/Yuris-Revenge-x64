// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "voxel_bake.h"
#include "voxel_pose.h"
#include <cmath>

namespace YR::Display {

// A pose is already deduplicated by the renderer. Reuse its winning VXL
// samples including the UseBuffer neighbor, but keep its native palette
// index and 24-bit atomic painter order completely untouched. Used only
// on submissions with a surface consumer. No offsets into live game data
// or strong references to unloaded models survive Build().
class Dx11SurfaceNormals {
    static constexpr unsigned Slots = 128, Ways = 4, MaxInputs = 4096;
    static constexpr unsigned MaxWords = 1u << 20;
    static constexpr unsigned Parts = Dx11VoxelRaster::MaxParts;
    static_assert(Parts == 3); // Matches SurfaceNormal in SpriteShader.
    struct Entry {
        std::weak_ptr<const VoxelModel> model;
        VoxelBake::Tile tile;
        std::vector<unsigned> pixels;
        std::uint64_t stamp{};
        unsigned offset{};
    };
    std::array<Entry, Slots> cache{};
    VoxelBake::Workspace workspace;
    std::vector<VoxelBake::Texel> texels;
    std::vector<unsigned> words;
    std::uint64_t frame{}, scenario{};
    unsigned bakes{}, budget{};

    struct Vector { float x, y, z; };
    static Vector Axis(unsigned xy, unsigned depth, bool flip)
    {
        // Same traversal reversal, scale removal and view space as SetIncident.
        const float x = float(std::int16_t(xy)), y = float(std::int16_t(xy >> 16));
        const float z = float(std::int16_t(depth));
        const float length = std::sqrt(x*x + y*y + z*z);
        const float scale = length ? (flip ? -1.f : 1.f)/length : 0.f;
        return {x*scale, y*scale, z*scale};
    }
    struct Basis {
        Vector x, y, z;
        unsigned type;
        Basis() = default;
        explicit Basis(const VoxelLayerTransform& p)
            : x(Axis(p.stepX,p.depth.stepX,p.strideX < 0)),
              y(Axis(p.stepY,p.depth.stepY,p.strideY < 0)),
              z(Axis(p.stepZ,p.depth.stepZ,p.reverse)), type(p.colorOnly ? 0u : p.normalType) {}
        unsigned Encode(unsigned normal) const
        {
            // 1 masks a lower part without inventing a normal for a
            // color-only or neutral texel. The shader translates it to 0.
            if (!type || type > 4) return 1u;
            const auto& n = voxelLightNormals[type-1][normal];
            const float a = x.x*n[0] + y.x*n[1] + z.x*n[2];
            const float b = x.y*n[0] + y.y*n[1] + z.y*n[2];
            const float c = x.z*n[0] + y.z*n[1] + z.z*n[2];
            const float norm = a*a+b*b+c*c;
            if (!(norm > 0.000001f)) return 1u;
            const float scale = 127.f/std::sqrt(norm);
            const auto pack = [&](float v) { return unsigned(128.5f+v*scale); };
            return 0x80000000u | pack(a) | (pack(b)<<8) | (pack(c)<<16);
        }
    };

    Entry* Find(const VoxelProjectionPart& part)
    {
        const auto& layer = part.layer;
        const auto* source = layer.SourceModel();
        if (!source || layer.bytes.size() > 1024*1024 ||
            part.extra.count != part.extra.View().size()) return nullptr;
        const auto first = VoxelLayerTransform::From(layer);
        const auto hash = VoxelPose::Bucket(layer,0) ^ unsigned(std::uintptr_t(source->get()) >> 6);
        auto* group = &cache[(hash % (Slots/Ways)) * Ways];
        Entry* victim = group;
        for (unsigned j = 0; j < Ways; ++j) {
            auto& e = group[j];
            if (e.model.lock() == *source && e.tile.first == first &&
                std::ranges::equal(e.tile.extra.View(),part.extra.View())) return &e;
            if (e.stamp < victim->stamp) victim = &e;
        }
        if (!bakes || victim->stamp == frame || !budget) return nullptr;
        const auto cost = [](const auto& l) { return std::uint64_t(l.xCount)*l.yCount*l.zCount; };
        auto volume = cost(first);
        for (const auto& extra : part.extra.View()) volume += cost(extra);
        if (volume > budget) return nullptr;
        budget -= unsigned(volume);
        --bakes;
        texels.clear();
        VoxelBake::Tile tile;
        if (!workspace.Bake(part, texels, tile)) return nullptr;
        tile.model.reset();
        // One basis per layer. The normal table is normally tiny compared
        // to the clip and most frames reuse this transformed tile as-is.
        std::array<Basis, VoxelExtraLayers::Max + 1> bases{Basis(first)};
        unsigned count = 1;
        for (const auto& extra : part.extra.View()) bases[count++] = Basis(extra);
        victim->pixels.resize(texels.size());
        for (std::size_t i = 0; i < texels.size(); ++i) {
            const auto& t = texels[i];
            victim->pixels[i] = t.layer && t.color ? bases[t.layer-1].Encode(t.normal) : 0u;
        }
        victim->tile = std::move(tile);
        victim->model = *source;
        victim->offset = 0;
        return victim;
    }

    bool Append(const VoxelProjectionPart& part, unsigned at)
    {
        auto* entry = Find(part);
        if (!entry) return false;
        const auto& t = entry->tile;
        const unsigned x = (std::max)(part.sourceX,t.left), y = (std::max)(part.sourceY,t.top);
        const unsigned endX = (std::min)(part.sourceX+part.width,t.left+t.width);
        const unsigned endY = (std::min)(part.sourceY+part.height,t.top+t.height);
        if (endX <= x || endY <= y) return true;
        if (entry->stamp != frame) {
            if (entry->pixels.size() > MaxWords - words.size()) return false;
            entry->offset = unsigned(words.size());
            words.insert(words.end(),entry->pixels.begin(),entry->pixels.end());
            entry->stamp = frame;
        }
        words[at] = entry->offset + (y-t.top)*t.width + x-t.left;
        words[at+1] = (part.destX+x-part.sourceX) | ((part.destY+y-part.sourceY)<<16);
        words[at+2] = (endX-x) | ((endY-y)<<9) | (t.width<<18);
        return true;
    }

public:
    std::span<const unsigned> Build(std::span<const VoxelProjectionInput> inputs, std::uint64_t generation)
    {
        if (inputs.empty() || inputs.size() > MaxInputs) return {};
        if (generation != scenario) {
            cache = {};
            scenario = generation;
        }
        ++frame;
        bakes = 8;
        budget = 2u*1024*1024; // Cold poses only. Missing planes fall back to neutral this frame.
        const unsigned prefix = unsigned(inputs.size())*Parts*3u;
        words.assign(prefix,0u);
        unsigned base = 0;
        for (const auto& in : inputs) {
            if (!in.shadow && !in.shadowRadius && in.parts.size() <= Parts) {
                if (in.parts.empty()) {
                    Append({in,0,0,256,256,0,0},base);
                } else {
                    unsigned at = base;
                    for (const auto& part : in.parts) {
                        if (!Append(part,at)) {
                            // No stale hull normal through an unavailable turret.
                            std::fill_n(words.data()+base,Parts*3u,0u);
                            break;
                        }
                        at += 3;
                    }
                }
            }
            base += Parts*3u;
        }
        if (words.size() == prefix) return {};
        return words;
    }
};

} // namespace YR::Display
