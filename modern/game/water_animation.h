// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <new>
#include <unordered_map>

class AnimClass;

namespace YR::Display {

// Render_Coord is the rear corner. Use exactly the same axis for all
// pieces, even when the art offset puts an animation on a different cell.
constexpr int Foundation_Water_Offset(int width, int height)
{
    return 12 * (width + height);
}

// No owner pointers or serialized fields. The key is removed at animation
// destruction, and the offset is recovered from the art slot after swizzling.
class BuildingWaterLines {
    std::unordered_map<const AnimClass*, int> offsets;
public:
    void Bind(const AnimClass* anim, int foundation, int artY) noexcept
    {
        try {
            offsets.insert_or_assign(anim, foundation - artY);
        } catch (const std::bad_alloc&) {
            // Visual-only allocation failure must not interrupt construction.
        }
    }
    void Forget(const AnimClass* anim) { offsets.erase(anim); }
    void Clear() { offsets.clear(); }
    int Axis(const AnimClass* anim, int screenY) const
    {
        const auto it = offsets.find(anim);
        return it == offsets.end() ? -1 : screenY + it->second;
    }
};

inline BuildingWaterLines buildingWaterLines;

} // namespace YR::Display
