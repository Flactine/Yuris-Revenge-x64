// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rect.h"
#include <algorithm>

class Surface;

namespace YR::Display {
// Use the same vertical allowance and midpoint rounding as
// Tactical::Clamp_To_Tactical_Rect. The odd pixel goes on the right/bottom.
inline Point2D Map_Margins(const Rect& local, int width, int height) noexcept
{
    if (local.Width <= 0 || local.Height <= 0) return {0, 0};
    return {(std::max)(0, width - 60 * local.Width),
            (std::max)(0, height - 15 * (2 * local.Height + 9))};
}

inline void Clamp_Radar_View(Rect& view, const Rect& radar) noexcept
{
    view.Width = std::clamp(view.Width, 0, (std::max)(0, radar.Width));
    view.Height = std::clamp(view.Height, 0, (std::max)(0, radar.Height));
    view.X = std::clamp(view.X, radar.X, radar.X + (std::max)(0, radar.Width - view.Width));
    view.Y = std::clamp(view.Y, radar.Y, radar.Y + (std::max)(0, radar.Height - view.Height));
}

void Mask_Native_Map_Edges(Surface& surface);
}
