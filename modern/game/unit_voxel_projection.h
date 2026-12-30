// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "_voxel.h"
#include "voxdrsys.h"
#include "display/dx11_voxel_raster.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <span>

class TechnoClass;

// Read only the active draw on the game thread, before the next Reset.
extern VoxelRenderStruct VoxelRenderData[64];
extern int VoxelRenderDataCount, VoxelShadowRenderDataCount;
extern Vector3 MinVoxelBounds, MaxVoxelBounds;

namespace YR::Display {

// The bottom face centre and long edge describe the hull's roll axis.
inline bool Unit_Waterline(int& x, int& y, int& dx, int& dy, bool& longX) noexcept
{
    if (VoxelRenderDataCount <= 0) return false;
    const float cx = 0.5f * (MinVoxelBounds.X + MaxVoxelBounds.X);
    const float cy = 0.5f * (MinVoxelBounds.Y + MaxVoxelBounds.Y);
    float mx = 0.f, my = 0.f;
    float best = -1.f, ux = 0.f, uy = 0.f;
    bool alongX = false;
    for (int layer = 0; layer < VoxelRenderDataCount; ++layer) {
        const auto& corners = VoxelRenderData[layer].BoxCorner;
        for (int i = 0; i < 4; ++i) {
            mx += corners[i].X - cx;
            my += corners[i].Y - cy;
            const auto& next = corners[(i + 1) & 3];
            const float ex = next.X - corners[i].X;
            const float ey = next.Y - corners[i].Y;
            const float ez = next.Z - corners[i].Z;
            const float length = ex * ex + ey * ey + ez * ez;
            if (length > best) {
                best = length;
                ux = ex;
                uy = ey;
                alongX = (i & 1) != 0;
            }
        }
    }
    if (!(best > 0.25f)) return false;
    const float scale = 0.25f / float(VoxelRenderDataCount);
    const int cx8 = static_cast<int>(std::lround(mx * scale));
    const int cy8 = static_cast<int>(std::lround(my * scale));
    const int dirX = static_cast<int>(std::lround(ux));
    const int dirY = static_cast<int>(std::lround(uy));
    if (!dirX && !dirY) return false;
    x = cx8;
    y = cy8;
    dx = dirX;
    dy = dirY;
    longX = alongX;
    return true;
}

struct CachedUnitVoxelPart {
    VoxelProjectionInput layer;
    int offsetX, offsetY;
    int sourceX, sourceY, width, height;
    VoxelExtraLayers extra{};
};

// The indexed unit pass needs the exact result of Draw_Voxel's extension
// decision for projection. Consume this one-call scope before invoking any
// provider, so even a nested draw of the same actor cannot use the request.
struct UnitVoxelPicture {
    const VoxelDataStruct* model{};
    int frame{}, key{}, brightness{};
    Point2D point;
    Matrix3D matrix;
};

class UnitVoxelPictureScope {
    inline static thread_local UnitVoxelPictureScope* pending{};
    UnitVoxelPictureScope* previous;
    const TechnoClass* actor;
public:
    UnitVoxelPicture& picture;
    bool replay;
    UnitVoxelPictureScope(const TechnoClass* owner, UnitVoxelPicture& result, bool resolved)
        : previous(pending), actor(owner), picture(result), replay(resolved) { pending = this; }
    ~UnitVoxelPictureScope() { pending = previous; }
    UnitVoxelPictureScope(const UnitVoxelPictureScope&) = delete;
    UnitVoxelPictureScope& operator=(const UnitVoxelPictureScope&) = delete;

