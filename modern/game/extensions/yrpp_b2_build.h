// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_plans.h"
#include "yrpp_b2_map.h"

namespace GameExtensions::B2 {
inline int Deploy(const YR_BuildPlansV1* p,int unit,int building) {
    int32_t action=-1;
    return p && p->deploy && p->deploy(unit,building,&action)==1 && unsigned(action)<=YR_B2_DEPLOY_NATIVE
        ? action : YR_B2_DEPLOY_SEARCH;
}
inline bool Preview(const YR_DeployStyleV1& v) {
    return v.struct_size>=sizeof(v) && Asset(v.animation) && Asset(v.shape) && Asset(v.palette) &&
        v.x>=-8192 && v.x<=8192 && v.y>=-8192 && v.y<=8192 && v.z>=-8192 && v.z<=8192;
}
// A missing type-specific animation can request one global fallback.
// Never rebind the unit's geometry, image or palette from that answer.
template<class Resolve,class Global>
inline int PreviewAnimation(const char* name,Resolve resolve,Global global) {
    const auto present=[](const char* s){ return *s && _stricmp(s,"none") && _stricmp(s,"<none>"); };
    if (!present(name)) return -1;
    const int first=resolve(name);
    if (first>=0) return first;
    YR_DeployStyleV1 fallback{};
    if (!global(fallback) || !Preview(fallback) || !present(fallback.animation) ||
        !_stricmp(name,fallback.animation)) return -1;
    return resolve(fallback.animation);
}
inline bool Limit(const YR_LimitPlanV1& v) {
    return v.struct_size>=sizeof(v) && v.flags<=7 && v.factor>=1 && v.ceiling>=0;
}
inline bool Crate(const YR_BuildPlansV1* api,const YR_SidebarConfigV2& view,const char* name,int& drop) {
    int32_t powerup=-2;
    if (!api || !api->crate || api->crate(&view,name,&powerup)!=1 || powerup < -1 || powerup>18) return false;
    drop=powerup;
    return true;
}
}
class SuperWeaponTypeClass;
namespace GameExtensions::Phase3Rules {
struct BoundDelivery {
    YR_SuperDeliveryDataV1 rule{};
    int nearFrames=15, farFrames=915;
};
const BoundDelivery* Bound(const SuperWeaponTypeClass*);
inline bool ApplyWeeds(BoundDelivery& binding,const YR_WeedPlanV1& v) {
    if (v.struct_size<sizeof(v) || v.amount<=0 || unsigned(v.storage_timer)>1 ||
        v.near_frames<=0 || v.far_frames<=0 || !(v.threshold>=0 && v.threshold<=1)) return false;
    auto& r=binding.rule;
    r.present|=YR_DELIVERY_AMOUNT|YR_DELIVERY_READINESS|YR_DELIVERY_STORAGE_TIMER;
    r.amount=v.amount;
    r.readiness=v.threshold;
    r.storage_timer=v.storage_timer;
    binding.nearFrames=v.near_frames;
    binding.farFrames=v.far_frames;
    return true;
}
template<class Legacy>
int ResolveTab(const YR_SuperPlansV1* api,const YR_RuleSourceV1& src,Legacy fallback) {
    int32_t tab=-1;
    if (api && api->tab && api->tab(&src,&tab)==1 && unsigned(tab)<4) return tab;
    const int prior=fallback();
    return unsigned(prior)<4 ? prior : 1;
}
}
