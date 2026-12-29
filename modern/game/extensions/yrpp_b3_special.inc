// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include "combat_policy_api.h"
#include "weapon.h"
#include "warhead.h"
#include "_warhead.h"
#include "techno.h"
#include "techtype.h"
#include "house.h"
#include "cell.h"
#include "mission.hh"
namespace GameExtensions::Battle::Special {
// Capture can nest through attached effects. Never leak the previous
// projectile's identity into a different controller or victim.
struct Capture {
    const TechnoClass* controller;
    const TechnoClass* victim;
    int warhead;
    const Capture* prior;
    static inline thread_local const Capture* current=nullptr;
    Capture(const TechnoClass* c,const TechnoClass* v,int w)
        : controller(c),victim(v),warhead(w),prior(current) { current=this; }
    Capture(const Capture&)=delete;
    ~Capture() { current=prior; }
    static int Source(const TechnoClass* c,const TechnoClass* v) {
        return current && current->controller==c && current->victim==v ? current->warhead : -1;
    }
};
inline int TargetFacts(const AbstractClass* target,bool explicitEmpty=false) {
    if (!target) return 0;
    const auto* techno=target->Is_Techno() ? static_cast<const TechnoClass*>(target) : nullptr;
    const auto* cell=techno ? techno->Get_Cell_Ptr() :
        target->Fetch_RTTI()==RTTI_CELL ? static_cast<const CellClass*>(target) : nullptr;
    int flags=AirTargetFlags(target);
    if (cell) {
        const bool bridge=cell->Is_Bridge_Here();
        flags|=YR_B_TARGET_SURFACE_FACTS;
        if (!bridge && cell->Land_Type()==LAND_WATER) flags|=YR_B_TARGET_WATER;
        if (!techno) flags|=YR_B_TARGET_EMPTY;
        else if (explicitEmpty) {
            const auto* content=cell->Cell_Occupier(bridge);
            if (!content || !content->Is_Techno()) flags|=YR_B_TARGET_EMPTY;
        }
    }
    return flags;
}
inline int RuleValue(const TechnoClass& u,int kind,int original,int low,int high,
                     const AbstractClass* target=nullptr,const WeaponTypeClass* weapon=nullptr,
                     int slot=-1,int flags=0,const HouseClass* source=nullptr,bool explicitEmpty=false) {
    if (!Enabled(YR_B_SPECIAL_RULE) || !u.IsActive || u.IsInLimbo || !u.Techno_Type_Class()) return original;
    auto e=Native(YR_B_SPECIAL_RULE,original,source ? source : u.House,&u,target);
    const auto* type=u.Techno_Type_Class();
    e.kind=kind;
    e.type_index=type->Fetch_Heap_ID();
    e.instance=u.Fetch_ID();
    const auto p=target ? target->Center_Coord() : u.Center_Coord();
    e.position={p.X,p.Y,p.Z};
    auto& s=e.data.scene;
    s.type_name=type->Name();
    s.resource=weapon ? weapon->Fetch_ID() : -1;
    s.layer=target ? target->Fetch_RTTI() : u.Fetch_RTTI();
    s.frame=slot;
    s.flags=flags|(u.House && u.House->IsHuman ? 2 : 0);
    if (kind==7) s.flags|=TargetFacts(target,explicitEmpty);
    else if (kind==5) s.flags|=AirTargetFlags(target);
    s.facing=u.BurstIndex;
    s.palette=weapon && weapon->WarheadPtr ? weapon->WarheadPtr->Fetch_ID() : -1;
    return Reduce(e,low,high);
}
inline bool Allowed(const TechnoClass& u,const AbstractClass* target,const WeaponTypeClass& w,
                    int slot,bool checkIron) {
    if (!target) return true;
    const auto* t=target->Is_Techno() ? static_cast<const TechnoClass*>(target) : nullptr;
    if (t && t->IsIronCurtained()) {
        const bool original=!checkIron || !u.House || u.House->IsHuman;
        if (!RuleValue(u,4,original,0,1,t,&w,slot,t->ForceShielded ? 1 : 0)) return false;
    }
    if (!Enabled(YR_B_SPECIAL_RULE)) return true;
    if (w.WarheadPtr && w.WarheadPtr->Airstrike && !RuleValue(u,5,1,0,1,target,&w,slot)) return false;
    return RuleValue(u,7,1,0,1,target,&w,slot)!=0;
}
inline int Organic(TechnoClass& u,HouseClass* source,int duration,bool shield) {
    return RuleValue(u,1,0,0,2,nullptr,nullptr,duration,shield ? 1 : 0,source);
}
inline const WarheadTypeClass* KillWarhead(const TechnoClass& u,HouseClass* source,bool shield,
                                         const WarheadTypeClass* original) {
    const int id=RuleValue(u,2,-1,0,Warheads.Count()-1,nullptr,nullptr,-1,shield ? 1 : 0,source);
    return unsigned(id)<unsigned(Warheads.Count()) && Warheads[id] ? Warheads[id] : original;
}
inline int ProjectileFall(int id,int type,int prior,int next,int chuteCap,int bareCap,bool attached) {
    auto e=Native(YR_B_UNIT_RULE,next);
    e.kind=YR_B_RULE_PROJECTILE_FALL;
    ProjectileContext(e);
    e.instance=id;
    e.type_index=type;
    // Descending only. Bound displacement like projectile Z coordinates.
    e.data.unit_rule={-32767,0,prior,chuteCap,attached ? 1.0 : 0.0,double(bareCap)};
    return Reduce(e,-32767,0);
}
inline MissionType Landing(const TechnoClass& u,MissionType original) {
    return MissionType(RuleValue(u,3,int(original),MISSION_FIRST,MISSION_COUNT-1));
}
inline int Color(const TechnoClass& u,int kind,int original,const AbstractClass* target) {
    if (!Enabled(YR_B_AIR_DRAW) || !u.IsActive || u.IsInLimbo || !u.Techno_Type_Class()) return original;
    auto e=Native(YR_B_AIR_DRAW,original,u.House,&u,target);
    e.kind=kind;
    e.type_index=u.Techno_Type_Class()->Fetch_Heap_ID();
    e.data.scene.type_name=u.Techno_Type_Class()->Name();
    return Reduce(e,0,kind==5 ? 0xffffff : kind==9 ? 15 : 2000);
}
}
