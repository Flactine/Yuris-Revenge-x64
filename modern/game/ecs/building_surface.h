// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <type_traits>

namespace YR::ECS {
// A frame number alone cannot identify a tile sprite. The same number
// indexes two different SHPs, and the mission can change before the art
// catches up. Record both choices at sight loss, never an asset pointer.
struct BuildingSurface {
    static constexpr unsigned Buildup = 1, FixedDepth = 2, MovingGate = 4;
    unsigned char flags{};

    static constexpr bool UsesBuildup(bool construction, bool placed) noexcept
    { return construction || !placed; }

    static constexpr BuildingSurface Capture(bool construction, bool placed, bool shifted, bool gate = false) noexcept
    {
        return {static_cast<unsigned char>((UsesBuildup(construction, placed) ? Buildup : 0) |
            (shifted ? 0 : FixedDepth) | (gate ? MovingGate : 0))};
    }
    constexpr bool Making() const noexcept { return (flags & Buildup) != 0; }
    constexpr bool Shifted() const noexcept { return !(flags & FixedDepth); }
    constexpr bool Gate() const noexcept { return (flags & MovingGate) != 0; }
    constexpr bool Bib() const noexcept { return !Making() && !Gate(); }
    constexpr bool Valid(bool buildingHead) const noexcept
    {
        if (!buildingHead) return flags == 0;
        // Active doors use MISSION_OPEN, never the fixed construction Z origin.
        return !(flags & ~(Buildup | FixedDepth | MovingGate)) && (!Gate() || Shifted());
    }
};
static_assert(sizeof(BuildingSurface) == 1 && std::is_trivially_copyable_v<BuildingSurface>);
} // namespace YR::ECS
