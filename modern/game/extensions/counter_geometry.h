// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>
namespace counter_geometry {
struct Range { int64_t first,last; };
inline Range visible(int64_t count,int64_t origin,int64_t step,int64_t clip,int64_t width,int64_t sprite) {
    if (count<=0 || width<=0 || sprite<=0 || !step) return {};
    const bool reverse=step<0;
    if (reverse) {origin+=(count-1)*step;step=-step;}
    const auto floor=[&](int64_t n) {return n/step-(n%step<0);};
    const int64_t first=std::clamp(-floor(-(clip-sprite-origin)),int64_t(0),count);
    const int64_t last=std::clamp(floor(clip+width+sprite-origin)+1,first,count);
    return reverse ? Range{count-last,count-first} : Range{first,last};
}
}
