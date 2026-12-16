// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_scenario.h"
#include "geometry.h"
#include "cell.h"

namespace YR::Common::Coverage {
enum class Crossing { None, Enter, Leave };
constexpr Crossing Cross(bool wasInside, bool inside) {
    return wasInside == inside ? Crossing::None : inside ? Crossing::Enter : Crossing::Leave;
}
inline bool Revealed(const CellClass& tile) { return YR::Common::Detail::OnThread() && tile.IsMapped && tile.IsVisible; }
inline bool Sensed(const CellClass& tile, HousesType house, bool disguise = false) {
    if (!YR::Common::Detail::OnThread()) return false;
    return unsigned(house) < sizeof(tile.SensorsOfHouses) / sizeof(tile.SensorsOfHouses[0]) &&
        (disguise ? tile.Is_Disguise_Sensed(house) : tile.Is_Sensed(house));
}
inline const ObjectClass* First(const CellClass& tile, bool deck = false) {
    return YR::Common::Detail::OnThread() ? tile.Cell_Occupier(deck) : nullptr;
}
// Close_Object has one result. Reduce repeated foundation hits to the
// nearest occupied tile, retaining native encounter order on ties.
struct Closest {
    ObjectClass* object = nullptr;
    int leptons = 0;
    void Consider(ObjectClass& candidate, int distance) {
        if (distance >= 0 && (!object || distance < leptons)) {
            object = &candidate;
            leptons = distance;
        }
    }
};
} // namespace YR::Common::Coverage
