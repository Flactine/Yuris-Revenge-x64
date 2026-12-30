// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "parallel.h"
#include <algorithm>
#include <span>

namespace YR::ECS::AssaultRoutes {
// A route is the original two-dimensional segment to the candidate building.
// Only values from the decision currently being evaluated may enter a job.
struct Point { int x,y; };
struct Goal { Point point; int id; };
struct Field { Point point; int id,range; };

struct Segment {
    Goal goal;
    Point origin;
    double dx,dy,length;
    Segment(Point from,Goal to) noexcept
        : goal(to),origin(from),dx(double(to.point.x)-from.x),dy(double(to.point.y)-from.y),
          length(dx*dx+dy*dy) {}

    bool Crosses(const Field& field) const noexcept {
        if (field.id==goal.id || field.range<=0) return false;
        const double t=length>0 ? (std::clamp)(((double(field.point.x)-origin.x)*dx+
            (double(field.point.y)-origin.y)*dy)/length,0.,1.) : 0.;
        const double x=origin.x+t*dx-field.point.x,y=origin.y+t*dy-field.point.y;
        // Tangency is safe, matching the native strict comparison.
        return x*x+y*y<double(field.range)*field.range;
    }
};

// Exactly one advance for each slot examined, including rejected buildings.
// A shortened roster or a wrapped cursor must never yield a negative index.
inline int Next(int& cursor,int count) noexcept {
    if (count<=0) return -1;
    const int slot=cursor<0 ? 0 : cursor>=count ? cursor%count : cursor;
    cursor=slot+1==count ? 0 : slot+1;
    return slot;
}

struct Choice {
    int index=-1;
    double value=0.;
    void Consider(int slot,bool yard,bool factory,int distance) noexcept {
        const double rank=(yard ? 4000000. : factory ? 2000000. : 1000000.)-distance;
        if (index<0 || rank>value) { index=slot; value=rank; }
    }
};

struct Batch {
    // Scratch limits only. The owner uses live serial queries for larger
    // requests. No truncation, retained map pointers or cross-frame cache.
    static constexpr unsigned MaxGoals=64,MaxFields=256;
    static constexpr unsigned PairsPerChunk=1024;
    static bool Fits(int sites,std::size_t controllers) noexcept {
        return sites>1 && unsigned(sites)<=MaxGoals && controllers && controllers<=MaxFields;
    }
    Point origin;
    Goal goals[MaxGoals];
    Field fields[MaxFields];
    unsigned char blocked[MaxGoals];
    unsigned sites=0,threats=0;

    void Compute(unsigned begin,unsigned end) noexcept {
        const std::span<const Field> active(fields,threats);
        for (unsigned i=begin;i<end;++i) {
            Segment path(origin,goals[i]);
            blocked[i]=0;
            for (const auto& field:active) {
                if (path.Crosses(field)) { blocked[i]=1; break; }
            }
        }
    }
    void Evaluate(WorkTotals* totals) noexcept {
        if (!sites || !threats) return;
        if (sites*threats<=PairsPerChunk) {
            Compute(0,sites);
            return;
        }
        const unsigned grain=(PairsPerChunk+threats-1)/threats;
        ParallelFor(sites,grain,[this](unsigned begin,unsigned end) noexcept {
            Compute(begin,end);
        },totals);
    }
    bool Blocked(unsigned site) const noexcept { return threats && blocked[site]!=0; }
};
}
