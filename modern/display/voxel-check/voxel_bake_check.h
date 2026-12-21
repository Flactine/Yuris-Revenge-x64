// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "../voxel_bake.h"
#include <d3d11.h>
#include <wrl/client.h>
#include <cstdio>

namespace YR::Display::VoxelBake {

// Synchronous readback belongs only to the offline fixture. Project each
// part separately to retain the shader's per-part Z before composition.
class Oracle {
    Dx11VoxelRaster raster;
    Microsoft::WRL::ComPtr<ID3D11Buffer> staging;
    std::vector<std::uint32_t> gpu = std::vector<std::uint32_t>(Dx11VoxelRaster::Pixels);
    using Plane = std::array<std::uint8_t, Dx11VoxelRaster::Pixels>;
    std::unique_ptr<Plane> cpu = std::make_unique<Plane>(), baked = std::make_unique<Plane>();

    bool Reference(ID3D11Device& device, ID3D11DeviceContext& context, const VoxelProjectionInput& input)
    {
        auto* view = raster.Project(device, context, {&input, 1});
        if (!view) return false;
        Microsoft::WRL::ComPtr<ID3D11Resource> src;
        view->GetResource(&src);
        const UINT bytes = Dx11VoxelRaster::Pixels * sizeof(std::uint32_t);
        if (!staging) {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = bytes;
            desc.Usage = D3D11_USAGE_STAGING;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            if (FAILED(device.CreateBuffer(&desc, nullptr, &staging))) return false;
        }
        const D3D11_BOX box{0, 0, 0, bytes, 1, 1};
        context.CopySubresourceRegion(staging.Get(), 0, 0, 0, 0, src.Get(), 0, &box);
        Replay_Voxel_Projection(input, *cpu);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context.Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;
        std::memcpy(gpu.data(), mapped.pData, bytes);
        context.Unmap(staging.Get(), 0);
        return true;
    }

public:
    bool Part(ID3D11Device& device, ID3D11DeviceContext& context, std::span<const Texel> atlas,
        const Tile& tile, VoxelProjectionPart part)
    {
        if (!tile.Matches(part)) return false;
        part.sourceX = part.sourceY = part.destX = part.destY = 0;
        part.width = part.height = 256;
        part.remapIndex = false;
        VoxelProjectionInput input{};
        input.parts = {&part,1};
        if (!Reference(device, context, input)) return false;
        for (unsigned i = 0; i < gpu.size(); ++i) {
            const unsigned x = i % 256 - tile.left, y = i / 256 - tile.top;
            Texel sample{};
            if (x < tile.width && y < tile.height) sample = atlas[tile.offset + y * tile.width + x];
            const auto color = Shade(sample, part);
            if (color != (*cpu)[i] || color != (gpu[i] & 255) ||
                (part.layer.depth.enabled && sample.z != ((gpu[i] >> 8) & 255))) {
                std::fprintf(stderr, "Part at %u,%u: baked %u/z%u CPU %u GPU %u/z%u\n",
                    i%256, i/256, color, sample.z, (*cpu)[i], gpu[i]&255, (gpu[i]>>8)&255);
                return false;
            }
        }
        return true;
    }

    bool Combined(ID3D11Device& device, ID3D11DeviceContext& context, std::span<const Texel> atlas,
        std::span<const Tile* const> tiles, const VoxelProjectionInput& input)
    {
        if (!Compose(atlas, tiles, input, *baked) || !Reference(device, context, input)) return false;
        for (unsigned i = 0; i < gpu.size(); ++i) {
            if ((*baked)[i] != (*cpu)[i] || (*baked)[i] != (gpu[i] & 255)) {
                std::fprintf(stderr, "Composition at %u,%u: baked %u CPU %u GPU %u\n",
                    i%256, i/256, (*baked)[i], (*cpu)[i], gpu[i]&255);
                return false;
            }
        }
        return true;
    }
};
}