    static UnitVoxelPictureScope* Take(const TechnoClass* owner)
    {
        auto* request = pending;
        if (!request || request->actor != owner) return nullptr;
        pending = nullptr;
        return request;
    }
};

struct VoxelLayerPose {
    unsigned layer;
    int frame;
    bool operator==(const VoxelLayerPose&) const = default;
};

inline bool Begin_Voxel_Part(VoxelLibrary& voxel, const MotionLibrary& motion, int frame, const Matrix3D& matrix,
    std::span<const VoxelLayerPose> selection = {})
{
    const auto layers = voxel.Get_Layer_Count();
    const auto count = selection.empty() ? layers : unsigned(selection.size());
    if (voxel.Load_Failed() || !layers || count > layers || count > VoxelExtraLayers::Max + 1
        || motion.Load_Failed() || motion.Get_Layer_Count() < static_cast<int>(layers)
        || motion.Get_Frame_Count() < 1) return false;

    VoxelDrawSystem::Begin_Dx11_Projection();
    // Only participating layers (at most 64) contribute to the shared crop.
    // Keep their actual VXL indices even for a sparse set of shadow layers.
    for (unsigned i = 0; i < count; ++i) {
        const auto [index, sample] = selection.empty() ? VoxelLayerPose{i, frame} : selection[i];
        if (index >= layers || unsigned(voxel.Get_Layer(index).InfoIndex) >= voxel.Get_Layer_Info_Count()) return false;
        const auto& transform = motion.Get_Layer_Matrix(index, sample);
        if (VoxelDrawSystem::Skip_Hidden_HVA(transform)) continue;
        VoxelDrawSystem::Prep_For_Object(&voxel, index, 0, VoxelCameraMatrix * (matrix * transform));
    }
    return true;
}

inline bool Prepare_Unit_Voxel_Part(const VoxelLibrary& model, VoxelProjectionInput& layer,
    VoxelExtraLayers& extra, SurfaceRegion& region, bool useDepth, unsigned selected = 0)
{
    const auto requested = selected ? selected : model.Get_Layer_Count();
    if (requested > model.Get_Layer_Count() || VoxelDrawSystem::HiddenHVALayers >= requested) return false;
    const auto count = requested - VoxelDrawSystem::HiddenHVALayers;
    if (count == 1 && !useDepth) {
        if (VoxelRenderData[0].VoxLib != &model
            || !VoxelDrawSystem::Prepare_Dx11_Projection(layer, region)) return false;
    } else if (!count || count > VoxelExtraLayers::Max + 1
        || VoxelRenderDataCount != static_cast<int>(count) || VoxelShadowRenderDataCount
        || VoxelDrawSystem::EnableZBuffer) return false;
    else {
        // Match _Render's strict exchange order, including tied Z values,
        // without reordering the active draw or sorting the whole render array.
        static_assert(VoxelExtraLayers::Max + 1 == std::size(VoxelRenderData));
        std::array<VoxelRenderStruct*, std::size(VoxelRenderData)> order;
        // Sorting on a cold pose only, bounded by 64 layers. A stable sort
        // changes the tie order when an earlier exchange crosses equal Zs.
        for (unsigned i = 0; i < count; ++i) {
            if (VoxelRenderData[i].VoxLib != &model) return false;
            order[i] = &VoxelRenderData[i];
        }
        for (unsigned i = 0; i + 1 < count; ++i) {
            for (unsigned j = i + 1; j < count; ++j) {
                if (order[i]->MaxBounds.Z > order[j]->MaxBounds.Z) std::swap(order[i], order[j]);
            }
        }
        // Independent single-layer crops would round the transforms differently.
        Vector3 center = 0.5f * (MaxVoxelBounds + MinVoxelBounds);
        const auto prepare = [&](unsigned i, VoxelProjectionInput& out) {
            auto& draw = *order[useDepth ? count - 1 - i : i];
            return draw.VoxLib->Prepare_Dx11_Projection(draw, center, out, useDepth);
        };
        if (!prepare(0, layer)) return false;
        std::array<VoxelLayerTransform, VoxelExtraLayers::Max> transforms;
        for (unsigned i = 1; i < count; ++i) {
            VoxelProjectionInput next{};
            if (!prepare(i, next)
                || !Is_Valid_Voxel_Projection(next)) return false;
            transforms[i - 1] = VoxelLayerTransform::From(next);
        }
        if (!extra.Assign(std::span(transforms).first(count - 1))) return false;
        const int width = static_cast<int>(MaxVoxelBounds.X - MinVoxelBounds.X) + 8;
        const int height = static_cast<int>(MaxVoxelBounds.Y - MinVoxelBounds.Y) + 8;
        region.Bounds = Rect(VOXEL_BITMAP_WIDTH / 2 - width / 2, VOXEL_BITMAP_HEIGHT / 2 - height / 2, width, height);
        region.Point = Point2D(static_cast<int>(center.X) - width / 2, static_cast<int>(center.Y) - height / 2);
    }
    if (!Unit_Waterline(layer.waterlineX, layer.waterlineY, layer.waterlineDirX, layer.waterlineDirY,
            layer.waterlineLongX))
        layer.waterlineX = layer.waterlineY = VoxelProjectionInput::NoWaterline,
            layer.waterlineDirX = layer.waterlineDirY = 0, layer.waterlineLongX = false;
    return true;
}

// Game draw thread only. A pose either supplements a real RLE entry or
// remembers a GPU-first draw by its type's index and key. Never insert a
// placeholder in a legacy index: its readers require actual RLE pixels.
class UnitVoxelPoseCache {
    // A clipped unit has no scene command to own its first pose. Allocate only
    // when a vehicle cannot reserve its original fixed slots. At most 1,024
    // records share the existing palette and VXL data, with no image copies.
    // The two ordered indexes cap searches even for deliberate hash collisions.
    struct CollisionPoses {
        using Key = std::pair<std::uintptr_t, int>;
        using Reverse = std::multimap<const VoxelLibrary*, Key>;
        struct Record {
            Reverse::iterator model;
            CachedUnitVoxelPart part;
            std::array<std::uint8_t, VOXEL_PALETTE_SIZE> normalShades;
        };
        using Entries = std::map<Key, Record>;
        Entries entries;
        Reverse models;

