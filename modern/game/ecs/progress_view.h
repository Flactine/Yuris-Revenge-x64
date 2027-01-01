// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_view.h"
#include "marker_run.h"

namespace YR::ECS {
// The owner binds SHPs for one synchronous submission. The display data
// contains only their slots, never entity, map, plugin or resource pointers.
enum class ProgressArt : unsigned char { Empty, Extra0, Extra1, Extra2, Clock, Factory, Count };
struct ProgressAccess {
    bool exposed{}, selectedOrHover{};
    bool Timers() const noexcept { return exposed; }
    // Selection/hover affects factory progress only.
    bool Factory() const noexcept { return exposed || selectedOrHover; }
};

class ProgressView {
    struct Row {
        int x, y, frame, filled, length;
        ProgressArt art;
        bool diagonal;
    };
    BattleView view;
    // Three status meters, one site clock, two production lanes.
    Row rows[6];
    unsigned count{};
public:
    explicit ProgressView(BattleView key) noexcept : view(key) {}
    bool Empty() const noexcept { return !count; }
    void Clock(int x, int y, int frame) noexcept
    {
        if (count < 6 && frame > 0) rows[count++] = {x, y - 48, frame, 1, 1, ProgressArt::Clock, false};
    }
    void Bar(ProgressArt art, bool building, int anchorX, int anchorY, int delta,
        int offsetX, int offsetY, int length, int filled, int frame, int lane = 0) noexcept
    {
        if (count == 6 || length <= 0 || filled < 0 || filled > length ||
            art == ProgressArt::Empty || art == ProgressArt::Clock || art >= ProgressArt::Count ||
            unsigned(lane) > 1) return;
        const auto size = std::int64_t(length);
        const auto x = std::int64_t(anchorX) + offsetX + (building ? 10 + size * 4 : -size) + 6 * lane;
        const auto y = std::int64_t(anchorY) + offsetY + delta + (building ? 7 - size * 2 : -28) + 3 * lane;
        if (x < -32768 || x > 32767 || y < -32768 || y > 32767) return;
        rows[count++] = {int(x), int(y), frame, filled, length, art, building};
    }

    // Replaces the native per-row and per-pip walks. Missing factory art
    // leaves the empty tail in place, including its original offsets.
    template<class Paint, class Repeat = std::nullptr_t>
    bool Draw(BattleView current, bool background, Paint&& paint, Repeat&& repeat = nullptr) const
    {
        if (current != view) return false;
        for (unsigned n = 0; n < count; ++n) {
            const auto& row = rows[n];
            const auto span = [&](ProgressArt art, int frame, int first, int end) {
                const MarkerRun run{end - first, row.diagonal, art == ProgressArt::Empty};
                if constexpr (!std::is_same_v<std::remove_cvref_t<Repeat>, std::nullptr_t>) {
                    if (first < end)
                        first += run.Prefix(row.x + run.X(first), row.y + run.Y(first), repeat, art, frame);
                }
                for (int i = first; i < end; ++i)
                    paint(art, frame, row.x + run.X(i), row.y + run.Y(i));
            };
            if (row.frame >= 0) span(row.art, row.frame, 0, row.filled);
            if (background) span(ProgressArt::Empty, 0, row.filled, row.length);
        }
        return true;
    }
};
static_assert(std::is_trivially_copyable_v<ProgressView>);
}
