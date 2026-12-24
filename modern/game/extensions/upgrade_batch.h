// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "upgrade_selection.h"
#include <algorithm>
#include <cstring>
#include <vector>
namespace GameExtensions::UpgradeWork {
struct Batch {
    uint64_t binding{};
    int owner=-1;
    std::vector<uint64_t> pending;
    bool Valid(int n) const {
        return n>0 && n<=YR_UPGRADE_BATCH_LIMIT && pending.size()==size_t((n+63)/64) &&
            (!(n&63) || !(pending.back()>>(n&63)));
    }
};
struct BatchCall {
    const YR_UpgradeSelectionV1& source;
    YR_UpgradeFactV1 facts;
    const int32_t* weights;
    int draws=0,limit=0;
    bool invalid=false;
    uint64_t* removable;
    static int32_t __cdecl Chance(void* raw,int32_t i) {
        auto& c=*static_cast<BatchCall*>(raw);
        if (unsigned(i)>=unsigned(c.source.count)) { c.invalid=true; return 0; }
        return c.weights[i];
    }
    static int32_t __cdecl Draw(void* raw) {
        auto& c=*static_cast<BatchCall*>(raw);
        if (c.draws>=c.limit) { c.invalid=true; return 0; }
        ++c.draws;
        return c.source.draw(c.source.context);
    }
    static int32_t __cdecl Fact(void* raw,int32_t i) {
        auto& c=*static_cast<BatchCall*>(raw);
        if (unsigned(i)>=unsigned(c.source.count)) { c.invalid=true; return YR_UPGRADE_INVALID; }
        const auto result=c.facts(c.source.context,i);
        if (result==YR_UPGRADE_INVALID || (c.source.explicit_list && result==YR_UPGRADE_INSTALLED))
            c.removable[i/64]|=uint64_t(1)<<(i&63);
        return result;
    }
};
// Returns false ONLY on a pristine first decline. No legacy re-entry after
// drawing or after a bad response. Scratch is bounded, without retry allocation.
template<class StartOrder>
bool RunBatch(Work& w,Batch& state,const YR_UpgradeBatchV1& api,const YR_UpgradeSelectionV1& source,
              YR_UpgradeFactV1 facts,QuoteState& quote,const int32_t* weights,StartOrder start) {
    auto reject=[&]{ w.batch=-2; return true; };
    const int n=source.count;
    const bool sampled=w.batch>0;
    if (!state.Valid(n) || (sampled && w.batch!=n) || w.approved ||
        unsigned(w.cursor)>unsigned(source.explicit_list ? 0 : n)) return reject();
    const size_t words=state.pending.size();
    // One transaction over only the active 1..64 words per due tick, to
    // prevent partial writes and detect reintroduced bits on malformed replies.
    uint64_t staged[YR_UPGRADE_BATCH_LIMIT/64],allowed[YR_UPGRADE_BATCH_LIMIT/64];
    std::copy_n(state.pending.data(),words,staged);
    std::fill_n(allowed,words,0ull);
    BatchCall call{source,facts,weights,0,sampled?0:n,false,allowed};
    const YR_UpgradeSelectionV1 input{n,source.explicit_list,source.initial_delay,0,w.cursor,0,&call,
        BatchCall::Chance,BatchCall::Draw,nullptr};
    int delay=-1,selected=-2;
    quote.Reset();
    try { selected=api.select_v3(&input,BatchCall::Fact,staged,uint32_t(words),sampled,&delay); }
    catch (...) { return reject(); }
    if (call.invalid) return reject();
    if (selected==-2 && !sampled && !call.draws && delay==-1 &&
        !std::memcmp(staged,state.pending.data(),words*sizeof(uint64_t))) {
        quote.Reset();
        return false;
    }
    if (delay<0 || selected< -1 || selected>=n || ((n&63) && (staged[words-1]>>(n&63))) ||
        (selected>=0 && (quote.slot!=selected || quote.cost<0 ||
            !(staged[selected/64]&(uint64_t(1)<<(selected&63)))))) return reject();
    if (sampled) for (size_t i=0;i<words;++i)
        if ((staged[i]&~state.pending[i]) || (state.pending[i]&~staged[i]&~allowed[i])) return reject();
    std::copy_n(staged,words,state.pending.data());
    w.delay=delay;
    w.batch=n;
    if (selected>=0 && start(selected,quote.cost)) {
        if (source.explicit_list) state.pending[selected/64]&=~(uint64_t(1)<<(selected&63));
        else w.cursor=selected+1;
    }
    return true;
}
}