        static Key Id(const void* owner, int key) { return {reinterpret_cast<std::uintptr_t>(owner), key}; }

        Record* Insert(const VoxelIndexClass& index, int key, const VoxelLibrary& model)
        {
            auto [it, inserted] = entries.try_emplace(Id(&index, key));
            if (!inserted) return nullptr;
            try {
                it->second.model = models.emplace(&model, it->first);
            } catch (const std::bad_alloc&) {
                entries.erase(it);
                throw;
            }
            return &it->second;
        }

        void Erase(const void* index, int key)
        {
            const auto it = entries.find(Id(index, key));
            if (it == entries.end()) return;
            models.erase(it->second.model);
            entries.erase(it);
        }

        // On index clear or model unload, visit exactly the affected records
        // to unlink both indexes and release any shared layer transforms.
        // A generation alone would strand their capacity until the next game.
        void Forget_Index(const void* index)
        {
            const auto start = Id(index, INT_MIN);
            auto it = entries.lower_bound(start);
            while (it != entries.end() && it->first.first == start.first) {
                models.erase(it->second.model);
                it = entries.erase(it);
            }
        }

        void Forget_Model(const VoxelLibrary& model)
        {
            auto [it, end] = models.equal_range(&model);
            while (it != end) {
                entries.erase(it->second);
                it = models.erase(it);
            }
        }
    };

public:
    void Remember(const StaticBufferClass::Entry& entry, const VoxelLibrary& model, const SurfaceRegion& rendered, bool useDepth)
    {
        if (!Available(&entry, -1, model)) return;
        VoxelProjectionInput layer{};
        VoxelExtraLayers extra{};
        SurfaceRegion region;
        if (!Prepare_Unit_Voxel_Part(model, layer, extra, region, useDepth)
            || region.Point != rendered.Point || region.Bounds != rendered.Bounds
            || !Is_Valid_Voxel_Projection(layer)) return;
        Store(&entry, -1, model, layer, extra, region);
    }

    const CachedUnitVoxelPart* Find(const StaticBufferClass::Entry& entry, const VoxelLibrary* model)
    {
        return Lookup(&entry, -1, model);
    }

