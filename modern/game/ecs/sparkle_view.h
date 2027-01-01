// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <type_traits>

namespace YR::ECS {
// Point order matters when two raised cells or random offsets overlap.
// The random generator, lifetime and colour ramp stay with the producer.
struct SparklePoint {
    int x, y;
    std::uint16_t color;
};
static_assert(std::is_trivially_copyable_v<SparklePoint> && sizeof(SparklePoint) == 12);

// Submit short ordered runs. Capacity bounds the stack, never the number
// of visible sparkles. No per-frame list, pixel locks or native cell handles.
class SparkleRun {
    SparklePoint points[64];
    unsigned count{};
public:
    template<class Paint> void Finish(Paint& paint)
    {
        if (count) paint(points, count);
        count = 0;
    }
    template<class Paint> void Emit(SparklePoint point, Paint& paint)
    {
        points[count++] = point;
        if (count == sizeof(points) / sizeof(*points)) Finish(paint);
    }
};
} // namespace YR::ECS
