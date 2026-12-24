// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "_voxel.h"
#include "bsurface.h"
#include "game/voxel_blit.h"
#include "game/unit_voxel_projection.h"
#include "xsurface.h"

#include <unordered_map>

extern VoxelShadowRenderStruct VoxelShadowRenderData[64];

namespace YR::Display {

std::shared_ptr<const VoxelProjectionInput> Last_Unit_Projection();
std::shared_ptr<const VoxelProjectionInput> Own_Clipped_Unit(const VoxelProjectionInput& input);

// FootClass adjusts the destination before forwarding a shadow to TechnoClass.
// Keep the matching composite alive only across that call, including rollback.
struct UnitShadowScope {
    static inline thread_local UnitShadowScope* current = nullptr;
    UnitShadowScope* previous = current;
    std::shared_ptr<const VoxelProjectionInput> body;
    bool& composited;
    const VoxelProjectionInput* clipped;

    UnitShadowScope(bool projected, bool& drawn, const VoxelProjectionInput* hidden = nullptr)
        : composited(drawn), clipped(hidden)
    {
        if (projected && !clipped) body = Last_Unit_Projection();
        current = this;
    }
    ~UnitShadowScope() { current = previous; }

    void Restore(Surface& surface)
    {
        // A failed allocation/queue can fall back after the body was deferred.
        // Restore only its 8-bit contour, never the scene or a GPU readback.
        const auto* source = clipped ? clipped : body.get();
        if (composited || !source) return;
        auto* pixels = static_cast<std::uint8_t*>(surface.Lock());
        if (!pixels) return;
        Replay_Voxel_Projection(*source, std::span<std::uint8_t, Dx11VoxelRaster::Pixels>(
            pixels, Dx11VoxelRaster::Pixels));
        surface.Unlock();
        composited = true;
    }
};

struct ShadowPose {
    SurfaceRegion region;
    VoxelProjectionInput input{};
};

// Protect the first silhouette until its type index or model is cleared.
// A full cache uses real RLE rather than losing an older pose. A separate
// per-device atlas may evict any shadow and reproject from this snapshot.
class ShadowPoseCache {
    struct Group {
        const VoxelLibrary* model{};
        std::size_t bytes{};
        std::unordered_map<int, ShadowPose> poses;
    };
    std::unordered_map<const void*, Group> byIndex;
    std::unordered_map<const VoxelLibrary*, const void*> byModel;
    std::size_t retained = 0, count = 0;

public:
    const ShadowPose* Find(const VoxelIndexClass& index, int key, const VoxelLibrary& model) const
    {
        const auto group = byIndex.find(&index);
        if (group == byIndex.end() || group->second.model != &model) return nullptr;
        const auto it = group->second.poses.find(key);
        return it == group->second.poses.end() ? nullptr : &it->second;
    }

    bool Remember(const VoxelIndexClass& index, int key, const VoxelLibrary& model, const ShadowPose& pose)
    {
        const auto& shadow = *pose.input.shadow;
        auto bytes = shadow.endOffsets.size();
        if (shadow.contour) {
            // Up to three immutable VXL snapshots and their light tables.
            // Conservatively charge a full VPL for every lit part.
            for (const auto& part : shadow.contour->parts) {
                bytes += part.layer.bytes.size() + part.layer.normalShades.size() + part.layer.palette.size()
                    + part.extra.count * sizeof(VoxelLayerTransform);
            }
            bytes += shadow.contour->indexTranslation.size();
        }
        if (count >= 1024 || bytes > 32u * 1024 * 1024 - retained) return false;
        auto group = byIndex.find(&index);
        if (group == byIndex.end()) {
            if (byModel.contains(&model)) return false;
            group = byIndex.try_emplace(&index).first;
            try {
                byModel.emplace(&model, &index);
            } catch (const std::bad_alloc&) {
                byIndex.erase(group);
                throw;
            }
            group->second.model = &model;
        }
        auto& g = group->second;
        if (g.model != &model || !g.poses.emplace(key, pose).second) return false;
        ++count;
        retained += bytes;
        g.bytes += bytes;
        return true;
    }

    void Forget(const void* index)
    {
        const auto group = byIndex.find(index);
        if (group == byIndex.end()) return;
        count -= group->second.poses.size();
        retained -= group->second.bytes;
        byModel.erase(group->second.model);
        byIndex.erase(group);
    }

    void Forget(const VoxelLibrary& model)
    {
        const auto owner = byModel.find(&model);
        if (owner != byModel.end()) Forget(owner->second);
    }

