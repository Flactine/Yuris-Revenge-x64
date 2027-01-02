// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "battle_view.h"
#include "marker_run.h"

namespace YR::ECS {
struct HealthPoint { int x, y; };

// Only the projector knows the native coordinate system. In particular the
// health bar rounds odd dimensions up, while the selection box rounds down.
struct BuildingHealthLayout {
    HealthPoint top, base;
    int length;
    template<class Project>
    static BuildingHealthLayout Projected(int width, int depth, int height, Project&& project)
    {
        const int x = width / 2 - width, y = depth - depth / 2;
        const auto top = project(x, y, height);
        const auto back = project(x, -y, height);
        return {top, project(x, y, 0), (top.y - back.y) / 2};
    }
};

// A single strip. Boards are submitted separately because the marker service
// runs between the HP board and its fill. No SHP, actor or callback is retained.
class HealthView {
    BattleView view;
    HealthPoint origin, board;
    int length, rows, boardFrame;
    bool diagonal;
    HealthView(BattleView key, HealthPoint start, HealthPoint plate, int size, int height,
        int plateFrame, bool building) noexcept
        : view(key), origin(start), board(plate), length(size), rows(height),
          boardFrame(plateFrame), diagonal(building) {}
public:
    static HealthView Building(BattleView key, HealthPoint anchor, BuildingHealthLayout layout) noexcept
    {
        const int n = layout.length;
        return {key, {anchor.x + layout.top.x + 4 * n + 3, anchor.y + layout.top.y + 4 - 2 * n},
            {}, n, 1, -1, true};
    }
    static HealthView Mobile(BattleView key, HealthPoint anchor, int delta, bool infantry,
        int size = 17, int height = 1) noexcept
    {
        const int y = anchor.y + delta - (infantry ? 24 : 25);
        if (infantry) return {key, {anchor.x - 5, y}, {anchor.x + 11, y - 1}, 8, 1, 1, false};
        return {key, {anchor.x + 2 - size, y}, {anchor.x + 1, y - 1}, size, height, 0, false};
    }
    static HealthView Shield(BattleView key, HealthPoint anchor, int delta, int hpRows,
        int offset, int size, int height) noexcept
    {
        const int y = anchor.y + delta - 32 - hpRows + offset;
        return {key, {anchor.x + 2 - size, y + 1}, {anchor.x + 1, y}, size, height, 0, false};
    }
    int Length() const noexcept { return length; }
    template<class Paint>
    void DrawShield(BattleView current, Paint&& paint) const
    {
        if (current == view && diagonal && length > 0) paint(origin, length);
    }
    // Full strip, including the unfilled end. Coordinates are relative to
    // the marker clip, just like Draw. Do not expose a previous perspective.
    template<class Report>
    void Bounds(BattleView current, Report&& report) const
    {
        if (current != view || length <= 0 || rows <= 0) return;
        const int n = length - 1;
        report(origin.x - (diagonal ? 4*n : 0) - 2, origin.y - 2,
            (diagonal ? 4 : 2)*n + 5, rows + (diagonal ? 2*n : 0) + 4);
    }
    int Count(double ratio) const noexcept
    {
        if (length <= 0) return 0;
        const int n = int(ratio * length);
        return n < 1 ? 1 : n >= length ? length : n;
    }
    int ShieldCount(int points, int maximum) const noexcept
    {
        if (maximum <= 0 || length <= 0) return 0;
        const auto n = std::int64_t(points) * length / maximum;
        return n < 1 ? 1 : int(n);
    }
    static int MobileFrame(double ratio, double yellow, double red) noexcept
    { return ratio <= red ? 18 : ratio <= yellow ? 17 : 16; }

    template<class Paint>
    void DrawBoard(BattleView current, Paint&& paint) const
    {
        if (current == view && boardFrame >= 0) paint(boardFrame, board.x, board.y);
    }
    template<class Paint, class Repeat = std::nullptr_t>
    void Draw(BattleView current, int frame, int packed, Paint&& paint, Repeat&& repeat = nullptr) const
    {
        if (current != view || length <= 0 || rows <= 0) return;
        const int count = packed / 4;
        const MarkerRun step{0, diagonal};
        const auto span = [&](int image, int first, int end, bool filled) {
            if constexpr (!std::is_same_v<std::remove_cvref_t<Repeat>, std::nullptr_t>) {
                // Leave the translucent final column on the normal path.
                if (rows == 1) {
                    const MarkerRun run{end - first - int(filled && (packed & 3)), diagonal, !filled};
                    first += run.Prefix(origin.x + step.X(first), origin.y + step.Y(first), repeat, image);
                }
            }
            for (int i = first; i < end; ++i)
                for (int row = 0; row < rows; ++row)
                    paint(image, origin.x + step.X(i), origin.y + step.Y(i) + row, i, count);
        };
        span(frame, 0, count, true);
        if (diagonal) span(0, count, length, false);
    }
};
static_assert(std::is_trivially_copyable_v<HealthView>);
}
