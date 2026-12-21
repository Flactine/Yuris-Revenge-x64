// SPDX-License-Identifier: GPL-3.0-or-later
// Included once in rules_session.cpp.
#include "shields.h"
#include "combat.h"
#include "weapon.h"
#include "warhead.h"
#include <map>
#include <string>
#include <set>
#ifdef YR_ECS_SHIELD_PROBE
#include "game/ecs/shield_probe.h"
#endif
namespace GameExtensions::Shield {
namespace {
struct Profile {
    YR_ShieldRuleV1 rule{};
    YR_HealthBarStyleV1 bar{};
    int armor=-1;
    bool powered{};
};
struct CaseLess {
    using is_transparent=void;
    bool operator()(const std::string& a,const std::string& b) const { return _stricmp(a.c_str(),b.c_str())<0; }
    bool operator()(const char* a,const std::string& b) const { return _stricmp(a,b.c_str())<0; }
    bool operator()(const std::string& a,const char* b) const { return _stricmp(a.c_str(),b)<0; }
};
struct Filter {
    bool enabled{};
    std::set<std::string,CaseLess> types;
    bool Applies(const char* name) const {return enabled && (types.empty() || types.contains(name));}
};
struct Policy { Filter pierce,shatter; };
std::map<std::string,Policy,CaseLess> overrides;
bool OfflineShield(const TechnoClass& unit,const Profile& p) {
    return p.powered && (unit.Deactivated || unit.IsUnderEMP() ||
        (unit.House && unit.House->Power<unit.House->Drain) ||
        (unit.Fetch_RTTI()==RTTI_BUILDING && !unit.IsPowerOnline()));
}
std::unordered_map<int,Profile> profiles;
bool reading{};
int Key(const TechnoTypeClass& t) {
    return 1+int(t.Fetch_RTTI())+256*int(t.Fetch_Heap_ID());
}
const auto* Api() {
    const auto* p=Lookup<YR_ShieldPolicyV1>(YR_SHIELD_POLICY_SERVICE,1);
    return p && p->begin && p->bind ? p : nullptr;
}
const Profile* Find(int id) {
    const auto it=profiles.find(id);
    return it==profiles.end() ? nullptr : &it->second;
}
const Profile* Update(TechnoClass& u,int key) {
    const auto* p=Find(key);
    if (u.ShieldProfile!=key) {
        u.ShieldProfile=key;
        u.ShieldPoints=0;
        u.ShieldDue=0;
        if (p) {
            u.ShieldPoints=p->rule.initial;
            Schedule(p->rule,Frame,u.ShieldPoints,u.ShieldDue);
        }
    }
    return p;
}
}
bool enabled{};
void Clear() {
    overrides.clear();
    profiles.clear();
    enabled=reading=false;
    if (auto* p=Api()) p->begin(nullptr,nullptr);
}
void Begin(const YR_SidebarConfigV2& cfg,YR_ListEntriesV1 values) {
    overrides.clear();
    profiles.clear();
    enabled=false;
    auto* p=Api();
    reading=p && p->begin(&cfg,values);
}
void Warhead(const YR_SidebarConfigV2& cfg,const char* name) {
    if (!enabled || !cfg.read || !name) return;
    Policy policy;
    char buffer[1024]{};
    const auto read=[&](const char* key) {
        return cfg.read(cfg.context,YR_INI_MAP,name,key,buffer,sizeof(buffer)) ||
            cfg.read(cfg.context,YR_INI_RULES,name,key,buffer,sizeof(buffer));
    };
    const auto load=[&](Filter& f,const char* key,const char* types) {
        f.enabled=read(key) && *buffer && std::strchr("1yYtT",*buffer);
        if (!f.enabled || !read(types)) return;
        // Parse once per configured warhead. No string list walk on hit.
        char* context{};
        for (auto* id=strtok_s(buffer,", \t",&context);id;id=strtok_s(nullptr,", \t",&context))
            if (_stricmp(id,"none")) f.types.emplace(id);
    };
    load(policy.pierce,"Shield.Penetrate","Shield.Penetrate.Types");
    load(policy.shatter,"Shield.Break","Shield.Break.Types");
    if (policy.pierce.enabled || policy.shatter.enabled) overrides.insert_or_assign(name,std::move(policy));
}
void Bind(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& t) {
    if (!reading) return;
    auto* p=Api();
    Profile data{};
    auto& r=data.rule;
    if (!p || !p->bind(&cfg,t.Name(),&r) || !r.name[0] || !memchr(r.name,0,sizeof r.name) ||
        r.maximum<=0 || unsigned(r.initial)>unsigned(r.maximum) || r.heal<0 || r.respawn<0 ||
        unsigned(r.pass)>1000 || unsigned(r.absorb)>1000 || r.offset < -128 || r.offset>128) return;
    if (const auto* v=RuleViews::Defense(r.name)) {
        const auto& d=v->bind_defense;
        data.powered=d.powered!=0;
        if (!d.inherit_armor_from_techno && *d.armor) data.armor=int(Armor_From_Name(d.armor));
    }
    const auto* bars=Lookup<YR_HealthBarV1>(YR_HEALTH_BAR_SERVICE,1);
    if (bars && bars->struct_size>=sizeof(YR_ShieldStylesV1)) {
        const auto* ext=reinterpret_cast<const YR_ShieldStylesV1*>(bars);
        auto& b=data.bar;
        if (!ext->shield || !ext->shield(&cfg,t.Name(),r.name,&b) || b.length<2 || b.length>62 ||
            unsigned(b.rows)>5 || !memchr(b.board,0,sizeof b.board)) b={};
    }
    profiles.insert_or_assign(Key(t),data);
    enabled=true;
}
void Tick(TechnoClass& u) {
#ifdef YR_ECS_SHIELD_PROBE
    YR::ECS::Probe::Call observation(u, false);
#endif
    if (u.IsInLimbo || u.Strength<=0 || !RulesActive()) return;
    const auto* t=u.Techno_Type_Class();
    if (!t) return;
    const int key=Key(*t);
    // Same type and no pending timer costs no hash lookup. Rebind on type
    // change, including conversion to an unshielded type. Never mutate on draw.
    if (u.ShieldProfile==key && (!u.ShieldDue || u.ShieldDue>Frame)) return;
    if (auto* p=Update(u,key);p && !OfflineShield(u,*p)) Recover(p->rule,Frame,u.ShieldPoints,u.ShieldDue);
}
bool Damage(TechnoClass& u,int& hit,int raw,int distance,const WarheadTypeClass* warhead) {
#ifdef YR_ECS_SHIELD_PROBE
    YR::ECS::Probe::Call observation(u, true);
#endif
    if (!RulesActive() || !u.Techno_Type_Class()) return false;
    const auto* p=Update(u,Key(*u.Techno_Type_Class()));
    if (!p || !u.ShieldPoints || !warhead || OfflineShield(u,*p)) return false;
    if (!overrides.empty()) {
        const auto it=overrides.find(warhead->Name());
        if (it!=overrides.end()) {
            if (it->second.pierce.Applies(p->rule.name)) return false;
            if (it->second.shatter.Applies(p->rule.name)) {
                u.ShieldPoints=0;
                Schedule(p->rule,Frame,0,u.ShieldDue);
                return true;
            }
        }
    }
    const int old=u.ShieldPoints;
    const int shield=p->armor<0 ? hit : Modify_Damage(raw,warhead,static_cast<ArmorType>(p->armor),distance);
    hit=AbsorbArmor(p->rule,u.ShieldPoints,hit,shield);
    if (old!=u.ShieldPoints && (!u.ShieldPoints || p->rule.restart || !u.ShieldDue))
        Schedule(p->rule,Frame,u.ShieldPoints,u.ShieldDue);
    return old>0 && !u.ShieldPoints;
}
bool Read(const TechnoClass& u,Sample& out) {
    if (!RulesActive() || !u.Techno_Type_Class()) return false;
    const int key=Key(*u.Techno_Type_Class());
    auto* p=Find(key);
    if (!p || OfflineShield(u,*p)) return false;
    out={u.ShieldProfile==key ? u.ShieldPoints : p->rule.initial,p->rule.maximum,p->rule.offset,p->bar};
    return out.points>0 && out.points<=out.maximum;
}
}
