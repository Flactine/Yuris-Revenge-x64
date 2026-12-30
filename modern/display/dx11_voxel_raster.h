// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "local_lights.h"
#include "voxel_model.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct ID3D11ShaderResourceView;

namespace YR::Display {

// Registered once from the original VXL normal sets. Unused indices,
// including the reserved neutral entries, are zero vectors.
inline float voxelLightNormals[4][256][3]{};

// Blinn half vector in the same view space as the VXL projection basis.
struct VoxelGloss {
    float x{}, y{}, z{}, strength{};
    bool operator==(const VoxelGloss&) const = default;
};
struct VoxelProjectionPart;
struct VoxelShadowProjection;

struct VoxelDepthTransform {
    std::uint16_t origin{}, stepX{}, stepY{}, stepZ{};
    bool enabled{};
    bool operator==(const VoxelDepthTransform&) const = default;
};

struct VoxelProjectionInput {
    std::span<const std::uint8_t> bytes;
    std::span<const std::uint8_t> normalShades;
    std::span<const std::uint8_t> palette;
    std::uint32_t startTable, endTable, columnData;
    std::uint32_t origin, stepX, stepY, stepZ;
    std::uint32_t xCount, yCount, zCount;
    std::int32_t startIndex, strideX, strideY;
    bool reverse, lighting;
    // A vehicle uses one scene slot, with parts in painter's order. A direct
    // multi-layer VXL has one full-size part and no index translation. Its
    // scene command already carries the clipped sampling rectangle.
    std::span<const VoxelProjectionPart> parts{};
    std::span<const std::uint8_t> indexTranslation{};
    // Optional ground-gradient prefix of the clipped vehicle. The remaining
    // rows keep their bottom-anchored 90-degree gradient in the same draw.
    int groundRows{};
    int groundZAdjust{};
    std::shared_ptr<const VoxelShadowProjection> shadow{};
    VoxelDepthTransform depth{};
    bool colorOnly{}; // NormalType 0 stores one byte per voxel, even in a lit multi-layer draw.
    std::uint8_t normalType{};
    VoxelIncidentLight incident{}; // Publication only, independent of cached poses.
    VoxelGloss gloss{};
    unsigned shadowRadius{}; // Filter the complete translated pose before any scene clipping.
    static constexpr int NoWaterline = (-2147483647 - 1);
    int waterlineX = NoWaterline; // Bottom-face centre at the projection anchor.
    int waterlineY = NoWaterline;
    int waterlineDirX{}; // Screen-space bow-axis direction.
    int waterlineDirY{};
    bool waterlineLongX{}; // Long edge is model X rather than Y.
    bool reflectionOnly{}; // Writes the reflected-image plane, not the scene.
    bool Has_Waterline() const noexcept { return waterlineX != NoWaterline; }

    // Borrowed like bytes until publication. The queue rebinds this to its
    // own strong reference. Pose tables never pin an unloaded asset.
    const VoxelModelHandle* model{};
    const VoxelModelHandle* SourceModel() const
    {
        if (!model || !*model) return nullptr;
        const auto data = (*model)->Bytes();
        return bytes.data() == data.data() && bytes.size() == data.size() ? model : nullptr;
    }
};

// A first shadow owns its original mask inputs, including the pose that
// excluded body pixels. The current turret direction need not match that pose.
struct VoxelShadowProjection {
    std::vector<std::uint8_t> endOffsets;
    std::uint32_t origin{}, stepX{}, stepY{};
    unsigned columns{}, rows{};
    int left{}, top{};
    bool reusable{};
    std::shared_ptr<const VoxelProjectionInput> contour;
};

// All layers of a part share its VXL blob, light tables and crop. Store only
// the additional column layout and fixed-point transform in the pose and batch.
struct VoxelLayerTransform {
    std::uint32_t startTable, endTable, columnData;
    std::uint32_t origin, stepX, stepY, stepZ;
    std::uint32_t xCount, yCount, zCount;
    std::int32_t startIndex, strideX, strideY;
    bool reverse;
    VoxelDepthTransform depth{};
    bool colorOnly{}; // NormalType 0 stores one byte per voxel, even in a lit multi-layer draw.
    std::uint8_t normalType{};
    bool operator==(const VoxelLayerTransform&) const = default;

    static VoxelLayerTransform From(const VoxelProjectionInput& layer)
    {
        return {layer.startTable, layer.endTable, layer.columnData, layer.origin, layer.stepX, layer.stepY,
            layer.stepZ, layer.xCount, layer.yCount, layer.zCount, layer.startIndex, layer.strideX,
            layer.strideY, layer.reverse, layer.depth, layer.colorOnly, layer.normalType};
    }

