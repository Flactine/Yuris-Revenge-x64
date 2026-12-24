// SPDX-License-Identifier: GPL-3.0-or-later
// Included once in rules_session.cpp.
#include "shields.h"
#include "battle_visuals.h"
#include "scenario.h"
#include "yrpp_b_api.h"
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
    int carrierId{}; // session-local validity check only, never serialized
    YR_ShieldRuleV1 rule{};
    YR_HealthBarStyleV1 bar{};
    int armor=-1;
    const int* inherited=nullptr;
    int Armor() const noexcept { return inherited && *inherited>=0 ? *inherited : armor; }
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
struct Policy {
    Filter pierce,shatter;
    int32_t cookie{};
    bool supplied{},fracture{};
    int Resolve(const char* shield) const {
        if (supplied) {
            const auto* p=Policies::Tail<PH_ShieldPlansV1>(YR_SHIELD_POLICY_SERVICE);
            const int result=p && p->impact ? p->impact(cookie,shield) : -1;
            return unsigned(result)<=PH_SHIELD_BREAK ? result : PH_SHIELD_COVER;
        }
        if (pierce.Applies(shield)) return PH_SHIELD_PIERCE;
        return shatter.Applies(shield) ? PH_SHIELD_BREAK : PH_SHIELD_COVER;
    }
};
// Only requested names have storage. Map nodes stay stable even when
// the source type binds after a type that consumes its shield profile.
std::map<std::string,int,CaseLess> requestedArmor;
std::map<std::string,Policy,CaseLess> overrides;
bool OfflineShield(const TechnoClass& unit,const Profile& p) {
    return p.powered && (unit.Deactivated || unit.IsUnderEMP() ||
        (unit.House && unit.House->Power<unit.House->Drain) ||
        (unit.Fetch_RTTI()==RTTI_BUILDING && !unit.IsPowerOnline()));
}
std::unordered_map<int,Profile> profiles;
// Only native profile keys are written to ShieldProfile. A provider
// resolves its saved name again after the current bind pass.
std::map<std::string,int,CaseLess> namedProfiles;
bool reading{},haveBreaks{};
int Key(const TechnoTypeClass& t) {
    return 1+int(t.Fetch_RTTI())+256*int(t.Fetch_Heap_ID());
}
const auto* Api() {
    const auto* p=Lookup<YR_ShieldPolicyV1>(YR_SHIELD_POLICY_SERVICE,1);
    return p && p->begin && p->bind ? p : nullptr;
}
const Profile* Find(int id) {
    const auto it=profiles.find(id);
    if (it==profiles.end() || id<=0) return nullptr;
    // A type can leave a registry and its old slot can be reused in
    // the same rules session. Check only the originating type's slot.
    const int index=(id-1)/256;
    auto current=[&](const auto& types) {
        return index<types.Count() && types[index] && types[index]->Fetch_ID()==it->second.carrierId;
    };
    bool valid=false;
    switch ((id-1)%256) {
        case RTTI_UNITTYPE: valid=current(UnitTypes); break;
        case RTTI_INFANTRYTYPE: valid=current(InfantryTypes); break;
        case RTTI_BUILDINGTYPE: valid=current(BuildingTypes); break;
        case RTTI_AIRCRAFTTYPE: valid=current(AircraftTypes); break;
    }
    return valid ? &it->second : nullptr;
}
int Effective(const TechnoClass& u,int key,bool* rebound=nullptr) {
    // Nested inspection by a damage/recovery callback must observe the
    // committed state without a second provider dispatch.
    if (Battle::InCallback()) return u.ShieldProfile ? u.ShieldProfile : key;
    if (!Battle::Enabled(YR_B_SHIELD_PROFILE)) return key;
    const auto* base=Find(key);
    const auto choice=Battle::ShieldBinding(u,base ? base->rule.name : nullptr);
    if (choice.value==YR_B_SHIELD_REMOVE) return 0;
    if (!choice.value || !choice.shield_name) return key;
    const auto it=namedProfiles.find(choice.shield_name);
    if (it==namedProfiles.end()) return key;
    const auto* p=Find(it->second);
    if (!p || _stricmp(p->rule.name,choice.shield_name)) return key;
    if (rebound) *rebound=choice.value==YR_B_SHIELD_REBIND;
    return it->second;
}
bool Bound(const TechnoClass& u,int key,const Profile* p,bool rebound) {
    if (!p || unsigned(u.ShieldPoints)>unsigned(p->rule.maximum) || u.ShieldDue<0) return false;
    if (u.ShieldProfile==key || rebound) return true;
    const auto* prior=Find(u.ShieldProfile);
    return prior && !_stricmp(prior->rule.name,p->rule.name);
}
const Profile* Update(TechnoClass& u,int key,bool rebound=false) {
    const auto* p=Find(key);
    if (u.ShieldProfile!=key) {
        const bool same=Bound(u,key,p,rebound);
        u.ShieldProfile=key;
        if (same) return p;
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
void RequireArmor(const char* name) {
    if (reading && name && *name && strnlen(name,128)<128) requestedArmor.try_emplace(name,-1);
}
void Clear() {
    namedProfiles.clear();
    overrides.clear();
    profiles.clear();
    requestedArmor.clear();
    enabled=reading=haveBreaks=false;
    if (auto* p=Api()) p->begin(nullptr,nullptr);
}
void Begin(const YR_SidebarConfigV2& cfg,YR_ListEntriesV1 values) {
    namedProfiles.clear();
    overrides.clear();
    profiles.clear();
    requestedArmor.clear();
    enabled=haveBreaks=false;
    auto* p=Api();
    reading=p && p->begin(&cfg,values);
}
void Warhead(const YR_SidebarConfigV2& cfg,const char* name) {
    if (!enabled || !cfg.read || !name) return;
    Policy policy;
    const auto* p=Policies::Tail<PH_ShieldPlansV1>(YR_SHIELD_POLICY_SERVICE);
    if (p && p->warhead && p->impact && p->warhead(&cfg,name,&policy.cookie)==1) {
        policy.supplied=true;
        if (const auto* plan=Policies::Tail<PH_ShieldBreakPlansV1>(YR_SHIELD_POLICY_SERVICE);
            plan && plan->fracture) {
            ReadOnlyScope guard;
            policy.fracture=plan->fracture(PH_SHIELD_PROBE,name,nullptr,nullptr,0)==1;
            haveBreaks|=policy.fracture;
        }
        overrides.insert_or_assign(name,std::move(policy));
        return;
    }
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
    else if (auto i=overrides.find(name);i!=overrides.end()) overrides.erase(i);
}
void Bind(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& t) {
    if (!reading) return;
    if (!requestedArmor.empty()) {
        const auto slot=requestedArmor.find(t.Name());
        if (slot!=requestedArmor.end()) slot->second=int(t.Armor);
    }
    auto* p=Api();
    Profile data{};
    auto& r=data.rule;
    if (!p || !p->bind(&cfg,t.Name(),&r) || !r.name[0] || !memchr(r.name,0,sizeof r.name) ||
        r.maximum<=0 || unsigned(r.initial)>unsigned(r.maximum) || r.heal<0 || r.respawn<0 ||
        unsigned(r.pass)>1000 || unsigned(r.absorb)>1000 || r.offset < -128 || r.offset>128) return;
    if (const auto* v=RuleViews::Defense(r.name)) {
        const auto& d=v->bind_defense;
        data.powered=d.powered!=0;
        bool inherit=d.inherit_armor_from_techno!=0;
        if (const auto* carrier=Policies::Tail<PH_ShieldCarrierV1>(YR_SHIELD_POLICY_SERVICE);
            carrier && carrier->inherit) {
            const int choice=carrier->inherit(r.name,t.Name(),int(inherit));
            if (choice==0 || choice==1) inherit=choice!=0;
        }
        // A named source can bind later. Profile::Armor keeps it ahead of this fallback.
        if (!inherit && *d.armor && memchr(d.armor,0,sizeof d.armor))
            data.armor=int(Armor_From_Name(d.armor));
        if ((d.present&32) && *d.inherit_from && memchr(d.inherit_from,0,sizeof d.inherit_from)) {
            const auto slot=requestedArmor.find(d.inherit_from);
            if (slot!=requestedArmor.end()) data.inherited=&slot->second;
        }
    }
    const auto* bars=Lookup<YR_HealthBarV1>(YR_HEALTH_BAR_SERVICE,1);
    if (bars && bars->struct_size>=sizeof(YR_ShieldStylesV1)) {
        const auto* ext=reinterpret_cast<const YR_ShieldStylesV1*>(bars);
        auto& b=data.bar;
        if (!ext->shield || !ext->shield(&cfg,t.Name(),r.name,&b) || b.length<2 || b.length>62 ||
            unsigned(b.rows)>5 || !memchr(b.board,0,sizeof b.board)) b={};
    }
    data.carrierId=t.Fetch_ID();
    profiles.insert_or_assign(Key(t),data);
    auto [it,added]=namedProfiles.try_emplace(r.name,Key(t));
    if (!added) {
        const auto* old=Find(it->second);
        if (!old || _stricmp(old->rule.name,r.name)) it->second=Key(t);
    }
    enabled=true;
}
void Convert(const TechnoClass& source,TechnoClass& result,const TechnoTypeClass& previous) {
    if (!RulesActive() || !result.Techno_Type_Class()) return;
    const int before=Battle::Enabled(YR_B_SHIELD_PROFILE) ? source.ShieldProfile : Key(previous);
    const int after=Effective(result,Key(*result.Techno_Type_Class()));
    const auto* old=Find(before);
    const auto* next=Find(after);
    if (!old || !next || source.ShieldProfile!=before) return;
    const int hp=ConvertPoints(source.ShieldPoints,old->rule.maximum,next->rule.maximum);
    const int due=source.ShieldDue;
    result.ShieldProfile=after;
    result.ShieldPoints=hp;
    Schedule(next->rule,Frame,hp,result.ShieldDue);
    if (result.ShieldDue && due && ! _stricmp(old->rule.name,next->rule.name))
        result.ShieldDue=due;
}
static void Commit(TechnoClass& u,const WarheadTypeClass* wh,int raw,int distance,int hp,int due,int& hit,bool fracture=false) {
    const int old=u.ShieldPoints,oldDue=u.ShieldDue;
    const auto kind=wh ? YR_B_SHIELD_HIT : YR_B_SHIELD_RECOVER;
    if (!fracture && Battle::Enabled(YR_B_SHIELD_PLAN))
        Battle::ShieldPlan(kind,u,wh,raw,distance,hp,due,hit);
    u.ShieldPoints=hp;
    u.ShieldDue=due;
    if ((old!=hp || oldDue!=due) && Battle::Enabled(YR_B_SHIELD_COMMITTED))
        Battle::ShieldCommitted(kind,u,wh,raw,distance,old,oldDue,hit);
}
// Bind the probe to the existing warhead record. No DLL calls for unrelated
// blasts, no extra target collection, and no retained callback across games.
bool ProbesBreak(const WarheadTypeClass& wh) {
    if (!enabled || !haveBreaks || !RulesActive() || ReadOnlyScope::Active()) return false;
    const auto it=overrides.find(wh.Name());
    return it!=overrides.end() && it->second.fracture;
}
static bool BreakChoice(int stage,const WarheadTypeClass* wh,const Profile& p,char (&weapon)[128]) {
    if (!RulesActive() || ReadOnlyScope::Active()) return false;
    const auto* plan=Policies::Tail<PH_ShieldBreakPlansV1>(YR_SHIELD_POLICY_SERVICE);
    if (!plan || !plan->fracture) return false;
    PH_ShieldBreakV1 out{};
    ReadOnlyScope guard;
    if (plan->fracture(stage,wh ? wh->Name() : nullptr,p.rule.name,&out,sizeof(out))!=1 ||
        !memchr(out.weapon,0,sizeof(out.weapon))) return false;
    memcpy(weapon,out.weapon,sizeof(weapon));
    return true;
}
int BreakArt(const TechnoClass& u,const WarheadTypeClass* wh) {
    if (!Scen || !RulesActive() || ReadOnlyScope::Active()) return -1;
    const auto* art=Policies::Tail<PH_ShieldArtV1>(YR_SHIELD_POLICY_SERVICE);
    if (!art || !art->break_art) return -1;
    const auto* profile=Find(u.ShieldProfile);
    if (!profile) return -1;
    const char* const* names=nullptr;
    uint32_t count=0;
    int indices[256];
    const auto epoch=GameModule().ServiceRevision();
    {
        ReadOnlyScope guard;
        try {
            if (art->break_art(wh ? wh->Name() : nullptr,profile->rule.name,&names,&count)!=1 ||
                epoch!=GameModule().ServiceRevision() || !names || !count || count>256) return -1;
        } catch (...) { return -1; }
        // Only on a committed break. Validate every weighted choice before
        // consuming sync RNG. Use the existing per-scenario animation index.
        for (uint32_t i=0;i<count;++i) {
            const auto* name=names[i];
            if (!name || !*name || !memchr(name,0,128)) return -1;
            indices[i]=Battle::TileAnimation(-1,name);
            if (indices[i]<0) return -1;
        }
    }
    return indices[count==1 ? 0 : Scen->RandomNumber(0,int(count)-1)];
}
void BrokenWeapon(const TechnoClass& u,const WarheadTypeClass* wh,char (&weapon)[128]) {
    if (const auto* p=Find(u.ShieldProfile)) BreakChoice(PH_SHIELD_BROKEN,wh,*p,weapon);
}
bool DetonationBreak(TechnoClass& u,TechnoClass*& source,const WarheadTypeClass& wh,int raw,int distance) {
    if (!enabled || !RulesActive() || !u.IsActive || u.IsInLimbo || u.Strength<=0 ||
        u.DestructionSettled || !u.TClass || ReadOnlyScope::Active()) return false;
    bool rebound=false;
    const int key=Effective(u,Key(*u.TClass),&rebound);
    const auto* p=Find(key);
    if (!p || OfflineShield(u,*p)) return false;
    const int old=Bound(u,key,p,rebound) ? u.ShieldPoints : p->rule.initial;
    char weapon[128]{};
    if (old<=0 || !BreakChoice(PH_SHIELD_DETONATE,&wh,*p,weapon)) return false;
    Update(u,key,rebound);
    int due=0,hit=0;
    Schedule(p->rule,Frame,0,due);
    Commit(u,&wh,raw,distance,0,due,hit,true);
    if (old>u.ShieldPoints && Battle::Enabled(YR_B_SETTLED))
        Battle::Settled::Change(YR_B_SETTLED_SHIELD,old,u.ShieldPoints,wh.Fetch_ID(),u.House,u,source);
    if (u.ShieldPoints) return false;
    FinishBreak(u,source,&wh,weapon);
    return true;
}
void Tick(TechnoClass& u) {
#ifdef YR_ECS_SHIELD_PROBE
    YR::ECS::Probe::Call observation(u, false);
#endif
    if (u.IsInLimbo || u.Strength<=0 || !RulesActive()) return;
    const auto* t=u.Techno_Type_Class();
    if (!t) return;
    bool rebound=false;
    const int key=Effective(u,Key(*t),&rebound);
    // Without a selector, no lookup is needed on an unchanged type
    // until its next timer. Presentation never calls Update.
    if (u.ShieldProfile==key && (!u.ShieldDue || u.ShieldDue>Frame)) return;
    if (auto* p=Update(u,key,rebound);p && u.ShieldDue>0 && u.ShieldDue<=Frame && !OfflineShield(u,*p)) {
        int hp=u.ShieldPoints,due=u.ShieldDue,hull=0;
        Recover(p->rule,Frame,hp,due);
        Commit(u,nullptr,0,0,hp,due,hull);
    }
}
bool Damage(TechnoClass& u,int& hit,int raw,int distance,const WarheadTypeClass* warhead) {
#ifdef YR_ECS_SHIELD_PROBE
    YR::ECS::Probe::Call observation(u, true);
#endif
    if (!RulesActive() || !u.Techno_Type_Class()) return false;
    bool rebound=false;
    const int key=Effective(u,Key(*u.Techno_Type_Class()),&rebound);
    const auto* p=Update(u,key,rebound);
    if (!p || !u.ShieldPoints || !warhead || OfflineShield(u,*p)) return false;
    bool shatter=false;
    if (!overrides.empty()) {
        const auto it=overrides.find(warhead->Name());
        if (it!=overrides.end()) {
            const int mode=it->second.Resolve(p->rule.name);
            if (mode==PH_SHIELD_PIERCE) return false;
            shatter=mode==PH_SHIELD_BREAK;
        }
    }
    if (Battle::Enabled(YR_B_SHIELD_COVER) && !Battle::ShieldCover(u,*warhead)) return false;
    const int old=u.ShieldPoints;
    int hp=old,due=u.ShieldDue;
    if (shatter) hp=0;
    else {
        const int armor=p->Armor();
        const int shield=armor<0 ? hit : Modify_Damage(raw,warhead,static_cast<ArmorType>(armor),distance);
        hit=AbsorbArmor(p->rule,hp,hit,shield);
    }
    if (old!=hp && (!hp || p->rule.restart || !due)) Schedule(p->rule,Frame,hp,due);
    Commit(u,warhead,raw,distance,hp,due,hit);
    return old>0 && !u.ShieldPoints;
}
bool TargetArmor(const TechnoClass& u,const WarheadTypeClass& wh,int& armor) {
    if (!enabled || !RulesActive() || !u.Techno_Type_Class()) return false;
    bool rebound=false;
    const int key=Effective(u,Key(*u.Techno_Type_Class()),&rebound);
    const auto* p=Find(key);
    if (!p || OfflineShield(u,*p) || (Bound(u,key,p,rebound) ? u.ShieldPoints : p->rule.initial)<=0) return false;
    if (!overrides.empty()) {
        const auto it=overrides.find(wh.Name());
        if (it!=overrides.end() && it->second.Resolve(p->rule.name)==PH_SHIELD_PIERCE) return false;
    }
    if (Battle::Enabled(YR_B_SHIELD_COVER) && !Battle::ShieldCover(u,wh)) return false;
    if (const int active=p->Armor(); active>=0) armor=active;
    return true;
}
bool Inspect(const TechnoClass& u,const WarheadTypeClass* wh,YR_BShieldV1& out) {
    const auto* t=u.Techno_Type_Class();
    if (!t || !enabled || !RulesActive() || out.struct_size<sizeof(out)) return false;
    bool rebound=false;
    const int key=Effective(u,Key(*t),&rebound);
    const auto* p=Find(key);
    if (!p) return false;
    const auto& r=p->rule;
    const bool bound=Bound(u,key,p,rebound);
    const int armor=p->Armor();
    YR_BShieldV1 info{sizeof(info),bound ? u.ShieldPoints : r.initial,r.maximum,r.initial,
        bound ? u.ShieldDue : 0,armor<0 ? int(t->Armor) : armor,p->powered,OfflineShield(u,*p),
        r.absorb,r.pass,r.discard,r.restart,r.heal,r.interval,r.respawn,r.delay};
    info.initialized=bound;
    strcpy_s(info.name,r.name);
    if (wh && !overrides.empty()) {
        const auto it=overrides.find(wh->Name());
        if (it!=overrides.end()) {
            const int mode=it->second.Resolve(r.name);
            info.pierced=mode==PH_SHIELD_PIERCE;
            info.shatter=mode==PH_SHIELD_BREAK;
        }
    }
    out=info;
    return true;
}
bool Read(const TechnoClass& u,Sample& out) {
    if (!RulesActive() || !u.Techno_Type_Class()) return false;
    bool rebound=false;
    const int key=Effective(u,Key(*u.Techno_Type_Class()),&rebound);
    auto* p=Find(key);
    if (!p || OfflineShield(u,*p)) return false;
    out={Bound(u,key,p,rebound) ? u.ShieldPoints : p->rule.initial,p->rule.maximum,p->rule.offset,p->bar};
    return out.points>0 && out.points<=out.maximum;
}
}
