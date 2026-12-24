// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "rule_views.h"
#include "geometry.h"
#include "build_limits.h"
#include "build_limits_api.h"
#include "yrpp_b2_access.h"
#include "yrpp_b2_limits.h"
#include "banners.h"
#include "service_lookup.h"
#include "techno_policy.h"
#include "production_lines.h"
#include "upgrade_work.h"
#include "airport.h"
#include "airport_exit.h"
#include "game/common_counts.h"
#include "game/engine_production.h"
#include "game/production_index.h"
#include "counter_runtime.h"
#include "game/building_index.h"
#include "persistence/policy_block.h"
#include "globals.h"
#include "ccini.h"
#include "_rules.h"
#include "infatype.h"
#include "unittype.h"
#include "airctype.h"
#include "builtype.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <set>
#include <string_view>
#include <vector>

namespace GameExtensions::BuildLimits {
namespace {
using Group = NativeSave::LimitGroup;
using Term = PH_LimitTermV1;
using Key = YR::Common::TypeKey;
using Type = const TechnoTypeClass*;
constexpr unsigned Shared=1, Any=2, Queue=4;
struct State {
    std::vector<Group> groups;
    std::vector<Term> terms;
    std::vector<int> lookup;
    // These three fields exist only during scenario configuration.
    CCINIClass* map{};
    bool reading{};
    std::vector<std::pair<int,bool>> products;
};
State state;

const PhobosBuildLimitsV1* Api()
{
    const auto* p=Lookup<PhobosBuildLimitsV1>(PH_BUILD_LIMITS_SERVICE,1);
    return p && p->semantics==1 && p->blocked ? p : nullptr;
}

Type Resolve(int slot)
{
    if (slot<0) return nullptr;
    const int id=slot/4;
    switch (slot%4) {
    case 0: return id<InfantryTypes.Count() ? InfantryTypes[id] : nullptr;
    case 1: return id<UnitTypes.Count() ? UnitTypes[id] : nullptr;
    case 2: return id<AircraftTypes.Count() ? AircraftTypes[id] : nullptr;
    default: return id<BuildingTypes.Count() ? BuildingTypes[id] : nullptr;
    }
}
Type Alternate(Type type)
{
    if (type->DeploysInto) return type->DeploysInto;
    return type->UndeploysInto;
}

using Name=std::array<char,24>;
Name Fold(std::string_view id)
{
    Name name{};
    for (size_t i=0;i<id.size() && i<name.size();++i)
        name[i]=id[i]>='a' && id[i]<='z' ? char(id[i]-32) : id[i];
    return name;
}
using Names=std::vector<std::pair<Name,int>>;

struct Settings {
    const char* section;
    const CCINIClass* Source(const char* key) const {
        return state.map && state.map->Is_Present(section,key) ? state.map : RuleINI;
    }
    std::string_view Read(const char* key) const {
        auto* ini=Source(key);
        auto* e=ini ? ini->Find_Entry(section,key) : nullptr;
        return e && e->Value ? e->Value : "";
    }
    bool Flag(const char* key,bool fallback) const {
        auto* ini=Source(key);
        return ini ? ini->Get_Bool(section,key,fallback) : fallback;
    }
};

std::string_view Trim(std::string_view s)
{
    auto first=s.find_first_not_of(" \t");
    return first==s.npos ? std::string_view{} : s.substr(first,s.find_last_not_of(" \t")-first+1);
}
int Number(std::string_view s,int fallback)
{
    s=Trim(s);
    if (s.empty()) return fallback;
    int n{};
    auto r=std::from_chars(s.data(),s.data()+s.size(),n);
    return r.ec==std::errc{} && r.ptr==s.data()+s.size() ? n : fallback;
}
int Factor(Type type)
{
    return (std::max)(1,Number(Settings{type->Name()}.Read("BuildLimitGroup.Factor"),1));
}

template<class Parse>
std::vector<int> List(std::string_view line,Parse parse)
{
    std::vector<int> result;
    if (Trim(line).empty()) return result;
    for (;;) {
        const auto comma=line.find(',');
        result.push_back(parse(Trim(line.substr(0,comma))));
        if (comma==line.npos) return result;
        line.remove_prefix(comma+1);
    }
}

void Compile(int product,const Names& names,bool supplied)
{
    auto* type=Resolve(product);
    if (!type) return;
    Settings cfg{type->Name()},general{"General"};
    auto find=[&](std::string_view id) {
        if (id.empty() || id.size()>24) return -1;
        const auto name=Fold(id);
        auto it=std::lower_bound(names.begin(),names.end(),std::pair{name,-1});
        return it!=names.end() && it->first==name ? it->second : -1;
    };
    if (const auto* policy=supplied ? B2::Build() : nullptr; policy && policy->limit) {
        ConfigView view(state.map,nullptr);
        YR_LimitPlanV1 plan{};
        plan.struct_size=sizeof(plan);
        B2::LimitInput input(find);
        auto counterpart=[](int slot) {
            const auto* member=Resolve(slot);
            const auto* alt=member ? Alternate(member) : nullptr;
            if (!alt) return -1;
            const int id=Key::From(*alt).UnscoredIndex();
            return Resolve(id)==alt ? id : -1;
        };
        if (policy->limit(&view,type->Name(),&input,decltype(input)::Emit,&plan)==1 &&
            input.Finish(plan,counterpart) &&
            state.terms.size()+input.members.size()+input.extras.size()<=UINT32_MAX) {
            const auto first=uint32_t(state.terms.size());
            state.terms.insert(state.terms.end(),input.members.begin(),input.members.end());
            state.terms.insert(state.terms.end(),input.extras.begin(),input.extras.end());
            state.groups.push_back({product,plan.factor,plan.ceiling,first,uint32_t(input.members.size()),
                uint32_t(input.extras.size()),plan.flags});
            return;
        }
    }
    auto number=[](std::string_view s){return Number(s,-1);};
    auto members=List(cfg.Read("BuildLimitGroup.Types"),find);
    auto limits=List(cfg.Read("BuildLimitGroup.Nums"),number);
    if (members.empty() || (limits.size()!=1 && limits.size()!=members.size())) return;
    const auto flag=[&](const char* key) {return cfg.Flag(key,general.Flag(key,false));};
    const bool shared=limits.size()==1;
    const unsigned flags=(shared ? Shared:0u) |
        (flag("BuildLimitGroup.ContentIfAnyMatch") ? Any:0u) |
        (flag("BuildLimitGroup.NotBuildableIfQueueMatch") ? Queue:0u);
    const int ceiling=(std::max)(0,Number(cfg.Read("BuildLimitGroup.ExtraLimit.MaxNum"),0));
    Group group{product,Factor(type),ceiling,uint32_t(state.terms.size()),0,0,flags};
    std::set<int> listed;
    for (size_t i=0;i<members.size();++i)
        if (members[i]<0 || limits[shared ? 0:i]<0 || !listed.insert(members[i]).second) return;
    for (size_t i=0;i<members.size();++i) {
        const int slot=members[i];
        const auto* member=Resolve(slot);
        const int weight=Factor(member);
        state.terms.push_back({slot,weight,limits[shared ? 0:i]});
        // Shared quotas count a deployed pair once, even if both forms
        // occur in the list. Explicit entries keep their individual weights.
        if (shared) if (auto* alt=Alternate(member)) {
            const int key=Key::From(*alt).UnscoredIndex();
            if (Resolve(key)==alt && listed.insert(key).second)
                state.terms.push_back({key,weight,limits.front()});
        }
    }
    group.members=uint32_t(state.terms.size())-group.first;
    const auto extras=List(cfg.Read("BuildLimitGroup.ExtraLimit.Types"),find);
    const auto increments=List(cfg.Read("BuildLimitGroup.ExtraLimit.Nums"),number);
    const auto caps=List(cfg.Read("BuildLimitGroup.ExtraLimit.MaxCount"),number);
    for (size_t i=0;i<extras.size() && i<increments.size();++i) {
        if (extras[i]<0 || increments[i]<=0) continue;
        state.terms.push_back({extras[i],increments[i],i<caps.size() ? (std::max)(0,caps[i]):0});
        ++group.extras;
    }
    state.groups.push_back(group);
}

struct Query { const HouseClass& owner; bool shared; int product=-1, excluded=0; };
int64_t Amount(const HouseClass& owner,Type type,bool queue)
{
    const auto key=Key::From(*type);
    const auto* building=key.category==RTTI_BUILDINGTYPE ? static_cast<const BuildingTypeClass*>(type) : nullptr;
    const bool upgrade=building && (*building->PowersUpBuilding || RuleViews::ExtendedUpgrade(building->Name()));
    int64_t total=upgrade ? int64_t(BuildingIndex::UpgradeCount(&owner,key.id)) : YR::Common::Owned(owner,key);
    if (building) total+=Counters::VirtualCount(owner,key.id);
    if (auto* jet=AirportExit::Proxy(type)) total+=YR::Common::Owned(owner,{RTTI_UNITTYPE,jet->HeapID});
    if (queue) {
        auto* f=owner.Fetch_Factory(Airport::Kind(*type),type->Naval,building ? building->BuildCat : 0);
        if (f) {
            total+=f->Total(type);
            const auto* obj=f->Get_Object();
            if (!upgrade && obj && obj->TClass==type && obj->House==&owner && obj->CountedAsOwned &&
                !type->DontScore && !type->IsInsignificant) --total;
        }
        total+=Lines::Reserved(const_cast<HouseClass&>(owner),*type,true);
        if (building && UpgradeWork::DefenseProduct(owner)==type) ++total;
    }
    return total;
}

int32_t __cdecl Count(void* raw,int32_t slot,int32_t queued,int32_t extra)
{
    const auto& q=*static_cast<const Query*>(raw);
    const auto* t=Resolve(slot);
    if (!t) return -1;
    auto total=Amount(q.owner,t,queued!=0);
    if (queued && !extra && slot==q.product) total=(std::max)(int64_t(0),total-q.excluded);
    if (!q.shared && !extra)
        if (auto* alt=Alternate(t)) total+=Amount(q.owner,alt,queued!=0);
    return int32_t((std::min)(total,int64_t(INT_MAX)));
}
}

bool Available() { return Api() && Banners::Available(); }
void Clear() { state=State{}; }
void Begin(CCINIClass* map,NativeSave::PolicyBlock* snapshot)
{
    Clear();
    if (snapshot) {
        state.groups=std::move(snapshot->limitGroups);
        state.terms=std::move(snapshot->limitTerms);
    } else {
        state.reading=true;
        state.map=map;
    }
}
void Register(const TechnoTypeClass& type,int slot)
{
    if (!state.reading) return;
    const auto* p=B2::Build();
    if (p && p->has_limit && p->limit) {
        ConfigView view(state.map,nullptr);
        int32_t present=-1;
        if (p->has_limit(&view,type.Name(),&present)==1 && unsigned(present)<=1) {
            if (present) state.products.emplace_back(slot,true);
            return;
        }
    }
    if (!Settings{type.Name()}.Read("BuildLimitGroup.Types").empty()) state.products.emplace_back(slot,false);
}

uint64_t Finalize()
{
    if (!state.products.empty()) {
        Names names;
        names.reserve(TechnoTypes.Count());
        for (int i=0;i<TechnoTypes.Count();++i) {
            if (const auto* t=TechnoTypes[i]) {
                const int slot=Key::From(*t).UnscoredIndex();
                if (Resolve(slot)==t) names.emplace_back(Fold(t->Name()),slot);
            }
        }
        std::sort(names.begin(),names.end());
        std::sort(state.products.begin(),state.products.end());
        for (const auto& [slot,supplied]:state.products) Compile(slot,names,supplied);
        decltype(state.products){}.swap(state.products);
    }
    if (state.map) state.map->Reset();
    if (RuleINI) RuleINI->Reset();
    state.map=nullptr;
    state.reading=false;
    if (state.groups.empty()) return 0;
    state.lookup.assign(size_t(state.groups.back().product)+1,-1);
    uint64_t hash=14695981039346656037ull;
    const auto word=[&](uint32_t n) {
        for (unsigned i=0;i<32;i+=8) hash=(hash^uint8_t(n>>i))*1099511628211ull;
    };
    word(uint32_t(state.groups.size()));
    int index=0;
    for (const auto& g:state.groups) {
        state.lookup[g.product]=index++;
        word(g.product); word(g.factor); word(g.ceiling); word(g.members); word(g.extras); word(g.flags);
    }
    for (const auto& t:state.terms) { word(t.slot); word(t.weight); word(t.limit); }
    return hash;
}
void Measure(NativeSave::PolicyHeader& h)
{
    h.limitGroups=uint32_t(state.groups.size());
    h.limitTerms=uint32_t(state.terms.size());
}
void Capture(NativeSave::PolicyBlock& dest)
{
    dest.limitGroups=state.groups;
    dest.limitTerms=state.terms;
    Measure(dest.header);
}

void Reconcile(HouseClass& owner)
{
    if (state.groups.empty() || !TechnoPolicy::Authorized()) return;
    const auto* api=Api();
    if (!api) return;
    using Orders=YR::Common::Production::Engine::Orders;
    // On a buildability change, in stable group order. The policy asks
    // whether one MORE item fits. Discount the last existing reservation
    // before asking so a queue exactly at its cap is left untouched.
    for (const auto& g:state.groups) {
        auto* type=Resolve(g.product);
        if (!type) continue;
        const auto cat=type->Fetch_RTTI()==RTTI_BUILDINGTYPE ? static_cast<const BuildingTypeClass*>(type)->BuildCat : 0;
        auto* f=owner.Fetch_Factory(Airport::Kind(*type),type->Naval,cat);
        const int native=f ? ProductionIndex::Waiting(*f,type) : 0;
        if (!native && !Lines::HasOrder(owner,*type)) continue;
        const auto* terms=state.terms.data()+g.first;
        auto excess=[&](int excluded) {
            Query query{owner,bool(g.flags&Shared),g.product,excluded};
            return api->blocked(&query,Count,terms,g.members,terms+g.members,g.extras,g.product,g.factor,
                query.shared,!!(g.flags&Any),!!(g.flags&Queue),g.ceiling)==1;
        };
        if (!excess(1)) continue;
        const int available=native+Lines::Reserved(owner,*type,true);
        if (available<=0) continue;
        int lo=1,hi=available;
        if (!(g.flags&Queue)) lo=hi;
        while (lo<hi) {
            const int mid=lo+(hi-lo)/2;
            if (excess(mid+1)) lo=mid+1;
            else hi=mid;
        }
        int trim=lo-Lines::TrimWaiting(owner,*type,lo);
        if (trim<=0 || !native) continue;
        if (trim>=native) Orders::RemoveMatching(*f,*type,true);
        else {
            int count=0;
            while (Orders::Queued(*f,count)) ++count;
            for (int i=count-1;i>=0 && trim;--i)
                if (Orders::Queued(*f,i)==type && Orders::Remove(*f,i,*type).Removed) --trim;
        }
    }
}
bool Blocked(const HouseClass& owner,const TechnoTypeClass& type,bool includeQueue)
{
    if (state.lookup.empty()) return false;
    const int key=Key::From(type).UnscoredIndex();
    if (unsigned(key)>=state.lookup.size()) return false;
    const int id=state.lookup[key];
    if (id<0 || !TechnoPolicy::Authorized() || Resolve(key)!=&type) return false;
    const auto& g=state.groups[id];
    auto* terms=state.terms.data()+g.first;
    Query query{owner,bool(g.flags&Shared)};
    return Api()->blocked(&query,Count,terms,g.members,terms+g.members,g.extras,key,g.factor,
        query.shared,!!(g.flags&Any),includeQueue && (g.flags&Queue),g.ceiling)==1;
}
}
