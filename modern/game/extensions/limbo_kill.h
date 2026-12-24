// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phase3_rules_api.h"

namespace GameExtensions::LimboKillPlan {
template<class House,class Visit,class Allied,class Neutral,class Revoke>
void Apply(const YR_LimboKillDataV1& rule,House& owner,Visit visit,Allied allied,Neutral neutral,Revoke revoke,
           decltype(YR_SuperRulesV1::accepts) accepts=nullptr) {
    if (!rule.present || !rule.count || rule.count>YR_LIMBO_KILL_MAX_GROUPS || !rule.affects_house) return;
    auto apply=[&](House& target) {
        // Successful launch only; iterate unique configured groups, not objects.
        for (uint32_t i=0;i<rule.count;++i)
            if (rule.amounts[i]) revoke(target,rule.groups[i],rule.amounts[i]<0 ? INT32_MAX : rule.amounts[i]);
    };
    if (rule.affects_house==1) {
        if (!accepts || accepts(1,1,0,0)) apply(owner);
        return;
    }
    // Once per successful launch: live relations require visiting house slots.
    // This avoids an alliance cache and never traverses building collections.
    visit([&](House& target) {
        const bool same=&target==&owner;
        const bool ally=!same && allied(owner,target);
        if (accepts) {
            if (accepts(rule.affects_house,same,ally,!same && neutral(target))) apply(target);
            return;
        }
        // Original v1 mask for providers without the appended predicate.
        const auto relation=same ? 1u : ally ? 2u : 4u;
        if ((rule.affects_house&relation) || (&target!=&owner && (rule.affects_house&8u) && neutral(target))) apply(target);
    });
}
}
