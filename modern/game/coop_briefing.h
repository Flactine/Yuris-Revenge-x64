// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>

namespace YR::Spawn {

inline constexpr int CoopBriefingLabel = 0x7f00;

// Use the briefing dialog's native text size. Center in the playable area,
// reserving space for the sidebar and the bottom help line at 640x480 too.
constexpr RECT BriefingArea(int width, int height, int sidebar, RECT native)
{
    const int field = width - sidebar;
    const int available = height - 32;
    if (field <= 96 || available <= 96) return {};
    const int w = (native.right - native.left < field - 32) ? native.right - native.left : field - 32;
    const int h = (native.bottom - native.top < available - 32) ? native.bottom - native.top : available - 32;
    const int x = (field - w) / 2;
    const int y = (available - h) / 2;
    return {x, y, x + w, y + h};
}

} // namespace YR::Spawn
