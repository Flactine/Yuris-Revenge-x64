// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>
#include <climits>
#include <list>
#include <map>

namespace GameExtensions::HiddenDelivery {
struct DeliveryRun { int32_t type{},group{},count{}; };
static_assert(sizeof(DeliveryRun)==12);
struct Order {
    std::map<int,std::list<DeliveryRun>> groups;
    uint32_t size{};
    bool CanAdd(int type,int group) const {
        const auto found=groups.find(group);
        return found!=groups.end() && !found->second.empty() && found->second.back().type==type ?
            found->second.back().count<INT_MAX : size<65536;
    }
    bool Add(int type,int group,int count=1) {
        if (type<0 || group<0 || count<=0 || !CanAdd(type,group)) return false;
        const auto [at,inserted]=groups.try_emplace(group);
        auto& runs=at->second;
        if (!runs.empty() && runs.back().type==type) {
            if (runs.back().count>INT_MAX-count) return false;
            runs.back().count+=count;
        } else {
            try { runs.push_back({type,group,count}); }
            catch (...) { if (inserted) groups.erase(at); throw; }
            ++size;
        }
        return true;
    }
    int Remove(int type,int group,int amount) noexcept {
        const auto at=groups.find(group);
        if (at==groups.end() || amount<=0) return 0;
        auto& runs=at->second;
        int removed=0;
        // Revocation events only, this group's runs: typed removal must retain
        // the relative order of other types; an object scan cannot recover it.
        for (auto it=runs.begin();it!=runs.end() && removed<amount;) {
            if (it->type!=type) { ++it; continue; }
            const int take=(std::min)(amount-removed,it->count);
            removed+=take;
            it->count-=take;
            if (!it->count) { it=runs.erase(it); --size; } else ++it;
        }
        if (runs.empty()) groups.erase(at);
        return removed;
    }
    const DeliveryRun* First(int group) const noexcept {
        const auto at=groups.find(group);
        return at==groups.end() ? nullptr : &at->second.front();
    }
};
}
