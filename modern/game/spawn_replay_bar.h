// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>

namespace YR::Spawn::Replay {
struct BarState {
    bool visible = false, paused = false;
    int frame = 0, last = 0, fps = 0, target = -1, checkpoint = -1;
    bool checkpointFailed = false;
};
inline BarState bar{};
enum class BarAction { None, Pause, Faster, Slower, Seek, StepBack, StepForward };
struct BarHit { BarAction action = BarAction::None; int frame = -1; };
struct BarRect {
    int x{}, y{}, width{}, height{};
    bool Contains(int px, int py) const noexcept
    {
        return width > 0 && height > 0 && px >= x && py >= y &&
            std::int64_t(px) - x < width && std::int64_t(py) - y < height;
    }
};
struct BarLayout {
    BarRect panel{}, start{}, back{}, slower{}, pause{}, faster{}, forward{}, end{}, timeline{}, status{};
};
inline BarLayout barLayout{};
inline void ClearBarLayout() noexcept { barLayout = {}; }

// Pure screen-space layout. Hide rather than expose clipped or overlapping
// controls on tiny windows. The renderer publishes only successfully drawn geometry.
inline BarLayout MakeBarLayout(int x, int y, int width, int height, int lineHeight) noexcept
{
    if (x < 0 || y < 0 || width < 300 || height < 1 || lineHeight < 1 || lineHeight > 100)
        return {};
    const int row = lineHeight + 8, panelHeight = row * 2 + 18;
    if (height < panelHeight + 16 || std::int64_t(x) + width > INT32_MAX ||
        std::int64_t(y) + height > INT32_MAX) return {};
    const int span = (std::min)(620, width - 16);
    const int left = x + (width - span) / 2, top = y + height - panelHeight - 8;
    BarLayout result;
    result.panel = {left, top, span, panelHeight};
    const int pauseWidth = span >= 400 ? 72 : 28;
    result.start = {left + 6, top + 5, 28, row};
    result.back = {left + 38, top + 5, 28, row};
    result.slower = {left + 70, top + 5, 28, row};
    result.pause = {left + 102, top + 5, pauseWidth, row};
    result.faster = {left + 106 + pauseWidth, top + 5, 28, row};
    result.forward = {left + 138 + pauseWidth, top + 5, 28, row};
    result.end = {left + 170 + pauseWidth, top + 5, 28, row};
    result.status = {left + 204 + pauseWidth, top + 5, span - 210 - pauseWidth, row};
    result.timeline = {left + 8, top + row + 10, span - 16, row};
    return result;
}

inline int BarFrameOffset(int frame, int last, int width) noexcept
{
    return last > 0 && width > 1
        ? int(std::int64_t((std::clamp)(frame, 0, last)) * (width - 1) / last) : 0;
}

inline BarHit HitBar(int x, int y) noexcept
{
    if (!bar.visible) { ClearBarLayout(); return {}; }
    const auto& g = barLayout;
    if (!g.panel.Contains(x, y)) return {};
    if (bar.last > 0) {
        if (g.start.Contains(x, y)) return {BarAction::Seek, 0};
        if (g.end.Contains(x, y)) return {BarAction::Seek, bar.last};
        if (bar.target < 0) {
            if (bar.frame > 0 && g.back.Contains(x, y)) return {BarAction::StepBack, -1};
            if (bar.frame < bar.last && g.forward.Contains(x, y)) return {BarAction::StepForward, -1};
        }
    }
    if (g.pause.Contains(x, y)) return {BarAction::Pause, -1};
    if (g.slower.Contains(x, y)) return {BarAction::Slower, -1};
    if (g.faster.Contains(x, y)) return {BarAction::Faster, -1};
    if (bar.last > 0 && g.timeline.width > 1 && g.timeline.Contains(x, y)) {
        const auto distance = std::int64_t(x) - g.timeline.x;
        return {BarAction::Seek, int(distance * bar.last / (g.timeline.width - 1))};
    }
    return {};
}
}
