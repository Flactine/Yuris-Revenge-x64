// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "rule_views.h"
#include "rules_session.h"
#include "extension_host.h"
#include "techtype.h"
#include "builtype.h"
#include "globals.h"
#include "site_values.h"
#include "techno_policy.h"
#include <cstddef>
#include <charconv>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace GameExtensions::RuleViews {
namespace {
// Query during binding only. Validate both the registered and advertised
// sizes for each optional field, including a partially implemented tail.
template<class T>
const T* RuleTail(const char* id,uint32_t version,uint32_t need) {
    const auto* p=static_cast<const T*>(GameModule().FindService(id,version,need));
    if (!p) return nullptr;
    if constexpr (requires { p->base.struct_size; }) {
        if (p->base.struct_size<need) return nullptr;
    } else if constexpr (requires { p->base.base.struct_size; }) {
        if (p->base.base.struct_size<need) return nullptr;
    } // SelectedDisplay has only the registry byte count.
    if constexpr (requires { p->base.semantics; })
        if (p->base.semantics!=1) return nullptr;
    return p;
}

struct Session {
    uint64_t revision{};
    std::unordered_map<const TechnoTypeClass*,TypeView> types;
    std::unordered_map<int32_t,WeaponView> weapons;
    std::unordered_map<std::string,ImpactView> impacts;
    std::unordered_map<std::string,AttachmentView> attachments;
    std::unordered_map<std::string,DefenseView> shields;
    TriggerView trigger{};
    OptionsView options{};
    decltype(PhobosTriggerRulesV1::trigger_rules) trigger_rules{};
    decltype(PhobosShieldRulesV1::bind_defense) bind_defense{};
    decltype(PhobosTypeRulesV1::combat_rules) combat_rules{};
    decltype(PhobosTypeRulesV1::life_rules) life_rules{};
    decltype(PhobosTypeRulesV1::movement_rules) movement_rules{};
    decltype(PhobosTypeRulesV1::transport_rules) transport_rules{};
    decltype(PhobosTypeRulesV1::mount_rules) mount_rules{};
    decltype(PhobosTypeRulesV1::spawn_rules) spawn_rules{};
    decltype(PhobosTypeRulesV1::facility_rules) facility_rules{};
    decltype(PhobosTypeRulesV1::factory_rules) factory_rules{};
    decltype(PhobosSiteRulesV1::placement_rules) placement_rules{};
    decltype(PhobosTypeRulesV1::fire_rules) fire_rules{};
    decltype(PhobosTypeRulesV1::damage_rules) damage_rules{};
    decltype(PhobosTypeRulesV1::impact_rules) impact_rules{};
    decltype(PhobosTypeRulesV1::attachment_rules) attachment_rules{};
    decltype(PhobosTypeRulesV1::visibility_rules) visibility_rules{};
    decltype(PhobosTypeRulesV1::relation_rules) relation_rules{};
    decltype(PhobosHudRulesV1::display_options) display_options{};
    decltype(PhobosHudRulesV1::input_options) input_options{};
    decltype(PhobosEntryRulesV1::entry_style) entry_style{};
} session;

bool Active() {
    return session.revision && session.revision==GameModule().ServiceRevision() && RulesActive();
}
template<class F,class T>
bool Read(F read,const YR_SidebarConfigV2& cfg,const char* key,T& out) {
    if (read && read(&cfg,key,&out,sizeof(out))==1 && out.present) return true;
    out={};
    return false;
}

// Configuration only. Preserve section iteration even if a nested read
// resets the host INI cursor. The two sources may name the same type.
template<class Map,class Bind>
void Registered(const YR_SidebarConfigV2& cfg,YR_ListEntriesV1 list,
                const char* group,Map& result,Bind bind) {
    if (!list) return;
    std::vector<std::string> names;
    const auto visit=+[](void* context,const char* name) {
        if (name && *name && std::strlen(name)<128)
            static_cast<std::vector<std::string>*>(context)->emplace_back(name);
    };
    list(cfg.context,YR_INI_RULES,group,visit,&names);
    list(cfg.context,YR_INI_MAP,group,visit,&names);
    for (const auto& name:names) {
        if (result.contains(name)) continue;
        typename Map::mapped_type value{};
        if (bind(name.c_str(),value)) result.emplace(name,value);
    }
}
template<class Map,class Key>
const typename Map::mapped_type* Find(const Map& map,Key key) {
    if (!Active() || map.empty()) return nullptr;
    auto it=map.find(key);
    return it==map.end()?nullptr:&it->second;
}
}

