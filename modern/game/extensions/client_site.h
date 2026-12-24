// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace GameExtensions::Client {
// Existing perimeter only, once per completed auto-placement attempt.
// Each cell needs a real footprint test. No sort, duplicate corners or
// extra pass. The original scan interleaves opposite sides per coordinate.
template<class Try>
bool Perimeter(int order,int left,int right,int top,int bottom,Try probe) {
    if (order==0xe4) {
        for (int x=left;x<=right;++x)
            if (probe(x,bottom) || probe(x,top)) return true;
        for (int y=top+1;y<bottom;++y)
            if (probe(right,y) || probe(left,y)) return true;
        return false;
    }
    for (int shift=0;shift<8;shift+=2) {
        const int edge=(order>>shift)&3;
        if (edge<2) {
            for (int x=left;x<=right;++x)
                if (probe(x,edge ? top : bottom)) return true;
        } else {
            for (int y=top+1;y<bottom;++y)
                if (probe(edge==2 ? right : left,y)) return true;
        }
    }
    return false;
}
constexpr int Anchor(int order,int n,int count) {
    return order&256 ? n : count-1-n;
}
}
