// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_override_gate.h"
#include "yrpp_b2_build.h"
#include <climits>

namespace GameExtensions::B2 {
inline const YR_WorldOverrideV1* WorldOverride(bool binding=false) noexcept {
    if (!OverrideAllowed(binding)) return nullptr;
    const auto* api=Lookup<YR_WorldOverrideV1>(YR_WORLD_OVERRIDE_SERVICE,1);
    return api && api->semantics==1 && (api->preview || api->choose) ? api : nullptr;
}
inline bool OverrideChoice(int op,int a,int b,int c,int d,int low,int high,int& result) noexcept {
    int minimum=0,limit=1;
    switch (op) {
    case YR_B2_LIFT_MEMBER:
        if (a<0 || b<0 || c<0 || d< -1) return false;
        break;
    case YR_B2_MANUAL_SAVE: limit=3; break;
    case YR_B2_COUNT_GATE: case YR_B2_PREFER_NODE: break;
    case YR_B2_LINE_RETRY: minimum=1; limit=3600; break;
    case YR_B2_EFFECT_RETRY:
        if (c!=1 || d<=0) return false;
        limit=INT_MAX;
        break;
    default: return false;
    }
    const auto* api=WorldOverride();
    if (!api || !api->choose) return false;
    const auto epoch=GameModule().ServiceRevision();
    ReadOnlyScope guard;
    int32_t value=INT_MIN;
    try {
        if (api->choose(op,a,b,c,d,&value)!=1) return false;
    } catch (...) { return false; }
    if (epoch!=GameModule().ServiceRevision() || value<minimum || value>limit || value<low || value>high)
        return false;
    result=value;
    return true;
}
inline bool OverridePreview(const YR_SidebarConfigV2& cfg,const char* name,YR_DeployStyleV1& out) noexcept {
    const auto* api=WorldOverride();
    if (!name || !api || !api->preview) return false;
    const auto epoch=GameModule().ServiceRevision();
    ReadOnlyScope guard;
    YR_DeployStyleV1 value{};
    value.struct_size=sizeof(value);
    try {
        if (api->preview(&cfg,name,&value)!=1) return false;
    } catch (...) { return false; }
    if (epoch!=GameModule().ServiceRevision() || !Preview(value)) return false;
    out=value;
    return true;
}
}
