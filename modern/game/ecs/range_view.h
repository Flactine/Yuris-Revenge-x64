// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_view.h"
#include "tactical_links.h"
#include <algorithm>
#include <cstdlib>
#include <cstdint>
#include <vector>

namespace YR::ECS {
struct RangeAudience {
    BattleView view;
    bool fog, defeated, visionary;
    bool operator==(const RangeAudience&) const noexcept = default;
};

// During the existing classification pass, replace each row-major int with
// a four-byte local position, state and four exposed sides. A neighboring
// cell that does not pass the legal test can never gain an interior edge.
class RangeTile {
    std::uint32_t bits;
public:
    static constexpr int Axis = 4096;
    RangeTile(int i, int j, unsigned state, unsigned sides) noexcept :
        bits(unsigned(i) | (unsigned(j) << 12) | (state << 24) | (sides << 26)) {}
    int X() const noexcept { return bits & 0xfff; }
    int Y() const noexcept { return (bits >> 12) & 0xfff; }
    unsigned State() const noexcept { return (bits >> 24) & 3; }
    unsigned Sides() const noexcept { return (bits >> 26) & 15; }
};

struct RangeOutline {
    LinkPixel center;
    unsigned sides;
    template<class Stroke>
    void Paint(int half, Stroke& stroke) const
    {
        const auto [x, y] = center;
        const LinkPixel p[] = {{x-2*half,y}, {x,y-half}, {x+2*half,y}, {x,y+half}, {x-2*half,y}};
        for (unsigned side = 0; side != 4; ++side) {
            if (!(sides & (1u << side))) continue;
            const auto a = p[side], b = p[side+1];
            const auto at = [=](int t) {
                return LinkPixel{a.x + (b.x-a.x)*t/6, a.y + (b.y-a.y)*t/6};
            };
            for (int i = 0; i < 6; i += 2) stroke(at(i), at(i+1));
        }
    }
};

struct RangeSpan { int left{}, end{}, color{-1}; };
static_assert(sizeof(RangeTile) == 4 && std::is_trivially_copyable_v<RangeTile>);
static_assert(sizeof(RangeOutline) == 12 && sizeof(RangeSpan) == 12);

// Numeric scratch belongs to a single drawing pass. The producer visits
// projected columns from left to right. Submit fills before dotted borders.
class RangeSweep {
    std::vector<RangeSpan> rows;
    std::vector<RangeOutline> edges;
    int width{}, height{}, half{}, first{}, last{};
public:
    void Begin(int w, int h, int halfHeight, std::size_t boundaryCount)
    {
        // Keep the previous capacity, but never a previous frame's spans.
        if (first < last) std::fill(rows.begin() + first, rows.begin() + last, RangeSpan{});
        edges.clear();
        if (rows.size() < std::size_t(h)) rows.resize(h);
        if (edges.capacity() < boundaryCount)
            edges.reserve((std::max)(boundaryCount, edges.capacity() * 2));
        width = w;
        first = height = h;
        last = 0;
        half = halfHeight;
    }

    template<class Fill>
    void Add(LinkPixel c, int color, unsigned sides, Fill& fill)
    {
        if (c.x < -2*half || c.x > width+2*half || c.y < -half || c.y > height+half) return;
        if (sides) edges.push_back({c, sides});
        const int top = (std::max)(0,c.y-half), bottom = (std::min)(height,c.y+half);
        first = (std::min)(first, top);
        last = (std::max)(last, bottom);
        for (int y = top; y < bottom; ++y) {
            const int dx = 2*half - std::abs(2*(y-c.y)+1);
            const int a = (std::max)(0,c.x-dx), end = (std::min)(width,c.x+dx);
            if (a >= end) continue;
            auto& span = rows[y];
            if (color == span.color && a <= span.end) {
                span.end = (std::max)(span.end,end);
            } else {
                if (span.color >= 0) fill(y,span);
                span = {a,end,color};
            }
        }
    }

    template<class Fill, class Stroke>
    void Finish(Fill& fill, Stroke& stroke)
    {
        for (int y = first; y < last; ++y) {
            auto& row = rows[y];
            if (row.color >= 0) fill(y,row);
            row = {};
        }
        first = height;
        last = 0;
        for (const auto& edge : edges) edge.Paint(half,stroke);
        edges.clear();
    }
};
} // namespace YR::ECS
