// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
#pragma once
#include <algorithm>

namespace YR::Navigation {
// For flat tiles the four In_Local_Radar inequalities reduce to one
// inclusive X interval per (row, height). No map, rule or object pointers.
class FlatRows {
    struct Row { int low, high, height; unsigned version; };
    Row rows[512]{};
    int top{}, bottom{}, left{}, right{};
    unsigned version{};
public:
    void SetBounds(int width, int x, int y, int w, int h) {
        const int t=width+2*y, b=t+2*(h+1);
        const int l=2*x-width, r=l+2*w;
        if (version && t==top && b==bottom && l==left && r==right) return;
        top=t; bottom=b; left=l; right=r;
        if (!++version) {
            for (auto& row:rows) row.version=0;
            ++version;
        }
    }
    bool Inside(int x, int y, int height) {
        if (unsigned(y)>=512 || unsigned(x)>=512 || !version) return false;
        auto& row=rows[y];
        if (row.version!=version || row.height!=height) {
            row.low=(std::max)(top+height-y+1,y+left+1);
            row.high=(std::min)(bottom+height-y,y+right-1);
            row.height=height;
            row.version=version;
        }
        return x>=row.low && x<=row.high;
    }
};
}
