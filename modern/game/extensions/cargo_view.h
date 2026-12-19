// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "cargo_display.h"
#include <algorithm>

namespace GameExtensions::CargoView {
// Draw only visible centers, clipped by the dimensions of the centered SHP.
// A nominal count can be INT_MAX. Skipping a hidden run must still advance
// subsequent centers. Visit at most one icon per pixel plus the art width.
template<class Draw>
void Icons(const YR_CargoStyleV1& bar,const YR_CargoRunsV1& runs,int64_t origin,int width,
    int64_t left,int64_t right,int frames,Draw draw)
{
    if (width<1 || left>=right) return;
    const int64_t step = bar.spacing>0 ? bar.spacing : width;
    left -= (width-1)/2;
    right += width/2;
    auto run = [&](int count,int frame) {
        if (count<=0) return;
        const int64_t start = origin;
        origin += step*count;
        if (frame<0 || frame>=frames || origin<=left || start>=right) return;
        const auto skip = start<left ? (left-start+step-1)/step : 0;
        for (auto x=start+skip*step; x<origin && x<right; x+=step)
            if (x>=INT32_MIN && x<=INT32_MAX) draw(frame,int(x));
    };
    run(runs.full,bar.frame);
    run(runs.partial,bar.partial_frame);
    run(runs.empty,bar.empty_frame);
}
}
