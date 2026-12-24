// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ccini.h"
#include "yrpp_b3_policy.inc"
#include "game/spawn.h"
namespace GameExtensions::B3 {
template<uint32_t Source>
inline int32_t __cdecl ReadLayer(void* context,uint32_t source,const char* section,const char* key,
                                 char* value,uint32_t size) {
    if (!value || !size || size>INT32_MAX) return 0;
    *value=0;
    if (!context || source!=Source || !section || !key) return 0;
    auto& ini=*static_cast<CCINIClass*>(context);
    // INI caches by address. A borrowed section may disappear on return.
    ini.Reset();
    const int n=ini.Get_String(section,key,"",value,int(size));
    ini.Reset();
    return n;
}
inline bool CanReadLayer() {
    const auto* launch=YR::Spawn::Current();
    return OfflineSession() && (!launch || (launch->mode!=YR::Spawn::Mode::Network &&
        !launch->replayFile[0] && (!launch->recordReplay || launch->mode==YR::Spawn::Mode::Load)));
}
inline bool ReturnPlan(const CCINIClass& ini,const char* section,int prior,YR_ReturnPlanV1& plan) {
    if (!CanReadLayer()) return false;
    const YR_SidebarConfigV2 cfg{"",const_cast<CCINIClass*>(&ini),ReadLayer<YR_INI_RULES>,nullptr};
    return Bind(YR_PLAN_RETURN,cfg,section,plan,prior,true) &&
        (plan.enabled|plan.exact|plan.keep_target|plan.keep_selected)<=1;
}
inline int Early(const CCINIClass& ini,const char* section,bool previous,uint32_t op) {
    if (!CanReadLayer()) return -1;
    const YR_SidebarConfigV2 cfg{"",const_cast<CCINIClass*>(&ini),ReadLayer<YR_INI_RULES>,nullptr};
    YR_UnitSwitchV1 value{};
    return Bind(op,cfg,section,value,previous,true) && value.enabled<=1 ? int(value.enabled) : -1;
}
}
