// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b3_plans.h"
#include "yrpp_override_gate.h"

namespace GameExtensions::B3 {
inline const YR_UnitOverrideV1* UnitOverride(bool early) noexcept {
    if (!OverrideAllowed(early)) return nullptr;
    const auto* p=Lookup<YR_UnitOverrideV1>(YR_UNIT_OVERRIDE_SERVICE,1);
    return p && p->semantics==1 ? p : nullptr;
}
inline bool ResetDeathOverride(bool early) noexcept {
    const auto* p=UnitOverride(early);
    if (!p || !p->bind || !p->decide) return false;
    const auto epoch=GameModule().ServiceRevision();
    const YR_UnitBindV1 reset{sizeof(reset),YR_PLAN_DEATH,nullptr,nullptr,0};
    ReadOnlyScope guard;
    try {
        return p->bind(&reset,nullptr,0)==1 && epoch==GameModule().ServiceRevision();
    } catch (...) { return false; }
}
template<class T>
inline bool OverrideBind(const YR_UnitBindV1& in,T& output,bool early) noexcept {
    if (in.struct_size<sizeof(in)) return false;
    switch (in.operation) {
    case YR_PLAN_DEATH:
        if (!in.config || !in.type || !*in.type || in.index || sizeof(T)!=sizeof(YR_DeathPlanV1)) return false;
        break;
    case YR_PLAN_PART:
        if (unsigned(in.index)>=64) return false;
        break;
    case YR_PLAN_PARTS: break;
    case YR_PLAN_DRIVE_DYNAMICS:
        if (!in.config || !in.type || !*in.type || in.index || sizeof(T)!=sizeof(YR_DriveDynamicsV1)) return false;
        break;
    case YR_PLAN_HULL: case YR_PLAN_DRIVE: case YR_PLAN_FLIGHT:
    case YR_PLAN_DECK: case YR_PLAN_BAY: case YR_PLAN_IMAGE_SWAP: case YR_PLAN_IMAGE_NAME: break;
    default: return false;
    }
    const auto* p=UnitOverride(early);
    if (!p || !p->bind || (in.operation==YR_PLAN_DEATH && !p->decide)) return false;
    const auto epoch=GameModule().ServiceRevision();
    ReadOnlyScope guard;
    T value{};
    value.struct_size=sizeof(T);
    try {
        if (p->bind(&in,&value,sizeof(value))!=1) return false;
    } catch (...) { return false; }
    if (epoch!=GameModule().ServiceRevision() || value.struct_size!=sizeof(T)) return false;
    output=value;
    return true;
}
inline bool OverrideDecide(const YR_UnitFactsV1& in,int low,int high,int& result) noexcept {
    if (in.struct_size<sizeof(in) || low>high) return false;
    unsigned limit=1;
    switch (in.operation) {
    case YR_DECIDE_AIM: case YR_DECIDE_REVERSE: break;
    case YR_DECIDE_OWNER: case YR_DECIDE_DEATH:
        if (!in.type || !*in.type) return false;
        limit=in.operation==YR_DECIDE_DEATH ? 3u : (in.data.death.pending==1 ? 2u : 1u);
        break;
    default: return false;
    }
    const auto* p=UnitOverride(false);
    if (!p || !p->decide) return false;
    const auto epoch=GameModule().ServiceRevision();
    ReadOnlyScope guard;
    YR_UnitChoiceV1 value{sizeof(value),-1};
    try {
        if (p->decide(&in,&value)!=1) return false;
    } catch (...) { return false; }
    if (epoch!=GameModule().ServiceRevision() || value.struct_size!=sizeof(value) ||
        unsigned(value.value)>limit || value.value<low || value.value>high) return false;
    result=value.value;
    return true;
}
}