    bool Can_Remember_Direct(const VoxelIndexClass& index, int key, const VoxelLibrary& model)
    {
        return Available(&index, key, model);
    }

    void Drop_Direct(const VoxelIndexClass& index, int key)
    {
        Release_Slot(index, key);
        if (collisions) collisions->Erase(&index, key);
    }

    void Remember_Materialized(const StaticBufferClass::Entry& entry, const VoxelLibrary& model,
        const VoxelIndexClass& index, int key, const CachedUnitVoxelPart& pose, const SurfaceRegion& region)
    {
        // The RLE entry now owns the first pose. Release its direct slot even
        // when the entry address hashes to that very slot.
        Release_Slot(index, key);
        if (Available(&entry, -1, model)) Store(&entry, -1, model, pose.layer, pose.extra, region);
        // A sparse pose owns its normal table until the copy is complete.
        if (collisions) collisions->Erase(&index, key);
    }

    void Remember_Direct(const VoxelIndexClass& index, int key, const VoxelLibrary& model,
        const VoxelProjectionPart& part, const SurfaceRegion& region)
    {
        // The caller validated the complete projection even when fully clipped.
        Store(&index, key, model, part.layer, part.extra, region);
    }

    const CachedUnitVoxelPart* Find_Direct(const VoxelIndexClass& index, int key, const VoxelLibrary* model)
    {
        const auto* pose = Lookup(&index, key, model);
        if (pose || !collisions) return pose;
        const auto it = collisions->entries.find(CollisionPoses::Id(&index, key));
        return it != collisions->entries.end() && it->second.model->first == model ? &it->second.part : nullptr;
    }

    bool Reserve_Unit(const VoxelIndexClass& index, int key, const VoxelLibrary& model,
        const VoxelProjectionPart& part, const SurfaceRegion& region)
    {
        if (Can_Remember_Direct(index, key, model)) {
            Remember_Direct(index, key, model, part, region);
            return true;
        }
        const auto& slot = Slot_For(&index, key);
        if (slot.owner == &index && slot.key == key && Protected(slot)) return false;
        auto layer = part.layer;
        Bind_Palette(layer);
        try {
            if (!collisions) collisions = std::make_unique<CollisionPoses>();
            if (collisions->entries.size() >= slots.size()) return false;
            auto* record = collisions->Insert(index, key, model);
            if (!record) return false;
            Save_Pose(*record, layer, part.extra, region);
            return true;
        } catch (const std::bad_alloc&) {
            return false; // Draw all parts through the original path.
        }
    }

    void Invalidate()
    {
        ++generation;
        hasPalette = false;
        collisions.reset();
    }

    void Invalidate_Index(const void* index)
    {
        auto& owner = Owner_Slot(index);
        if (owner.index == index) owner.index = nullptr;
        if (collisions) collisions->Forget_Index(index);
    }

    void Invalidate_Model(const VoxelLibrary& model)
    {
        // A borrowed VXL span becomes inaccessible without scanning pose slots
        // or affecting the history of any other loaded asset.
        auto& modelSlot = Model_Slot(model);
        if (modelSlot.model == &model) modelSlot.model = nullptr;
        if (collisions) collisions->Forget_Model(model);
    }

private:
    void Release_Slot(const VoxelIndexClass& index, int key)
    {
        auto& slot = Slot_For(&index, key);
        if (slot.owner == &index && slot.key == key) slot.generation = 0;
    }

    // Never evict a live direct pose or create two bindings for one key.
    bool Available(const void* owner, int key, const VoxelLibrary& model)
    {
        if (key != -1) {
            if (collisions && collisions->entries.contains(CollisionPoses::Id(owner, key))) return false;
            const auto& indexSlot = Owner_Slot(owner);
            if (indexSlot.index != owner && Protected(indexSlot)) return false;
        }
        const auto& target = Model_Slot(model);
        if (target.model != &model && Protected(target)) return false;
        return !Protected(Slot_For(owner, key));
    }

