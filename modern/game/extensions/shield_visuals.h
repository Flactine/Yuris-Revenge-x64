// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shields.h"
#include "point.h"
class ShapeSet;
namespace GameExtensions::Shield {
// Digital displays include depleted, respawning shields. Pips can opt out
// independently and offline shields reserve space but have zero filled pips.
bool DrawSample(const TechnoClass&,Sample&);
bool BracketOffset(const TechnoClass&,int&);
void ForgetIdle(TechnoClass&) noexcept;
void RestoreIdle(TechnoClass&);

struct BarPlan {
    const ShapeSet* board{};
    const ShapeSet* pips{};
    int length{},filled{},rows{1},frame{},empty{},boardFrame{};
    int64_t offset{};
    bool building{},infantry{};
};
bool PlanBar(const TechnoClass&,int buildingLength,bool hideBoard,BarPlan&);
inline int PipCount(int hp,int maximum,int length) {
    if (hp<=0 || maximum<=0 || length<=0) return 0;
    // Absolute respawns may exceed capacity. Clip the visible bar only.
    if (hp>=maximum) return length;
    return (std::max)(1,int((int64_t(hp)*length+maximum/2)/maximum));
}
template<class Paint>
void PaintBar(const BarPlan& bar,const Point2D& anchor,Paint paint) {
    // One sprite per visible pip (and optional K-style row). Building
    // pips include the empty tail. No object or asset lookups in the loops.
    if (bar.building) {
        for (int i=0;i<bar.length;++i)
            paint(bar.pips,i<bar.filled ? bar.frame : bar.empty,anchor+Point2D(-6-4*i,-3+2*i),false);
        return;
    }
    const auto y=int64_t(anchor.Y)-31+int(bar.infantry)+bar.offset;
    if (y<INT_MIN || y>INT_MAX-bar.rows) return;
    const int left=int(bar.infantry)-bar.length;
    if (bar.board)
        paint(bar.board,bar.boardFrame,Point2D(anchor.X+(bar.infantry ? 11 : 1),int(y)),true);
    for (int i=0;i<bar.filled;++i)
        for (int row=0;row<bar.rows;++row)
            paint(bar.pips,bar.frame,Point2D(anchor.X+left+2*(i+1),int(y)+1+row),false);
}
template<class Paint>
void DrawBar(const TechnoClass& u,const Point2D& anchor,int buildingLength,bool hideBoard,Paint paint) {
    BarPlan bar;
    if (enabled && PlanBar(u,buildingLength,hideBoard,bar)) PaintBar(bar,anchor,paint);
}
}
