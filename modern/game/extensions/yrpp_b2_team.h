// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_plans.h"
class TechnoClass;
class FootClass;
namespace GameExtensions::TeamMasks {
bool Test(TechnoClass&,const YR_TargetPlanV1&,FootClass&);
}
namespace GameExtensions::B2 {
inline YR_TargetPlanV1 Target(const YR_TeamPlansV1* api,int mask) {
    YR_TargetPlanV1 plan{sizeof(plan),0,0,2,4};
    if (api && api->target && api->target(mask,&plan)==1 && plan.struct_size>=sizeof(plan) &&
        plan.predicate>=YR_B2_ANY && plan.predicate<=YR_B2_LAND && unsigned(plan.neutral)<=2 &&
        unsigned(plan.threat_scale)<=64 && unsigned(plan.weapon_scale)<=64) return plan;
    const int neutral=mask==27 ? 2 : mask==8 || mask==10 || mask==11 || mask==33 || mask==37;
    return {sizeof(plan),mask,neutral,2,4};
}
inline int Sampling(const YR_TeamPlansV1* api,int id,int value,int random) {
    int32_t mode=-1;
    if (api && api->sample && api->sample(id,value,random,&mode)==1 && unsigned(mode)<=YR_B2_SAMPLE_OBJECT)
        return mode;
    return random ? YR_B2_SAMPLE_TYPE : YR_B2_SCORE_ALL;
}
inline unsigned Retry(const YR_TeamPlansV1* api,int id,int left) {
    int32_t delay=0;
    return api && api->retry_frames && api->retry_frames(id,left,&delay)==1 && delay>0 ? unsigned(delay) : 30u;
}
template<class Draw>
int Enemy(const YR_TeamPlansV1* api,int mode,Draw draw) {
    int32_t next=-2;
    if (api && api->enemy && api->enemy(mode,&next)==1 && next>=-1 && next<=2) mode=next;
    return mode==2 ? draw() : mode>=-1 && mode<=1 ? mode : -1;
}
inline int Award(const YR_TeamPlansV1* api,int& pending) {
    int32_t award=-1,retain=-1;
    if (api && api->reward && api->reward(pending,&award,&retain)==1 && award>=0 && retain>=0) {
        pending=retain;
        return award;
    }
    const int old=pending;
    pending=0;
    return old;
}
inline void Timeout(const YR_TeamPlansV1* api,int period,bool& repeat,bool& guard) {
    int32_t a=-1,b=-1;
    if (api && api->timeout && api->timeout(period,&a,&b)==1 && unsigned(a)<=1 && unsigned(b)<=1) {
        repeat=a!=0;
        guard=b!=0;
    }
}
}