    void Bind_Palette(VoxelProjectionInput& layer)
    {
        if (layer.lighting) {
            // Normally shared by every lit VXL. Keep the colors used by the
            // RLE entry even if the global VPL is subsequently overwritten.
            if (!hasPalette || std::memcmp(palette.data(), layer.palette.data(), palette.size()) != 0) {
                Invalidate();
                std::ranges::copy(layer.palette, palette.begin());
                hasPalette = true;
            }
            layer.palette = palette;
        }
    }

    void Store(const void* owner, int key, const VoxelLibrary& model, VoxelProjectionInput layer,
        const VoxelExtraLayers& extra, const SurfaceRegion& region)
    {
        Bind_Palette(layer);
        auto& slot = Slot_For(owner, key);
        slot.owner = owner;
        slot.key = key;
        slot.model = &model;
        slot.generation = generation;
        auto& modelSlot = Model_Slot(model);
        if (modelSlot.model != &model) {
            modelSlot.model = &model;
            ++modelSlot.generation;
            modelSlot.directGeneration = 0;
        }
        if (key != -1) {
            modelSlot.directGeneration = generation;
            auto& indexSlot = Owner_Slot(owner);
            if (indexSlot.index != owner) {
                indexSlot.index = owner;
                ++indexSlot.serial;
            }
            indexSlot.generation = generation;
            slot.ownerSlot = static_cast<std::uint16_t>(&indexSlot - owners.data());
            slot.ownerSerial = indexSlot.serial;
        }
        slot.modelSlot = static_cast<std::uint16_t>(&modelSlot - models.data());
        slot.modelGeneration = modelSlot.generation;
        Save_Pose(slot, layer, extra, region);
    }

    static void Save_Pose(auto& slot, VoxelProjectionInput layer,
        const VoxelExtraLayers& extra, const SurfaceRegion& region)
    {
        if (layer.lighting) {
            if (layer.normalShades.data() != slot.normalShades.data())
                std::ranges::copy(layer.normalShades, slot.normalShades.begin());
            layer.normalShades = slot.normalShades;
        } else {
            layer.normalShades = {};
            layer.palette = {};
        }
        slot.part = {layer, region.Point.X, region.Point.Y, region.Bounds.X, region.Bounds.Y,
            region.Bounds.Width, region.Bounds.Height, extra};
    }

    const CachedUnitVoxelPart* Lookup(const void* owner, int key, const VoxelLibrary* model)
    {
        const auto& slot = Slot_For(owner, key);
        return model && slot.generation == generation && slot.owner == owner && slot.key == key
            && slot.model == model && Bound(slot) ? &slot.part : nullptr;
    }

    struct Slot {
        const void* owner;
        int key;
        // Use the existing x64 padding. Serials belong to a specific slot:
        // rebinding the same address in its neighbor must not revive a pose.
        std::uint16_t ownerSlot, modelSlot;
        const VoxelLibrary* model;
        std::uint64_t generation;
        std::uint64_t modelGeneration;
        std::uint64_t ownerSerial;
        CachedUnitVoxelPart part;
        std::array<std::uint8_t, VOXEL_PALETTE_SIZE> normalShades;
    };
    struct OwnerSlot {
        const void* index;
        std::uint64_t generation, serial;
    };
    struct ModelSlot {
        const VoxelLibrary* model;
        std::uint64_t generation;
        std::uint64_t directGeneration;
    };

    static std::size_t Index(const void* pointer, int key = -1)
    {
        auto address = reinterpret_cast<std::uintptr_t>(pointer);
        address ^= static_cast<unsigned>(key) + 1u;
        address ^= address >> 17;
        address *= 0x9e3779b97f4a7c15ULL;
        return address >> (64 - IndexBits);
    }

    bool Bound(const Slot& slot) const
    {
        if (slot.key != -1) {
            const auto& owner = owners[slot.ownerSlot];
            if (owner.index != slot.owner || owner.serial != slot.ownerSerial) return false;
        }
        const auto& model = models[slot.modelSlot];
        return model.model == slot.model && model.generation == slot.modelGeneration;
    }

