// SPDX-License-Identifier: GPL-3.0-or-later
// Port of Utilities/EnumFunctions.cpp::AreCellAndObjectsEligible in both
// projects. Use the ordinary house rule here, not Telescope's detailed one.
#pragma once
#include "yrpp_read.hpp"
#include "yrpp_target.hpp"

namespace YRpp {
constexpr HouseTargetFacts PhobosFacts(uint32_t flags) noexcept {
    return {bool(flags & YR_HOUSE_SELF), bool(flags & YR_HOUSE_PASSIVE), bool(flags & YR_HOUSE_ALLY)};
}
constexpr Telescope::HouseTargetFacts TelescopeFacts(uint32_t flags) noexcept {
    return {bool(flags & YR_HOUSE_KNOWN), bool(flags & YR_HOUSE_SELF), bool(flags & YR_HOUSE_ALLY),
            bool(flags & YR_HOUSE_SPECIAL_ID), bool(flags & (YR_HOUSE_PASSIVE | YR_HOUSE_NEUTRAL_ID))};
}
constexpr bool MatchesHouse(AffectedHouse mask, uint32_t flags) noexcept {
    return mask == AffectedHouse::All ||
        ((flags & YR_HOUSE_KNOWN) && CanTargetHouse(mask, PhobosFacts(flags)));
}
constexpr bool MatchesHouse(Telescope::AffectedHouse mask, uint32_t flags) noexcept {
    return Telescope::EnumFunctions::CanTargetHouse(mask, TelescopeFacts(flags));
}
constexpr TargetTechnoKind TargetKind(int32_t kind) noexcept {
    switch (kind) {
    case YR_TECHNO_INFANTRY: return TargetTechnoKind::Infantry;
    case YR_TECHNO_UNIT: return TargetTechnoKind::Unit;
    case YR_TECHNO_AIRCRAFT: return TargetTechnoKind::Aircraft;
    case YR_TECHNO_BUILDING: return TargetTechnoKind::Building;
    default: return TargetTechnoKind::Other;
    }
}

namespace EnumFunctions {
// 'eligible' is meaningful only on OK. A failed read must allow a caller to
// fall back, never treat an unreadable cell as empty or an unknown owner as hostile.
template<class Mask>
int32_t AreCellAndObjectsEligible(const Reader& reader, CellStruct at, AffectedTarget allowed,
    Mask houses, const YR_TechnoRefV1* observer, bool explicitEmptyCells,
    bool considerAircraftSeparately, bool allowBridges, bool& eligible) noexcept {
    eligible = false;
    YR_CellSnapshotV1 cell;
    const auto status = reader.ReadCell(at, YR_CELL_GROUND, observer, cell);
    if (status != YR_TECHNO_OK) return status;
    const CellTargetFacts facts{bool(cell.flags & YR_CELL_WATER), bool(cell.flags & YR_CELL_HAS_BRIDGE),
                                bool(cell.flags & YR_CELL_TOP_TECHNO)};
    if (!IsCellEligible(facts, allowed, explicitEmptyCells, allowBridges)) return YR_TECHNO_OK;
    // Only this bounded, caller-owned batch. Every occupant has a veto.
    for (uint32_t i = 0; i < cell.count; ++i) {
        const auto& row = cell.objects[i];
        if (observer && !MatchesHouse(houses, row.house_flags)) {
            if (!(row.house_flags & YR_HOUSE_KNOWN)) return YR_TECHNO_INVALID;
            return YR_TECHNO_OK;
        }
        const auto kind = TargetKind(row.ref.kind);
        if (kind == TargetTechnoKind::Other) return YR_TECHNO_INVALID;
        if (!IsTechnoEligible({kind, bool(row.flags & YR_CELL_STRANGE)}, allowed, considerAircraftSeparately))
            return YR_TECHNO_OK;
    }
    eligible = true;
    return YR_TECHNO_OK;
}
} // namespace EnumFunctions
} // namespace YRpp
