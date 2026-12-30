// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "unit_draw.h"
#include "matrix3d.h"

namespace YR::ECS {
// Draw_Point can call an extension. Resolve it once before drawing the
// payload. The payload owns its own sling offset, never the carrier's bob.
struct AircraftDrawOrigin {
    Point2D body;
    int frame;

    static AircraftDrawOrigin Read(Point2D anchor, Point2D offset, int clock, int frames) noexcept {
        return {anchor + offset, frames > 0 ? int(unsigned(clock) % unsigned(frames)) : -1};
    }
};

// Capture only after nested cargo drawing. Terrain projection and deck lift
// round separately in Tactical, so projecting a raised Z is not equivalent.
struct AircraftReceiver {
    Coord ground;
    int clearance;
    bool span;

    template<class Tile>
    static AircraftReceiver Read(SpatialPosition position, const Tile& tile) {
        const auto& p = position.point;
        const int z = tile.Get_Height(p);
        const int height = position.layer.Relative(p.Z, z);
        const bool bridge = UnitDrawLight::OverSpan(position.layer, height, tile);
        // An airborne unit can cast onto a span without occupying its deck.
        return {Coord(p.X, p.Y, z), p.Z - z - (bridge ? BRIDGE_LEPTON_HEIGHT : 0), bridge};
    }

    int Z() const noexcept { return ground.Z + (span ? BRIDGE_LEPTON_HEIGHT : 0); }

    template<class Camera>
    Point2D Project(Camera& camera) const {
        Point2D pixel;
        // Even a rejected origin can cast into the clip.
        camera.Coord_To_Pixel(ground, pixel);
        if (span) pixel.Y -= camera.Z_Lepton_To_Pixel(BRIDGE_LEPTON_HEIGHT);
        return pixel;
    }
};

// Final spatial inputs between the payload and the shadow provider. The
// owner resolves the model for each pass. Both use the exact same animated
// pose, including a disabled cache key for crashes and custom transforms.
struct AircraftProjection {
    AircraftDrawOrigin origin;
    Point2D shadow;
    int receiverZ, clearance, key;
    Matrix3D matrix;
};

// The provider needs the unrounded level light and terrain contribution.
// Preserve integer division before multiplication for the native fallback.
struct AircraftLight {
    int altitude, level, base;

    int Native() const noexcept { return base + level * (altitude / (2 * LEVEL_LEPTON_H)); }
};
}
