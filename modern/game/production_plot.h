// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extensions/optional_policies.h"
#include "extensions/phase3_rules_api.h"
namespace ProductionAdmission {
struct Area { int x,y,w,h; const BuildingTypeClass* type; };
// A sorted row has at most 32 disjoint runs in 64 cells. Use scratch only
// after the bounding-box test, never per AI tick or per building type.
struct Plot {
    YR_PlotSpanV1 spans[64*32];
    YR_PlotV1 view;
    bool Read(const Area& a) {
        const int bib=a.type->IsBibbed ? 1 : 0;
        if (a.w<1 || a.w>64 || a.h<1 || a.h>64-bib) return false;
        view={a.x,a.y,a.w,a.h+bib,bib,0,nullptr};
        if (!a.type->CustomFoundation) return true;
        // Ares Bind sorts, deduplicates and terminates this exact cell
        // list. Reading occupied cells is necessary to preserve holes.
        auto* cells=a.type->Occupy_List(true);
        if (!cells) return false;
        const int limit=a.w*a.h;
        for (int i=0; ; ++i) {
            const Cell c=cells[i];
            if (c==REFRESH_EOL) break;
            if (i==limit || unsigned(c.X)>=unsigned(a.w) || unsigned(c.Y)>=unsigned(a.h)) return false;
            if (view.count) {
                auto& last=spans[view.count-1];
                if (last.y>c.Y || (last.y==c.Y && last.end>c.X)) return false;
                if (last.y==c.Y && last.end==c.X) { ++last.end; continue; }
            }
            if (view.count>=64*32) return false;
            spans[view.count++]={c.Y,c.X,c.X+1};
        }
        if (!view.count) return false;
        if (bib) spans[view.count++]={a.h,0,a.w};
        view.spans=spans;
        return true;
    }
};
__declspec(noinline) inline bool Refine(const YR_AIPlacementV1& api,const Area& a,const Area& b,int gap,bool fallback) {
    Plot first,second;
    if (!first.Read(a) || !second.Read(b)) return fallback;
    try {
        const int v=api.overlap(&first.view,&second.view,gap);
        return v==0 || v==1 ? v!=0 : fallback;
    } catch (...) { return fallback; }
}
inline bool Conflict(const Area& a,const Area& b,int gap) {
    if (a.x>=b.x+b.w+gap || b.x>=a.x+a.w+gap) return false;
    const bool rect=a.y<b.y+b.h+gap && b.y<a.y+a.h+gap;
    if ((!a.type->CustomFoundation && !b.type->CustomFoundation) ||
        a.y>=b.y+b.h+gap+int(b.type->IsBibbed) || b.y>=a.y+a.h+gap+int(a.type->IsBibbed)) return rect;
    const auto* api=GameExtensions::Policies::Tail<YR_AIPlacementV1>(YR_AI_PLANNING_SERVICE);
    // A legacy route table published a different function at this
    // offset under ABI 1. Only the unambiguous placement size is safe.
    return api && api->base.struct_size==sizeof(*api) && api->base.semantics==1 && api->overlap ? Refine(*api,a,b,gap,rect) : rect;
}
}
