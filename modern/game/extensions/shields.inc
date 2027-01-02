// SPDX-License-Identifier: GPL-3.0-or-later
// Included once in rules_session.cpp.
#include "shields.h"
#include "game/common_counts.h"
#include "game/ecs/type_components.h"
#include "tag.h"
#include "unit.h"
#include "unittype.h"
#include "map_events.h"
#include "yrpp_a_loss.h"
#include "revent.h"
#include "vox.h"
#include "yrpp_b_native.h"
#include "shield_visuals.h"
#include "game/ares_ui.h"
#include "shapeset.h"
#include "game/engine_combat.h"
#include <deque>
#include "parasite.h"
#include <array>
#include "game/attached_visual.h"
#include "battle_visuals.h"
#include "scenario.h"
#include "yrpp_b_api.h"
#include "combat.h"
#include "weapon.h"
#include "anim.h"
#include "animtype.h"
#include "warhead.h"
#include <map>
#include <string>
#include <set>
#include <vector>
#ifdef YR_ECS_SHIELD_PROBE
#include "game/ecs/shield_probe.h"
#endif
namespace GameExtensions::Shield {
namespace {
// Stable, case-insensitive identifiers for dynamic rules. Collision is
// rejected at registration; no order-dependent array index enters a save.
unsigned RuleKey(const char* s) {
    unsigned h=2166136261U;
    while (*s) {
        unsigned c=static_cast<unsigned char>(*s++);
        if (c>='a' && c<='z') c-='a'-'A';
        h=(h^c)*16777619U;
    }
    return (h & 0x7fffffffU) | 1u;
}
struct Profile {
    ShieldTypeClass type{};
    void BindType() {
        const bool legacy=!full.rule.maximum;
        const auto& h=full.heal;
        const auto& r=full.respawn;
        type={rule.maximum,legacy ? double(rule.heal) : h.amount, legacy ? double(rule.respawn) : r.amount,
            legacy ? rule.interval : h.rate,legacy ? rule.delay : r.rate,
            legacy ? 0 : h.delay,legacy ? 0 : r.delay,
            bool(legacy ? rule.restart : h.restart),!legacy && r.restart,
            powered,full.enabled_by.count!=0,rule.discard!=0,legacy};
    }
    int carrierId{},definition{};
    YR_ShieldRuleV1 rule{};
    YR_HealthBarStyleV1 bar{};
    int armor=-1;
    const int* inherited=nullptr;
    bool powered{},critImmune{},inherit{},hasIdle{};
    PH_ShieldIdleV1 idle{};
    mutable int idleTypes[6]{-2,-2,-2,-2,-2,-2};
    mutable bool detachOnCloak[6]{};
    PH_ShieldTypeV1 full{};
    bool Inherit(const TechnoTypeClass& carrier) const noexcept {
        if (!inherit) return false;
        if (carrierId && carrier.Fetch_ID()==carrierId) return true;
        auto* api=Policies::Tail<PH_ShieldCarrierV1>(YR_SHIELD_POLICY_SERVICE);
        return !api || !api->inherit || api->inherit(rule.name,carrier.Name(),1)!=0;
    }
    int Armor(const TechnoClass& u,int prior=-1) const noexcept {
        const int carrier=prior>=0 && !full.rule.maximum ? prior : int(u.TClass->Armor);
        if (inherited && *inherited>=0) return *inherited;
        if (inherit && u.TClass && (definition && u.ShieldProfile==definition ?
            u.ShieldData.InheritArmor!=0 : Inherit(*u.TClass))) return carrier;
        return armor>=0 ? armor : carrier;
    }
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
// The optional tail is one capability. A partial table must not pair
// legacy carrier data with a recovery modifier that needs a named origin.
const PH_ShieldFullV1* FullApi() {
    const auto* api=Policies::Tail<PH_ShieldFullV1>(YR_SHIELD_POLICY_SERVICE);
    return api && api->type && api->effects && api->matches ? api : nullptr;
}
struct Policy {
    Filter pierce,shatter;
    int32_t cookie{};
    bool supplied{},fracture{},edits{};
    std::vector<int> attach;
    std::map<std::string,int,CaseLess> remove;
    bool removeAll{},replaceOnly{},replaceNonrespawning{},inheritState{};
    int minimumDelay{};
    bool complete{};
    PH_ShieldEffectsV1 full{};
    // Cache only a registered definition's stable key, never a reused carrier slot.
    mutable int matched{};
    mutable int result{};
    int Match(const Profile& profile) const {
        const char* shield=profile.rule.name;
        if (complete) {
            if (matched && matched==profile.definition) return result;
            auto* api=FullApi();
            int flags=api ? api->matches(full.cookie,shield) : -1;
            if (flags<0) return 0;
            matched=profile.definition;
            return result=flags;
        }
        if (supplied) {
            auto* p=Policies::Tail<PH_ShieldPlansV1>(YR_SHIELD_POLICY_SERVICE);
            int value=p && p->impact ? p->impact(cookie,shield) : -1;
            return value==PH_SHIELD_PIERCE ? PH_SHIELD_MATCH_PIERCE :
                value==PH_SHIELD_BREAK ? PH_SHIELD_MATCH_BREAK : 0;
        }
        return (pierce.Applies(shield) ? PH_SHIELD_MATCH_PIERCE : 0) |
            (shatter.Applies(shield) ? PH_SHIELD_MATCH_BREAK : 0);
    }
};
struct TextList {
    std::vector<std::string> ids;
    std::vector<const char*> view;
};
std::deque<TextList> storage;
bool CopyNames(PH_ShieldNamesV1& list,bool animation=false) {
    if (!list.count) { list={}; return true; }
    if (list.count>256 || !list.names) return false;
    auto& owned=storage.emplace_back();
    owned.ids.reserve(list.count); owned.view.reserve(list.count);
    // Configuration only. A provider's entire list expires on the next call.
    for (unsigned i=0;i<list.count;++i) {
        auto* id=list.names[i];
        if (!id || !*id || strnlen(id,128)>=128) return false;
        if (animation && Battle::TileAnimation(-1,id)<0) continue;
        owned.view.push_back(owned.ids.emplace_back(id).c_str());
    }
    list.count=uint32_t(owned.view.size());
    list.names=list.count ? owned.view.data() : nullptr;
    return true;
}
}
bool CopyFx(PH_ShieldFXV1& fx) {
    if (!memchr(fx.break_weapon,0,128) || !memchr(fx.respawn_weapon,0,128)) return false;
    // Mix Read<false> discards unresolved references before choosing an
    // override or consuming any synchronized random draw.
    if (*fx.respawn_weapon && !Battle::RegisteredShieldWeapon(fx.respawn_weapon)) *fx.respawn_weapon=0;
    return CopyNames(fx.hit_anim,true) && CopyNames(fx.break_anim,true) && CopyNames(fx.respawn_anim,true);
}
namespace {
std::unordered_map<int,const Policy*> clockRules;
std::unordered_map<int,std::vector<int>> suppliers;
std::map<std::string,std::vector<int>,CaseLess> supplyNames;
std::unordered_map<int,std::unordered_map<int,std::set<const BuildingClass*>>> providers;
std::unordered_map<int,YR_HealthBarStyleV1> carrierBars;
bool catalog{};
// Only requested names have storage. Map nodes stay stable even when
// the source type binds after a type that consumes its shield profile.
std::map<std::string,int,CaseLess> requestedArmor;
std::map<std::string,Policy,CaseLess> overrides;
bool PowerLost(const TechnoClass& unit,const Profile& p) {
    return p.powered && (unit.Deactivated || unit.IsUnderEMP() ||
        (unit.Fetch_RTTI()==RTTI_BUILDING && !unit.IsPowerOnline()));
}
// ShieldClass::Online is sampled by OnlineCheck in AI, not on each hit.
bool OfflineShield(const TechnoClass& u,const Profile& p) {
    return p.powered && u.ShieldProfile && !u.ShieldData.Online;
}
// Save keys stay independent of the compact type index. Positive carrier
// slots are sparse, negative keys identify named definitions across binds.
YR::ECS::TypeComponents<std::unique_ptr<Profile>> carriers;
std::unordered_map<int,Profile> namedRules;
int CarrierSlot(int key) {
    if (key<=0) return -1;
    return YR::Common::TypeKey{RTTIType((key-1)%256),(key-1)/256}.UnscoredIndex();
}
std::map<std::string,int,CaseLess> namedProfiles;
bool reading{},haveBreaks{};

std::set<int> idleVisuals;
int Key(const TechnoTypeClass& t) {
    return 1+int(t.Fetch_RTTI())+256*int(t.Fetch_Heap_ID());
}
const auto* Api() {
    const auto* p=Lookup<YR_ShieldPolicyV1>(YR_SHIELD_POLICY_SERVICE,1);
    return p && p->begin && p->bind ? p : nullptr;
}
const Profile* Find(int id) {
    if (id<0) {
        const auto it=namedRules.find(id);
        return it==namedRules.end() ? nullptr : &it->second;
    }
    const auto* row=carriers.Find(CarrierSlot(id));
    if (!row || !*row) return nullptr;
    // A type can leave a registry and its old slot can be reused in
    // the same rules session. Check only the originating type's slot.
    const int index=(id-1)/256;
    auto current=[&](const auto& types) {
        return index<types.Count() && types[index] && types[index]->Fetch_ID()==(*row)->carrierId;
    };
    bool valid=false;
    switch ((id-1)%256) {
        case RTTI_UNITTYPE: valid=current(UnitTypes); break;
        case RTTI_INFANTRYTYPE: valid=current(InfantryTypes); break;
        case RTTI_BUILDINGTYPE: valid=current(BuildingTypes); break;
        case RTTI_AIRCRAFTTYPE: valid=current(AircraftTypes); break;
    }
    return valid ? row->get() : nullptr;
}
int Effective(const TechnoClass& u,int key,bool* rebound=nullptr) {
    if (u.ShieldOverride) key=u.ShieldOverride==INT_MIN ? 0 : u.ShieldOverride;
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
    if (!p) return false;
    if (u.ShieldProfile==key || rebound) return true;
    const auto* prior=Find(u.ShieldProfile);
    return prior && !_stricmp(prior->rule.name,p->rule.name);
}
const Policy* PolicyFor(const WarheadTypeClass* wh) {
    if (!wh || overrides.empty()) return nullptr;
    auto it=overrides.find(wh->Name());
    return it==overrides.end() ? nullptr : &it->second;
}
bool Retired(const TechnoClass& u) {
    return u.IsSinking || u.DestructionSettled || (u.IsActive && u.Strength<=0);
}
const Profile* View(const TechnoClass& u,int& hp) {
    if (!enabled || !RulesActive() || !u.TClass || Retired(u)) return nullptr;
    bool rebound=false;
    int key=Effective(u,Key(*u.TClass),&rebound);
    auto* p=Find(key);
    if (p) hp=Bound(u,key,p,rebound) ? u.ShieldData.HP : p->rule.initial;
    return p;
}
const Policy* Modifier(int id) {
    auto it=clockRules.find(id);
    return it==clockRules.end() ? nullptr : it->second;
}
bool IsRespawnable(const TechnoClass&,const Profile&);
}
#include "shield_visuals.inc"
namespace {
static void Reset() {
    ClearVisuals();
    namedProfiles.clear(); carriers.Clear(); namedRules.clear();
    clockRules.clear(); overrides.clear(); requestedArmor.clear(); storage.clear();
    suppliers.clear(); supplyNames.clear(); providers.clear(); carrierBars.clear();
    enabled=reading=haveBreaks=catalog=false;
}
}
void Release(TechnoClass& u) { if (u.ShieldAnimation) EndIdle(u); }
bool enabled{};
bool HasCatalog() { return catalog || enabled; }
bool WatchesBuildings() noexcept { return !suppliers.empty(); }
bool WatchBuilding(int id) { return !suppliers.empty() && suppliers.contains(id); }
void ResetOnline() { providers.clear(); }
void RegisterProvider(int owner,int type,const BuildingClass* site,bool add) {
    if (suppliers.empty()) return;
    auto it=suppliers.find(type);
    if (it==suppliers.end()) return;
    // BuildingIndex owns membership. Power can change before the next
    // building AI, so index candidates, never a cached eligibility bit.
    auto& byShield=providers[owner];
    for (int key:it->second) {
        if (add) byShield[key].insert(site);
        else if (auto row=byShield.find(key);row!=byShield.end()) {
            row->second.erase(site);
            if (row->second.empty()) byShield.erase(row);
        }
    }
    if (byShield.empty()) providers.erase(owner);
}
void RequireArmor(const char* name) {
    if (reading && name && *name && strnlen(name,128)<128) requestedArmor.try_emplace(name,-1);
}
void Clear() {
    Reset();
    if (auto* p=Api()) p->begin(nullptr,nullptr);
}
static bool Valid(const YR_ShieldRuleV1& r,bool full) {
    return *r.name && memchr(r.name,0,sizeof r.name) && r.maximum>0 &&
        (full ? r.initial<=r.maximum : unsigned(r.initial)<=unsigned(r.maximum)) && (full || r.respawn>=0) && r.delay>=0 && r.interval>=0 &&
        (full || (unsigned(r.pass)<=1000 && unsigned(r.absorb)<=1000 && r.offset>=-128 && r.offset<=128));
}
static YR_HealthBarStyleV1 Bar(const YR_SidebarConfigV2& cfg,const char* unit,const char* name) {
    const auto* ext=Policies::Tail<YR_ShieldStylesV1>(YR_HEALTH_BAR_SERVICE);
    YR_HealthBarStyleV1 b{};
    if (!ext || !ext->shield || ext->shield(&cfg,unit,name,&b)!=1 || b.length<2 ||
        b.length>62 || b.rows<1 || b.rows>5 || !memchr(b.board,0,sizeof b.board)) return {};
    return b;
}
static int NamedProfile(const YR_SidebarConfigV2&,const char*);
void Begin(const YR_SidebarConfigV2& cfg,YR_ListEntriesV1 values) {
    Reset();
    auto* p=Api();
    reading=p && p->begin(&cfg,values);
    if (!reading) return;
    catalog=true;
    if (!FullApi() || !values) return;
    const auto* binding=Policies::Tail<PH_ShieldBindingV1>(YR_SHIELD_POLICY_SERVICE);
    if (binding && binding->resolve && binding->carrier)
        binding->resolve(+[](const char* id)->int32_t { return id && *id && RuleTypeKey(id)>=0; });
    // Snapshot declared names before invoking another configuration callback.
    // Register even definitions with no static carrier (BIND and AttachTypes).
    std::vector<std::string> names;
    auto visit=+[](void* ctx,const char* name) {
        if (name && *name && strnlen(name,128)<128)
            static_cast<std::vector<std::string>*>(ctx)->emplace_back(name);
    };
    values(cfg.context,YR_INI_RULES,"ShieldTypes",visit,&names);
    values(cfg.context,YR_INI_MAP,"ShieldTypes",visit,&names);
    for (const auto& name:names) NamedProfile(cfg,name.c_str());
    ActivateProfiles();
}
void ActivateProfiles() noexcept {
    // Map binding normally precedes Ready. Recheck after the SDK activates
    // its listeners, including catalog-only maps with no static carriers.
    if (!namedProfiles.empty() && Battle::Enabled(YR_B_SHIELD_PROFILE)) enabled=true;
}
static void IdleProfile(const YR_SidebarConfigV2& cfg,Profile& data) {
    const auto* api=Policies::Tail<PH_ShieldRuntimeV1>(YR_SHIELD_POLICY_SERVICE);
    if (api && api->idle) {
        PH_ShieldIdleV1 idle{};
        if (api->idle(&cfg,data.rule.name,&idle)==1 && memchr(idle.animation,0,sizeof idle.animation) &&
            unsigned(idle.temporal_action)<=4) data.idle=idle;
    }
}
static void LegacyProfile(const YR_SidebarConfigV2& cfg,Profile& data) {
    auto& r=data.rule;
    if (const auto* v=RuleViews::Defense(r.name)) {
        const auto& d=v->bind_defense;
        data.powered=d.powered!=0;
        data.inherit=d.inherit_armor_from_techno!=0;
        if (*d.armor && memchr(d.armor,0,sizeof d.armor)) data.armor=int(Armor_From_Name(d.armor));
        if ((d.present&32) && *d.inherit_from && memchr(d.inherit_from,0,sizeof d.inherit_from)) {
            auto i=requestedArmor.find(d.inherit_from);
            if (i!=requestedArmor.end()) data.inherited=&i->second;
        }
    }
    char immune[24]{};
    if (cfg.read && (cfg.read(cfg.context,YR_INI_MAP,r.name,"ImmuneToCrit",immune,sizeof immune) ||
        cfg.read(cfg.context,YR_INI_RULES,r.name,"ImmuneToCrit",immune,sizeof immune)))
        data.critImmune=*immune && std::strchr("1yYtT",*immune);
    IdleProfile(cfg,data);
    data.hasIdle=*data.idle.animation!=0;
}
static int NamedProfile(const YR_SidebarConfigV2& cfg,const char* name) {
    if (!name || !*name || strnlen(name,128)>=128) return 0;
    if (auto i=namedProfiles.find(name);i!=namedProfiles.end()) return i->second;
    int key=-int(RuleKey(name));
    if (namedRules.contains(key)) return 0;
    Profile data;
    if (const auto* api=FullApi()) {
        auto& f=data.full;
        if (api->type(&cfg,name,&f)!=1 || !Valid(f.rule,true) || _stricmp(f.rule.name,name) ||
            !memchr(f.armor,0,128) || !memchr(f.inherit_from,0,128) || !memchr(f.visual.background,0,128) ||
            !CopyNames(f.enabled_by) || !CopyFx(f.visual.fx)) return 0;
        for (auto& id:f.visual.idle) {
            if (!memchr(id,0,128)) return 0;
            data.hasIdle|=id[0]!=0;
        }
        data.rule=f.rule;
        data.powered=f.powered!=0; data.critImmune=f.immune_crit!=0;
        data.armor=int(Armor_From_Name(*f.armor?f.armor:"none"));
        data.inherit=f.inherit!=0;
        if (*f.inherit_from) data.inherited=&requestedArmor.try_emplace(f.inherit_from,-1).first->second;
        for (unsigned i=0;i<f.enabled_by.count;++i) {
            auto& names=supplyNames[f.enabled_by.names[i]];
            if (names.empty() || names.back()!=key) names.push_back(key);
        }
        data.bar=Bar(cfg,"<none>",name);
    } else {
        auto* older=Policies::Tail<PH_ShieldRuntimeV1>(YR_SHIELD_POLICY_SERVICE);
        if (!older || !older->named || older->named(&cfg,name,&data.rule)!=1 ||
            !Valid(data.rule,false) || _stricmp(data.rule.name,name)) return 0;
        LegacyProfile(cfg,data);
    }
    data.BindType();
    data.definition=key;
    namedRules.emplace(key,data);
    namedProfiles.emplace(name,key);
    return key;
}
static void LoadEdits(const YR_SidebarConfigV2& cfg,const char* name,Policy& policy,const PH_ShieldEditV1* edits=nullptr) {
    const auto* api=Policies::Tail<PH_ShieldRuntimeV1>(YR_SHIELD_POLICY_SERVICE);
    PH_ShieldEditV1 edit{};
    if (edits) edit=*edits;
    else if (!api || !api->edit || api->edit(&cfg,name,&edit)!=1) return;
    if (edit.attach_count>256 || edit.remove_count>256 ||
        (edit.attach_count && !edit.attach) || (edit.remove_count && !edit.remove)) return;
    // Configuration only: the ordered remove index selects its paired attach
    // once per hit; no list walk or global object query occurs during combat.
    std::vector<std::string> attached;
    attached.reserve(edit.attach_count);
    for (uint32_t i=0;i<edit.attach_count;++i) {
        const auto* id=edit.attach[i];
        if (!id || !*id || strnlen(id,128)>=128) return;
        attached.emplace_back(id);
    }
    for (uint32_t i=0;i<edit.remove_count;++i) {
        const auto* id=edit.remove[i];
        if (id && *id && strnlen(id,128)<128) policy.remove.try_emplace(id,int(i));
    }
    policy.removeAll=edit.remove_all!=0;
    policy.replaceOnly=edit.replace_only!=0;
    policy.replaceNonrespawning=edit.replace_nonrespawning!=0;
    policy.inheritState=edit.inherit_state!=0;
    policy.minimumDelay=(std::max)(0,edit.minimum_delay);
    // A registered zero-capacity slot still pairs with RemoveTypes.
    for (const auto& id:attached) policy.attach.push_back(NamedProfile(cfg,id.c_str()));
    enabled|=!policy.attach.empty();
    policy.edits=policy.removeAll || !policy.remove.empty() || !policy.attach.empty();
    haveBreaks|=policy.edits;
}
void Warhead(const YR_SidebarConfigV2& cfg,const char* name) {
    if (!reading || !cfg.read || !name) return;
    Policy policy;
    if (const auto* full=FullApi()) {
        auto& f=policy.full;
        const int id=int(RuleKey(name));
        if (full->effects(&cfg,name,&f)!=1 || !CopyFx(f.fx)) {
            clockRules.erase(id); overrides.erase(name); return;
        }
        LoadEdits(cfg,name,policy,&f.edits);
        f.edits={};
        policy.complete=true;
        policy.fracture=f.shatter || f.heal.duration>0 || f.respawn.duration>0 || f.heal.reset || f.respawn.reset;
        haveBreaks|=policy.fracture;
        auto& slot=overrides.insert_or_assign(name,std::move(policy)).first->second;
        if (slot.full.heal.duration>0 || slot.full.respawn.duration>0) {
            auto [i,ok]=clockRules.try_emplace(id,&slot);
            if (!ok && i->second!=&slot) i->second=nullptr;
        }
        return;
    }
    LoadEdits(cfg,name,policy);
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
    if (p && p->warhead && p->impact) {
        if (policy.edits) overrides.insert_or_assign(name,std::move(policy));
        else overrides.erase(name);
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
    if (policy.edits || policy.pierce.enabled || policy.shatter.enabled) overrides.insert_or_assign(name,std::move(policy));
    else if (auto i=overrides.find(name);i!=overrides.end()) overrides.erase(i);
}
bool BlocksCritical(const TechnoClass& u) noexcept {
    int hp=0;
    const auto* p=View(u,hp);
    return p && hp>0 && p->critImmune && !OfflineShield(u,*p);
}
void Bind(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& t) {
    if (!reading) return;
    if (auto i=requestedArmor.find(t.Name());i!=requestedArmor.end()) i->second=int(t.Armor);
    if (!supplyNames.empty() && t.Fetch_RTTI()==RTTI_BUILDINGTYPE) {
        if (auto i=supplyNames.find(t.Name());i!=supplyNames.end()) {
            suppliers[int(t.Fetch_Heap_ID())]=i->second;
        }
    }
    auto* api=Api();
    if (!api) return;
    auto* signedApi=Policies::Tail<PH_ShieldSignedV1>(YR_SHIELD_POLICY_SERVICE);
    auto bind=signedApi && signedApi->bind_signed ? signedApi->bind_signed : api->bind;
    const int key=Key(t);
    auto bar=Bar(cfg,t.Name(),"<none>");
    if (bar.length) carrierBars[key]=bar;
    YR_ShieldRuleV1 r{};
    const auto* binding=Policies::Tail<PH_ShieldBindingV1>(YR_SHIELD_POLICY_SERVICE);
    if (binding && binding->carrier && binding->resolve && FullApi()) {
        if (binding->carrier(&cfg,t.Name(),r.name,sizeof r.name)!=1 ||
            !memchr(r.name,0,sizeof r.name) || !namedProfiles.contains(r.name)) return;
    } else if (bind(&cfg,t.Name(),&r)!=1 || !Valid(r,true)) return;
    Profile data;
    auto found=namedProfiles.find(r.name);
    if (found!=namedProfiles.end() && found->second<0) {
        data=*Find(found->second);
    } else {
        if (!Valid(r,false)) return;
        data.rule=r;
        LegacyProfile(cfg,data);
        data.BindType();
        if (found==namedProfiles.end() || !Find(found->second)) namedProfiles.insert_or_assign(r.name,key);
    }
    data.bar=Bar(cfg,t.Name(),r.name);
    // Resolve the static carrier whitelist once. Attached shields still
    // query by the actual carrier when the name came from an edit or a peer.
    if (data.inherit) {
        auto* carrier=Policies::Tail<PH_ShieldCarrierV1>(YR_SHIELD_POLICY_SERVICE);
        if (carrier && carrier->inherit && carrier->inherit(r.name,t.Name(),1)==0) data.inherit=false;
    }
    data.carrierId=t.Fetch_ID();
    const int slot=CarrierSlot(key);
    if (slot<0) return;
    auto& row=carriers.Ensure(unsigned(slot));
    if (row) *row=data;
    else row=std::make_unique<Profile>(data);
    enabled=true;
}
namespace {
bool IsRespawnable(const TechnoClass& u,const Profile& p) {
    const auto& s=u.ShieldData;
    return (s.Timers.Respawn_WHModifier.InProgress() ? s.Respawn_Warhead : p.type.Respawn)!=0.;
}
void Override(TechnoClass& u,const Profile& p,bool down,const Policy& wh,int id) {
    const auto& mod=down ? wh.full.respawn : wh.full.heal;
    if (mod.duration<=0 && !mod.reset) return;
    if (mod.duration>0 && (!p.definition || Modifier(id)!=&wh)) return;
    auto& s=u.ShieldData;
    const auto& base=down ? p.full.respawn : p.full.heal;
    const double amount=mod.has_amount ? mod.amount : base.amount;
    const bool restart=mod.restart<0 ? base.restart!=0 : mod.restart!=0;
    if (down) s.SetRespawn(&p.type,mod.duration,amount,mod.rate,restart,mod.delay,mod.reset!=0,id,p.definition);
    else s.SetSelfHealing(&p.type,mod.duration,amount,mod.rate,restart,mod.delay,mod.reset!=0);
}
bool Supplied(const TechnoClass& u,const Profile& p) {
    if (!p.full.enabled_by.count) return true;
    if (!u.House) return false;
    auto it=providers.find(u.House->Fetch_ID());
    if (it==providers.end()) return false;
    auto n=it->second.find(-int(u.ShieldData.identity));
    if (n==it->second.end()) return false;
    // ShieldClass::EnabledByCheck, narrowed to the owner's named types.
    for (const auto* building:n->second)
        if (!(building->Deactivated || building->IsUnderEMP()) && building->IsPowerOnline())
            return true;
    return false;
}
void Init(TechnoClass& u,int key,const Profile* p,int hp) {
    Release(u);
    u.ShieldProfile=p ? key : 0;
    u.ShieldData.Initialize(hp,p ? RuleKey(p->rule.name) : 0);
    if (p && !p->carrierId && u.TClass) u.ShieldData.InheritArmor=p->Inherit(*u.TClass);
}
const Profile* Update(TechnoClass& u,int key,bool rebound=false) {
    const auto* p=Find(key);
    if (p && u.ShieldProfile!=key) {
        if (Bound(u,key,p,rebound)) {
            u.ShieldProfile=key; u.ShieldData.identity=RuleKey(p->rule.name);
            u.ShieldData.InheritArmor=!p->carrierId && u.TClass && p->Inherit(*u.TClass);
        } else Init(u,key,p,p ? p->rule.initial : 0);
    } else if (!p && u.ShieldProfile) Init(u,0,nullptr,0);
    return p;
}
}
bool PrepareReceipt(TechnoClass& unit) {
    if (!enabled || !unit.TClass || !RulesActive() || Retired(unit)) return false;
    bool rebound=false;
    const int key=Effective(unit,Key(*unit.TClass),&rebound);
    return Update(unit,key,rebound)!=nullptr;
}
void Convert(const TechnoClass& source,TechnoClass& result,const TechnoTypeClass& previous) {
    if (!enabled || !RulesActive() || !result.TClass) return;
    int before=source.ShieldProfile ? source.ShieldProfile : source.ShieldOverride ?
        source.ShieldOverride : Key(previous);
    auto* old=Find(before);
    const bool inplace=&source==&result;
    if (inplace && !old) {
        result.ShieldOverride=INT_MIN;
        Init(result,0,nullptr,0);
        return;
    }
    // DeploysInto constructs/binds the recipient first. Transfer defaults
    // use its Attached flag before ConvertCheck copies the donor's fields.
    const bool attached=result.ShieldData.Attached!=0;
    int transfer=old && old->full.rule.maximum ?
        (inplace && old->full.convert>=0 ? old->full.convert : old->full.transfer) : -1;
    const bool keep=old && (transfer<0 ? attached : transfer!=0);
    int overrideKey=0;
    if (keep) {
        auto it=namedProfiles.find(old->rule.name);
        if (it!=namedProfiles.end()) overrideKey=it->second;
    }
    result.ShieldOverride=overrideKey;
    const int after=Effective(result,Key(*result.TClass));
    const auto* next=Find(after);
    if (!old || !next) { Init(result,after,next,next ? next->rule.initial : 0); return; }
    const bool same=!_stricmp(old->rule.name,next->rule.name);
    auto& s=result.ShieldData;
    ShieldClass initial;
    const ShieldClass* donor=&source.ShieldData;
    if (!source.ShieldProfile) {
        initial.Initialize(old->rule.initial);
        donor=&initial;
    }
    if (!inplace) Release(result);
    if (!result.ShieldProfile) s.Initialize(old->rule.initial);
    result.ShieldProfile=after;
    // Mix assigns the new type before GetHealthRatio and only then
    // converts HP. A matching pair keeps its current animation.
    if (result.ShieldAnimation && !same) {
        const double ratio=double(s.HP)/next->type.Strength;
        if (_stricmp(IdleName(result,*old,ratio),IdleName(result,*next,ratio))) EndIdle(result);
    }
    s.ConvertCheck(&old->type,&next->type,inplace ? nullptr : donor,same);
    s.identity=RuleKey(next->rule.name);
    s.InheritArmor=!next->carrierId && next->Inherit(*result.TClass);
}

// Only a subscribed SDK planner needs the pre-transition image. All normal
// hits and AI steps work directly on the one persisted ShieldClass.
struct Transition {
    TechnoClass& u;
    int old,oldDue;
    bool plan;
    ShieldClass before;
    explicit Transition(TechnoClass& unit,bool allow=true)
        : u(unit),old(unit.ShieldData.HP),oldDue(unit.ShieldDeadline()),
          plan(allow && Battle::Enabled(YR_B_SHIELD_PLAN)) {
        if (plan) before=u.ShieldData;
    }
    void Commit(const WarheadTypeClass* wh,int raw,int distance,int& hit) {
        const auto kind=wh ? YR_B_SHIELD_HIT : YR_B_SHIELD_RECOVER;
        auto& s=u.ShieldData;
        if (plan) {
            const auto after=s;
            int hp=s.HP,due=s.Deadline();
            // AI sampled power and enabling structures before this change.
            before.Online=s.Online;
            before.IsSelfHealingEnabled=s.IsSelfHealingEnabled;
            before.Temporal=s.Temporal;
            s=before;
            const bool chosen=Battle::ShieldPlan(kind,u,wh,raw,distance,hp,due,hit);
            s=after;
            if (chosen) {
                const bool changedPhase=(hp<=0)!=(s.HP<=0);
                if (changedPhase) {
                    s=before;
                    if (hp<=0) s.LastBreakFrame=Frame;
                }
                s.HP=hp;
                if (changedPhase || due!=s.Deadline()) {
                    auto& main=hp<=0 ? s.Timers.Respawn : s.Timers.SelfHealing;
                    if (due) main.Start((std::max)(0,due-Frame));
                    else main.Stop();
                }
            }
        }
        if (old>0 && s.HP<=0 && u.ShieldAnimation) EndIdle(u);
        if ((old!=s.HP || oldDue!=s.Deadline()) && Battle::Enabled(YR_B_SHIELD_COMMITTED))
            Battle::ShieldCommitted(kind,u,wh,raw,distance,old,oldDue,hit);
    }
};
// Bind the probe to the existing warhead record. No DLL calls for unrelated
// blasts, no extra target collection, and no retained callback across games.
bool ProbesBreak(const WarheadTypeClass& wh,bool receipt,bool otherEffects) {
    if (!enabled || !haveBreaks || !RulesActive() || (ReadOnlyScope::Active() && burstWarhead!=&wh)) return false;
    const auto it=overrides.find(wh.Name());
    return it!=overrides.end() && (it->second.complete ? bool(it->second.full.detonate)!=receipt : !receipt) &&
        (it->second.edits || (it->second.fracture && (receipt || otherEffects || !it->second.complete ||
            it->second.full.shatter || it->second.full.heal.duration>0 || it->second.full.respawn.duration>0)));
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
static void EditShield(TechnoClass& u,const Policy& policy) {
    if (!policy.edits || !u.TClass) return;
    const int key=Effective(u,Key(*u.TClass));
    const auto* old=Update(u,key);
    int removedIndex=-1;
    const int previous=old ? u.ShieldData.HP : 0,maximum=old ? old->rule.maximum : 0;
    if (old) {
        if (const auto i=policy.remove.find(old->rule.name);i!=policy.remove.end()) removedIndex=i->second;
        if (removedIndex>=0 || policy.removeAll) {
            Init(u,0,nullptr,0);
            u.ShieldOverride=INT_MIN;
            old=nullptr;
        }
    }
    if (policy.attach.empty()) return;
    int selected=0;
    if (!policy.replaceOnly || policy.removeAll) selected=policy.attach.front();
    if (policy.replaceOnly && removedIndex>=0)
        selected=policy.attach[(std::min)(size_t(removedIndex),policy.attach.size()-1)];
    const auto* next=Find(selected);
    if (!next || (old && !(policy.replaceNonrespawning && u.ShieldData.HP<=0 && !IsRespawnable(u,*old) &&
        int64_t(Frame)-(std::max)(0,u.ShieldData.LastBreakFrame)>=policy.minimumDelay))) return;
    u.ShieldOverride=selected;
    Init(u,selected,next,next->rule.initial);
    auto& shield=u.ShieldData;
    shield.Attached=1;
    if (policy.replaceOnly && policy.inheritState) {
        // WarheadType/Detonate.cpp:552-559. SetHP followed by two resets.
        const auto& type=next->type;
        shield.HP=maximum ? (std::min)(type.Strength,ScaleByRatio(type.Strength,previous,maximum)) : type.Strength;
        shield.SetRespawn(&type,0,type.Respawn,type.Respawn_Rate,type.Respawn_RestartInCombat,-1,true,0,0);
        shield.SetSelfHealing(&type,0,type.SelfHealing,type.SelfHealing_Rate,type.SelfHealing_RestartInCombat,-1,true);
    }
}
bool FinishBreak(TechnoClass& u,TechnoClass*& source,const WarheadTypeClass* wh,const char* planned) {
    const auto* p=Find(u.ShieldProfile);
    if (!p) return true;
    const bool passenger=u.IsInLimbo && Battle::PassengerHit(u);
    if (u.IsInLimbo && !passenger) return true;
    const bool ordinary=!planned;
    const int profile=u.ShieldProfile;
    const YR::Common::Combat::Engine::Identity subject(&u),attacker(source);
    const auto live=[&] {
        if (source && !attacker.Matches(source)) source=nullptr;
        return subject.Matches(&u) && u.IsActive && u.Strength>0 && !u.DestructionSettled && (passenger || !u.IsInLimbo);
    };
    char weapon[128]{};
    if (p->full.rule.maximum) {
        auto* effect=PolicyFor(wh);
        const char* name=effect && *effect->full.fx.break_weapon ?
            effect->full.fx.break_weapon : p->full.visual.fx.break_weapon;
        strcpy_s(weapon,name);
        ShieldEffect(u,*p,effect,1,0,wh);
    } else {
        if (ordinary) BrokenWeapon(u,wh,weapon);
        else strcpy_s(weapon,planned);
        const int id=BreakArt(u,wh);
        if (!live()) return false;
        if (unsigned(id)<unsigned(AnimTypes.Count()) && AnimTypes[id] &&
            !u.ShieldData.HP && u.ShieldProfile==profile) {
            auto* effect=new AnimClass(AnimTypes[id],u.PositionCoord);
            if (!live()) return false;
            if (effect) Battle::BindInvoker(*effect,&u,u.House);
        }
    }
    if (!live()) return false;
    if (*weapon && RulesActive() && !u.ShieldData.HP && u.ShieldProfile==profile) {
        Battle::EmitShieldWeapon(u,weapon);
        if (!live()) return false;
    }
    return live();
}
bool DetonationBreak(TechnoClass& u,TechnoClass*& source,const WarheadTypeClass& wh,int raw,int distance,
                     HouseClass* owner,bool receipt) {
    if (!enabled || !haveBreaks || !RulesActive() || !u.IsActive || u.IsInLimbo || u.Strength<=0 ||
        u.DestructionSettled || !u.TClass || (ReadOnlyScope::Active() && burstWarhead!=&wh)) return false;
    const auto* policy=PolicyFor(&wh);
    if (!policy || (!policy->edits && !policy->fracture) || (receipt && !raw) ||
        (policy->complete ? (bool(policy->full.detonate)==receipt) : receipt)) return false;
    // House and pre-edit armor were tested together with attached effects
    // before the first per-recipient change (including owner conversion).
    if (policy->complete && u.TemporalTargetingMe) return false;
    EditShield(u,*policy);
    bool rebound=false;
    const int key=Effective(u,Key(*u.TClass),&rebound);
    const auto* p=Update(u,key,rebound);
    if (!p) return false;
    const int flags=policy->Match(*p);
    const int old=u.ShieldData.HP;
    char weapon[128]{};
    bool broken=old>0 && !OfflineShield(u,*p) && (policy->complete ?
        (flags&PH_SHIELD_MATCH_BREAK)!=0 : BreakChoice(PH_SHIELD_DETONATE,&wh,*p,weapon));
    if (broken) {
        int hit=0;
        Transition change(u,false);
        u.ShieldData.BreakShield(&p->type);
        change.Commit(&wh,raw,distance,hit);
        if (Battle::Enabled(YR_B_SETTLED))
            Battle::Settled::Change(YR_B_SETTLED_SHIELD,old,u.ShieldData.HP,wh.Fetch_ID(),u.House,u,source);
        if (!FinishBreak(u,source,&wh,weapon) || u.ShieldProfile!=key || !RulesActive()) return true;
    }
    if (policy->complete) {
        const int id=int(RuleKey(wh.Name()));
        if (flags&PH_SHIELD_MATCH_RESPAWN) Override(u,*p,true,*policy,id);
        if (flags&PH_SHIELD_MATCH_HEAL) Override(u,*p,false,*policy,id);
    }
    return broken;
}
void Temporal(TechnoClass& u,bool start) {
    if (!enabled || !u.ShieldProfile || !start) return;
    u.ShieldData.AI_Temporal();
    if (u.ShieldAnimation) Idle(u,Find(u.ShieldProfile));
}
struct RecoveryHost {
    TechnoClass& u;
    const Profile& p;
    int key;
    Transition step;
    bool alive=true;
    bool Respawned() {
        int hull=0;
        step.Commit(nullptr,0,0,hull);
        if (u.ShieldData.HP<=0) return true;
        const auto& s=u.ShieldData;
        const auto* mod=s.Timers.Respawn_WHModifier.InProgress() ? Modifier(s.RespawnEffect) : nullptr;
        const auto* original=mod ? Find(s.RespawnOrigin) : nullptr;
        const auto& fx=original ? *original : p;
        const YR::Common::Combat::Engine::Identity subject(&u);
        const char* weapon=mod && *mod->full.fx.respawn_weapon ?
            mod->full.fx.respawn_weapon : fx.full.visual.fx.respawn_weapon;
        const auto live=[&] {
            alive=subject.Matches(&u) && u.IsActive && u.Strength>0 && !u.IsInLimbo && !u.DestructionSettled;
            return alive && u.ShieldProfile==key && RulesActive();
        };
        ShieldEffect(u,fx,mod,2,0,nullptr);
        if (!live()) return false;
        if (*weapon && u.ShieldData.HP>0) {
            Battle::EmitShieldWeapon(u,weapon);
            if (!live()) return false;
        }
        step.old=u.ShieldData.HP;
        step.oldDue=u.ShieldDeadline();
        if (step.plan) step.before=u.ShieldData;
        return true;
    }
    bool Healed() {
        int hull=0;
        step.Commit(nullptr,0,0,hull);
        if (u.ShieldData.HP<=0) {
            TechnoClass* cause=nullptr;
            alive=FinishBreak(u,cause,nullptr,"");
            if (!alive || u.ShieldProfile!=key || !RulesActive()) return false;
        }
        return true;
    }
    bool Idle() {
        if (!p.hasIdle && !*p.idle.animation && !u.ShieldAnimation) return true;
        bool changed=false;
        const auto& v=p.full.visual;
        if (Rule && u.TClass && u.TClass->MaxStrength>0 && (*v.idle[3] || *v.idle[4] || *v.idle[5])) {
            const double ratio=double(u.Strength)/u.TClass->MaxStrength;
            changed=ThresholdChanged(u.ShieldData.LastTechnoHealthRatio,ratio);
            u.ShieldData.LastTechnoHealthRatio=ratio;
        }
        alive=Shield::Idle(u,&p,changed && u.ShieldAnimation);
        return alive && u.ShieldProfile==key && RulesActive();
    }
};
// The old ECS deadline only reflected the active main timer. A modifier
// can expire earlier, and a stopped timer must first resume even at zero.
// Skip AI only when the six native timers and the visual state stay put.
static bool WaitingForRecovery(const TechnoClass& u,const Profile& p) {
    const auto& s=u.ShieldData;
    if (p.hasIdle || u.ShieldAnimation || p.type.Powered || p.type.HasEnabledBy ||
        s.Temporal || !s.Online || !s.IsSelfHealingEnabled) return false;
    const auto& t=s.Timers;
    if (t.SelfHealing_WHModifier.IsTicking() || t.Respawn_WHModifier.IsTicking()) return false;
    if (s.HP>0)
        return !t.SelfHealing_CombatRestart.IsTicking() && t.SelfHealing.IsTicking() &&
            (!p.type.SelfHealing || t.SelfHealing.HasTimeLeft());
    return !t.Respawn_CombatRestart.IsTicking() && t.Respawn.IsTicking() &&
        (!p.type.Respawn || t.Respawn.HasTimeLeft());
}
bool Tick(TechnoClass& u) {
#ifdef YR_ECS_SHIELD_PROBE
    YR::ECS::Probe::Call observation(u, false);
#endif
    if (u.IsImmobilized || u.IsInLimbo) return true;
    if (u.IsSinking || u.Strength<=0 || !u.IsActive) { Init(u,0,nullptr,0); return true; }
    if (!RulesActive() || !u.TClass) return true;
    bool rebound=false;
    const int key=Effective(u,Key(*u.TClass),&rebound);
    const auto* p=Update(u,key,rebound);
    if (!p || u.TemporalTargetingMe || WaitingForRecovery(u,*p)) return true;
    RecoveryHost host{u,*p,key,Transition(u)};
    u.ShieldData.AI(&p->type,!PowerLost(u,*p),Supplied(u,*p),host,[&] {
        if (!u.ShieldAnimation) return true;
        host.alive=Idle(u,p,true);
        return host.alive && u.ShieldProfile==key && RulesActive();
    });
    return host.alive;
}
static bool Covered(const TechnoClass& u,const Profile& p,const WarheadTypeClass& wh,int flags) {
    return !(flags&PH_SHIELD_MATCH_PIERCE) && !OfflineShield(u,p) &&
        (!Battle::Enabled(YR_B_SHIELD_COVER) || Battle::ShieldCover(u,wh));
}
bool Receive(TechnoClass& u,TechnoClass*& source,const WarheadTypeClass& wh,int& damage,int distance,HouseClass* owner,bool blocked) {
#ifdef YR_ECS_SHIELD_PROBE
    YR::ECS::Probe::Call observation(u,true);
#endif
    if (!damage || !u.TClass || !RulesActive()) return true;
    const auto* p=Find(u.ShieldProfile);
    if (!p) return true;
    const auto& f=p->full;
    const auto* w=PolicyFor(&wh);
    const auto flags=w ? w->Match(*p) : 0;
    auto& s=u.ShieldData;
    const int damageRecord=damage;
    const int key=u.ShieldProfile;
    const bool active=s.HP>0 && s.Online;
    // Mix ShieldClass.cpp:177-189. Foot has already checked the raw hit,
    // but the intervening multiplier can turn it into a repair. Perform
    // the shield's own check before penetration and invulnerability.
    if (damage<0 && active && !s.Temporal && u.Is_Foot()) {
        auto& foot=static_cast<FootClass&>(u);
        if (foot.ParasiteEatingMe && Battle::ExpelParasite(foot,source,owner,nullptr,damage)) {
            const YR::Common::Combat::Engine::Identity subject(&u),attacker(source);
            const bool wasLimbo=u.IsInLimbo;
            foot.ParasiteEatingMe->ParasiteImUsing->SuppressAndExit();
            if (source && !attacker.Matches(source)) source=nullptr;
            if (!subject.Matches(&u) || !u.IsActive || u.Strength<=0 || u.DestructionSettled ||
                (!wasLimbo && u.IsInLimbo)) return false;
            if (u.ShieldProfile!=key || !RulesActive()) return true;
        }
    }
    const bool covered=active && Covered(u,*p,wh,flags);
    auto restart=[&] {
        s.SetRespawnRestartInCombat(&p->type);
        s.SetSelfHealingRestartInCombat(&p->type);
    };
    bool restarted=false;
    if (covered && !blocked && !s.Temporal && !u.TClass->IsImmune &&
        !(source && u.TClass->IsTypeImmune && source->TClass==u.TClass && source->House==u.House)) {
        const YR::Common::Combat::Engine::Identity subject(&u),attacker(source);
        const bool wasLimbo=u.IsInLimbo;
        const auto live=[&] {
            if (source && !attacker.Matches(source)) source=nullptr;
            return subject.Matches(&u) && u.IsActive && u.Strength>0 && !u.DestructionSettled &&
                (wasLimbo || !u.IsInLimbo);
        };
        Transition change(u);
        int shown=0;
        int nDamageLeft=damage;
        if (!f.rule.maximum && (flags&PH_SHIELD_MATCH_BREAK)) s.BreakShield(&p->type);
        else {
            const auto armor=ArmorType(p->Armor(u));
            const double versus=wh.Versus(armor);
            const auto* e=w && w->complete ? &w->full : nullptr;
            const bool affectsShield=e && (flags&PH_SHIELD_MATCH_ABSORB);
            const double absorbPercent=affectsShield && e->has_absorb ? e->absorb :
                f.rule.maximum ? f.absorb : p->rule.absorb*.001;
            const double passPercent=affectsShield && e->has_pass ? e->pass :
                f.rule.maximum ? f.pass : p->rule.pass*.001;
            int minDmg=INT_MIN,maxDmg=INT_MAX;
            if (f.rule.maximum) {
                minDmg=e ? Truncate((e->has_min?e->minimum:f.minimum)*e->min_multiplier) : f.minimum;
                maxDmg=e ? Truncate((e->has_max?e->maximum:f.maximum)*e->max_multiplier) : f.maximum;
            }
            // Recipient eligibility, parasite expulsion and the AE armor query
            // are native receipt stages. Do not apply hull armor to the pass share.
            int nDamage=damage;
            double armorMultiplier=1.;
            const bool eligible=wh.Affects_House(source && source->House ? source->House : owner,u.House) && !wh.Temporal;
            if (!eligible) nDamage=0;
            else if (damage>=0) {
                if (f.apply_armor) {
                    armorMultiplier=HitArmor(u,wh,source && source->House ? source->House : owner);
                    nDamage=armorMultiplier>0. ? (std::max)(Truncate(nDamage/armorMultiplier),0) : 0;
                }
                nDamage=Modify_Damage(nDamage,&wh,armor,distance);
            } else {
                nDamage=-Modify_Damage(damage==INT_MIN ? INT_MAX : -damage,&wh,armor,distance);
            }
            nDamageLeft=s.ReceiveDamage(&p->type,damage,nDamage,absorbPercent,eligible ? passPercent : 0.,
                armorMultiplier,versus,wh.Versus(u.TClass->Armor),minDmg,maxDmg,shown);
        }
        // The SDK plan must include the combat restart. A selected deadline
        // then wins and is reported unchanged to the committed observer.
        const bool reset=(nDamageLeft>=0 && damageRecord>nDamageLeft) ||
            (damageRecord>0 && !wh.Psychedelic &&
             wh.Versus(s.HP>0 ? ArmorType(p->Armor(u)) : u.TClass->Armor)*damageRecord>=1.);
        if (reset && (s.HP>0 || change.plan)) {
            restart();
            restarted=true;
        }
        // BreakShield fires a native self weapon before the enclosing
        // ReceiveDamage hook restarts combat timers. Its WH can change them.
        const bool nativeBreak=s.HP<=0 && !change.plan;
        if (nativeBreak) EndIdle(u);
        else change.Commit(&wh,damageRecord,distance,nDamageLeft);
        if (Battle::Enabled(YR_B_SETTLED))
            Battle::Settled::Change(YR_B_SETTLED_SHIELD,change.old,(std::min)(change.old,s.HP),
                wh.Fetch_ID(),u.House,u,source,shown);
        if (change.old>s.HP) {
            if (u.House && u.House==PlayerPtr && Battle::Provokes(YR_B_RESPONSE_ALERT,u,source,&wh)) {
                if (u.Fetch_RTTI()==RTTI_BUILDING) u.House->Attacked(static_cast<BuildingClass*>(&u));
                else if (u.Fetch_RTTI()==RTTI_UNIT && static_cast<UnitClass&>(u).Class->Harvester &&
                    RadarEventClass::Create(RADAREVENT_HARVESTER_ATTACKED,u.Destination_Coord().As_Cell()))
                    VoxClass::Play("EVA_OreMinerUnderAttack",-1,-1);
            }
            if ((u.Cloak==CLOAKED || u.Cloak==CLOAKING) &&
                (!Modules::hitRulesActive || !Modules::HitFor(*u.TClass,wh).keepCloak)) {
                u.Do_Shimmer();
                if (!live()) return false;
            }
            if (s.HP<=0) {
                if (!FinishBreak(u,source,&wh) || !live()) return false;
                if (nativeBreak && u.ShieldProfile==key && RulesActive()) {
                    if (reset) { restart(); restarted=true; }
                    change.Commit(&wh,damageRecord,distance,nDamageLeft);
                }
            } else if (!ShieldEffect(u,*p,w,0,shown,&wh) || !live()) return false;
        }
        if (u.ShieldProfile==key && u.ShieldAnimation && change.old!=s.HP && s.HP>0 && (!Idle(u,p,true) || !live())) return false;
        // Hooks.ReceiveDamage.cpp:192-218. A negative nDamageLeft is a
        // sentinel and must not replace the original repair amount.
        if (nDamageLeft>=0) {
            damage=nDamageLeft;
            if (u.Tag && (!u.ShieldProfile || s.HP<=0)) {
                u.Tag->Spring(TEventType(MapEvents::ShieldBroken),&u);
                if (!live()) return false;
            }
        }
    }
    if (!restarted && u.ShieldProfile==key && damageRecord>0 && !wh.Psychedelic &&
        (damageRecord>damage || wh.Versus(covered && s.HP>0 ? ArmorType(p->Armor(u)) : u.TClass->Armor)*damageRecord>=1.))
        restart();
    return true;
}
bool TargetArmor(const TechnoClass& u,const WarheadTypeClass& wh,int& armor) {
    int hp=0;
    const auto* p=View(u,hp);
    if (!p || hp<=0) return false;
    const auto* w=PolicyFor(&wh);
    if (!Covered(u,*p,wh,w ? w->Match(*p) : 0)) return false;
    armor=p->Armor(u,armor);
    return true;
}
int Armor(const TechnoClass& u,const WarheadTypeClass& wh) {
    int armor=int(u.TClass->Armor);
    if (enabled) TargetArmor(u,wh,armor);
    return armor;
}
int Armor(const TechnoClass& u,const WarheadTypeClass* wh) {
    return wh ? Armor(u,*wh) : int(u.TClass->Armor);
}
bool Repairable(const TechnoClass& u,const WarheadTypeClass* wh) {
    if (!enabled || !wh) return false;
    int hp=0;
    const auto* p=View(u,hp);
    if (!p || hp<=0 || hp>=p->rule.maximum) return false;
    const auto* w=PolicyFor(wh);
    if (u.Is_Foot() && static_cast<const FootClass&>(u).ParasiteEatingMe && !OfflineShield(u,*p)) return true;
    return Covered(u,*p,*wh,w ? w->Match(*p) : 0) && wh->Versus(ArmorType(p->Armor(u)))>0;
}
bool CanRepair(const TechnoClass& healer,const TechnoClass& target,int slot) {
    if (!enabled) return false;
    if (slot<0) slot=healer.What_Weapon_Should_I_Use(const_cast<TechnoClass*>(&target));
    if (unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS || !healer.Is_Valid_Weapon_Index(slot)) return false;
    const auto* data=healer.Get_Class_Weapon_Data(slot);
    return data && data->Weapon && data->Weapon->Attack<0 && Repairable(target,data->Weapon->WarheadPtr);
}
bool Inspect(const TechnoClass& u,const WarheadTypeClass* wh,YR_BShieldV1& out) {
    const auto* t=u.Techno_Type_Class();
    if (!t || !enabled || !RulesActive() || Retired(u) || out.struct_size<sizeof(out)) return false;
    bool rebound=false;
    const int key=Effective(u,Key(*t),&rebound);
    const auto* p=Find(key);
    if (!p) return false;
    const auto& r=p->rule;
    const bool bound=Bound(u,key,p,rebound);
    const int armor=p->Armor(u);
    YR_BShieldV1 info{sizeof(info),bound ? u.ShieldData.HP : r.initial,r.maximum,r.initial,
        bound ? u.ShieldDeadline() : 0,armor<0 ? int(t->Armor) : armor,p->powered,OfflineShield(u,*p),
        r.absorb,r.pass,r.discard,r.restart,r.heal,r.interval,r.respawn,r.delay};
    info.initialized=bound;
    strcpy_s(info.name,r.name);
    if (wh && !overrides.empty()) {
        const auto it=overrides.find(wh->Name());
        if (it!=overrides.end()) {
            const int mode=it->second.Match(*p);
            info.pierced=(mode&PH_SHIELD_MATCH_PIERCE)!=0;
            info.shatter=(mode&PH_SHIELD_MATCH_BREAK)!=0;
        }
    }
    out=info;
    return true;
}
bool Read(const TechnoClass& u,Sample& out) {
    int hp=0;
    auto* p=View(u,hp);
    if (!p || hp<=0 || OfflineShield(u,*p)) return false;
    out={hp,p->rule.maximum,p->rule.offset,p->bar};
    return true;
}
bool Restore(TechnoClass& u) {
    if (u.ShieldOverride && u.ShieldOverride!=INT_MIN && !Find(u.ShieldOverride)) return false;
    const auto& s=u.ShieldData;
    if (!u.ShieldProfile) return !s.HP && !s.identity && !u.ShieldAnimation;
    const auto* p=Find(u.ShieldProfile);
    if (!p || s.identity!=RuleKey(p->rule.name) || s.Online>1 || s.Temporal>1 ||
        s.Attached>1 || s.IsSelfHealingEnabled>1 || unsigned(s.InheritArmor)>1 || s.LastBreakFrame< -1 ||
        !std::isfinite(s.LastTechnoHealthRatio) || !std::isfinite(s.SelfHealing_Warhead) || !std::isfinite(s.Respawn_Warhead) ||
        s.SelfHealing_Rate_Warhead< -1 || s.Respawn_Rate_Warhead< -1 ||
        (s.RespawnEffect && (!Modifier(s.RespawnEffect) || !Find(s.RespawnOrigin))) ||
        (s.Timers.Respawn_WHModifier.HasStarted() && !s.RespawnEffect)) return false;
    const auto valid=[](const CDTimerClass& timer) {
        return timer.StartTime>=-1 && timer.StartTime<=Frame && timer.TimeLeft>=0;
    };
    const auto& t=s.Timers;
    return valid(t.SelfHealing_CombatRestart) && valid(t.SelfHealing) && valid(t.SelfHealing_WHModifier) &&
        valid(t.Respawn_CombatRestart) && valid(t.Respawn) && valid(t.Respawn_WHModifier);
}
}
