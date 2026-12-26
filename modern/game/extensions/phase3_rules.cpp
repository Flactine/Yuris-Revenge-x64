// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "phase3_rules.h"
#include "local_scene.h"
#include "team_decisions_runtime.h"
#include "yrpp_b2_build.h"
#include "yrpp_world_override_access.h"
#include "yrpp_b2_access.h"
#include "b2_p5_access.h"
#include "rules.h"
#include "yrpp_b_keep.h"
#include <cstddef>
static_assert(offsetof(YR_ScenarioRulesDataV1,keep_buildings)==4);
static_assert(offsetof(YR_ScenarioRulesDataV1,shrapnel_ground)==124);
static_assert(offsetof(YR_ScenarioRulesDataV1,keep_defenses)==128);
static_assert(sizeof(YR_ScenarioRulesDataV1)==152);
#include "limbo_kill.h"
#include "phase3_rule_prefix.h"
#include "rules_session.h"
#include "extension_host.h"
#include "globals.h"
#include "_rules.h"
#include "ccini.h"
#include "service_lookup.h"
#include "techtype.h"
#include "bullettype.h"
#include "warhead.h"
#include "_weapon.h"
#include "weapon.h"
#include "suprtype.h"
#include "terrtype.h"
#include "overtype.h"
#include "animtype.h"
#include "ptype.h"
#include "psystype.h"
#include "house.h"
#include "houstype.h"
#include "counter_runtime.h"
#include "game/ares_slot_colors.h"
#include "scheme.h"
#include <unordered_map>

extern CCINIClass ArtINI;

namespace GameExtensions::Phase3Rules {
namespace {
// Query each provider once per service epoch. Copy only a whole-pointer
// prefix jointly covered by the registered byte length and the table.
template<class T>
T Prefix(const char* id) {
    auto& mod = GameModule();
    return RulePrefix::Query<T>([&](uint32_t bytes) { return mod.FindService(id,1,bytes); });
}

struct Providers {
    YR_ProjectileRulesV1 projectile;
    YR_WorldRulesV1 world;
    YR_SuperRulesV1 super;
    YR_AIPlanningV1 ai;
    YR_ArtRulesV1 art;
    uint64_t epoch;
};

Providers tables{};
const Providers& Tables() {
    const auto epoch = GameModule().ServiceRevision();
    if (epoch != tables.epoch) {
        tables = {Prefix<YR_ProjectileRulesV1>(YR_PROJECTILE_RULES_SERVICE),
                  Prefix<YR_WorldRulesV1>(YR_WORLD_RULES_SERVICE),
                  Prefix<YR_SuperRulesV1>(YR_SUPER_RULES_SERVICE),
                  Prefix<YR_AIPlanningV1>(YR_AI_PLANNING_SERVICE),
                  Prefix<YR_ArtRulesV1>(YR_ART_RULES_SERVICE),epoch};
    }
    return tables;
}

// No registry or type scans on game ticks. Store only configured types and
// never insert on a read. These tables contain no borrowed INI strings.
template<class Key, class Value>
struct ByType {
    std::unordered_map<Key,Value> values;

    template<class Callback>
    void load(Key key, const YR_RuleSourceV1& source, Callback fn) {
        if (!fn) return;
        Value v{};
        if (fn(&source,&v,sizeof(v)) == 1 && v.present) values.insert_or_assign(key,v);
        else if (!values.empty()) values.erase(key);
    }

