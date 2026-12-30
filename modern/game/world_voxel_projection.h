// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "_alpha.h"
#include "_zbuffer.h"
#include "blit.h"
#include "bsurface.h"
#include "lightcon.h"
#include "rlerle.h"
#include "game/ecs/voxel_placement.h"
#include "game/gpu_shroud.h"
#include "game/gpu_sprite_batch.h"
#include "game/unit_voxel_projection.h"
#include "game/voxel_blit.h"

namespace YR::Display {

// An unsupported visual or a full batch needs the first indexed pose, even
// when it was initially GPU-only. Replay that immutable snapshot once into
// the legacy cache. Keep the temporary image off the normal draw stack.
__declspec(noinline) inline StaticBufferClass::Entry* Materialize_World_Voxel(const CachedUnitVoxelPart& pose,
    const VoxelLibrary& model, VoxelIndexClass& cache, int key)
{
    const Rect atlas(0, 0, Dx11VoxelRaster::Width, Dx11VoxelRaster::Height);
    const SurfaceRegion region{{pose.offsetX, pose.offsetY}, {pose.sourceX, pose.sourceY, pose.width, pose.height}};
    if (Intersect(atlas, region.Bounds) != region.Bounds) return nullptr;
    const VoxelProjectionPart part{pose.layer, 0, 0, Dx11VoxelRaster::Width, Dx11VoxelRaster::Height, 0, 0, pose.extra};
    VoxelProjectionInput projection{};
    projection.parts = {&part, 1};
    std::array<std::uint8_t, Dx11VoxelRaster::Pixels + 2> pixels;
    Replay_Voxel_Projection(projection, std::span(pixels).first<Dx11VoxelRaster::Pixels>());
    // The legacy line compressor peeks beyond the last zero run.
    pixels[Dx11VoxelRaster::Pixels] = pixels[Dx11VoxelRaster::Pixels + 1] = 1;
    BSurface surface(atlas.Width, atlas.Height, 1, pixels.data());
    auto* entry = VoxelStaticBuffer.Add(surface, region);
    if (!entry || !cache.Add_Index(key, entry)) {
        ObjectTypeClass::Clear_Voxel_Indexes();
        entry = VoxelStaticBuffer.Add(surface, region);
        if (entry) cache.Add_Index(key, entry);
    } else {
        UnitVoxelPoses.Remember_Materialized(*entry, model, cache, key, pose, region);
    }
    return entry;
}

// Simulation-side asset preparation. These resource references live only
// until Queue_Voxel_Area owns a projection. No live game actor, locomotor,
// global camera, or write to simulation state is required by either step.
struct WorldVoxelProjection {
    const VoxelDataStruct& model;
    const Matrix3D& matrix;
    const VoxelIndexClass* cache;
    int key;
    VoxelProjectionPart part{};
    SurfaceRegion region{};
    ECS::VoxelArea area{};
    bool cached{}, needsBinding{};

    bool Prepare(Surface& target, int frame, const CachedUnitVoxelPart* pose,
        const ECS::VoxelPlacement& placement, bool useBuffer)
    {
        cached = pose != nullptr;
        if (pose) {
            part.layer = pose->layer;
            part.extra = pose->extra;
            region.Point = Point2D(pose->offsetX, pose->offsetY);
            region.Bounds = Rect(pose->sourceX, pose->sourceY, pose->width, pose->height);
        } else {
            if (!model.VoxLib || !model.MotLib ||
                (key != -1 && (!cache || !UnitVoxelPoses.Can_Remember_Direct(*cache, key, *model.VoxLib))) ||
                !Begin_Voxel_Part(*model.VoxLib, *model.MotLib, frame, matrix)) return false;
            if (!VoxelRenderDataCount) return true;
            if (!Prepare_Unit_Voxel_Part(*model.VoxLib, part.layer, part.extra, region, useBuffer)) return false;
        }
        const Rect atlas(0, 0, Dx11VoxelRaster::Width, Dx11VoxelRaster::Height);
        const Rect clip = placement.Clip(cached);
        area.Place(placement, cached, region.Bounds, region.Point, clip);
        if (XSurface::Clip_Software_Copy(area.destination, clip, target.Get_Rect(), area.source, atlas, atlas)) {
            area.Clipped(cached, clip, region.Bounds.Y);
            area.visible = !placement.shrouded || !Fully_Shrouded(area.destination);
        }
        // Even an entirely clipped cold pose can enter the native pose cache.
        needsBinding = area.visible || (!cached && cache && key != -1);
        return true;
    }

    void PrepareLight() const
    {
        if (!cached && part.layer.lighting)
            VoxelDrawSystem::Precalculate_Light(model.VoxLib, 0, 0, matrix, VoxelCameraMatrix, VoxelLightSource, 3.0f);
    }

    bool Queue(Surface& target, const RLEBlitter* blitter, int adjust, ZGradientType gradient,
        int brightness, unsigned short tint)
    {
        VoxelProjectionInput direct{};
        if (part.extra.count) {
            part.width = Dx11VoxelRaster::Width;
            part.height = Dx11VoxelRaster::Height;
            direct.parts = {&part, 1};
        }
        const auto& projection = part.extra.count ? direct : part.layer;
        if (area.visible) {
            if (!Queue_Voxel_Area(target, area.destination, area.bottom, area.source, projection,
                    blitter, adjust, gradient, brightness, tint, area.topMargin)) return false;
        } else if (!Is_Valid_Voxel_Projection(projection)) return false;
        if (!cached && cache && key != -1)
            UnitVoxelPoses.Remember_Direct(*cache, key, *model.VoxLib, part, region);
        return true;
    }
};

} // namespace YR::Display
