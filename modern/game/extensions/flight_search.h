// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <cmath>

// Ordered, short-circuit searches for a lost projectile target. These use
// only the requested cell rings / aircraft bins, never a global object list.
namespace FlightSearch {
template<class Visit> bool Ground(int range,Visit visit) {
    if (visit(0,0)) return true;
    const int last=(std::min)(256,int(range/256.+.99));
    // CellSpreadEnumerator visits each ring by ascending Y, then X.
    // Subtract the preceding ring to skip its interior in constant time.
    auto width=[](int r,int y) {return (std::min)(r-y/2,2*(r-y)+1);};
    for (int r=1;r<=last;++r) for (int y=-r;y<=r;++y) {
        const int d=std::abs(y),outer=width(r,d),inner=d==r ? -1:width(r-1,d);
        for (int x=-outer;x<=outer;++x) {
            if (inner>=0 && x==-inner) x=inner+1;
            if (visit(x,y)) return true;
        }
    }
    return false;
}

// Preserve the tracker order without overwriting CurrentVector in a nested
// weapon callback. The range is already clamped by GetVectorIndex.
template<class Visit> bool Air(int center,int lo,int hi,Visit visit) {
    if (visit(center)) return true;
    const int right=hi%20-center%20,up=center/20-lo/20;
    const int down=hi/20-center/20,left=center%20-lo%20;
    auto axis=[&](int n,int step) {
        for (;n>0;--n) if (visit(center+n*step)) return true;
        return false;
    };
    if (axis(right,1) || axis(up,-20) || axis(down,20) || axis(left,-1)) return true;
    auto corner=[&](int w,int h,int x,int y) {
        for (int i=1;i<=(std::min)(w,h);++i) if (visit(center+i*(x+y))) return true;
        return w>=2 && h>=2 && (visit(center+2*x+y) || visit(center+x+2*y));
    };
    if (corner(left,up,-1,-20) || corner(left,down,-1,20) ||
        corner(right,up,1,-20) || corner(right,down,1,20)) return true;
    // The x64 tracker also visits the remaining off-axis bins on large maps.
    auto rest=[&](int w,int h,int dx,int dy) {
        for (int y=1;y<=h;++y) for (int x=1;x<=w;++x) {
            if (x==y || (w>=2 && h>=2 && x<=2 && y<=2)) continue;
            if (visit(center+x*dx+y*dy)) return true;
        }
        return false;
    };
    return rest(left,up,-1,-20) || rest(left,down,-1,20) ||
           rest(right,up,1,-20) || rest(right,down,1,20);
}
}
