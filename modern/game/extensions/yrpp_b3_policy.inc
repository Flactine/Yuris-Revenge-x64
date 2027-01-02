// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b3_plans.h"
#include "optional_policies.h"
#include "yrpp_unit_override_access.h"
namespace GameExtensions::B3 {
template<size_t N> inline bool Text(const char (&text)[N]) {
    return std::memchr(text,0,N)!=nullptr;
}
inline const YR_UnitPlansV1* Plans(bool early=false) {
    if (!(early ? LocalRulesSession() : RulesActive())) return nullptr;
    const auto* p=Policies::Tail<YR_UnitPlansV1>(YR_UNIT_POLICY_SERVICE);
    return p && p->semantics==1 ? p : nullptr;
}
template<class T> inline bool Bind(uint32_t op,const YR_SidebarConfigV2& cfg,const char* name,
                                  T& output,int index=0,bool early=false) {
    const YR_UnitBindV1 in{sizeof(in),op,&cfg,name,index};
    if (OverrideBind(in,output,early)) return true;
    const auto* p=Plans(early);
    if (!p || !p->bind) return false;

    output.struct_size=sizeof(T);
    return p->bind(&in,&output,sizeof(T))==1 && output.struct_size==sizeof(T) && Plans(early)==p;
}
// Resolve once at configuration. An explicit empty plan disables the marker.
// A bad name must not destroy a previously usable fallback.
template<class Resolve> inline bool SquadMarker(const YR_TransferPlanV1& plan,int& marker,Resolve resolve) {
    if (plan.struct_size!=sizeof(plan) || *plan.sound || !Text(plan.animation)) return false;
    if (!*plan.animation) { marker=-1; return true; }
    const int index=resolve(plan.animation);
    if (index<0) return false;
    marker=index;
    return true;
}
// The manifest header and all slots form one transaction. Never fill
// missing slots from another provider or retry after a revision change.
struct ManifestSource {
    bool overrideOnly;
    uint64_t epoch;
    template<class T> bool Read(uint32_t op,const YR_SidebarConfigV2& cfg,const char* name,
                                T& output,int index=0) const {
        if (epoch!=GameModule().ServiceRevision()) return false;
        const YR_UnitBindV1 in{sizeof(in),op,&cfg,name,index};
        if (overrideOnly) return OverrideBind(in,output,false);
        const auto* p=Plans();
        if (!p || !p->bind) return false;
        output.struct_size=sizeof(T);
        try {
            return p->bind(&in,&output,sizeof(T))==1 && output.struct_size==sizeof(T) &&
                epoch==GameModule().ServiceRevision() && Plans()==p;
        } catch (...) { return false; }
    }
};
template<class Read> bool Manifest(Read read) {
    const auto epoch=GameModule().ServiceRevision();
    const auto* p=UnitOverride(false);
    if (p && p->bind && read(ManifestSource{true,epoch})) return true;
    return epoch==GameModule().ServiceRevision() && read(ManifestSource{false,epoch});
}
inline int Decide(const YR_UnitFactsV1& in,int low,int high) {
    int result;
    if (OverrideDecide(in,low,high,result)) return result;
    const auto* p=Plans();
    YR_UnitChoiceV1 out{sizeof(out),in.original};
    return p && p->decide && p->decide(&in,&out)==1 && out.struct_size==sizeof(out) &&
        out.value>=low && out.value<=high && Plans()==p ? out.value : in.original;
}
inline int Choice(uint32_t op,const char* name,int actor,int frame,int original,int low,int high,
                  int a=0,int b=0,int c=0,int d=0,double sample=0.) {
    YR_UnitFactsV1 in{sizeof(in),op,name,actor,frame,original,{}};
    in.data.choice={a,b,c,d,sample};
    return Decide(in,low,high);
}
inline int Aim(uint32_t op,const char* type,int actor,int frame,uint32_t group,int original,
               int low,int high,int others=0,int candidate=0) {
    const auto* p=RulesActive() ? Policies::Tail<YR_WeaponPlansV1>(YR_WEAPON_POLICY_SERVICE) : nullptr;
    if (!p || p->semantics!=1 || !p->choose) return original;
    const YR_AimFactsV1 in{sizeof(in),op,group,type,actor,frame,original,low,high,others,candidate};
    YR_UnitChoiceV1 out{sizeof(out),original};
    return p->choose(&in,&out)==1 && out.struct_size==sizeof(out) &&
        out.value>=low && out.value<=high && RulesActive() &&
        Policies::Tail<YR_WeaponPlansV1>(YR_WEAPON_POLICY_SERVICE)==p ? out.value : original;
}
inline bool FollowBeyondRange(const char* type,int actor,int frame,int weapon,int slot,int target) {
    return Aim(YR_AIM_BEAM_RANGE,type,actor,frame,weapon,0,0,1,slot,target)!=0;
}
inline int AirportOffset(const char* type,int site,int frame,unsigned mask,bool proxy) {
    if (mask==1) return 0;
    const int original=(mask&8) ? 3 : (mask&4) ? 2 : 1;
    const int index=Choice(YR_DECIDE_AIRPORT_OFFSET,type,site,frame,original,0,3,int(mask),proxy);
    return (mask&(1u<<index)) ? index : original;
}
inline int SpawnPort(const char* type,int actor,int frame,int weapon,int node,int burst) {
    if (burst<=1) return 0;
    return Aim(YR_AIM_SPAWN_PORT,type,actor,frame,weapon,node%burst,0,burst-1,node,burst);
}
inline int64_t SingleReach(const char* warhead,int building,int frame,int snap,int width,int height) {
    const int64_t padding=(int64_t(width)+height)*64;
    if (padding<0 || padding>65535) return int64_t(snap)+padding;
    return int64_t(snap)+Aim(YR_AIM_SINGLE_PADDING,warhead,building,frame,snap,
        int(padding),0,65535,width,height);
}
}
