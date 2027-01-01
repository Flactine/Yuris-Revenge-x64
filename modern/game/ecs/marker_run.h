// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cassert>
#include <cstddef>
#include <type_traits>

namespace YR::ECS {
// A repeat is only a run of identical, fully opaque stamps. It describes
// no object, palette, permission or world position. A consumer can accept
// any prefix and leave the remainder on the original scalar path.
struct MarkerRun {
    static constexpr int Limit = 64;
    int count{};
    bool diagonal{}, empty{};
    int X(int index) const noexcept { return (diagonal ? -4 : 2) * index; }
    int Y(int index) const noexcept { return diagonal ? 2 * index : 0; }

    template<class Repeat, class... Art>
    int Prefix(int x, int y, Repeat&& repeat, Art... art) const
    {
        if (count < 2 || count > Limit) return 0;
        const int accepted = repeat(art..., x, y, *this);
        assert(accepted >= 0 && accepted <= count);
        return accepted;
    }
};
} // namespace YR::ECS
