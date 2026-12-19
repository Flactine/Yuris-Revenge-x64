// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "phase3_rules_api.h"

namespace GameExtensions::LimboKillPlan {
template<class House,class Visit,class Allied,class Neutral,class Revoke>
void Apply(const YR_LimboKillDataV1& rule,House& owner,Visit visit,Allied allied,Neutral neutral,Revoke revoke) {
    if (!rule.present || !rule.count || rule.count>YR_LIMBO_KILL_MAX_GROUPS || !rule.affects_house) return;
    auto apply=[&](House& target) {
        // Successful launch only; iterate unique configured groups, not objects.
        for (uint32_t i=0;i<rule.count;++i)
            if (rule.amounts[i]) revoke(target,rule.groups[i],rule.amounts[i]<0 ? INT32_MAX : rule.amounts[i]);
    };
    if (rule.affects_house==1) { apply(owner); return; }
    // Once per successful launch: live relations require visiting house slots.
    // This avoids an alliance cache and never traverses building collections.
    visit([&](House& target) {
        const auto relation=&target==&owner ? 1u : allied(owner,target) ? 2u : 4u;
        if ((rule.affects_house&relation) || (&target!=&owner && (rule.affects_house&8u) && neutral(target))) apply(target);
    });
}
}
