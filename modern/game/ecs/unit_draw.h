// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "spatial.h"
#include "face.h"

namespace YR::ECS {
// Camera projection can be shared. Transport, clipping and ion blast offsets
// belong to this draw only, including a nested draw of suspended cargo.
struct UnitDrawOrigin {
    Point2D raw, body;

    static constexpr int TransportOffset(bool carried) noexcept { return carried ? 14 : 0; }

    static UnitDrawOrigin Read(Point2D pixel, int ionOffset, bool carried) noexcept {
        pixel.Y -= ionOffset;
        return {pixel, Point2D(pixel.X, pixel.Y + TransportOffset(carried))};
    }

    Point2D Hook(Point2D carrier, Point2D cargo) const noexcept {
        return body + (cargo - carrier);
    }
};

// Keep native directions until the last conversion. Rounding via the SDK's
// Dir256 first would advance some frames just before a sector boundary.
struct UnitDrawFacing {
    DirType body, turret;

    template<class Actor>
    static UnitDrawFacing Read(const Actor& actor) {
        return {actor.PrimaryFacing.Current(), actor.SecondaryFacing.Current()};
    }

    double RelativeYaw() const noexcept { return turret.As_Radian32() - body.As_Radian32(); }

    static unsigned ShapeFacing(DirType direction) noexcept {
        return (direction.As_Dir32() + 4) % 32U;
    }

    static bool BarrelAbove(DirType direction) noexcept {
        const int quadrant = direction.As_Dir4();
        return quadrant > 0 && quadrant < 3;
    }
};

// Ground shading and the suspended VXL shadow use the same continuous span.
// Jumpjet art has a different bridge-head rule, evaluated by its owner.
struct UnitDrawLight {
    int terrain, correction;

    template<class Tile>
    static bool OverSpan(SpatialLayer layer, int agl, const Tile& tile) {
        return agl >= (layer.deck ? 0 : BRIDGE_LEPTON_HEIGHT) && tile.IsUnderBridge &&
            tile.Adjacent_Cell(tile.IsBridgeEastWest ? FACING_N : FACING_W).IsUnderBridge;
    }

    template<class Tile, class LevelLight, class InAir>
    static UnitDrawLight Read(SpatialLayer layer, int agl, const Tile& surface,
        const Tile& lighting, LevelLight&& level, InAir&& airborne) {
        // Virtual Get_Cell and the actual position need not refer to the same
        // tile. Only evaluate weather or airborne state on its native branch.
        const int adjustment = OverSpan(layer, agl, surface) ? 4 * level() :
            (lighting.IsOvershadowed && !airborne() ? -500 : 0);
        return {lighting.Brightness, adjustment};
    }

    int Brightness(int extra) const noexcept { return terrain + correction + extra; }
};
}
