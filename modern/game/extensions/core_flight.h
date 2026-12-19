// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace GameExtensions::Core {
// Map lepton coordinates fit in signed 32 bits; use 64-bit cross products.
constexpr bool CrossedCell(int32_t x0,int32_t y0,int32_t x1,int32_t y1,int32_t cx,int32_t cy) {
    const int64_t left=int64_t(cx)-128,right=int64_t(cx)+127;
    const int64_t top=int64_t(cy)-128,bottom=int64_t(cy)+127;
    if ((x0>x1 ? x0 : x1)<left || (x0<x1 ? x0 : x1)>right ||
        (y0>y1 ? y0 : y1)<top || (y0<y1 ? y0 : y1)>bottom) return false;
    const int64_t dx=int64_t(x1)-x0,dy=int64_t(y1)-y0;
    const auto side=[&](int64_t x,int64_t y) { return dx*(y-y0)-dy*(x-x0); };
    return side(dy>0 ? right : left,dx>0 ? top : bottom)<=0 &&
        side(dy>0 ? left : right,dx>0 ? bottom : top)>=0;
}
}
