// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <type_traits>

namespace YR::ECS {
struct SelectionPoint {
    int x{}, y{}, z{};
    bool operator==(const SelectionPoint&) const noexcept = default;
};
struct SelectionLine {
    SelectionPoint from, to;
    bool operator==(const SelectionLine&) const noexcept = default;
};

// A synchronous value snapshot of the building box. Projection and depth
// remain the consumer's responsibility: truncate the world-space quarter
// first, then project each resulting endpoint with the native projector.
class SelectionView {
    SelectionPoint center;
    int x, y, height;
    SelectionPoint Corner(int dx, int dy, int dz) const noexcept
    { return {center.x + dx, center.y + dy, center.z + dz}; }
    static int Quarter(int a, int b) noexcept
    { return int((std::int64_t(a) * 3 + b) / 4); }
public:
    SelectionView(SelectionPoint origin, SelectionPoint dimensions) noexcept
        : center(origin), x(dimensions.x / 2), y(dimensions.y / 2), height(dimensions.z) {}

    template<class Paint>
    static void Single(SelectionPoint a, SelectionPoint b, Paint&& paint)
    {
        const SelectionPoint q{Quarter(a.x, b.x), Quarter(a.y, b.y), Quarter(a.z, b.z)};
        // Equal-height segments deliberately start at the quarter, too.
        paint(a.z > q.z ? SelectionLine{a, q} : SelectionLine{q, a});
    }
    template<class Paint>
    static void Double(SelectionPoint a, SelectionPoint b, Paint&& paint)
    {
        Single(a, b, paint);
        Single(b, a, paint);
    }
    template<class Paint>
    void Pre(Paint&& paint) const
    {
        const auto back = Corner(-x, -y, 0), top = Corner(-x, -y, height);
        Double(back, top, paint);
        Double(back, Corner(x, -y, 0), paint);
        Double(back, Corner(-x, y, 0), paint);
        Double(top, Corner(-x, y, height), paint);
        Double(top, Corner(x, -y, height), paint);
    }
    template<class Paint>
    void PostBeforeHealth(Paint&& paint) const
    {
        const auto front = Corner(x, y, 0);
        Double(front, Corner(-x, y, 0), paint);
        Double(front, Corner(x, -y, 0), paint);
        Double(Corner(-x, y, 0), Corner(-x, y, height), paint);
        Double(Corner(x, -y, 0), Corner(x, -y, height), paint);
    }
    template<class Paint>
    void PostAfterHealth(Paint&& paint) const
    {
        const auto top = Corner(x, y, height);
        Single(Corner(x, y, 0), top, paint);
        Single(Corner(x, -y, height), top, paint);
        Single(Corner(-x, y, height), top, paint);
    }
};
static_assert(std::is_trivially_copyable_v<SelectionView>);
static_assert(std::is_trivially_copyable_v<SelectionLine>);
} // namespace YR::ECS
