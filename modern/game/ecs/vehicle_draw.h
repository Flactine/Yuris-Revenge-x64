// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "unit_draw.h"
#include "voxel_placement.h"
#include "matrix3d.h"
#include <algorithm>

namespace YR::ECS {

// One native mount, after model selection. Animated, callback-defined rigs
// have their own per-barrel recoil, so they do not consume this pose.
struct VehicleMount {
    UnitDrawFacing facing;
    DirType pitch;
    float turretTravel, barrelTravel;

    template<class Actor>
    static VehicleMount Read(const Actor& unit)
    {
        return {UnitDrawFacing::Read(unit), unit.BarrelPitch.Current(),
            unit.TurretRecoil.State ? unit.TurretRecoil.TravelSoFar : 0.f,
            unit.BarrelRecoil.State ? unit.BarrelRecoil.TravelSoFar : 0.f};
    }

    // Each part moves relative to the same pivot. Moving the parent first
    // would translate the barrel twice during a simultaneous recoil.
    void Apply(Matrix3D& turret, Matrix3D& barrel) const
    {
        turret.Rotate_Z(facing.RelativeYaw());
        barrel = turret;
        const auto center = turret.Get_Translation();
        barrel.Translate(-center);
        if (turretTravel) turret.Translate_X(-turretTravel);
        if (barrelTravel) barrel.Translate_X(-barrelTravel);
        barrel.Rotate_Y(-pitch.As_Radian32());
        barrel.Translate(center);
    }

    // Keep heading, slope, HVA frame and charger in disjoint fields. A
    // custom pivot or a pose too large to represent bypasses both indexes.
    int TurretKey(int pose, bool offset, int frame, int charger, bool custom) const noexcept
    {
        if (custom || turretTravel || unsigned(pose) > 0x7ffu ||
            unsigned(frame) > 255u || unsigned(charger) > 127u) return -1;
        return ((pose << 5) & (offset ? 0xffe0 : 0xfc00)) |
            int(facing.turret.As_Dir32()) | (frame << 16) | (charger << 24);
    }

    // Mounted barrels always draw HVA frame zero in a separate index.
    // Use the same angular quantization as Rotate_Y. East is level.
    int BarrelKey(int turretKey) const noexcept
    {
        if (barrelTravel || turretKey < 0) return -1;
        return (turretKey & ~0xff0000) | (((int(pitch.As_Dir32()) + 24) & 31) << 16);
    }
};

// One 256x256 indexed composite. The bridge seam and sinking line stay
// attached to its original silhouette even when either band is clipped.
struct VehiclePlacement {
    VoxelPlacement view;

    int Waterline(const Rect& dirty) const noexcept
    {
        return view.cameraY + view.anchor.Y + dirty.Y + dirty.Height - 128;
    }
    Rect Destination(const Rect& dirty) const
    {
        return Rect(dirty.X + view.anchor.X - 128, dirty.Y + view.anchor.Y - 128,
            dirty.Width, dirty.Height);
    }
    static int GroundRows(const Rect& dirty, const Rect& source) noexcept
    {
        return std::clamp(dirty.Y + dirty.Height - 16 - source.Y, 0, source.Height);
    }
};
} // namespace YR::ECS
