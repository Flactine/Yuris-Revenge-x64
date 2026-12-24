// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_followup.h"
#include "optional_policies.h"
#include "yrpp_world_override_access.h"

namespace GameExtensions::B2 {
inline const YR_WorldChoicesV1* Choices() noexcept {
    return RulesActive() ? Policies::Tail<YR_WorldChoicesV1>(YR_WORLD_RULES_SERVICE) : nullptr;
}
inline int Choose(int op,int a,int b,int c,int d,int fallback,int low=0,int high=1) noexcept {
    int result;
    if (OverrideChoice(op,a,b,c,d,low,high,result)) return result;
    return Decision(Choices(),op,a,b,c,d,fallback,low,high);
}
inline int SiteOrder(int product,int owner,int count) noexcept {
    return SitePermutation(Choose(YR_B2_SITE_ORDER,product,owner,count,0,0xe4,0,511));
}
}
