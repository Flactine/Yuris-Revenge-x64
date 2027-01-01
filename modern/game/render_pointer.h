// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_capture.h"
#include <cstdint>

class Cell;
class Coord;
class Point2D;
class ObjectClass;
class TechnoClass;

namespace YR::ECS { struct PlanHits; }

namespace YR::Display {
// Only the main screen may stage actor hits. The scope closes before Copy;
// neither disposal nor successful Copy publishes them. The window owner
// confirms the matching pixel revision after a successful presentation.
class PointerFrame final {
    BattleCapture::Stamp image{};
    bool owns{};
public:
    explicit PointerFrame(BattleCapture::Stamp source) noexcept;
    ~PointerFrame();
    PointerFrame(const PointerFrame&) = delete;
    PointerFrame& operator=(const PointerFrame&) = delete;
};
struct PointerTotals {
    std::uint64_t terrain{}, picks{}, terrainCells{}, samples{}, skipped{};
};
PointerTotals Read_Pointer_Totals() noexcept;
void Cancel_Planning_Pointer() noexcept;
// The primary outline pass records its already projected planning nodes.
// Published reads return false for a retired display. A successful null
// view means standalone, non-presented drawing uses its native hover list.
ECS::PlanHits* Preparing_Plan_Hits() noexcept;
bool Presented_Plan_Hits(const ECS::PlanHits*& hits) noexcept;
// Borrow the confirmed table once per visible-unit command. The visitor
// only collects candidates. On interruption its caller discards the prefix.
bool Visit_Presented_Technos(void* state, bool (*collect)(void*, TechnoClass*));
// Placement and cursor refresh only need terrain. Do not walk selectable
// actors or dispatch an object filter for this physical screen coordinate.
bool Resolve_Battle_Cell(const Point2D& screen, Cell& cell);
// The button supplies physical pixels relative to TacticalRect. Commit all
// five outputs together, only after the last synchronous callback returns.
bool Resolve_Battle_Point(const Point2D& relative, Cell& cell, Coord& coord,
    ObjectClass*& object, bool& fog, bool& shadow);
} // namespace YR::Display
