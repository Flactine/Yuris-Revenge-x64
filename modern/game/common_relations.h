// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_scenario.h"
#include "geometry.h"
#include "foot.h"
#include "team.h"
#include "teamtype.h"
#include "building.h"

namespace YR::Common::Relations {
inline const InfantryClass* Occupant(const BuildingClass& site, int index) {
    if (!YR::Common::Detail::OnThread()) return nullptr;
    return unsigned(index) < unsigned(site.Occupants.Count()) ? site.Occupants[index] : nullptr;
}
} // namespace YR::Common::Relations
