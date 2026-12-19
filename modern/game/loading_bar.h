// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::Display {
// SPLDBR is a single image. The native animation exposes its left edge
// progressively, never a frame counter. Reject invalid ratios before the cast.
constexpr int LoadingBarWidth(int width, double ratio) noexcept
{
    return width <= 0 || !(ratio > 0) ? 0 : ratio >= 1 ? width : int(width * ratio);
}
constexpr bool LoadingBarShape(unsigned width, unsigned height, unsigned frames) noexcept
{
    return width == 456 && height == 25 && frames == 1;
}
}
