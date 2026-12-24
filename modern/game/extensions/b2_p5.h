// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_pipeline.h"
#include "production_dispatch.h"
#include <climits>
#include <cstring>
#include <cmath>
namespace GameExtensions::Pipeline {
inline thread_local bool busy{};
struct Scope {
    Scope(){ busy=true; }
    ~Scope(){ busy=false; }
};
inline bool Name(const char* s) { return s && *s && strnlen(s,257)<=256; }
inline bool Valid(const YR_PipelineV1* p) {
    return p && p->struct_size>=sizeof(*p) && p->semantics==1;
}
inline int Ask(const YR_PipelineV1* p,int domain,const YR_PlanItemV1* items,
               unsigned n,int low,int high,int fallback) {
    if (!Valid(p) || busy || !p->choose || !items || !n || n>16) return fallback;
    Scope guard;
    int32_t result=INT_MIN;
    return p->choose(domain,items,n,&result)==1 && result>=low && result<=high ? result : fallback;
}
inline int Charge(const YR_PipelineV1* p,int stage,int owner,int type,int cost,int delay,double stored) {
    const YR_PlanItemV1 item{stage,owner,type,cost,delay,stored,nullptr};
    return Ask(p,YR_PLAN_CHARGE,&item,1,stage==1 ? 1 : 0,stage==1 ? 3600 : 1,delay);
}
template<class Store>
bool Debit(Store& store,float amount) {
    float paid[4]{};
    int slots=0;
    // Storage has four physical slots. Retain the actual debits for undo.
    while (amount>0 && slots<4) {
        paid[slots]=store.Decrease_Amount(amount,slots);
        amount-=paid[slots++];
    }
    if (!amount) return true;
    while (slots) {
        --slots;
        store.Increase_Amount(paid[slots],slots);
    }
    return false;
}
// Negative means abstention; zero explicitly suppresses all effects.
inline int Order(const YR_PipelineV1* p,const YR_PlanItemV1* items,unsigned count) {
    if (!count || count>3) return -1;
    int order=Ask(p,YR_PLAN_EFFECTS,items,count,0,321,-1);
    if (order<=0) return order;
    unsigned mask=0;
    for (unsigned i=0;i<count;++i) mask|=1u<<items[i].kind;
    int reversed=0;
    while (order) {
        int id=order%10;
        if (!(mask&(1u<<id))) return -1;
        mask^=1u<<id;
        reversed=reversed*10+id;
        order/=10;
    }
    return mask ? -1 : reversed;
}
// First attempt only. The rest retain FIFO order, including after a veto.
// No per-order search or permanent queue copy. Called only by a dirty pump.
template<class Read>
int Priority(const YR_PipelineV1* p,Read read,const YR_DispatchQueueV1* q=nullptr) {
    if (busy) return 0;
    const auto priority=q && q->base.base.struct_size>=sizeof(*q) ? q->priority : nullptr;
    if (!priority && (!Valid(p) || !p->choose)) return 0;
    YR_PlanItemV1 items[16];
    int n=0;
    while (n<16 && read(n,items[n])) ++n;
    if (n<2) return 0;
    if (priority) {
        Scope guard;
        int32_t result=-1;
        try {
            if (priority(items,unsigned(n),&result)==1 && unsigned(result)<unsigned(n)) return result;
        } catch (...) {}
    }
    try { return Ask(p,YR_PLAN_QUEUE,items,unsigned(n),0,n-1,0); }
    catch (...) { return 0; }
}
template<class Config,class Draft>
struct Transaction {
    const Config& config;
    Draft& draft;
    unsigned visits=4096,entries=65536,records=65536;
    bool visiting=false,failed=false;
    static int32_t __cdecl Visit(void* ptr,const char* section,void* user,YR_PlanSinkV1 sink) {
        auto& t=*static_cast<Transaction*>(ptr);
        if (t.failed || t.visiting || !t.visits || !sink || !Name(section)) {
            t.failed=true;
            return 0;
        }
        --t.visits;
        t.visiting=true;
        const bool ok=t.config.Visit(section,t.entries,[&](const char* k,const char* v) {
            return !t.failed && sink(user,k,v)==1 && !t.failed;
        });
        t.visiting=false;
        if (!ok) t.failed=true;
        return !t.failed;
    }
    static int32_t __cdecl Emit(void* ptr,const YR_PlanItemV1* item) {
        auto& t=*static_cast<Transaction*>(ptr);
        if (t.failed || !item || !t.records || !std::isfinite(item->value) ||
            (item->name && !Name(item->name)) || !t.draft.Add(*item)) {
            t.failed=true;
            return 0;
        }
        --t.records;
        return 1;
    }
    bool Run(const YR_PipelineV1* p,int domain) {
        if (busy || !Valid(p) || !p->compile) return false;
        Scope guard;
        const YR_PlanInputV1 input{sizeof(input),this,Visit,Emit};
        return p->compile(domain,&input)==1 && !failed && draft.Finish();
    }
};
}
