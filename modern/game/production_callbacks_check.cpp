// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/production_callbacks.h"
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {
void Check(bool ok,const char* message) {
    if (ok) return;
    std::fprintf(stderr,"FAIL: %s\n",message);
    std::exit(1);
}
struct Product {
    const char* id;
    const char* Name() const { return id; }
};
struct Queue {
    std::vector<std::string> items{"prior"};
    int calls{}, restores{}, reads{};
    int rejectAt{};
    bool broken{};
    uint32_t cursor{7};
    YR_DispatchV1 table() {
        YR_DispatchV1 d{};
        d.struct_size=sizeof(d);
        d.state=this;
        d.recover=[](void* ctx,int h,int m,const char* id) {
            auto& q=*static_cast<Queue*>(ctx);
            Check(h==3 && m==5,"return to the original owner and manager");
            if (++q.calls==q.rejectAt) return 0;
            q.items.emplace_back(id);
            return 1;
        };
        d.count=[](void* ctx,int,int,const char*) {
            auto& q=*static_cast<Queue*>(ctx);
            ++q.reads;
            return int(q.items.size());
        };
        d.item=[](void* ctx,int,int,int i) { return static_cast<Queue*>(ctx)->items.at(i).c_str(); };
        d.cursor=[](void* ctx,int,int) { return static_cast<Queue*>(ctx)->cursor; };
        d.restore=[](void* ctx,int h,int m,uint32_t cursor,const char* const* items,int n) {
            auto& q=*static_cast<Queue*>(ctx);
            Check(h==3 && m==5 && cursor==q.cursor,"preserve the manager cursor");
            ++q.restores;
            if (q.broken) return 0;
            std::vector<std::string> replacement(items,items+n);
            q.items.swap(replacement);
            return 1;
        };
        return d;
    }
};
void Recovery() {
    using GameExtensions::ProductionCallbacks::ReturnLane;
    Product a{"A"}, b{"B"};
    std::vector<Product*> waiting{&a,&b};
    const std::vector<std::string> expected{"prior","A","A","B"};
    Queue normal;
    Check(!ReturnLane(normal.table(),3,5,&a,waiting) && normal.items==expected &&
        !normal.reads && !normal.restores,"no snapshot during normal recovery");
    Queue transient;
    transient.rejectAt=2;
    Check(!ReturnLane(transient.table(),3,5,&a,waiting) && transient.items==expected &&
        transient.restores==1 && transient.calls==2,
        "second return failed: preserve FIFO and both identical orders exactly once");
    Queue first;
    first.rejectAt=1;
    Check(!ReturnLane(first.table(),3,5,&a,waiting) && first.items==expected &&
        first.calls==1,"an active job and both pending jobs are restored in one operation");
    Queue noActive;
    noActive.rejectAt=2;
    Check(!ReturnLane(noActive.table(),3,5,static_cast<Product*>(nullptr),waiting) &&
        noActive.items==std::vector<std::string>{"prior","A","B"},
        "last waiting order restored without an active job");
    Queue permanent;
    permanent.rejectAt=2;
    permanent.broken=true;
    Product* released=nullptr;
    Check(ReturnLane(permanent.table(),3,5,&a,waiting,[&](Product* p){ released=p; })==1 &&
        released==&a && permanent.restores==1 &&
        permanent.items==std::vector<std::string>{"prior","A","B"},
        "report unrecoverable orders, keep accepted prefix and remaining valid orders");
    Queue limited;
    auto full=limited.table();
    full.recover=[](void*,int,int,const char*) { return 0; };
    full.count=[](void*,int,int,const char*) { return 100000; };
    Check(ReturnLane(full,3,5,&a,waiting)==3 && !limited.restores,
        "reject an oversized snapshot before reading its entries");
    Queue malformed;
    auto broken=malformed.table();
    broken.recover=full.recover;
    broken.item=[](void*,int,int,int) -> const char* { return nullptr; };
    Check(ReturnLane(broken,3,5,&a,waiting)==3 && malformed.reads==1 && !malformed.restores,
        "one snapshot attempt per lane, never restore an incomplete queue");
}
struct Counter {
    int value;
    int Peek(int i) const { Check(i==0,"out-of-range lookup"); return value; }
};
struct Owner { Counter ABQuantity; };
void CashSamples() {
    using GameExtensions::ProductionCallbacks::Cash;
    struct Provider { unsigned generation{4}; YR_CashOrderV1 entry{500,1}; } state;
    const auto epoch=[&] { return state.generation; };
    YR_ProductionCashV1 api{};
    api.state=&state;
    Check(!Cash(nullptr,"A",epoch) && !Cash(&api,"A",epoch),"missing cash policy keeps physical delivery");
    api.order=[](void* context,const char* type) ->const YR_CashOrderV1* {
        auto& service=*static_cast<Provider*>(context);
        if (*type=='B') return nullptr;
        if (*type=='C') ++service.generation;
        return &service.entry;
    };
    auto first=Cash(&api,"A",epoch);
    state.entry={0,0};
    auto second=Cash(&api,"A",epoch);
    Check(first && first->amount==500 && first->free_order && second && !second->amount &&
        !second->free_order,"the charged installment keeps its own cash facts across reconfiguration");
    Check(!Cash(&api,"B",epoch) && !Cash(&api,"C",epoch),"declined and revoked cash samples are never retained");
    Check(Cash(&api,"A",epoch).has_value(),"the next valid provider sample is accepted");
}
void Counts() {
    using GameExtensions::ProductionCallbacks::Allows;
    Owner one{{1}}, two{{2}};
    YR_ProductionGateV1 gate{};
    gate.state=&one;
    gate.allows=[](void* state,const char*,const void* ctx,YR_BuildingCountV1 count) {
        Check(ctx && ctx!=state,"production gate must not receive the owner address");
        Check(!count(nullptr,0) && !count(ctx,-1) && !count(ctx,1),"invalid indices return zero");
        return int(count(ctx,0)>=2);
    };
    Check(!Allows(gate,"A",one,1),"one building is insufficient");
    gate.state=&two;
    Check(Allows(gate,"A",two,1),"query another owner");
    auto nested=gate;
    nested.state=&gate;
    nested.allows=[](void* state,const char*,const void* ctx,YR_BuildingCountV1 count) {
        const auto& child=*static_cast<YR_ProductionGateV1*>(state);
        const auto& other=*static_cast<const Owner*>(child.state);
        return int(count(ctx,0)==1 && Allows(child,"B",other,1) && count(ctx,0)==1);
    };
    Check(Allows(nested,"A",one,1),"nested count queries retain separate contexts");
    two.ABQuantity.value=0;
    Check(!Allows(gate,"A",two,1),"ownership loss visible immediately");
}
}
int main() {
    Recovery();
    Counts();
    CashSamples();
    std::puts("PASS order recovery, borrowed count context and cash snapshot");
}
