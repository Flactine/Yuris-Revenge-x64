// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
#include <climits>

namespace GameExtensions::SiteValues {
inline long long PlacementWait(int timeout,int frame,int start) noexcept {
    return timeout>0 ? timeout-(static_cast<long long>(frame)-start) : LLONG_MAX;
}
// Fold the base, passengers, upgrades and each multiplicative enhancer before
// applying damage once. Flat enhancer amounts do not suffer damage.
inline int ScaledPower(long long rated, double health, double loss, double added) noexcept {
    if (double(rated)+added<=0.) return 0;
    const double scale = loss==1. ? health : 1.-loss+loss*health;
    // A negative multiplier can make the rated component negative. Floor a
    // negative damage scale only when its product is itself negative.
    const double scaled = std::trunc(double(rated)*scale);
    const double result = (scale<0. && scaled<0. ? 0. : scaled) + added;
    if (!(result>0.)) return 0;
    return result>=INT_MAX ? INT_MAX : static_cast<int>(result);
}

inline int CapturePercent(int start,int duration,int now) noexcept {
    if (duration<=0) return 100;
    const long long elapsed = static_cast<long long>(now)-start;
    if (elapsed<=0) return 0;
    if (elapsed>=duration) return 100;
    return static_cast<int>(elapsed*100/duration);
}
}