    bool Protected(const Slot& slot) const
    {
        return slot.generation == generation && slot.key != -1 && Bound(slot);
    }

    bool Protected(const OwnerSlot& slot) const { return slot.index && slot.generation == generation; }
    bool Protected(const ModelSlot& slot) const { return slot.model && slot.directGeneration == generation; }

    // Each original bucket has one fixed neighbor. Keep primary hits at one
    // probe. Check the neighbor for an existing binding before recycling a
    // vacated primary, including after single-index clears or asset unloads.
    Slot& Slot_For(const void* owner, int key)
    {
        const auto i = Index(owner, key);
        auto& primary = slots[i];
        if (primary.owner == owner && primary.key == key) return primary;
        auto& other = slots[i ^ 1u];
        return (other.owner == owner && other.key == key) || Protected(primary) ? other : primary;
    }

    OwnerSlot& Owner_Slot(const void* index)
    {
        const auto i = Index(index);
        auto& primary = owners[i];
        if (primary.index == index) return primary;
        auto& other = owners[i ^ 1u];
        return other.index == index || Protected(primary) ? other : primary;
    }

    ModelSlot& Model_Slot(const VoxelLibrary& model)
    {
        const auto i = Index(&model);
        auto& primary = models[i];
        if (primary.model == &model) return primary;
        auto& other = models[i ^ 1u];
        return other.model == &model || Protected(primary) ? other : primary;
    }

    friend struct UnitVoxelPoseCacheCheck;
    static constexpr unsigned IndexBits = 10;
    static_assert(IndexBits <= 16);
    std::array<Slot, 1u << IndexBits> slots{};
    std::array<ModelSlot, 1u << IndexBits> models{};
    std::array<OwnerSlot, 1u << IndexBits> owners{};
    std::unique_ptr<CollisionPoses> collisions;
    std::array<std::uint8_t, MAX_PALETTE_LOOKUP_ENTRIES * VOXEL_PALETTE_SIZE> palette;
    std::uint64_t generation = 1;
    bool hasPalette = false;
};

extern UnitVoxelPoseCache UnitVoxelPoses;
void Invalidate_Unit_Voxel_Poses();
void Invalidate_Unit_Voxel_Model(const VoxelLibrary& model);

class UnitVoxelProjection {
public:
    explicit UnitVoxelProjection(bool depth) : useDepth(depth) {}
    UnitVoxelProjection(const UnitVoxelProjection&) = delete;
    UnitVoxelProjection& operator=(const UnitVoxelProjection&) = delete;

    bool Add(const VoxelDataStruct& model, int frame, const Matrix3D& matrix, const Point2D& anchor,
        const Rect& atlas)
    {
        auto* voxel = model.VoxLib;
        auto* motion = model.MotLib;
        if (!voxel || !motion) return true; // Draw_Voxel skips missing parts.
        if (count == parts.size() || !Begin_Voxel_Part(*voxel, *motion, frame, matrix)) return false;
        if (!VoxelRenderDataCount) return true;
        return Add_Prepared(*voxel, anchor, atlas, &matrix);
    }

    bool Add_Prepared(VoxelLibrary& voxel, const Point2D& anchor, const Rect& atlas, const Matrix3D* matrix)
    {
        VoxelProjectionInput layer{};
        VoxelExtraLayers extra{};
        SurfaceRegion region;
        if (count == parts.size() || !Prepare_Unit_Voxel_Part(voxel, layer, extra, region, useDepth)) return false;
        if (layer.lighting) {
            if (matrix) {
                VoxelDrawSystem::Precalculate_Light(&voxel, 0, 0, *matrix, VoxelCameraMatrix, VoxelLightSource, 3.0f);
            }
            // The next part overwrites the legacy normal table.
            std::copy_n(layer.normalShades.begin(), normalShades[count].size(), normalShades[count].begin());
            layer.normalShades = normalShades[count];
        }
        const bool first = count == 0;
        const bool added = Add({layer, region.Point.X, region.Point.Y, region.Bounds.X, region.Bounds.Y,
            region.Bounds.Width, region.Bounds.Height, extra}, anchor, atlas);
        if (added && first) {
            waterlineX = layer.waterlineX;
            waterlineY = layer.waterlineY;
            waterlineDirX = layer.waterlineDirX;
            waterlineDirY = layer.waterlineDirY;
            waterlineLongX = layer.waterlineLongX;
        }
        return added;
    }

