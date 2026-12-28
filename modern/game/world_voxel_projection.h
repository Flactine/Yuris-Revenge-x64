// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "_alpha.h"
#include "_zbuffer.h"
#include "blit.h"
#include "bsurface.h"
#include "lightcon.h"
#include "rlerle.h"
#include "techno.h"
#include "tactical.h"
#include "_tactica.h"
#include "_rect.h"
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

inline bool Try_Queue_World_Voxel(const TechnoClass& object, Surface& target, const VoxelDataStruct& model,
    int frame, const Matrix3D& matrix, const CachedUnitVoxelPart* pose, const VoxelIndexClass* cache, int key,
    Rect clip, const Point2D& point, ShapeFlags_Type flags, int brightness, unsigned short tint, bool shrouded)
{
    VoxelProjectionPart part{};
    SurfaceRegion region;
    if (pose) {
        part.layer = pose->layer;
        part.extra = pose->extra;
        region.Point = Point2D(pose->offsetX, pose->offsetY);
        region.Bounds = Rect(pose->sourceX, pose->sourceY, pose->width, pose->height);
    } else {
        if (!model.VoxLib || !model.MotLib
            || (key != -1 && !UnitVoxelPoses.Can_Remember_Direct(*cache, key, *model.VoxLib))
            || !Begin_Voxel_Part(*model.VoxLib, *model.MotLib, frame, matrix)) return false;
        if (!VoxelRenderDataCount) return true;
        if (!Prepare_Unit_Voxel_Part(*model.VoxLib, part.layer, part.extra, region,
                object.Techno_Type_Class()->UseBuffer)) return false;
    }

    const Rect atlas(0, 0, Dx11VoxelRaster::Width, Dx11VoxelRaster::Height);
    // Only a freshly rendered object establishes or applies the waterline.
    // A cached draw uses Techno_Blit_Voxel's original clip and bottom.
    if (!pose && object.SinkingYOffset > 0) {
        clip = Intersect(clip, Rect(0, 0, TacticalRect.Width, object.SinkingYOffset - TacticalMap->TacPixelY));
    }
    const auto commitWaterline = [&] {
        if (!pose && object.IsSinking && object.SinkingYOffset <= 0) {
            const_cast<TechnoClass&>(object).SinkingYOffset =
                TacticalMap->TacPixelY + point.Y + region.Point.Y + region.Bounds.Height;
        }
    };
    Rect source = region.Bounds;
    Rect dest(region.Point + point, source.Width, source.Height);
    const int bottom = clip.Y + dest.Y + dest.Height;
    const bool visible = XSurface::Clip_Software_Copy(dest, clip, target.Get_Rect(), source, atlas, atlas) &&
        !(shrouded && Fully_Shrouded(dest + clip.Top_Left()));
    if (!visible && (pose || !cache || key == -1)) {
        commitWaterline();
        return true;
    }

    auto* converter = object.GetRemapColour();
    if (!converter) return false;
    VoxelProjectionInput direct{};
    if (part.extra.count) {
        part.width = atlas.Width;
        part.height = atlas.Height;
        direct.parts = {&part, 1};
    }
    const auto& projection = part.extra.count ? direct : part.layer;
    if (pose) {
        return Queue_Voxel_Area(target, dest + clip.Top_Left(), bottom, source, projection,
            converter->RLEBlitter_From_Flags(flags), object.Get_Z_Adjust(), object.Get_Z_Gradient(), brightness, tint,
            source.Y - region.Bounds.Y);
    }
    if (part.layer.lighting) {
        VoxelDrawSystem::Precalculate_Light(model.VoxLib, 0, 0, matrix, VoxelCameraMatrix, VoxelLightSource, 3.0f);
    }
    if (visible) {
        const auto area = dest + clip.Top_Left();
        if (!Queue_Voxel_Area(target, area, area.Y + area.Height, source, projection,
                converter->RLEBlitter_From_Flags(flags), object.Get_Z_Adjust(), object.Get_Z_Gradient(),
                brightness, tint)) return false;
    } else if (!Is_Valid_Voxel_Projection(projection)) {
        return false;
    }
    // Blit_Block can clip away the entire image after the original pose has
    // already been rasterized. A later same-key draw must see that pose too.
    if (cache && key != -1) UnitVoxelPoses.Remember_Direct(*cache, key, *model.VoxLib, part, region);
    commitWaterline();
    converter->Set_Remap(nullptr);
    return true;
}

} // namespace YR::Display