    void Reset()
    {
        byIndex.clear();
        byModel.clear();
        retained = count = 0;
    }
};
extern ShadowPoseCache ShadowPoses;

inline bool Prepare_Shadow(ShadowPose& pose, const VoxelDataStruct& model, int layer, const Matrix3D& matrix,
    bool aircraft, int dx, int dy, bool keyed, const UnitShadowScope* contour, const Point2D& point, const Rect& clip, int frame=0)
{
    auto* vox = model.VoxLib;
    auto* motion = model.MotLib;
    if (!vox || !motion || vox->Load_Failed() || motion->Load_Failed()
        || unsigned(layer) >= vox->Get_Layer_Count() || layer >= motion->Get_Layer_Count()
        || motion->Get_Frame_Count() <= 0 || unsigned(frame)>=unsigned(motion->Get_Frame_Count()) || unsigned(vox->Get_Layer(layer).InfoIndex) >= vox->Get_Layer_Info_Count())
        return false;
    const auto& info = vox->Get_Layer_Info(layer, 0);
    if (!vox->Has_Dx11_Shadow_Columns(info)) return false;
    Matrix3D camera;
    camera.Make_Identity();
    if (aircraft) camera.Scale(0.5f);
    VoxelDrawSystem::Begin_Dx11_Projection();
    VoxelDrawSystem::Prep_For_Shadow(vox, layer, 0, VoxelCameraMatrix * camera,
        matrix * Matrix3D(motion->Get_Layer_Matrix(layer, frame)), VoxelShadowLightVector);
    const auto& corners = VoxelShadowRenderData[0].ShadowCorner;
    const auto center = 0.5f * (MaxVoxelBounds + MinVoxelBounds);
    const int width = int(MaxVoxelBounds.X - MinVoxelBounds.X) + 8;
    const int height = int(MaxVoxelBounds.Y - MinVoxelBounds.Y) + 8;
    if (width <= 0 || height <= 0 || width > 256 || height > 256) return false;
    pose.region.Bounds = Rect(128 - width / 2, 128 - height / 2, width, height);
    pose.region.Point = Point2D(int(center.X) - width / 2, int(center.Y) - height / 2);
    // FootClass has already applied the independent shadow offset. An unkeyed
    // shadow outside this clip needs neither a contour copy nor a cache entry.
    if (!keyed && contour && contour->clipped && !Rect(pose.region.Point + point, width, height)
        .Is_Overlapping(Rect(0, 0, clip.Width, clip.Height))) return true;
    const auto pack = [](float x, float y) {
        return unsigned(static_cast<unsigned short>(short(x * 256.0f)))
            | (unsigned(static_cast<unsigned short>(short(y * 256.0f))) << 16);
    };
    auto shadow = std::make_shared<VoxelShadowProjection>();
    shadow->columns = info.XSize;
    shadow->rows = info.YSize;
    shadow->endOffsets.assign(info.EndOffset, info.EndOffset + 4 * info.XSize * info.YSize);
    shadow->origin = pack(corners[2].X + 128 - center.X, corners[2].Y + 128 - center.Y);
    shadow->stepX = pack((corners[1].X - corners[2].X) / info.XSize, (corners[1].Y - corners[2].Y) / info.XSize);
    shadow->stepY = pack((corners[3].X - corners[2].X) / info.YSize, (corners[3].Y - corners[2].Y) / info.YSize);
    shadow->left = int(dx + center.X);
    shadow->top = int(dy + center.Y);
    // Only a cache miss or a visible uncached shadow needs an immutable copy.
    if (contour) shadow->contour = contour->clipped ? Own_Clipped_Unit(*contour->clipped) : contour->body;
    shadow->reusable = keyed;
    pose.input.shadow = std::move(shadow);
    return true;
}

inline bool Queue_Shadow(const ShadowPose& pose, Surface& target, const Rect& clip, const Point2D& point,
    const RLEBlitter* blitter, int adjust, ZGradientType gradient)
{
    const Rect atlas(0, 0, 256, 256);
    auto source = pose.region.Bounds;
    Rect dest(pose.region.Point + point, source.Width, source.Height);
    const int bottom = clip.Y + dest.Y + dest.Height;
    if (!XSurface::Clip_Software_Copy(dest, clip, target.Get_Rect(), source, atlas, atlas)) return true;
    const auto area = dest + clip.Top_Left();
    return Queue_Voxel_Area(target, area, pose.input.shadow->reusable ? bottom : area.Y + area.Height,
        source, pose.input, blitter, adjust, gradient, 1000, 0);
}

// Materialize the original contour only when a software consumer asks for
// an already cached GPU pose. The fixed arena can reset all pose owners.
__declspec(noinline) inline StaticBufferClass::Entry* Materialize_Shadow(ShadowPose pose,
    VoxelIndexClass& index, int key)
{
    std::array<std::uint8_t, Dx11VoxelRaster::Pixels + 2> pixels;
    Replay_Voxel_Projection(pose.input, std::span(pixels).first<Dx11VoxelRaster::Pixels>());
    pixels[Dx11VoxelRaster::Pixels] = pixels[Dx11VoxelRaster::Pixels + 1] = 1;
    BSurface image(256, 256, 1, pixels.data());
    auto* entry = VoxelStaticBuffer.Add(image, pose.region);
    if (!entry || !index.Add_Index(key, entry)) {
        ObjectTypeClass::Clear_Voxel_Indexes();
        entry = VoxelStaticBuffer.Add(image, pose.region);
        if (entry) index.Add_Index(key, entry);
    }
    return entry;
}

} // namespace YR::Display
