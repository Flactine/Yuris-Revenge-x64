// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cmath>
#include <climits>

namespace GameExtensions::SiteValues {
inline unsigned FormIndex(unsigned direction, unsigned count) noexcept {
    return count ? (((direction+16u/count)&31u)*count)/32u : 0;
}
inline long long PlacementWait(int timeout,int frame,int start) noexcept {
    return timeout>0 ? timeout-(static_cast<long long>(frame)-start) : LLONG_MAX;
}
// Fold the base, passengers, upgrades and each multiplicative enhancer before
// applying damage once. Flat enhancer amounts do not suffer damage.
inline int ScaledPower(long long rated, double health, double loss, double added) noexcept {
    if (double(rated)+added<=0.) return 0;
    const double scale = loss==1. ? health : 1.-loss+loss*health;
    const double result = (scale<0. ? 0. : std::trunc(double(rated)*scale)) + added;
    if (!(result>0.)) return 0;
    return result>=INT_MAX ? INT_MAX : static_cast<int>(result);
}

inline int Delay(int base, bool overridden, int value, bool exempt, bool neutral) noexcept {
    const int frames = overridden ? value : base;
    return (exempt && neutral) || frames<0 ? 0 : frames;
}

inline int CapturePercent(int start,int duration,int now) noexcept {
    if (duration<=0) return 100;
    const long long elapsed = static_cast<long long>(now)-start;
    if (elapsed<=0) return 0;
    if (elapsed>=duration) return 100;
    return static_cast<int>(elapsed*100/duration);
}
}
