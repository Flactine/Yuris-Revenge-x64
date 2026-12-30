// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <set>
#include <utility>

namespace YR::ECS::CellSignals {
// Coordinates only: tag roles and attachment identity are read by consumers.
// Each orientation orders (fixed, varying), without a per-map-cell allocation.
struct Index {
    std::set<std::pair<int,int>> horizontal, vertical;
};
inline Index& State() { static Index value; return value; }
inline bool Add(int x, int y) {
    auto& index = State();
    const bool added = index.horizontal.emplace(y,x).second;
    index.vertical.emplace(x,y);
    return added;
}
inline void Remove(int x, int y) {
    auto& index = State();
    index.horizontal.erase({y,x});
    index.vertical.erase({x,y});
}
inline void Clear() {
    auto& index = State();
    index.horizontal.clear();
    index.vertical.clear();
}
template<bool Horizontal, class Callback>
bool Run(int fixed, int first, int length, Callback&& callback) {
    if (length <= 0) return true;
    const auto end = static_cast<std::int64_t>(first) + length;
    int previous = first;
    bool initial = true;
    for (;;) {
        int varying;
        {
            const auto& index = Horizontal ? State().horizontal : State().vertical;
            const auto next = initial ? index.lower_bound({fixed,first}) : index.upper_bound({fixed,previous});
            if (next == index.end() || next->first != fixed || next->second >= end) return true;
            varying = next->second;
        }
        // No reference or iterator crosses a synchronous trigger callback.
        // A rebound current coordinate is consumed once, just like cell stepping.
        previous = varying;
        initial = false;
        if (!callback(varying)) return false;
    }
}
}