void Clear() { session={}; }
void Begin(const YR_SidebarConfigV2& cfg,YR_ListEntriesV1 list) {
    if (!RulesActive()) return;
    session.revision=GameModule().ServiceRevision();
    if (const auto* p=RuleTail<PhobosTriggerRulesV1>(PH_AI_CONDITIONS_SERVICE,1,
            offsetof(PhobosTriggerRulesV1,trigger_rules)+sizeof(session.trigger_rules)))
        session.trigger_rules=p->trigger_rules;
    if (const auto* p=RuleTail<PhobosShieldRulesV1>(YR_SHIELD_POLICY_SERVICE,1,
            offsetof(PhobosShieldRulesV1,bind_defense)+sizeof(session.bind_defense)))
        session.bind_defense=p->bind_defense;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,combat_rules)+sizeof(session.combat_rules)))
        session.combat_rules=p->combat_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,life_rules)+sizeof(session.life_rules)))
        session.life_rules=p->life_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,movement_rules)+sizeof(session.movement_rules)))
        session.movement_rules=p->movement_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,transport_rules)+sizeof(session.transport_rules)))
        session.transport_rules=p->transport_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,mount_rules)+sizeof(session.mount_rules)))
        session.mount_rules=p->mount_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,spawn_rules)+sizeof(session.spawn_rules)))
        session.spawn_rules=p->spawn_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,facility_rules)+sizeof(session.facility_rules)))
        session.facility_rules=p->facility_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,factory_rules)+sizeof(session.factory_rules)))
        session.factory_rules=p->factory_rules;
    if (const auto* p=RuleTail<PhobosSiteRulesV1>(PH_PLACING_SERVICE,1,
            offsetof(PhobosSiteRulesV1,placement_rules)+sizeof(session.placement_rules)))
        session.placement_rules=p->placement_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,fire_rules)+sizeof(session.fire_rules)))
        session.fire_rules=p->fire_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,damage_rules)+sizeof(session.damage_rules)))
        session.damage_rules=p->damage_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,impact_rules)+sizeof(session.impact_rules)))
        session.impact_rules=p->impact_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,attachment_rules)+sizeof(session.attachment_rules)))
        session.attachment_rules=p->attachment_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,visibility_rules)+sizeof(session.visibility_rules)))
        session.visibility_rules=p->visibility_rules;
    if (const auto* p=RuleTail<PhobosTypeRulesV1>(PH_TECHNO_POLICY_SERVICE,1,
            offsetof(PhobosTypeRulesV1,relation_rules)+sizeof(session.relation_rules)))
        session.relation_rules=p->relation_rules;
    if (const auto* p=RuleTail<PhobosHudRulesV1>("Phobos.HUD",1,
            offsetof(PhobosHudRulesV1,display_options)+sizeof(session.display_options)))
        session.display_options=p->display_options;
    if (const auto* p=RuleTail<PhobosHudRulesV1>("Phobos.HUD",1,
            offsetof(PhobosHudRulesV1,input_options)+sizeof(session.input_options)))
        session.input_options=p->input_options;
    if (const auto* p=RuleTail<PhobosEntryRulesV1>("Phobos.SelectedDisplay",1,
            offsetof(PhobosEntryRulesV1,entry_style)+sizeof(session.entry_style)))
        session.entry_style=p->entry_style;
    Read(session.display_options,cfg,"AudioVisual",session.options.display_options);
    Read(session.input_options,cfg,"Phobos",session.options.input_options);
    ReadTrigger(cfg,"AI",session.trigger);
    if (session.attachment_rules)
        Registered(cfg,list,"AttachmentTypes",session.attachments,[&](const char* name,AttachmentView& out) {
            return Read(session.attachment_rules,cfg,name,out.attachment_rules);
        });
    if (session.bind_defense)
        Registered(cfg,list,"ShieldTypes",session.shields,[&](const char* name,DefenseView& out) {
            return Read(session.bind_defense,cfg,name,out.bind_defense);
        });
}

