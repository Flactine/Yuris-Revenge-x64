// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "coord.h"

namespace YR::ECS {
// A bridge on a tile does not put every occupant on the deck. Keep terrain
// levels separate from lepton heights (the latter include ramp offsets).
struct SpatialLayer {
    bool deck;

    // Ground locomotors resolve this between MARK_UP and MARK_DOWN. A
    // level entrance selects the deck; crossing beneath a span keeps ground.
    template<class Tile>
    bool Cross(const Tile& from, const Tile& to) const noexcept {
        if (to.IsUnderBridge) return deck || to.Height == from.Height - BRIDGE_CELL_HEIGHT;
        return deck && !from.IsUnderBridge;
    }

    // Hovercraft can join a span from above. Preserve the virtual altitude
    // read and only ask for it at a potential entrance.
    template<class Height>
    bool Hover(bool hasDeck, Height&& agl) const {
        return hasDeck && (deck || agl() >= BRIDGE_LEPTON_HEIGHT);
    }

    // Native AGL already includes the deck adjustment for a deck occupant.
    // A flying object may be over a bridge without occupying it.
    template<class Span>
    int FlightOffset(int agl, Span&& hasDeck) const {
        return !deck && agl >= BRIDGE_LEPTON_HEIGHT && hasDeck() ? BRIDGE_LEPTON_HEIGHT : 0;
    }

    int Level(int terrain) const noexcept {
        return terrain + (deck ? BRIDGE_CELL_HEIGHT : 0);
    }
    int AboveTerrain(int relative) const noexcept {
        return relative + (deck ? BRIDGE_LEPTON_HEIGHT : 0);
    }
    int Relative(int absolute, int ground) const noexcept {
        return absolute - ground - (deck ? BRIDGE_LEPTON_HEIGHT : 0);
    }
};

// Detached samples contain no entity, tile or locomotor references. Capture
// only the fields required at this boundary, never across a simulation callback.
struct SpatialPosition {
    Coord point;
    SpatialLayer layer;

    template<class Object>
    static SpatialPosition Read(const Object& actor) noexcept {
        return {actor.Position, {actor.IsOnBridge}};
    }
};

struct SpatialFacing {
    int body, turret;
    template<class Actor>
    static SpatialFacing Read(const Actor& actor) {
        return {int(actor.PrimaryFacing.Current().As_Dir256()),
                int(actor.SecondaryFacing.Current().As_Dir256())};
    }
};

struct SpatialMotion {
    bool destination, moving;
    template<class Foot>
    static SpatialMotion Read(const Foot& foot) {
        return {foot.NavCom != nullptr, foot.Locomotion && foot.Locomotion->Is_Moving_Now()};
    }
};

// Simulation only. The caller owns occupancy, Mark, passenger and radio
// ordering. Notify the planar index before overwriting its previous key.
struct SpatialWrite {
    Coord& point;
    template<class Move>
    bool Store(const Coord& next, Move&& planar) const {
        const bool xy = point.X != next.X || point.Y != next.Y;
        if (!xy && point.Z == next.Z) return false;
        if (xy) planar(point.X, point.Y, next.X, next.Y);
        point = next;
        return true;
    }
    void Height(int z) const noexcept { point.Z = z; }
};
} // namespace YR::ECS
