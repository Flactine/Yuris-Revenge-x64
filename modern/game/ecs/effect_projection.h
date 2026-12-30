// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "spatial.h"
#include <type_traits>

namespace YR::ECS {
// Only reuse the projected center if the draw origin still matches it.
// A clip correction is applied later by ObjectClass::Render.
struct EffectProjection {
    int x{}, y{}, z{}, u{}, v{};
    template<class Coord, class Pixel> static EffectProjection Capture(const Coord& p, const Pixel& q) noexcept
    { return {p.X, p.Y, p.Z, q.X, q.Y}; }
    template<class Coord, class Pixel> bool Project(const Coord& p, Pixel& q) const noexcept
    {
        if (x != p.X || y != p.Y || z != p.Z) return false;
        q.X = u;
        q.Y = v;
        return true;
    }
};

// One terrain height read per actual shadow. World Z, projected Z and
// the comparison plane must remain distinct on the bridge boundary.
struct EffectAltitude {
    int base, relative;
    template<class HasDeck>
    static EffectAltitude Projectile(const SpatialPosition& at, int terrain, HasDeck&& hasDeck)
    {
        const int height = at.layer.Relative(at.point.Z, terrain);
        const int offset = at.layer.FlightOffset(height, hasDeck);
        return {terrain + offset, height - offset};
    }
    // Debris uses the deck independently of the locomotor flag. The
    // one-lepton nudge belongs only to the projection, never to depth.
    static int DebrisDeck(int z, int terrain, bool span) noexcept
    { return span && z >= terrain + BRIDGE_LEPTON_HEIGHT ? BRIDGE_LEPTON_HEIGHT : 0; }
};
static_assert(std::is_trivially_copyable_v<EffectProjection> && std::is_trivially_copyable_v<EffectAltitude>);
} // namespace YR::ECS
