// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b3_policy.inc"

namespace GameExtensions::B3 {
inline const TechnoClass* AimTarget(const TechnoClass& unit)
{
    return unit.TarCom && unit.TarCom->Is_Techno() ? static_cast<const TechnoClass*>(unit.TarCom) : nullptr;
}
inline bool Pursue(const TechnoClass& unit,bool inRange,bool stop,bool openLoaded,bool sameNav)
{
    const bool follow=!inRange || !stop;
    if (!unit.TClass) return follow;
    const int legacy=Choice(YR_DECIDE_PURSUE,unit.TClass->Name(),unit.Fetch_ID(),Frame,
        follow,0,1,inRange,stop,openLoaded,sameNav);
    if (!Battle::Enabled(YR_B_UNIT_RULE)) return legacy!=0;
    return Battle::UnitRule(YR_B_RULE_PURSUIT,unit,AimTarget(unit),legacy,0,1,inRange,stop,openLoaded,sameNav)!=0;
}
inline bool StopApproach(const TechnoClass& unit,bool openLoaded)
{
    if (!unit.TClass) return !openLoaded;
    const int legacy=Choice(YR_DECIDE_STOP_APPROACH,unit.TClass->Name(),unit.Fetch_ID(),Frame,
        !openLoaded,0,1,openLoaded);
    if (!Battle::Enabled(YR_B_UNIT_RULE)) return legacy!=0;
    return Battle::UnitRule(YR_B_RULE_STOP_APPROACH,unit,AimTarget(unit),legacy,0,1,openLoaded)!=0;
}
inline int MovingExemptions(const TechnoClass& unit,bool enabled)
{
    if (!enabled || !unit.TClass) return enabled ? 3 : 0;
    const int legacy=Choice(YR_DECIDE_MOVING_EXEMPTIONS,unit.TClass->Name(),unit.Fetch_ID(),Frame,3,0,3);
    if (!Battle::Enabled(YR_B_UNIT_RULE)) return legacy;
    return Battle::UnitRule(YR_B_RULE_MOVING_EXEMPTIONS,unit,AimTarget(unit),legacy,0,3);
}
// This selects a simulation animation, never a client-only draw override.
// The saved FLH includes the launch parity. Do not mirror it again here.
inline int AnimationIndex(const TechnoClass& unit,int weapon,int count,unsigned direction,int original,
                          int slot,YR_BPointV1 point)
{
    if (!unit.TClass || count<=1 || !Battle::Enabled(YR_B_UNIT_RULE)) return original;
    auto e=Battle::Native(YR_B_UNIT_RULE,original,unit.House,&unit,unit.TarCom);
    e.kind=YR_B_RULE_FIRING_INDEX;
    e.type_index=unit.TClass->Fetch_Heap_ID();
    e.position=point;
    e.data.unit_rule={0,count-1,weapon,count,double(direction&0xffffu),double(slot)};
    return Battle::Reduce(e,0,count-1);
}
inline int InitialIndex(const TechnoClass& unit,int weapon,int count,unsigned direction,int original,
                        int slot,const Coord& point)
{
    return AnimationIndex(unit,weapon,count,direction,original,slot+512,{point.X,point.Y,point.Z});
}
inline int FiringIndex(const TechnoClass& unit,int weapon,int count,unsigned direction,int original,
                       int slot,int x,int y,int z)
{
    if (!unit.TClass || count<=1) return original;
    const int legacy=Choice(YR_DECIDE_FIRING_INDEX,unit.TClass->Name(),unit.Fetch_ID(),Frame,
        original,0,count-1,weapon,count,int(direction&0xffffu));
    return AnimationIndex(unit,weapon,count,direction,legacy,slot,{x,y,z});
}
}
