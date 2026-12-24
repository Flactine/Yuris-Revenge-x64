// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "coord.h"
namespace YR::Sight {
constexpr int Effective(int base,int extra,int limit) noexcept {
    if (base <= 0) return 0;
    if (base >= limit || extra >= limit-base) return limit;
    return base + (extra>0 ? extra : 0);
}
// Native CellSpread bands have distance max(dx,dy) + min(dx,dy)/2.
// For each row, solve both inequalities directly. A movement update
// skips the interior in one step, without building a second map-sized table.
class Span {
    int radius, inside, x = 0, y, last = -1, skip = -1;
    static int End(int r,int d) noexcept {
        if (d > r) return -1;
        const int across = r - d/2;
        return across >= d ? across : 2*(r-d)+1;
    }
public:
    Span(int r,int inner) noexcept : radius(r),inside(inner),y(-r-1) {}
    bool Next(Cell& offset) noexcept {
        while (x > last) {
            if (++y > radius) return false;
            const int d = y < 0 ? -y : y;
            last = End(radius,d);
            skip = End(inside,d);
            x = -last;
            if (skip == last) x = last + 1;
        }
        if (skip >= 0 && x == -skip) x = skip + 1;
        offset = Cell(x++,y);
        return true;
    }
};

class Cells {
    const Cell* offsets;
    const Cell* occlusion;
    int current, end, nativeStart;
    Span span;
    bool large;
public:
    Cell offset, blocker;
    bool local = true;
    Cells(int radius,int inner,bool capture,const int* counts,const Cell* table,const Cell* heights)
        : offsets(table),occlusion(heights),current(0),end(0),nativeStart(0),
          span(radius,capture ? -1 : inner),large(radius>10) {
        if (large) {
            nativeStart = capture ? inner : -1;
        } else {
            nativeStart = inner < 0 ? 0 : counts[inner];
            current = capture ? 0 : nativeStart;
            end = counts[radius];
        }
    }
    bool Next() noexcept {
        if (!large) {
            if (current >= end) return false;
            offset = offsets[current];
            if (occlusion) blocker = occlusion[current];
            local = current++ >= nativeStart;
            return true;
        }
        if (!span.Next(offset)) return false;
        const int x = offset.X, y = offset.Y;
        const int dx = x<0 ? -x : x, dy = y<0 ? -y : y;
        local = (dx>dy ? dx+dy/2 : dy+dx/2) > nativeStart;
        if (occlusion) {
            // Same inward octant as the native height offsets.
            blocker = Cell(2*dx < dy ? 0 : (x<0)-(x>0),2*dy < dx ? 0 : (y<0)-(y>0));
        }
        return true;
    }
};
}
