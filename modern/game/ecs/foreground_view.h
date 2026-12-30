// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_view.h"
#include <climits>

namespace YR::ECS {
// Synchronous display callbacks may change the context in which an overlay
// was chosen. Never keep the object, its owner or its screen point here.
struct ForegroundSubject {
    BattleView viewer;
    unsigned revision;
    int id, owner;

    template<class Object>
    static ForegroundSubject Capture(BattleView view, unsigned layer, const Object& object) noexcept
    {
        const auto* house = object.House;
        return {view, layer, object.ID, house ? int(house->HeapID) : -1};
    }

    template<class Object>
    bool Current(BattleView view, unsigned layer, const Object& object) const noexcept
    {
        // Check lifetime and layer before touching the original object.
        if (view != viewer || layer != revision) return false;
        const auto* house = object.House;
        return id == object.ID && owner == (house ? int(house->HeapID) : -1) &&
            object.IsVisible && !object.IsInLimbo;
    }
};

inline bool HiddenBuilding(bool fogged, bool fogOfWar, BattleView viewer) noexcept
{
    return fogged && fogOfWar && !viewer.debug && !viewer.fullMap;
}

enum class BuildingTip : unsigned char { None, Allied, Intel };

inline BuildingTip SelectBuildingTip(bool selected, bool down, bool hidden, bool observer,
    bool spied, bool allied) noexcept
{
    if (!selected || !down || hidden) return BuildingTip::None;
    if (observer || spied) return BuildingTip::Intel;
    return allied ? BuildingTip::Allied : BuildingTip::None;
}

// Adjust a freshly projected local center once. Reject invalid mod heights
// before narrowing, preserving native truncation for negative offsets.
inline bool BuildingTipY(int& y, int tileHeight, int foundationHeight, int zHeight) noexcept
{
    const auto top = std::int64_t(y) - tileHeight * (std::int64_t(foundationHeight) + zHeight) / 4;
    if (top < INT_MIN || top > INT_MAX) return false;
    y = int(top);
    return true;
}
}
