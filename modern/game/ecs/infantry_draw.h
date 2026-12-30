// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "unit_draw.h"

namespace YR::ECS {
// Keep the click anchor at the original point. The body and high-altitude
// shadow share the ion-blast displacement but use different receivers.
struct InfantryPlacement {
    Point2D body;

    static InfantryPlacement Read(Point2D point, int ionOffset) noexcept
    {
        point.Y -= ionOffset;
        return {point};
    }
    Point2D Shadow(int projectedHeight) const noexcept
    {
        return Point2D(body.X, body.Y + projectedHeight);
    }
};

// Select a visible sequence on the game thread. Only its numeric range,
// animation stage and resolved HumanShape row enter the native frame.
struct InfantryFrame {
    int first, count, stride, stage, row;

    template<class Sequence, class Direction>
    static InfantryFrame Read(const Sequence& sequence, int stage, Direction&& direction) {
        const int stride = sequence.Jump;
        return {sequence.Frame, sequence.Count, stride, stage, stride > 0 ? direction() : 0};
    }

    int Number() const noexcept {
        return first + stage % (count > 0 ? count : 1) + row * stride;
    }
};

// The walking-fire extension takes the unwrapped stage and body row. A
// rejected result is not a native frame: sample the native pose afterwards.
struct InfantryWalkFrame {
    int stage, count, bodyRow, frames;

    template<class Provider>
    int Try(Provider&& provider) const {
        const int frame = provider(stage, count, bodyRow, frames);
        return frame >= 0 && frame < frames ? frame : -1;
    }
};

struct InfantryLighting {
    int height, base, adjustment;

    template<class Level>
    static InfantryLighting Read(SpatialLayer layer, int agl, int targetLight,
        bool shaded, Level&& level) {
        // Off the deck the native AGL is already relative to the terrain.
        // The half-span cutoff is strict. A deck occupant always uses levels.
        if (layer.deck || (shaded && agl > BRIDGE_LEPTON_HEIGHT / 2)) {
            const int levels = agl / (2 * LEVEL_LEPTON_H);
            return {agl, targetLight, levels ? level() * levels : 0};
        }
        return {agl, targetLight, shaded ? -500 : 0};
    }

    int Brightness(int extra) const noexcept { return base + adjustment + extra; }

    template<class Surface>
    int ShadowHeight(Surface&& surface) const {
        // The infantry path always tests a full span against the captured
        // AGL. Only the tile is read again after the Jumpjet light callback.
        if (height >= BRIDGE_LEPTON_HEIGHT &&
            UnitDrawLight::OverSpan({false}, height, surface())) {
            return height - BRIDGE_LEPTON_HEIGHT;
        }
        return height;
    }
};
}