void BindType(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& type) {
    if (!Active()) return;
    const char* name=type.Name();
    TypeView out{};
    bool any=false;
    if (Read(session.combat_rules,cfg,name,out.combat_rules)) any=true;
    if (Read(session.life_rules,cfg,name,out.life_rules)) any=true;
    if (Read(session.movement_rules,cfg,name,out.movement_rules)) any=true;
    if (Read(session.transport_rules,cfg,name,out.transport_rules)) any=true;
    if (Read(session.mount_rules,cfg,name,out.mount_rules)) any=true;
    if (Read(session.spawn_rules,cfg,name,out.spawn_rules)) any=true;
    if ((type.Fetch_RTTI()==RTTI_BUILDINGTYPE || type.Fetch_RTTI()==RTTI_INFANTRYTYPE) &&
        Read(session.facility_rules,cfg,name,out.facility_rules)) {
        // The policy snapshot also owns the default (no flag). A map view
        // must never re-enable a factor disabled in the saved policy.
        if ((out.facility_rules.present & 1u) &&
            (TechnoPolicy::Capabilities() & PH_TECHNO_CAP_POWER_PLANT_DAMAGE))
            out.facility_rules.present &= ~1u;
        if (out.facility_rules.present) any=true;
    }
    if (out.facility_rules.present & (1u<<9)) {
        auto& text=out.facility_rules.engineer_progress_offset;
        const auto* end=static_cast<const char*>(std::memchr(text,0,sizeof(text)));
        const char* at=text;
        auto number=[&](int& value) {
            while (at<end && (*at==' ' || *at=='\t')) ++at;
            auto r=std::from_chars(at,end,value);
            at=r.ptr;
            while (at<end && (*at==' ' || *at=='\t')) ++at;
            return r.ec==std::errc{} && value>=-8192 && value<=8192;
        };
        int x{},y{};
        if (end && number(x) && at<end && *at++==',' && number(y) && at==end) {
            out.capture_x=x;
            out.capture_y=y;
        }
    }
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE && Read(session.factory_rules,cfg,name,out.factory_rules)) any=true;
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE && session.placement_rules) {
        PH_DeployFormsV1 forms{};
        if (session.placement_rules(&cfg,name,&forms.base,sizeof(forms))==1 && forms.base.present) {
            out.placement_rules=forms.base;
            any=true;
            const auto& b=static_cast<const BuildingTypeClass&>(type);
            if ((forms.base.present & 8) && forms.extra && !b.IsCanPlaceAnywhere) {
                // Bind only the two variants reachable at the main building's
                // fixed facing. No string parsing or registry walks on hover.
                const auto direction=unsigned(DirType(b.Deploy_Facing()).As_Dir32());
                auto pick=[&](const char* list) -> BuildingTypeClass* {
                    if (!std::memchr(list,0,sizeof(forms.land))) return nullptr;
                    const std::string text(list);
                    std::vector<std::string> ids;
                    constexpr char sep[]=", \t\r\n";
                    for (auto at=text.find_first_not_of(sep);at!=text.npos;) {
                        const auto end=text.find_first_of(sep,at);
                        ids.emplace_back(text.substr(at,end-at));
                        at=text.find_first_not_of(sep,end);
                    }
                    if (ids.empty()) return nullptr;
                    const auto& id=ids[SiteValues::FormIndex(direction,unsigned(ids.size()))];
                    const auto idx=BuildingTypeClass::From_Name(id.c_str());
                    if (unsigned(idx)>=unsigned(BuildingTypes.Count())) return nullptr;
                    auto* form=BuildingTypes[idx];
                    return form && form->BuildCat==b.BuildCat && !form->IsCanPlaceAnywhere ? form : nullptr;
                };
                if (forms.base.present & 16) out.deploy_land=pick(forms.land);
                if (forms.base.present & 32) out.deploy_water=pick(forms.water);
            }
        }
    } else if (Read(session.placement_rules,cfg,name,out.placement_rules)) any=true;
    if (Read(session.visibility_rules,cfg,name,out.visibility_rules)) any=true;
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE && Read(session.relation_rules,cfg,name,out.relation_rules)) any=true;
    if (Read(session.entry_style,cfg,name,out.entry_style)) any=true;
    if (any) session.types.insert_or_assign(&type,out);
}
bool HaveWeapons() { return Active() && session.fire_rules; }
bool HaveImpacts() { return Active() && (session.damage_rules || session.impact_rules); }
void BindWeapon(const YR_SidebarConfigV2& cfg,const char* name,int32_t id) {
    WeaponView out{};
    if (HaveWeapons() && id>=0 && Read(session.fire_rules,cfg,name,out.fire_rules))
        session.weapons.insert_or_assign(id,out);
}
void BindImpact(const YR_SidebarConfigV2& cfg,const char* name) {
    if (!HaveImpacts() || !name) return;
    ImpactView out{};
    const bool damage=Read(session.damage_rules,cfg,name,out.damage_rules);
    const bool impact=Read(session.impact_rules,cfg,name,out.impact_rules);
    if (damage || impact) session.impacts.insert_or_assign(name,out);
}
bool ReadTrigger(const YR_SidebarConfigV2& cfg,const char* section,TriggerView& out) {
    out={};
    return Active() && Read(session.trigger_rules,cfg,section,out.trigger_rules);
}
const TypeView* Type(const TechnoTypeClass* type) { return Find(session.types,type); }
const WeaponView* Weapon(int32_t index) { return Find(session.weapons,index); }
const ImpactView* Impact(const char* name) { return name ? Find(session.impacts,name) : nullptr; }
const AttachmentView* Attachment(const char* name) { return name ? Find(session.attachments,name) : nullptr; }
const DefenseView* Defense(const char* name) { return name ? Find(session.shields,name) : nullptr; }
const TriggerView* Trigger() { return Active() && session.trigger.trigger_rules.present ? &session.trigger : nullptr; }
const OptionsView* Options() {
    return Active() && (session.options.display_options.present || session.options.input_options.present)
        ? &session.options : nullptr;
}
}
