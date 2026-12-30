// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dialog.h"
#include "game/building_index.h"
#include "game/common_counts.h"
#include <cstdint>
#include <cwchar>

namespace GameExtensions::Battle::Cameo {
// Owned/trigger totals include the factory product as soon as production
// starts. The badge counts placed providers and installed upgrades only.
inline int PresentCount(const HouseClass& owner, const TechnoTypeClass& type)
{
    const auto key = YR::Common::TypeKey::From(type);
    if (key.id < 0) return 0;
    if (key.category != RTTI_BUILDINGTYPE) return YR::Common::Active(owner, key);
    std::int64_t total = type.DontScore ? std::int64_t(BuildingIndex::UnscoredCount(&owner, key.id))
                                       : YR::Common::Active(owner, key);
    total += BuildingIndex::UpgradeCount(&owner, key.id);
    return total > INT_MAX ? INT_MAX : int(total);
}

inline void DrawBuildingCount(Surface* target, const Rect& clip, int x, int y, int count, unsigned color)
{
    if (count <= 0) return;
    // Phobos-Mix uses Background (0x400), distinct from the translucent
    // production queue label. The text renderer measures and fills the box.
    constexpr auto style = TextPrintType(TPF_8POINT | TPF_FULLSHADOW | 0x400);
    wchar_t label[24]{};
    swprintf_s(label, L"%d", count);
    const Point2D at(x, y + 1);
    Simple_Text_Print_Wide(label, target, &clip, &at, color, 0, style, 1);
}
}
