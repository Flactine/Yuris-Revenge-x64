// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/common_counts.h"
#include "builtype.h"

namespace YR::Examples {
// Call on the simulation thread with the current house and building type.
// This tests one exact type. Power and upgrade rules belong to the caller.
inline bool HasActiveBuildings(const HouseClass& owner, const BuildingTypeClass& type, int required)
{
    if (required <= 0 || Common::Scenario().phase != Common::Phase::Running) return false;
    return Common::Active(owner, Common::TypeKey::From(type)) >= required;
}
} // namespace YR::Examples
