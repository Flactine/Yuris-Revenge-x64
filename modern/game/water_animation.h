// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <new>
#include <unordered_map>
#include "../display/water_settings.h"

class AnimClass;
class BuildingTypeClass;

namespace YR::Display {

// From Render_Coord (rear corner), the two map axes advance by (+/-30,15).
// Keep the same waterline for every frame, including damaged art.
constexpr WaterProfile Foundation_Profile(int width, int height, int levels)
{
    width = std::clamp(width, 1, 63);
    height = std::clamp(height, 1, 63);
    return {30 * (width - height), 15 * (width + height) - 1,
        (std::min)(224, 15 * std::clamp(levels, 1, 15)), width, height};
}

WaterProfile Building_Profile(const BuildingTypeClass& type);

// An animation can contain both a moving crane and static deck pixels.
// Keep the footprint and add a second axis for the elevated part only.
constexpr WaterProfile Attachment_Profile(WaterProfile foundation)
{
    if (foundation.wall > 30) {
        const int side = (std::min)(foundation.left, foundation.right);
        foundation.upperInset = (std::min)({30, side * 15 / 2, foundation.y / 2}) & ~1;
    }
    return foundation;
}

// No owner pointers or serialized fields. The key is removed at animation
// destruction, and the offset is recovered from the art slot after swizzling.
class BuildingWaterLines {
    std::unordered_map<const AnimClass*, WaterProfile> offsets;
public:
    void Bind(const AnimClass* anim, WaterProfile foundation, int artX, int artY) noexcept
    {
        try {
            offsets.insert_or_assign(anim, Attachment_Profile(foundation).At(-artX, -artY));
        } catch (const std::bad_alloc&) {
            // Visual-only allocation failure must not interrupt construction.
        }
    }
    void Forget(const AnimClass* anim) { offsets.erase(anim); }
    void Clear() { offsets.clear(); }
    WaterProfile Profile(const AnimClass* anim, int screenX, int screenY) const
    {
        const auto it = offsets.find(anim);
        return it == offsets.end() ? WaterProfile{} : it->second.At(screenX, screenY);
    }
};

inline BuildingWaterLines buildingWaterLines;

} // namespace YR::Display