    VoxelProjectionInput View(const VoxelProjectionInput& first) const
    {
        VoxelProjectionInput layer{first.bytes, first.normalShades, first.palette, startTable, endTable, columnData,
            origin, stepX, stepY, stepZ, xCount, yCount, zCount, startIndex, strideX, strideY, reverse, first.lighting};
        layer.model = first.model;
        layer.depth = depth;
        layer.colorOnly = colorOnly;
        layer.normalType = normalType;
        layer.waterlineX = first.waterlineX;
        layer.waterlineY = first.waterlineY;
        layer.waterlineDirX = first.waterlineDirX;
        layer.waterlineDirY = first.waterlineDirY;
        layer.waterlineLongX = first.waterlineLongX;
        layer.reflectionOnly = first.reflectionOnly;
        return layer;
    }
};

struct VoxelExtraLayers {
    static constexpr unsigned Max = 63; // VoxelRenderData has 64 entries including the first.
    unsigned count{};
    std::array<VoxelLayerTransform, 2> data{};

    // Common one-to-three layer parts stay inline. Larger poses allocate
    // once at preparation and share immutable transforms with pending draws.
    bool Assign(std::span<const VoxelLayerTransform> layers)
    {
        if (layers.size() > Max) return false;
        if (layers.size() > data.size()) {
            try {
                auto blocks = std::make_shared_for_overwrite<VoxelLayerTransform[]>(layers.size());
                std::copy(layers.begin(), layers.end(), blocks.get());
                overflow = std::move(blocks);
                allocated = static_cast<unsigned>(layers.size());
            } catch (const std::bad_alloc&) {
                return false;
            }
        } else {
            std::copy(layers.begin(), layers.end(), data.begin());
            overflow.reset();
        }
        count = static_cast<unsigned>(layers.size());
        return true;
    }

    std::span<const VoxelLayerTransform> View() const
    {
        if (count <= data.size()) return std::span(data).first(count);
        return overflow ? std::span(overflow.get(), allocated) : std::span<const VoxelLayerTransform>{};
    }

private:
    std::shared_ptr<const VoxelLayerTransform[]> overflow;
    unsigned allocated{};
};

struct VoxelProjectionPart {
    VoxelProjectionInput layer;
    unsigned sourceX, sourceY, width, height;
    unsigned destX, destY;
    VoxelExtraLayers extra{};
    bool remapIndex{}; // Cold translucent parts use the second 256-entry table.
};

class Dx11VoxelRaster {
public:
    static constexpr unsigned Width = 256;
    static constexpr unsigned Height = 256;
    static constexpr unsigned Pixels = Width * Height;
    // Each projection occupies one output slot, regardless of how many
    // body, turret and barrel layers are combined into it.
    static constexpr unsigned MaxSlots = 128; // Four reset words, plus an implicit spare plane.
    static constexpr unsigned MaxLayers = 128; // At most one atlas page per layer.
    static constexpr unsigned MaxParts = 3;
    static constexpr unsigned MaxResidentModels = 256;
    static constexpr unsigned MaxResidentModelBytes = 64 * 1024 * 1024;

    Dx11VoxelRaster();
    ~Dx11VoxelRaster();

    // One budget across every projection range in this scene submission.
    // Standalone projection and CPU reference checks default to no atlas.
    void Begin_Atlas_Scene(unsigned budget = 16, unsigned maxBakeUs = 0) {
        bakeBudget = {budget, maxBakeUs};
        useAtlas = true;
    }

    // Composite-only batches can overwrite just their destination rectangles.
    // The caller must prove that no read (including filter taps) escapes them.
    // Direct projections and contour masks still require the full zero plane.
    enum class Reads { FullSlot, CompositeBounds };

    // One 256x256 slot per input. The palette index is in the low eight bits.
    // Uses one D3D11 immediate context. The view is borrowed until the next Project.
    ID3D11ShaderResourceView* Project(ID3D11Device& device, ID3D11DeviceContext& context,
        std::span<const VoxelProjectionInput> projections, Reads reads = Reads::FullSlot);

#ifdef YR_DX11_VOXEL_CHECK
    struct ResidencyStats {
        unsigned models{};
        unsigned bytes{};
        std::uint64_t uploads{};
        std::uint64_t uploadedBytes{};
        std::uint64_t shadowProjections{}, shadowHits{}, contourReuses{};
        std::uint64_t depthHits{}, atlasBakes{}, atlasHits{}, mixedCompositions{}, atlasDispatches{};
        std::uint64_t columnGroups{}, groupedParts{};
    };
    ResidencyStats Get_Residency_Stats() const;
    void Single_Columns_For_Test(bool single);
#endif

private:
    struct BakeBudget {
        unsigned remaining, micros;
    } bakeBudget{};
    bool useAtlas{};
    struct State;
    std::unique_ptr<State> state;
};

bool Is_Valid_Voxel_Projection(const VoxelProjectionInput& input, unsigned* layers = nullptr);
void Replay_Voxel_Projection(const VoxelProjectionInput& input,
    std::span<std::uint8_t, Dx11VoxelRaster::Pixels> pixels);

} // namespace YR::Display
