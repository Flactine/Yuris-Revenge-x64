// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

namespace YR::Display {
// Only the bridge deck and its overhang cast a proportional shadow.
// Keep the terrain-object penalty and apply Extra*Light separately.
constexpr int Ground_Shadow_Offset(int ambient, bool bridge) noexcept
{
    return bridge ? -(ambient / 4) : -500;
}
static_assert(Ground_Shadow_Offset(400, true) == -100);
static_assert(Ground_Shadow_Offset(918, true) == -229);
static_assert(Ground_Shadow_Offset(918, false) == -500);
}
