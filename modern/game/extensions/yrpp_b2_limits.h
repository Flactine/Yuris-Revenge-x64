// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_build.h"
#include "build_limits_api.h"
#include <set>
#include <vector>

namespace GameExtensions::B2 {
// Configuration-only staging. Never append a partially emitted group to
// live data. At most one member and one bonus per registered type.
template<class Resolve>
struct LimitInput {
    Resolve resolve;
    bool valid=true;
    std::set<int> listed,bonus;
    std::vector<PH_LimitTermV1> members,extras;
    explicit LimitInput(Resolve fn):resolve(fn) {}
    static int32_t __cdecl Emit(void* ctx,const char* name,int32_t weight,int32_t limit,int32_t extra) {
        if (!ctx) return 0;
        auto& input=*static_cast<LimitInput*>(ctx);
        if (!input.valid) return 0;
        input.valid=false;
        if (!name || !*name || strnlen(name,25)>24 || weight<1 || limit<0 || unsigned(extra)>1) return 0;
        const int slot=input.resolve(name);
        if (slot<0 || !(extra ? input.bonus : input.listed).insert(slot).second) return 0;
        (extra ? input.extras : input.members).push_back({slot,weight,limit});
        input.valid=true;
        return 1;
    }
    template<class Alternate>
    bool Finish(const YR_LimitPlanV1& plan,Alternate alternate) {
        if (!valid || members.empty() || !Limit(plan)) return false;
        if (plan.flags&1) {
            // Only explicit members can define a deployment alias. One pass
            // after emission lets an explicitly listed form keep its weight.
            const auto count=members.size();
            for (size_t i=0;i<count;++i) {
                const auto term=members[i];
                if (term.limit!=members.front().limit) return false;
                const int slot=alternate(term.slot);
                if (slot>=0 && listed.insert(slot).second) members.push_back({slot,term.weight,term.limit});
            }
        }
        return true;
    }
};
}
