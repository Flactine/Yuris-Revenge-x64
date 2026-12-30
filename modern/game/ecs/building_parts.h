// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <type_traits>

namespace YR::ECS {
// One projection for a frozen building per clip. The turret blitter consumes
// absolute screen pixels; SHP submissions use the clip's local coordinates.
struct FrozenBuildingOrigin {
    int screenX, screenY, localX, localY, heightPixels;

    template<class Point, class Box>
    static FrozenBuildingOrigin Read(const Point& projected, const Box& view,
        const Box& clip, int height) noexcept {
        const int x = projected.X + view.X, y = projected.Y + view.Y;
        return {x, y, x - clip.X, y - clip.Y, height};
    }
};

// Visibility and heading are sampled before the pivot provider. Recoil,
// barrel pitch and layer order are resolved after it, before either draw.
struct BuildingTurretPose {
    int direction32;
    int clock;
    bool cache;

    template<class Stage>
    static bool Visible(bool constructing, bool selling, bool artillery, int last, Stage&& current) {
        if (artillery || (!constructing && !selling)) return true;
        const int stage = current();
        return (!constructing || stage >= last) && (!selling || stage <= 0);
    }

    int Frame(int count) const noexcept { return count > 0 ? clock % count : 0; }

    // Both parts have separate voxel indices. A pitched barrel must not
    // reuse pixels from a previous elevation. Never alias long HVA clips.
    int Key(int frame, int pitch32 = 0) const noexcept {
        if (!cache || unsigned(frame) > 255 || unsigned(pitch32) > 31 || unsigned(direction32) > 31)
            return -1;
        return direction32 | (pitch32 << 5) | (frame << 16);
    }

    static bool BarrelAhead(int quadrant) noexcept { return quadrant > 0 && quadrant < 3; }
    static bool MixedBarrelAhead(int direction) noexcept { return (28 + direction) % 32 <= 16; }
};
static_assert(std::is_trivially_copyable_v<FrozenBuildingOrigin>);
static_assert(std::is_trivially_copyable_v<BuildingTurretPose>);
}
