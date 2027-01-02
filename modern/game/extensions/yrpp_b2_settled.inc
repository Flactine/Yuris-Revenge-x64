// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_advice.inc"
#include <climits>

namespace GameExtensions::Battle::Settled {
constexpr int Delta(int after,int before) noexcept {
    const auto change=int64_t(after)-before;
    return change>INT_MAX ? INT_MAX : change<INT_MIN ? INT_MIN : int(change);
}
inline void Report(int kind,int amount,int type,const HouseClass* owner,
                   const AbstractClass* actor,const AbstractClass* target,YR_BPointV1 point,
                   int display=0) noexcept {
    if ((!amount && !(kind==YR_B_SETTLED_SHIELD && display)) || !Enabled(YR_B_SETTLED)) return;
    auto e=Native(YR_B_SETTLED,amount,owner,actor,target);
    e.kind=kind;
    e.type_index=type;
    e.position=point;
    if (kind==YR_B_SETTLED_SHIELD) e.data.shield_settled={sizeof(e.data.shield_settled),display};
    Reduce(e);
}
template<class Object>
void Change(int kind,int after,int before,int type,const HouseClass* owner,
            const Object& actor,const AbstractClass* target=nullptr,int display=0) {
    if ((after==before && !(kind==YR_B_SETTLED_SHIELD && display)) || !Enabled(YR_B_SETTLED)) return;
    const auto p=actor.Center_Coord();
    Report(kind,Delta(after,before),type,owner,&actor,target,{p.X,p.Y,p.Z},display);
}
inline int Audio(int kind,int original,int count,const HouseClass* owner,
                 const AbstractClass* actor,const AbstractClass* target) noexcept {
    if (!Enabled(YR_B_GRIND_AUDIO)) return original;
    auto e=Native(YR_B_GRIND_AUDIO,original,owner,actor,target);
    e.kind=kind;
    return kind==1 ? Reduce(e,0,1) : Reduce(e,-1,count>0 ? count-1 : -1);
}
template<class Site,class Unit>
bool Death(const Site& site,const Unit& entrant) noexcept {
    return !site.Class->Grinding || Audio(1,1,0,site.House,&site,&entrant)!=0;
}
}
