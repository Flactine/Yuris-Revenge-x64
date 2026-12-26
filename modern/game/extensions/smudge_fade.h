// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "cell.h"
namespace GameExtensions::SmudgeFade {
inline CellClass* first=nullptr;
inline void Remove(CellClass& c) noexcept {
    if (c.SmudgeFadePrevious) c.SmudgeFadePrevious->SmudgeFadeNext=c.SmudgeFadeNext;
    else if (first==&c) first=c.SmudgeFadeNext;
    if (c.SmudgeFadeNext) c.SmudgeFadeNext->SmudgeFadePrevious=c.SmudgeFadePrevious;
    c.SmudgeFadePrevious=c.SmudgeFadeNext=nullptr;
}
inline void Attach(CellClass& c) noexcept {
    c.SmudgeFadePrevious=nullptr;c.SmudgeFadeNext=first;
    if (first) first->SmudgeFadePrevious=&c;
    first=&c;
}
inline void Start(CellClass& c,int interval) noexcept {
    Remove(c);
    c.SmudgeFadeStage=0;c.SmudgeFadeInterval=interval;c.SmudgeFadeAt=Frame;
    if (interval>0 && c.Smudge!=SMUDGE_NONE) Attach(c);
}
inline void Restore(CellClass& c) noexcept {
    c.SmudgeFadePrevious=c.SmudgeFadeNext=nullptr;
    if (c.Smudge!=SMUDGE_NONE && c.SmudgeFadeInterval>0 && c.SmudgeFadeStage<4) Attach(c);
    else {c.SmudgeFadeInterval=c.SmudgeFadeAt=0;c.SmudgeFadeStage=0;}
}
// Only active stamped cells are visited once per logic tick, never the map.
// Generation frame is persisted. Links use no allocation and are rebuilt
// by each cell Load, then removed on destruction and replacement placement.
inline void Tick(bool pauseAll,bool fog) noexcept {
    if (pauseAll) return;
    for (auto* c=first;c;) {
        auto* next=c->SmudgeFadeNext;
        if (c->Smudge==SMUDGE_NONE) {Remove(*c);c->SmudgeFadeStage=0;}
        else if (!(fog && c->IsFogged) &&
            static_cast<unsigned>(Frame)-static_cast<unsigned>(c->SmudgeFadeAt)>=static_cast<unsigned>(c->SmudgeFadeInterval)) {
            c->SmudgeFadeAt=Frame;
            if (++c->SmudgeFadeStage==4) {c->Smudge=SMUDGE_NONE;Remove(*c);}
            c->Register_For_Redraw();
        }
        c=next;
    }
}
}
