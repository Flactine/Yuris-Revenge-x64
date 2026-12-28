// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "dialog.h"
#include <cwchar>

namespace GameExtensions::Battle::Cameo {
inline void DrawBuildingCount(Surface* target, const Rect& clip, int x, int y, int count, unsigned color)
{
    if (count <= 0) return;
    // Phobos-Mix uses Background (0x400), distinct from the translucent
    // production queue label. The text renderer measures and fills the box.
    constexpr auto style = TextPrintType(TPF_8POINT | TPF_FULLSHADOW | 0x400);
    wchar_t label[24]{};
    swprintf_s(label, L"%d", count);
    const Point2D at(x, y + 1);
    Simple_Text_Print_Wide(label, target, &clip, &at, color, 0, style, 1);
}
}
