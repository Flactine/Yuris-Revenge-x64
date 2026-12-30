// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "unit_voxel_projection.h"
#include "convert.h"

namespace YR::Display {

// Exists only while the owner prepares one vehicle. Part order is the
// draw order (including a barrel behind its turret). The scene receives
// copied projection data, never a model/index pointer or the local remap.
struct VehicleProjection {
    struct PartDraw {
        UnitVoxelPicture picture;
        VoxelIndexClass* cache;
        Rect clip;
        Matrix3D shadowMatrix;
        ShapeFlags_Type flags;
        bool reserved = false;
    };
    std::array<PartDraw, Dx11VoxelRaster::MaxParts> parts;
    UnitVoxelProjection projection;
    unsigned count{};
    std::array<unsigned char, 512> tables;

    explicit VehicleProjection(bool depth) : projection(depth) {}

    // A naval hull and its attachments must share one mirror plane. A
    // local Z flip gives the hull directly. Only a mounted part needs
    // the change of basis, using the unscaled hull as the rigid frame.
    // Visit just this visible ship's 1..3 sampled pictures once. The
    // ordinary atlas cannot supply faces occluded in the original view.
    bool Reflect(UnitVoxelProjection& image, const Rect& atlas) const
    {
        if (!count || !projection.Part_Count()) return false;
        Matrix3D worldMirror;
        if (count > 1) {
            const auto& hull = parts.front().shadowMatrix;
            Matrix3D mirrored = hull;
            mirrored.Scale_Z(-1.f);
            worldMirror = mirrored * Matrix3D::Orthogonal_Inverse(hull);
        }
        for (unsigned i = 0; i < count; ++i) {
            const auto& pic = parts[i].picture;
            Matrix3D matrix = pic.matrix;
            if (i) matrix = worldMirror * matrix;
            else matrix.Scale_Z(-1.f);
            if (!image.Add(*pic.model, pic.frame, matrix, pic.point, atlas)) return false;
        }
        return image.Part_Count() == projection.Part_Count() && image.Bounds().Is_Valid();
    }

    // Undo only reservations made by this composite, before a synchronous
    // RLE insertion can retire another cache key.
    void Rollback()
    {
        for (auto& part : std::span(parts).first(count)) {
            if (part.reserved) UnitVoxelPoses.Drop_Direct(*part.cache, part.picture.key);
            part.reserved = false;
        }
    }

    bool Prepare(VoxelProjectionInput& input, bool useCachedParts, unsigned partFlags,
        const Rect& cliprect, ConvertClass& drawer)
    {
        bool ready = true;
        bool remap = false;
        for (auto& part : std::span(parts).first(count)) {
            const auto& pic=part.picture;
            const bool keyed = useCachedParts && part.cache && pic.key != -1;
            const auto* entry = keyed ? (*part.cache)[pic.key] : nullptr;
            const auto* model = pic.model->VoxLib;
            auto& poses = UnitVoxelPoses;
            const auto* cached = !keyed ? nullptr : entry ? poses.Find(*entry, model)
                : poses.Find_Direct(*part.cache, pic.key, model);
            if (entry || cached) {
                ready = cached && projection.Add(*cached, pic.point, cliprect);
            } else if (model && pic.model->MotLib) {
                const unsigned previous = projection.Part_Count();
                ready = projection.Add(*pic.model, pic.frame, pic.matrix, pic.point, cliprect);
                // An entirely hidden HVA part has no palette or cache entry.
                if (ready && previous == projection.Part_Count()) continue;
                if (ready && keyed) {
                    part.reserved = projection.Reserve_Last(*model, *part.cache, pic.key, pic.point);
                    ready = part.reserved;
                }
                if (ready && partFlags) {
                    projection.Remap_Last();
                    remap = true;
                }
            }
            if (!ready) break;
        }
        input = projection.View(static_cast<const unsigned char*>(drawer.Get_Translate_Table()));
        if (ready && remap) {
            // Techno_Render_Voxel_Object applies the eight-bit remap on a
            // cold part only. Resolve the mutable palette once (256 entries)
            // rather than transforming any model pixels on the CPU.
            static constexpr auto indices = [] {
                std::array<unsigned char, 256> values{};
                for (unsigned i = 0; i < values.size(); ++i) values[i] = static_cast<unsigned char>(i);
                return values;
            }();
            std::memcpy(tables.data(), input.indexTranslation.data(), 256);
            tables[256] = 0;
            drawer.Blitter_From_Flags(ShapeFlags_Type(partFlags))->BlitForward(
                tables.data() + 256, indices.data(), 256);
            input.indexTranslation = tables;
        }
        return ready;
    }
};
} // namespace YR::Display
