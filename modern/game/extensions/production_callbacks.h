// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "production_dispatch.h"
#include "production_cash.h"
#include <optional>
#include <new>
#include <type_traits>
#include <vector>

namespace GameExtensions::ProductionCallbacks {
// Order data belongs to the provider until its next reset. No provider
// pointer can cross a later counter query, settlement or production event.
template<class Epoch>
std::optional<YR_CashOrderV1> Cash(const YR_ProductionCashV1* api,const char* type,Epoch&& revision) {
    if (!api || !api->order) return {};
    const auto before=revision();
    const auto* answer=api->order(api->state,type);
    if (!answer || before!=revision()) return {};
    return *answer;
}

// Synchronous borrowed callback. No HouseClass address crosses the boundary,
// and a nested query has its own counter view instead of changing a global.
template<class Owner>
bool Allows(const YR_ProductionGateV1& gate, const char* type, const Owner& owner, int limit) {
    struct Query {
        const decltype(owner.ABQuantity)& counts;
        int limit;
    };
    const Query query{owner.ABQuantity,limit};
    return gate.allows(gate.state,type,&query,[](const void* raw,int32_t index) -> int32_t {
        const auto* q=static_cast<const Query*>(raw);
        return q && index>=0 && index<q->limit ? q->counts.Peek(index) : 0;
    })!=0;
}

// The manager owns its FIFO and exposes only an atomic whole-queue restore.
// Only on a rejected return, take its CURRENT contents (including any accepted
// prefix) and append the unreturned suffix once. No payment or dispatch here.
template<class Product>
bool RestoreTail(const YR_DispatchV1& d,int house,int manager,Product rejected,
                 const std::vector<Product>& waiting,size_t next) {
    constexpr int limit=100000; // same queue bound as Lines::Capture and restore
    const int count=d.count(d.state,house,manager,nullptr);
    if (count<0 || count>=limit || waiting.size()-next>=size_t(limit-count)) return false;
    std::vector<const char*> ids;
    try {
        ids.reserve(size_t(count)+1+(waiting.size()-next));
    } catch (const std::bad_alloc&) {
        return false;
    }
    for (int i=0;i<count;++i) {
        const auto* id=d.item(d.state,house,manager,i);
        if (!id) return false;
        ids.push_back(id);
    }
    ids.push_back(rejected->Name());
    for (;next<waiting.size();++next) ids.push_back(waiting[next]->Name());
    const auto cursor=d.cursor(d.state,house,manager);
    return d.restore(d.state,house,manager,cursor,ids.data(),int(ids.size()))!=0;
}

template<class Product,class OnLost=std::nullptr_t>
size_t ReturnLane(const YR_DispatchV1& d,int house,int manager,Product active,
                  const std::vector<Product>& waiting,OnLost onLost=nullptr) {
    size_t failed=0;
    size_t next=0;
    while (active || next<waiting.size()) {
        auto* p=active ? active : waiting[next++];
        active=nullptr;
        if (d.recover(d.state,house,manager,p->Name())) continue;
        // A bad ID must not trigger a rebuild per item or block later returns.
        if (!failed && RestoreTail(d,house,manager,p,waiting,next)) return 0;
        if constexpr (!std::is_same_v<OnLost,std::nullptr_t>) onLost(p);
        ++failed;
    }
    return failed;
}
}
