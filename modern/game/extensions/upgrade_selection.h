// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "upgrade_work.h"
namespace GameExtensions::UpgradeWork {
// The quote is owned by the current invocation. A failed query must revoke
// even a previously successful quote. No persistent provider pointers.
struct QuoteState {
    int slot=-1,cost=-1;
    bool drew=false;
    void Reset() { slot=cost=-1; }
};
inline bool Window(int count,int page,uint64_t bits) {
    if (page<0 || page>64 || count<=0 || count>4096) return false;
    if (!page) return !bits;
    const int n=count-(page-1)*64;
    return n>0 && (n>=64 || !(bits>>n));
}
template<class StartOrder>
bool Submit(Work& w,const YR_UpgradeSelectionV1& input,const YR_UpgradeQueueV1* queue,
            const YR_UpgradeDecisionV1& legacy,YR_UpgradeFactV1 facts,QuoteState& quote,
            StartOrder start) {
    auto choice=input;
    const bool sequence=input.explicit_list!=0;
    bool modern=queue && queue->select_v2;
    if (modern && (sequence ? !Window(input.count,w.cursor,w.approved) :
            (unsigned(w.cursor)>unsigned(input.count) || w.approved))) return false;
    int selected=-2;
    try {
        if (modern) {
            selected=queue->select_v2(&choice,facts);
            if (choice.count!=input.count || choice.explicit_list!=input.explicit_list ||
                choice.initial_delay!=input.initial_delay || choice.context!=input.context ||
                choice.draw!=input.draw || choice.chance!=input.chance || choice.eligible!=input.eligible)
                return false;
            if (selected==-2) {
                if (quote.drew || choice.cursor!=w.cursor || choice.approved!=w.approved ||
                    choice.delay!=w.delay) return false;
                modern=false;
                quote.Reset();
            }
        }
        if (!modern) {
            if (unsigned(w.cursor)>64) return false;
            selected=legacy.select(&choice);
        }
    } catch (...) { return false; }
    if (choice.delay< -1 || selected< -1 || selected>=input.count ||
        (selected>=0 && (selected!=quote.slot || quote.cost<0))) return false;
    if (!modern) {
        if (unsigned(choice.cursor)>64) return false;
    } else if (sequence) {
        if (!Window(input.count,choice.cursor,choice.approved) ||
            choice.cursor<w.cursor || choice.cursor>w.cursor+1 ||
            (w.approved && (choice.cursor!=w.cursor || (choice.approved&~w.approved))) ||
            (selected>=0 && (choice.cursor!=1+selected/64 ||
                !(choice.approved&(uint64_t(1)<<(selected&63)))))) return false;
    } else if (choice.approved || choice.cursor!=(selected<0 ? w.cursor : selected+1)) return false;
    w.delay=choice.delay;
    if (sequence || !modern) {
        w.cursor=choice.cursor;
        w.approved=choice.approved;
    }
    if (selected<0 || !start(selected,quote.cost)) return false;
    if (sequence) w.approved&=~(uint64_t(1)<<(selected&63));
    else if (modern) w.cursor=selected+1;
    return true;
}
}
