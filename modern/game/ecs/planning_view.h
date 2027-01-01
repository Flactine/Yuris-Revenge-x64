// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "tactical_links.h"
#include <cstdint>
#include <span>

namespace YR::ECS {

// A line may cross the viewport with neither endpoint visible. Its two
// pins and optional midpoint retain the native order, including the pin
// *before* the symbol when entering a branch.
struct PlanStroke {
    enum Kind : std::uint8_t { Edge, Action, AttackMove, Lead, Branch, Destination };
    LinkPixel from, to;
    int border, ink, frame;
    Kind kind;
    std::uint8_t width;

    template<class Raster>
    void Paint(Raster& raster, bool filled) const
    {
        const int color = filled ? ink : border;
        if (kind == Destination) {
            raster.Dot(to, color, filled);
            return;
        }
        if (kind == Action || kind == Lead || kind == Branch)
            raster.Dot(from, color, filled);
        const int span = int(width) - (filled ? 2 : 0);
        for (int i = span/2 - span + 1; i <= span/2; ++i)
            raster.Line(from, to, i, color, filled);
        if (kind == Branch) raster.Dot(to, color, filled);
        if (frame != -1) raster.Symbol(from, to, color, border, frame, filled);
        if (kind == Action || kind == AttackMove)
            raster.Dot(to, color, filled);
    }
};

// Per-sample scratch for large shared nodes. First occurrence wins (also
// for duplicate owners). A collision can cost a native lookup, never a
// different member. Only the occupied words are reset, not all slots.
class PlanMemberSlots {
    static constexpr unsigned Capacity = 2048;
    std::uint64_t used[Capacity / 64]{};
    struct Entry { std::uint16_t group, member; };
    Entry entries[Capacity];
public:
    void Reset() noexcept { for (auto& bits : used) bits = 0; }
    void Offer(unsigned group, unsigned id, unsigned member) noexcept
    {
        const auto slot = id % Capacity;
        const auto bit = std::uint64_t{1} << (slot % 64);
        auto& bits = used[slot / 64];
        if (bits & bit || group > UINT16_MAX || member > UINT16_MAX) return;
        entries[slot] = {std::uint16_t(group), std::uint16_t(member)};
        bits |= bit;
    }
    int Lookup(unsigned group, unsigned id) const noexcept
    {
        const auto slot = id % Capacity;
        if (!(used[slot / 64] & (std::uint64_t{1} << (slot % 64)))) return -1;
        const auto hint = entries[slot];
        return hint.group == group ? int(hint.member) : -1;
    }
};

struct PlanBox {
    LinkPixel center;
    int border, ink;
    std::uint32_t end; // exclusive ordinal of the last incoming edge
};

// Call-local spans, never posted to a worker. The compositor receives no
// token, waypoint, member, house, selection or native navigation target.
struct PlanningView {
    std::span<const PlanStroke> strokes;
    std::span<const PlanBox> boxes;

    template<class Raster>
    void Paint(Raster& raster, bool filled) const
    {
        std::size_t i = 0;
        // Native order: incoming edges, lead box, next node. Fill the
        // boxes once again over crossing edges, then draw unit paths.
        for (const auto& box : boxes) {
            while (i < box.end) strokes[i++].Paint(raster, filled);
            raster.Box(box.center, filled ? box.ink : box.border, filled);
        }
        if (filled)
            for (const auto& box : boxes) raster.Box(box.center, box.ink, true);
        while (i < strokes.size()) strokes[i++].Paint(raster, filled);
    }
};

static_assert(std::is_trivially_copyable_v<PlanStroke> && sizeof(PlanStroke) <= 32);
static_assert(std::is_trivially_copyable_v<PlanBox> && sizeof(PlanBox) <= 20);
} // namespace YR::ECS
