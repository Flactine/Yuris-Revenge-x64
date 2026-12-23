// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef YR_MAP_LIMITS_H
#define YR_MAP_LIMITS_H

// Public map dimensions describe an isometric diamond, not the array
// pitch. Leave a guard band beyond the last cell and align bitmap rows.
#define YR_MAP_PITCH 832
namespace MapLimits {
inline constexpr int MaxSum = 800;
inline constexpr int Pitch = YR_MAP_PITCH;
inline constexpr int LegacyPitch = 512;
static_assert(Pitch > MaxSum + 1 && Pitch % 64 == 0 && Pitch < 1000);
constexpr bool Valid(int w, int h) {
    return w >= 2 && h >= 1 && w <= MaxSum && h <= MaxSum - w;
}
}
#endif