    bool Add(const CachedUnitVoxelPart& part, const Point2D& anchor, const Rect& atlas)
    {
        const Rect source(part.sourceX, part.sourceY, part.width, part.height);
        const Rect dest(anchor + Point2D(part.offsetX, part.offsetY), part.width, part.height);
        if (count == parts.size() || !source.Is_Valid() || Intersect(source, atlas) != source
            || Intersect(dest, atlas) != dest) return false;
        const bool first = count == 0;
        parts[count++] = {part.layer, static_cast<unsigned>(part.sourceX), static_cast<unsigned>(part.sourceY),
            static_cast<unsigned>(part.width), static_cast<unsigned>(part.height),
            static_cast<unsigned>(dest.X), static_cast<unsigned>(dest.Y), part.extra};
        // A later reservation may reuse an RLE side slot. Keep the normals
        // until the full vehicle has been snapshotted by the scene queue.
        auto& saved = parts[count - 1].layer;
        if (saved.lighting && saved.normalShades.data() != normalShades[count - 1].data()) {
            std::copy_n(saved.normalShades.data(), 256, normalShades[count - 1].data());
            saved.normalShades = normalShades[count - 1];
        }
        bounds = Union(bounds, dest);
        if (first) {
            waterlineX = part.layer.waterlineX;
            waterlineY = part.layer.waterlineY;
            waterlineDirX = part.layer.waterlineDirX;
            waterlineDirY = part.layer.waterlineDirY;
            waterlineLongX = part.layer.waterlineLongX;
        }
        return true;
    }

    // Reserve a direct key only after its pose is valid. If a later
    // component collides or submission fails, the caller releases all new
    // keys before the original blitters see this draw.
    bool Reserve_Last(const VoxelLibrary& model, const VoxelIndexClass& index, int key, const Point2D& anchor)
    {
        if (!count || key == -1) return false;
        const auto& p = parts[count - 1];
        if (!Is_Valid_Voxel_Projection(p.layer)) return false;
        const SurfaceRegion region{Point2D(int(p.destX), int(p.destY)) - anchor,
            Rect(int(p.sourceX), int(p.sourceY), int(p.width), int(p.height))};
        return UnitVoxelPoses.Reserve_Unit(index, key, model, p, region);
    }

    // Per-part flag, since cached RLE and first-render parts can be mixed.
    void Remap_Last() { if (count) parts[count - 1].remapIndex = true; }
    unsigned Part_Count() const { return count; }
    const Rect& Bounds() const { return bounds; }
    bool Waterline_Long_X() const noexcept { return waterlineLongX; }
    VoxelProjectionInput View(const unsigned char* translation) const
    {
        VoxelProjectionInput input{};
        input.parts = {parts.data(), count};
        input.indexTranslation = {translation, 256};
        input.waterlineX = waterlineX;
        input.waterlineY = waterlineY;
        input.waterlineDirX = waterlineDirX;
        input.waterlineDirY = waterlineDirY;
        input.waterlineLongX = waterlineLongX;
        return input;
    }

private:
    std::array<VoxelProjectionPart, Dx11VoxelRaster::MaxParts> parts;
    std::array<std::array<std::uint8_t, 256>, Dx11VoxelRaster::MaxParts> normalShades;
    unsigned count = 0;
    Rect bounds = RECT_NONE;
    bool useDepth;
    int waterlineX = VoxelProjectionInput::NoWaterline;
    int waterlineY = VoxelProjectionInput::NoWaterline;
    int waterlineDirX = 0;
    int waterlineDirY = 0;
    bool waterlineLongX = false;
};

} // namespace YR::Display