    const Value* find(Key key) const {
        if (values.empty() || !RulesActive()) return nullptr;
        const auto it = values.find(key);
        return it == values.end() ? nullptr : &it->second;
    }
};
struct AnimRemap {
    struct Options { bool invoker,lit; };
    std::unordered_map<const AnimTypeClass*,Options> options;
    char scheme[128]{};
    unsigned revision{};
    int index=-1;
    bool enabled{};
};
struct Config {
    AnimRemap remap;
    std::unordered_map<const SuperWeaponTypeClass*,int> tabs;
    ByType<const BulletTypeClass*,YR_TrajectoryDataV1> trajectory;
    ByType<const BulletTypeClass*,YR_ProjectilePayloadDataV1> payload;
    ByType<const BulletTypeClass*,BoundTravel> travel;
    ByType<const SuperWeaponTypeClass*,BoundDelivery> delivery;
    ByType<const SuperWeaponTypeClass*,YR_LimboKillDataV1> limboKill;
    ByType<const TerrainTypeClass*,YR_TerrainRulesDataV1> terrain;
    ByType<const OverlayTypeClass*,YR_OverlayRulesDataV1> overlay;
    ByType<const TechnoTypeClass*,YR_TechnoArtDataV1> art;
    ByType<const AnimTypeClass*,YR_AnimationRulesDataV1> animation;
    ByType<const ObjectTypeClass*,YR_ParticleRulesDataV1> particle;
    ByType<const WeaponTypeClass*,YR_BeamRulesDataV1> beam;
    ByType<const TechnoTypeClass*,YR_AudioRulesDataV1> audio;
    YR_ScenarioRulesDataV1 scenario{};
    Battle::KeepDefaults keep{};
    YR_BaseSiegeRulesV1 base{};
    int campaignRange=-1;
    YR_TaskBudgetDataV1 budget{};
    YR_SupportRulesDataV1 support{};
    YR_SceneRulesDataV1 scene{};
};
Config data;

YR_RuleSourceV1 Source(const YR_SidebarConfigV2& cfg, YR_EntryExistsV1 has, const ObjectTypeClass& type) {
    const char* art = type.Graphic_Name();
    return {sizeof(YR_RuleSourceV1),&cfg,has,type.Name(),art && *art ? art : nullptr};
}

template<class Value, class Callback>
void Global(Value& v, const YR_RuleSourceV1& source, Callback fn) {
    if (!fn || fn(&source,&v,sizeof(v)) != 1) v = {};
}

template<class Value>
const Value* Current(const Value& v) {
    return v.present && RulesActive() ? &v : nullptr;
}
}

bool Available() {
    if (const auto* pipeline=Pipeline::Get(true); pipeline && (pipeline->compile || pipeline->choose)) return true;
    const auto& p = Tables();
    const auto* plans=B2::Super();
    // Discovery precedes revision binding. No callback runs here.
    const auto* world=Policies::Tail<YR_MapPlansV1>(YR_WORLD_RULES_SERVICE);
    const auto* build=Policies::Tail<YR_BuildPlansV1>(YR_WORLD_RULES_SERVICE);
    const auto* choices=Policies::Tail<YR_WorldChoicesV1>(YR_WORLD_RULES_SERVICE);
    return B2::WorldOverride(true) || (choices && choices->base.base.base.semantics==1 && choices->choose) ||
           (plans && (plans->tab || plans->weeds)) ||
           (world && world->base.semantics==1 && world->save) ||
           (build && build->base.base.semantics==1 && (build->preview || build->deploy)) ||
           p.projectile.trajectory || p.projectile.payload || p.super.delivery || p.super.limbo_kill ||
           p.world.scenario || p.world.terrain || p.world.overlay ||
           p.ai.base_rules || p.ai.task_budget || p.ai.support_rules ||
           p.art.type_art || p.art.animation || p.art.particle ||
           p.art.beam || p.art.audio || p.art.scene;
}

int SuperTab(const SuperWeaponTypeClass* type) {
    if (!type || data.tabs.empty() || !RulesActive()) return 1;
    const auto it=data.tabs.find(type);
    return it==data.tabs.end() ? 1 : it->second;
}
bool HasDelivery() { return RulesActive() && Tables().super.delivery; }
// Map INI parsing precedes binding the session revision. Keep explicit empty
// overrides only when this service epoch supplies the optional rule.
bool KeepEmptyLimboKill(const char* key) {
    const auto& api=Tables().super;
    if (!key || !api.limbo_kill) return false;
    if (api.keep_empty) return api.keep_empty(key)!=0;
    // Older providers return a mask without the optional policy.
    return !_strnicmp(key,"LimboKill.",10) &&
        (!_stricmp(key+10,"IDs") || !_stricmp(key+10,"Counts") ||
         !_stricmp(key+10,"AffectsHouse") || !_stricmp(key+10,"Affected"));
}
bool HasLimboKill() { return RulesActive() && Tables().super.limbo_kill; }
bool HasBeam() { return RulesActive() && Tables().art.beam; }

void Clear() {
    LocalScene::Stop();
    TeamDecisions::Clear();
    tables = {};
    data = {};
}

void Begin(const YR_SidebarConfigV2& cfg, YR_EntryExistsV1 has) {
    if (!RulesActive() || !Available()) return;
    const auto& p = Tables();
    const YR_RuleSourceV1 global{sizeof(YR_RuleSourceV1),&cfg,has,nullptr,nullptr};
    // Clear before calling a prefix-only provider. Even malformed bits cannot
    // enable a field that was never written.
    data.scenario={};
    data.scenario.keep_buildings=data.scenario.keep_defenses=data.scenario.keep_infantry=
        data.scenario.keep_units=data.scenario.keep_aircraft=-1;
    data.scenario.gather_mcv=-1;
    Global(data.scenario,global,p.world.scenario);
    auto& s=data.scenario;
    const auto flag=[&](uint32_t bit,int value) {
        if (unsigned(value)>1) s.present&=~bit;
        return (s.present&bit) ? value : -1;
    };
    data.keep={flag(YR_SCENARIO_KEEP_BUILDINGS,s.keep_buildings),flag(YR_SCENARIO_KEEP_DEFENSES,s.keep_defenses),
        flag(YR_SCENARIO_KEEP_INFANTRY,s.keep_infantry),flag(YR_SCENARIO_KEEP_UNITS,s.keep_units),
        flag(YR_SCENARIO_KEEP_AIRCRAFT,s.keep_aircraft)};
    flag(YR_SCENARIO_GATHER_MCV,s.gather_mcv);
    data.campaignRange=-1;
    if (!p.ai.base_rules || p.ai.base_rules(&global,&data.base.base,sizeof(data.base))!=1)
        data.base={};
    if (p.ai.base_rules) {
        const auto& base=data.base.base;
        int limit=(base.present & YR_BASE_RULES_ADJACENT_MAX) ? base.adjacent_max : -1;
        // The host owns both layers. Never retain the borrowed map.
        constexpr auto key="AIAdjacentMax.Campaign";
        auto* layer=has && has(cfg.context,YR_INI_MAP,"AI",key) ? ConfigView::Map(cfg.context) : RuleINI;
        if (layer) {
            layer->Reset();
            limit=layer->Get_Int("AI",key,limit);
            layer->Reset();
        }
        data.campaignRange=limit;
    }
    Global(data.budget,global,p.ai.task_budget);
    Global(data.support,global,p.ai.support_rules);
    Global(data.scene,global,p.art.scene);
    LocalScene::Prepare(&data.scene);
    // The map override is only borrowed here. These definition families
    // have no shared techno/weapon loading pass or per-key reverse index.
    // Read each enabled family once on startup/restore, never world objects.
    auto visit = [&](const auto& types, auto bind) {
        for (int i = 0; i < types.Count(); ++i)
            if (const auto* type = types[i]) bind(type,Source(cfg,has,*type));
    };
    if (p.projectile.trajectory || p.projectile.payload || p.art.particle)
        visit(BulletTypes,[&](auto* t,const auto& src) {
            data.trajectory.load(t,src,p.projectile.trajectory);
            if (p.projectile.payload) {
                BoundTravel v{};
                const bool ok=p.projectile.payload(&src,&v.base,sizeof(YR_ProjectileTravelV1))==1;
                if (ok && v.base.present) data.payload.values.insert_or_assign(t,v.base);
                else data.payload.values.erase(t);
                if (ok && v.travel_bytes>=sizeof(YR_ProjectileTravelV1) && v.radius>=0 && v.radius<=524288 &&
                    v.warhead[sizeof(v.warhead)-1]==0 && v.attenuation>=0. && v.attenuation<=32767. &&
                    v.edge>=0. && v.edge<=32767.) {
                    // Resolve once, never scan the warhead catalog on projectile ticks.
                    if (v.warhead[0]) v.impactWarhead=WarheadTypeClass::From_Name(v.warhead);
                    data.travel.values.insert_or_assign(t,v);
                }
                else data.travel.values.erase(t);
            }
            data.particle.load(t,src,p.art.particle);
        });
    if (p.world.terrain)
        visit(TerrainTypes,[&](auto* t,const auto& src){ data.terrain.load(t,src,p.world.terrain); });
    if (p.world.overlay)
        visit(OverlayTypes,[&](auto* t,const auto& src){ data.overlay.load(t,src,p.world.overlay); });
    auto& remap=data.remap;
    remap={};
    if (p.art.animation) {
        remap.enabled=true;
        constexpr auto group="AudioVisual";
        constexpr auto scheme="AnimRemapDefaultColorScheme";
        constexpr auto fallback="AnimRemapUseInvokerFallback";
        auto* map=ConfigView::Map(cfg.context);
        if (cfg.read) cfg.read(cfg.context,has && has(cfg.context,YR_INI_MAP,group,scheme) ?
            YR_INI_MAP : YR_INI_RULES,group,scheme,remap.scheme,sizeof(remap.scheme));
        const bool useInvoker=B2::ReadBool(map,group,fallback,B2::ReadBool(RuleINI,group,fallback,0));
        visit(AnimTypes,[&](auto* t,const auto& src){
            data.animation.load(t,src,p.art.animation);
            if (!t->AltPalette) return;
            const auto* sec=src.art_section ? src.art_section : src.section;
            remap.options.emplace(t,AnimRemap::Options{
                B2::ReadBool(&ArtINI,sec,"AltPalette.UseInvokerFallback",useInvoker)!=0,
                B2::ReadBool(&ArtINI,sec,"AltPalette.ApplyLighting",0)!=0});
        });
    }
    if (p.art.particle) {
        auto part = [&](auto* t,const auto& src){ data.particle.load(t,src,p.art.particle); };
        visit(ParticleTypes,part);
        visit(ParticleSystemTypes,part);
    }
}

void Type(const YR_SidebarConfigV2& cfg, YR_EntryExistsV1 has, const TechnoTypeClass& type) {
    if (!RulesActive()) return;
    const auto& art = Tables().art;
    if (!art.type_art && !art.audio) return;
    const auto source = Source(cfg,has,type);
    data.art.load(&type,source,art.type_art);
    data.audio.load(&type,source,art.audio);
}

void Super(const YR_SidebarConfigV2& cfg, YR_EntryExistsV1 has, const SuperWeaponTypeClass& type) {
    if (!RulesActive()) return;
    const YR_RuleSourceV1 src{sizeof(src),&cfg,has,type.Name(),nullptr};
    const auto* plans=B2::Super();
    const auto delivery=Tables().super.delivery;
    const int tab=ResolveTab(plans,src,[&]() {
        if (!delivery) return 1;
        int value=RuleINI ? RuleINI->Get_Int(type.Name(),"TabIndex",1) : 1;
        if (auto* map=ConfigView::Map(cfg.context)) value=map->Get_Int(type.Name(),"TabIndex",value);
        return value;
    });
    if (tab!=1) data.tabs.insert_or_assign(&type,tab);
    else data.tabs.erase(&type);
    BoundDelivery bound{};
    auto& r=bound.rule;
    if (delivery && delivery(&src,&r,sizeof(r))==1 && r.present) {
        if (plans && plans->weeds && !type.UseChargeDrain && (r.present&YR_DELIVERY_USE_WEEDS) && r.use_weeds) {
            YR_WeedPlanV1 plan{};
            plan.struct_size=sizeof(plan);
            if (plans->weeds(&src,&r,Rule ? Rule->WeedCapacity : 0,&plan)==1) ApplyWeeds(bound,plan);
        }
        data.delivery.values.insert_or_assign(&type,bound);
    } else data.delivery.values.erase(&type);
    const auto fn=Tables().super.limbo_kill;
    if (!fn) data.limboKill.values.erase(&type);
    else data.limboKill.load(&type,{sizeof(YR_RuleSourceV1),&cfg,has,type.Name(),nullptr},fn);
}

void Weapon(const YR_SidebarConfigV2& cfg, YR_EntryExistsV1 has, const char* name, int32_t index) {
    if (!RulesActive() || unsigned(index)>=unsigned(Weapons.Count()) || !Weapons[index]) return;
    data.beam.load(Weapons[index],{sizeof(YR_RuleSourceV1),&cfg,has,name,nullptr},Tables().art.beam);
}

const YR_TrajectoryDataV1* Trajectory(const BulletTypeClass* t) { return data.trajectory.find(t); }
const BoundTravel* Travel(const BulletTypeClass* t) { return data.travel.find(t); }
const YR_ProjectilePayloadDataV1* Payload(const BulletTypeClass* t) { return data.payload.find(t); }
const BoundDelivery* Bound(const SuperWeaponTypeClass* t) { return data.delivery.find(t); }
const YR_SuperDeliveryDataV1* Delivery(const SuperWeaponTypeClass* t) {
    const auto* b=Bound(t);
    return b ? &b->rule : nullptr;
}
const YR_LimboKillDataV1* LimboKill(const SuperWeaponTypeClass* t) { return data.limboKill.find(t); }
void ApplyLimboKill(HouseClass& owner,const SuperWeaponTypeClass& type) {
    const auto* rule=LimboKill(&type);
    if (!rule || !HasLimboKill()) return;
    const auto snapshot=*rule;
    LimboKillPlan::Apply(snapshot,owner,[](auto visit) {
        for (int i=0;i<Houses.Count();++i) if (auto* house=Houses[i]) visit(*house);
    },[](HouseClass& source,HouseClass& target) { return source.Is_Ally(&target); },
    [](HouseClass& target) { return target.Class && !_stricmp(target.Class->IniName,"Neutral"); },
    [](HouseClass& house,int group,int amount) { return Counters::RevokeVirtualGroup(house,group,amount); },
    Tables().super.accepts);
}
const YR_ScenarioRulesDataV1* Scenario() { return Current(data.scenario); }
// A service revision change cannot invalidate counts already accumulated.
// Keep only copied scalars until EndRules or a fresh BeginRules clears data.
bool KeepsAlive(const TechnoTypeClass& type,bool native) noexcept {
    return data.keep.Applies(type,native);
}
const YR_TerrainRulesDataV1* Terrain(const TerrainTypeClass* t) { return data.terrain.find(t); }
const YR_OverlayRulesDataV1* Overlay(const OverlayTypeClass* t) { return data.overlay.find(t); }
const YR_BaseRulesDataV1* Base() { return Current(data.base.base); }
bool BaseOption(uint32_t bit) {
    const auto* rules=Base();
    if (!rules || !(rules->present&bit)) return false;
    switch (bit) {
        case YR_BASE_RULES_SPAWN_BIAS:return data.base.spawn_bias==1;
        case YR_BASE_RULES_FORBID_YARD:return data.base.forbid_yard==1;
        case YR_BASE_RULES_NODE_WALLS:return data.base.node_walls==1;
        case YR_BASE_RULES_CLEAN_WALL:return data.base.clean_wall==1;
        default:return false;
    }
}
int NodeRange(bool campaign) {
    if (campaign) return data.campaignRange>=0 && RulesActive() ? data.campaignRange : -1;
    const auto* v=Base();
    return v && (v->present & YR_BASE_RULES_ADJACENT_MAX) ? v->adjacent_max : -1;
}
int SiegeThreshold() {
    auto* rules=Base();
    constexpr auto required=YR_BASE_RULES_SELL_HEALTH|YR_BASE_RULES_ASSISTED;
    return rules && (rules->present&required)==required && data.base.assisted==1 &&
        unsigned(data.base.sell_health_percent)<=100 ? data.base.sell_health_percent : 0;
}
const YR_TaskBudgetDataV1* Budget() { return Current(data.budget); }
const YR_SupportRulesDataV1* Support() { return Current(data.support); }
const YR_TechnoArtDataV1* Art(const TechnoTypeClass* t) { return data.art.find(t); }
const YR_AnimationRulesDataV1* Animation(const AnimTypeClass* t) { return data.animation.find(t); }
int DefaultAnimScheme() {
    auto& r=data.remap;
    if (!r.enabled || !RulesActive() || !ColorSchemes.Count()) return -1;
    // Resolve the configured name at most once per scheme registry revision.
    // The existing name lookup scans color definitions, never world objects.
    if (r.index<0 || r.revision!=AresUI::SchemeRevision) {
        const int named=*r.scheme ? Fetch_Scheme_Index_By_Name(r.scheme) : -1;
        r.index=named<0 ? 0 : named;
        r.revision=AresUI::SchemeRevision;
    }
    return r.index<ColorSchemes.Count() ? r.index : -1;
}
int UnownedAnimScheme(const AnimTypeClass* type,const HouseClass* invoker) {
    const auto& options=data.remap.options;
    if (options.empty() || !RulesActive()) return -1;
    const auto it=options.find(type);
    if (it==options.end()) return -1;
    const int base=it->second.invoker && invoker && invoker->Scheme>0 && invoker->Scheme<=ColorSchemes.Count()
        ? invoker->Scheme-1 : DefaultAnimScheme();
    if (base<0 || !ColorSchemes[base]) return -1;
    if (it->second.lit && base+1<ColorSchemes.Count()) {
        const auto* lit=ColorSchemes[base+1];
        const char* name=ColorSchemes[base]->Name;
        if (lit && name && lit->Name && !_stricmp(lit->Name,name)) return base+1;
    }
    return base;
}
const YR_ParticleRulesDataV1* Particle(const ObjectTypeClass* t) { return data.particle.find(t); }
const YR_BeamRulesDataV1* Beam(int32_t index) {
    return unsigned(index)<unsigned(Weapons.Count()) ? data.beam.find(Weapons[index]) : nullptr;
}
int LaserDepth(const WeaponTypeClass* weapon,int64_t buildingOffset) {
    // Mix clamps the building's muzzle offset before adding the weapon
    // adjustment. Apply it once at creation, even on a stationary beam.
    const int native=buildingOffset>0 ? 0 : buildingOffset<INT16_MIN ? INT16_MIN : int(buildingOffset);
    const auto* rule=weapon ? data.beam.find(weapon) : nullptr;
    if (!rule || !(rule->present&YR_BEAM_LASER_Z)) return native;
    const int64_t depth=int64_t(native)+rule->laser_z;
    // Out-of-range INI data must not wrap the signed depth delta or
    // overflow the subsequent subtraction of the muzzle altitude.
    return depth<INT16_MIN || depth>INT16_MAX ? native : int(depth);
}
// Both coordinates originate in 32-bit tactical pixels. Widen before the
// subtraction and the single configured adjustment, then narrow once.
static constexpr int BoltOffset(int64_t pixels,uint32_t flags,int32_t adjust) {
    // If the configured depth cannot be represented, retain the original
    // nonpositive building offset. Also bound a wide native subtraction.
    const int native=pixels>0 ? 0 : pixels<INT_MIN ? INT_MIN : int(pixels);
    if (pixels>0 && !(flags&YR_BEAM_UNCLAMP_BOLT)) pixels=0;
    if (flags&YR_BEAM_BOLT_Z) pixels+=adjust;
    return pixels>INT_MAX || pixels<INT_MIN ? native : int(pixels);
}
static_assert(BoltOffset(15,0,7)==0 && BoltOffset(15,YR_BEAM_BOLT_Z,-5)==-5 &&
    BoltOffset(15,YR_BEAM_UNCLAMP_BOLT|YR_BEAM_BOLT_Z,-5)==10 &&
    BoltOffset(-17,YR_BEAM_BOLT_Z,5)==-12 &&
    BoltOffset(INT_MIN,YR_BEAM_BOLT_Z,-1)==INT_MIN &&
    BoltOffset(INT_MAX,YR_BEAM_UNCLAMP_BOLT|YR_BEAM_BOLT_Z,1)==0 &&
    BoltOffset(-17,YR_BEAM_BOLT_Z,INT_MIN)==-17 &&
    BoltOffset(1,YR_BEAM_UNCLAMP_BOLT|YR_BEAM_BOLT_Z,INT_MAX)==0);
int BoltDepth(const WeaponTypeClass* weapon,int64_t buildingOffset) {
    const auto* rule=weapon ? data.beam.find(weapon) : nullptr;
    return BoltOffset(buildingOffset,rule ? rule->present : 0,rule ? rule->bolt_z : 0);
}
const YR_AudioRulesDataV1* Audio(const TechnoTypeClass* t) { return data.audio.find(t); }
const YR_SceneRulesDataV1* Scene() { return Current(data.scene); }

}
