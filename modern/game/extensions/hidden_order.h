// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>
#include <climits>
#include <list>
#include <map>

namespace GameExtensions::HiddenDelivery {
struct DeliveryRun { int32_t type{},group{},count{},boonKind{-1},boonType{-1};
    // Limbo delivery bypasses installation: Universal parts have no target.
    int32_t target{-1}; };
static_assert(sizeof(DeliveryRun)==24);
struct Order {
    std::map<int,std::list<DeliveryRun>> groups;
    uint32_t size{};
    std::map<std::pair<int,int>,int64_t> boons;
    bool CanAdd(int type,int group) const {
        const auto found=groups.find(group);
        return found!=groups.end() && !found->second.empty() && found->second.back().type==type ?
            found->second.back().count<INT_MAX : size<65536;
    }
    bool Add(int type,int group,int count=1,int boonKind=-1,int boonType=-1) {
        if (type<0 || count<=0 || !CanAdd(type,group)) return false;
        const auto [at,inserted]=groups.try_emplace(group);
        auto& runs=at->second;
        const bool merge=!runs.empty() && runs.back().type==type &&
            runs.back().boonKind==boonKind && runs.back().boonType==boonType;
        if ((merge && runs.back().count>INT_MAX-count) || (!merge && size>=65536)) {
            if (inserted) groups.erase(at);
            return false;
        }
        decltype(boons)::iterator boon=boons.end();
        bool newBoon=false;
        try {
            if (boonKind>=0) {
                const auto result=boons.try_emplace({boonKind,boonType},0);
                boon=result.first; newBoon=result.second;
            }
            if (merge) runs.back().count+=count;
            else { runs.push_back({type,group,count,boonKind,boonType,-1}); ++size; }
            if (boon!=boons.end()) boon->second+=count;
        } catch (...) {
            if (newBoon) boons.erase(boon);
            if (inserted) groups.erase(at);
            throw;
        }
        return true;
    }
    int RemoveNewest(int type,int group,int amount) noexcept {
        const auto at=groups.find(group);
        if (at==groups.end() || amount<=0 || at->second.empty()) return 0;
        auto& run=at->second.back();
        if (run.type!=type) return 0;
        const int take=(std::min)(amount,run.count);
        if (run.boonKind>=0) {
            auto boon=boons.find({run.boonKind,run.boonType});
            if (boon!=boons.end() && !(boon->second-=take)) boons.erase(boon);
        }
        if (!(run.count-=take)) { at->second.pop_back(); --size; }
        if (at->second.empty()) groups.erase(at);
        return take;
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
            if (it->boonKind>=0) {
                auto boon=boons.find({it->boonKind,it->boonType});
                if (boon!=boons.end() && !(boon->second-=take)) boons.erase(boon);
            }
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
