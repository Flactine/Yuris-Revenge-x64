// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_plans.h"
#include <algorithm>
#include <cstdint>
#include <vector>

namespace GameExtensions::TechRoutes {
constexpr int Distribution = 100000000;

// Build only at scenario configuration. A rejected table consumes no RNG.
// An invalid selection must reuse the same roll, including zero-width slots.
class Choices {
    std::vector<int> ends, ids;
    int total{};
public:
    explicit Choices(size_t count) {
        ends.reserve(count);
        ids.reserve(count);
    }
    bool Add(int key, int weight) {
        if (key <= 0 || weight < 0 || weight > Distribution - total) return false;
        total += weight;
        ends.push_back(total);
        ids.push_back(key);
        return true;
    }
    bool Complete() const { return total==Distribution; }
    template<class Draw, class Select>
    int Pick(Draw draw, Select select) const {
        if (total != Distribution) return 0;
        const int roll = draw(0,total-1);
        if (unsigned(roll) >= unsigned(total)) return 0;
        const int slot = select(ends.data(),uint32_t(ends.size()),roll);
        if (unsigned(slot) < ids.size() && ends[slot] > (slot ? ends[slot-1] : 0)) return ids[slot];
        return ids[std::upper_bound(ends.begin(),ends.end(),roll)-ends.begin()];
    }
};

inline int PickSlot(const YR_AIPlansV1* p,const char* country,const int* ends,uint32_t count,int roll) {
    int32_t slot=-1;
    return p && p->route && p->route(country,ends,count,roll,&slot)==1 ? slot : -1;
}
inline int Rank(const YR_AIPlansV1* p,int owner,int building,int index) {
    int32_t rank=-1;
    return index>=0 && p && p->root_rank && p->root_rank(owner,building,index,&rank)==1 && rank>=0 ? rank : index;
}
inline int Site(const YR_AIPlansV1* p,int owner,int x,int y,int ore,bool prior) {
    int32_t action=-1;
    if (p && p->site && p->site(owner,x,y,ore,prior,&action)==1 && unsigned(action)<=YR_B2_COMMIT) return action;
    return ore>0 ? YR_B2_COMMIT : prior ? YR_B2_SKIP : YR_B2_KEEP;
}
inline bool ValidPlan(const YR_ExpansionPlanV1& v) {
    if (v.struct_size<sizeof(v) || v.stall<150 || v.stall>18000 || v.retry<30 || v.retry>3600 ||
        unsigned(v.compact)>1) return false;
    unsigned seen=0;
    // One configuration pass over five priorities. Duplicates would repeat
    // candidate and legality checks during every idle retry.
    for (int group:v.order) {
        if (group==-1) continue;
        if (unsigned(group)>YR_B2_NAVAL || (seen & (1u<<group))) return false;
        seen|=1u<<group;
    }
    return true;
}
inline int Selected(const std::vector<uint32_t>& slots, int house, bool human) {
    return !human && unsigned(house)<slots.size() ? int(slots[house]) : 0;
}
inline bool Listed(const std::vector<uint32_t>& flags,int id) {
    return unsigned(id)<flags.size() && flags[id]!=0;
}
}
