// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "rule_views.h"
#include "pip_spacing.h"
#include "game/distribution.h"
#include "selection_visuals.h"
#include "scheme.h"
#include "shields.h"
#include "rules_session.h"
#include "game/spawn.h"
#include "extension_host.h"
#include "techtype.h"
#include "ccini.h"
#include "_rules.h"
#include "service_lookup.h"
#include "yrpp_b2_followup_access.h"
extern CCINIClass RA2MDINI;
#include "builtype.h"
#include "production_art.h"
#include "phase3_rules.h"
#include "power_enhancer.h"
#include "../enhancer_preview.h"
#include "game/building_index.h"
#include "infantry.h"
#include <map>
#include <algorithm>
#include "voc.h"
#include "unittype.h"
#include "placement_forms.h"
#include <array>
#include "../production_admission.h"
#include "infatype.h"
#include "building.h"
#include "construction_cover.h"
#include "terrain.h"
#include "terrtype.h"
#include "scenario.h"
#include "ccrand.h"
#include "house.h"
#include "session.h"
#include "counter_runtime.h"
#include "game/common_house.h"
#include "game/ares_bounty.h"
#include "animtype.h"
#include "conquer.h"
#include "game/ares_factories.h"
#include <bit>
#include "map.h"
#include "_map.h"
#include "cell.h"
#include "houstype.h"
#include "aircraft.h"
#include "airctype.h"
#include "side.h"
#include "theme.h"
#include <unordered_set>
extern CCINIClass ArtINI;
#include "globals.h"
#include "site_values.h"
#include "techno_policy.h"
#include <cstddef>
#include <charconv>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>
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

// Supplementary fields have no slot in the current service prefix. Read
// them only at bind time, with the same layer order as the typed callbacks.
struct Layers {
    const CCINIClass* map;
    const char* section;
    bool flag(const char* key,bool fallback) const {
        const bool base=RuleINI ? RuleINI->Get_Bool(section,key,fallback) : fallback;
        return map ? map->Get_Bool(section,key,base) : base;
    }
    int integer(const char* key,int fallback) const {
        const int base=RuleINI ? RuleINI->Get_Int(section,key,fallback) : fallback;
        return map ? map->Get_Int(section,key,base) : base;
    }
    double real(const char* key,double fallback) const {
        const auto read=[&](const CCINIClass* ini,double def) {
            if (!ini) return def;
            const double value=ini->Get_Float(section,key,def);
            return std::isfinite(value) ? value : def;
        };
        return read(map,read(RuleINI,fallback));
    }
};
#include "selection_visuals_bind.inc"
struct FactorySite {
    int direction=-1,bib=2,rows=2;
    BuildingTypeClass::AnimDataType roof{};
    bool hasRoof=false;
};
struct Directions {
    std::array<BuildingTypeClass*,32> land{},water{};
    std::unordered_set<const BuildingTypeClass*> valid;
    std::unordered_set<const BuildingTypeClass*> identities;
    std::array<short,32> landFrames{},waterFrames{};
    std::string shape,palette;
    bool count=false;
};
struct GridEntry {
    const TechnoTypeClass* type{};
    bool enhanced{},spatial{};
};
struct GridLink {
    HouseClass* owner{};
    int type{};
    long long supply{},budget{};
};
using Plans=PH_TypePlanRulesV1;
struct Session {
    decltype(Plans::type_plan) type_plan{};
    decltype(Plans::share) share{};
    decltype(Plans::decay) decay{};
    decltype(Plans::research) research{};
    std::map<int,GridEntry> grid;
    std::unordered_map<TechnoClass*,GridLink> links;
    std::unordered_map<HouseClass*,std::map<int,std::map<int,TechnoClass*>>> members;
    std::unordered_map<const HouseClass*,long long> budget;
    std::unordered_map<const TechnoTypeClass*,int> ranges;
    bool spatial{},mobile{},hasHealingKind{};
    const YR_BuildingPolicyV1* policy{};
    YR_BuildDefaultsV1 defaults{};
    std::unordered_map<const TechnoTypeClass*,SiteRules> facilities;
    struct HealSample { const HouseClass* owner{}; int frame{},houses{},extra{}; };
    std::array<std::array<HealSample,2>,32> shared{};
    std::unordered_map<const BuildingTypeClass*,Directions> directions;
    std::unordered_map<const BuildingTypeClass*,BuildingOptions> buildingOptions;
    BuildingOptions buildingDefaults;
    PlacementArt preview;
    PlacementGrid placeGrid;
    decltype(GameModule().ServiceRevision()) terrainRevision{};
    std::unordered_map<const TerrainTypeClass*,unsigned> terrain;
    bool passable{},coverTerrain{},coverTechno{};
    std::unordered_map<const BuildingTypeClass*,unsigned> gates;
    std::unordered_map<const BuildingTypeClass*,PlacementArt> previews;
    unsigned academyCountries{};
    struct Training { AresFactories::Mask allow,ignore; };
    std::unordered_map<const BuildingTypeClass*,std::map<int,Training>> training;
    bool directRally{},initialOccupancy{};
    int cleanAir{};
    std::vector<unsigned> pending;
    std::vector<uint64_t> watched;
    std::unordered_map<const BuildingTypeClass*,FactorySite> sites;
    std::unordered_set<std::string> upgrades;
    std::array<std::unordered_map<const BuildingTypeClass*,BuildingTypeClass::AnimDataType>,BUILDING_UPGRADE_MAX> upgradeArt;
    uint64_t revision{};
    std::unordered_map<const TechnoTypeClass*,TypeView> types;
    std::unordered_map<const TechnoTypeClass*,InterceptGuard> guards;
    std::unordered_map<int32_t,WeaponView> weapons;
    std::unordered_map<std::string,ImpactView> impacts;
    std::unordered_map<std::string,bool> alphaParticles,alphaWarheads;
    bool alphaDefault{},hideAlphaFlash{};
    int alphaDetail{},briefingTheme=-1;
    std::vector<int> briefingSideThemes;
    std::unordered_map<std::string,AttachmentView> attachments;
    std::unordered_map<std::string,DefenseView> shields;
    TriggerView trigger{};
    OptionsView options{};
    bool box=true,deploy=true,buildings{},haveLowSelection{},haveDeployPriority{};
    std::unordered_map<int,uint32_t> forbidKeys;
    PH_MovementRulesV1 movement_defaults{};
    PH_TransportRulesV1 transport_defaults{};
    bool revert_passenger_owner{true};
    PH_RelationRulesV1 relation_defaults{};
    PH_LifeRulesV1 protection{};
    bool keep_force_shield{};
    bool stopPlanningOnEnter{true},infantryAutoDeploy{},autoAmmoDeploy{};
    std::uint64_t enhancerPreview{};
    double prone_crawl{-1.}, prone_other{-1.}, dump_amount{};
    int drop_delay{5}, drop_end_delay{5};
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

#include "building_binding.inc"
void Clear() {
    PipSpacing::Reset();
    Distribution::mode={};
    SelectionVisuals::config={};
    if (session.policy && session.revision==GameModule().ServiceRevision()) session.policy->reset();
    session={};
}
#include "site_rules.inc"
#include "mobile_power.inc"
#include "drain_rules.inc"
#include "building_options.inc"
#include "placement_art.inc"
#include "occupation_rules.inc"
#include "construction_cover.inc"
static const Plans* PlanPrefix(uint32_t bytes) {
    const auto* p=RuleTail<PH_TypePlanRulesV1>(PH_TECHNO_POLICY_SERVICE,1,bytes);
    return p && p->base.base.semantics==1 && p->base.base.configure_type ? p : nullptr;
}
#define PH_PLAN_CALLBACK(field) PlanPrefix(offsetof(Plans,field)+sizeof(Plans::field))
bool LayerOption(const CCINIClass& ini,unsigned operation,int previous,int& result,const char* section) {
    if (!OfflineSession()) return false;
    const auto* cfg=YR::Spawn::Current();
    if (cfg && (cfg->mode==YR::Spawn::Mode::Network || cfg->replayFile[0] ||
        (cfg->recordReplay && cfg->mode!=YR::Spawn::Mode::Load))) return false;
    const auto* p=PH_PLAN_CALLBACK(layer);
    if (!p || !p->layer) return false;
    const CCINIClass* layer=&ini;
    PH_LayerInputV1 input{sizeof(input),operation,previous,&layer,
        [](void* ctx,const char* section,const char* key,int fallback,int boolean)->int32_t {
            const auto* view=*static_cast<const CCINIClass**>(ctx);
            if (!section || !key) return fallback;
            const_cast<CCINIClass*>(view)->Reset();
            const int value=boolean ? int(view->Get_Bool(section,key,fallback!=0)) : view->Get_Int(section,key,fallback);
            const_cast<CCINIClass*>(view)->Reset();
            return value;
        },section};
    int32_t value=previous;
    if (p->layer(&input,&value)!=1) return false;
    if (operation==PH_LAYER_UPDATES ? unsigned(value)>7 :
        operation==PH_LAYER_TRAFFIC ? unsigned(value)>1 :
        operation==PH_LAYER_ROTATION ? unsigned(value)>3 : operation!=PH_LAYER_SIGHT) return false;
    result=value;
    return true;
}
void Begin(const YR_SidebarConfigV2& cfg,YR_ListEntriesV1 list) {
    if (!RulesActive()) return;
    session.revision=GameModule().ServiceRevision();
    if (auto* p=PH_PLAN_CALLBACK(type_plan)) session.type_plan=p->type_plan;
    if (auto* p=PH_PLAN_CALLBACK(share)) session.share=p->share;
    if (auto* p=PH_PLAN_CALLBACK(decay)) session.decay=p->decay;
    if (auto* p=PH_PLAN_CALLBACK(research)) session.research=p->research;
    const Source planSource(ConfigView::Map(cfg.context));
    PH_DisplayPlanV1 display{sizeof(display)};
    const auto* ui=PH_PLAN_CALLBACK(display);
    const bool plannedDisplay=ui && ui->display && ui->display(&planSource,&display)==1 &&
        display.struct_size>=sizeof(display) && display.flash_frames>=0 && unsigned(display.enhancer_preview)<=1;
    int32_t stop=1;
    const auto* movement=PH_PLAN_CALLBACK(stop_planning);
    const bool plannedStop=movement && movement->stop_planning &&
        movement->stop_planning(&planSource,&stop)==1 && unsigned(stop)<=1;
#undef PH_PLAN_CALLBACK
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
    // General defaults are read once. Only fields with a documented global
    // scope may inherit them; a type-level explicit false always wins.
    if (session.life_rules) {
        Read(session.life_rules,cfg,"CombatDamage",session.protection);
        constexpr auto key="ForceShield.KeptOnDeploy";
        session.keep_force_shield=RuleINI && RuleINI->Get_Bool("CombatDamage",key,false);
        if (auto* map=ConfigView::Map(cfg.context))
            session.keep_force_shield=map->Get_Bool("CombatDamage",key,session.keep_force_shield);
    }
    const Layers general{ConfigView::Map(cfg.context),"General"};
    const Layers art{general.map,"AudioVisual"};
    BindVisualDefaults(art);
    PipSpacing::Bind(RuleINI,general.map);
    const Layers controls{general.map,"GlobalControls"};
    auto& dist=Distribution::mode;
    dist={};
    if (controls.flag("AllowDistributionCommand",false)) {
        dist.enabled=true;
        dist.allies=controls.flag("AllowDistributionCommand.AffectsAllies",true);
        dist.enemies=controls.flag("AllowDistributionCommand.AffectsEnemies",true);
        dist.wheel=controls.flag("AllowDistributionCommand.SpreadModeScroll",true);
        dist.changeSpread=controls.flag("AllowDistributionCommand.SpreadMode",true);
        dist.changeFilter=controls.flag("AllowDistributionCommand.FilterMode",true);
        dist.spread=std::clamp(RA2MDINI.Get_Int("Phobos","DefaultDistributionSpreadMode",2),0,3);
        dist.filter=std::clamp(RA2MDINI.Get_Int("Phobos","DefaultDistributionFilterMode",2),0,3);
        for (const auto* layer : {static_cast<const CCINIClass*>(RuleINI),general.map}) {
            if (!layer) continue;
            dist.start=layer->Get_VocType("AudioVisual","StartDistributionModeSound",VocType(dist.start));
            dist.end=layer->Get_VocType("AudioVisual","EndDistributionModeSound",VocType(dist.end));
            dist.add=layer->Get_VocType("AudioVisual","AddDistributionModeCommandSound",VocType(dist.add));
        }
    }
    session.briefingTheme=general.map ? int(general.map->Get_ThemeType("Basic","BriefingTheme",THEME_NONE)) : -1;
    // One configuration pass, bounded by side types; no live-frame scan.
    session.briefingSideThemes.resize(Sides.Count(),-1);
    for (int i=0;i<Sides.Count();++i) if (Sides[i]) {
        const char* name=Sides[i]->Name();
        auto theme=RuleINI ? RuleINI->Get_ThemeType(name,"BriefingTheme",THEME_NONE) : THEME_NONE;
        if (general.map) theme=general.map->Get_ThemeType(name,"BriefingTheme",theme);
        session.briefingSideThemes[i]=int(theme);
    }
    session.alphaDetail=std::max(0,art.integer("LightFlashAlphaImageDetailLevel",0));
    session.alphaDefault=art.flag("WarheadParticleAlphaImageIsLightFlash",false);
    session.hideAlphaFlash=RA2MDINI.Get_Bool("Phobos","HideLightFlashEffects",false);
    // No particle/warhead bind callback supplies these flags. Resolve only
    // registered type names once per rules generation; spawn queries are O(1).
    Registered(cfg,list,"Particles",session.alphaParticles,[&](const char* name,bool& value) {
        value=Layers{general.map,name}.flag("AlphaImage.IsLightFlash",false);return value;
    });
    Registered(cfg,list,"Warheads",session.alphaWarheads,[&](const char* name,bool& value) {
        value=Layers{general.map,name}.flag("Particle.AlphaImageIsLightFlash",session.alphaDefault);return true;
    });
    static std::uint64_t previewRevision{};
    if (plannedDisplay ? display.enhancer_preview!=0 : (art.flag("ShowPowerPlantEnhancerRange",true) &&
        RA2MDINI.Get_Bool("Phobos","ShowPowerPlantEnhancerRange",false)))
        session.enhancerPreview=++previewRevision;
    if (const auto* policy=PublishedBuildingPolicy()) {
        const auto src=Source(general.map);
        if (policy->begin(&src,&cfg,&session.defaults)) {
            session.policy=policy;
            session.mobile=session.defaults.mobile!=0;
            session.preview=session.defaults.preview;
            static_cast<YR_GridV1&>(session.placeGrid)=session.defaults.grid;
            BuildingDefaults(src);
        }
    }
    if (session.placement_rules && session.policy) BindTerrain(general.map,*session.policy);
    if (plannedStop) session.stopPlanningOnEnter=stop!=0;
    else if (session.movement_rules) session.stopPlanningOnEnter=general.flag("StopPlanningOnEnter",true);
    if (session.movement_rules) {
        session.infantryAutoDeploy=general.flag("InfantryAutoDeploy",false);
        session.prone_crawl=general.real("ProneSpeed.Crawls",-1.);
        session.prone_other=general.real("ProneSpeed.NoCrawls",-1.);
    }
    if (session.facility_rules) session.dump_amount=general.real("HarvesterDumpAmount",0.);
    if (session.spawn_rules) {
        session.drop_delay=general.integer("ParadropDelay",5);
        session.drop_end_delay=general.integer("ParadropEndDelay",5);
    }
    Read(session.movement_rules,cfg,"General",session.movement_defaults);
    Read(session.transport_rules,cfg,"General",session.transport_defaults);
    if (session.transport_rules)
        session.revert_passenger_owner=general.flag("Passengers.SyncOwner.RevertOnExit",true);
    Read(session.relation_rules,cfg,"General",session.relation_defaults);
    const bool haveDisplay=Read(session.display_options,cfg,"AudioVisual",session.options.display_options);
    if (plannedDisplay) {
        session.options.display_options.present|=1;
        session.options.display_options.selection_flash_duration=display.flash_frames;
        session.options.show_selection_flash=display.flash_frames>0;
    } else if (haveDisplay)
        session.options.show_selection_flash=RA2MDINI.Get_Bool("Phobos","ShowFlashOnSelecting",false);
    PH_InputFiltersV1 filters{};
    if (session.input_options && session.input_options(&cfg,"Phobos",&filters.base,sizeof(filters))==1) {
        session.options.input_options=filters.base;
        session.box=!(filters.base.present&64) || filters.box;
        session.deploy=!(filters.base.present&128) || filters.deploy;
        session.buildings=(filters.base.present&256) && filters.buildings;
    }
    ReadTrigger(cfg,"AI",session.trigger);
    if (session.attachment_rules)
        Registered(cfg,list,"AttachmentTypes",session.attachments,[&](const char* name,AttachmentView& out) {
            return Read(session.attachment_rules,cfg,name,out.attachment_rules);
        });
    if (session.bind_defense)
        Registered(cfg,list,"ShieldTypes",session.shields,[&](const char* name,DefenseView& out) {
            if (!Read(session.bind_defense,cfg,name,out.bind_defense)) return false;
            GameExtensions::Shield::RequireArmor(out.bind_defense.inherit_from);
            return true;
        });
}

#include "production_rules.inc"

void BindType(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& type) {
    if (!Active()) return;
    const char* name=type.Name();
    TypeView out{};
    bool any=false;
    const Layers local{ConfigView::Map(cfg.context),name};
    const auto kind=type.Fetch_RTTI();
    BindMemberStyle(local,type);
    // Only interceptor types take a slot. The existing service selects the
    // weapon for actual fire, using the same zero-based index.
    session.guards.erase(&type);
    if (local.flag("Interceptor",false)) {
        InterceptGuard g;
        g.weapon=local.integer("Interceptor.Weapon",0);
        g.delay=(std::max)(1,local.integer("Interceptor.TargetingDelay",1));
        constexpr auto cylinder="Interceptor.GuardRange.IsCylindrical";
        g.cylindrical=local.flag(cylinder,Layers{local.map,"CombatDamage"}.flag(cylinder,false));
        const auto ranges=[&](int* slots,const char* rookie,const char* veteran,const char* elite) {
            const double base=local.real(rookie,0.);
            const double middle=local.real(veteran,base);
            const auto leptons=[](double cells) {return int(std::clamp(cells,0.,2048.)*CELL_LEPTON);};
            slots[0]=leptons(base);
            slots[1]=leptons(middle);
            slots[2]=leptons(local.real(elite,middle));
        };
        ranges(g.range,"Interceptor.GuardRange","Interceptor.VeteranGuardRange","Interceptor.EliteGuardRange");
        ranges(g.minimum,"Interceptor.MinimumGuardRange","Interceptor.VeteranMinimumGuardRange","Interceptor.EliteMinimumGuardRange");
        for (const CCINIClass* layer : {static_cast<const CCINIClass*>(RuleINI),local.map}) {
            char text[256]{};
            if (!layer || !layer->Get_String(name,"Interceptor.CanTargetHouses","",text,sizeof(text))) continue;
            char* context=nullptr;
            int mask=0;
            for (auto* token=strtok_s(text,", \t",&context);token;token=strtok_s(nullptr,", \t",&context)) {
                if (!_stricmp(token,"All")) mask|=7;
                else if (!_stricmp(token,"Owner") || !_stricmp(token,"Self")) mask|=1;
                else if (!_stricmp(token,"Allies") || !_stricmp(token,"Ally")) mask|=2;
                else if (!_stricmp(token,"Team")) mask|=3;
                else if (!_stricmp(token,"Enemies") || !_stricmp(token,"Enemy")) mask|=4;
                else if (_stricmp(token,"None")) {mask=-1;break;}
            }
            if (mask>=0) g.houses=mask;
        }
        if (g.houses && unsigned(g.weapon)<TechnoTypeClass::MAX_WEAPONS)
            session.guards.emplace(&type,g);
    }
    // Resolve presentation-only country and sound names once per type bind.
    const auto bindPresentation=[&](const CCINIClass* ini) {
        if (!ini) return;
        out.cameo_required_houses=uint32_t(ini->Get_Owners(name,"Cameo.RequiredHouses",int(out.cameo_required_houses)));
        out.voice_enter_aggressive=int(ini->Get_VocType(name,"VoiceEnterAggressiveStance",VocType(out.voice_enter_aggressive)));
        out.voice_exit_aggressive=int(ini->Get_VocType(name,"VoiceExitAggressiveStance",VocType(out.voice_exit_aggressive)));
    };
    bindPresentation(RuleINI);bindPresentation(local.map);
    any=out.cameo_required_houses!=~0u || out.voice_enter_aggressive>=0 || out.voice_exit_aggressive>=0;
    if (session.policy) {
        const auto src=Source(local.map);
        if (kind==RTTI_BUILDINGTYPE) BindFactory(src,static_cast<const BuildingTypeClass&>(type));
        if (kind==RTTI_AIRCRAFTTYPE) {
            out.landing_dir=session.policy->product(&src,name,1,0);
            any|=out.landing_dir!=INT_MIN;
        } else if (kind==RTTI_UNITTYPE || kind==RTTI_INFANTRYTYPE) {
            out.roof=session.policy->product(&src,name,0,type.JumpJet || type.BalloonHover);
            any|=out.roof>=0;
        }
    }
    PH_DeployArtPlanV1 deployment{};
    auto& plan=deployment.base;
    plan.struct_size=sizeof(deployment);
    if (session.type_plan) {
        const Source src(local.map);
        const auto family=kind==RTTI_UNITTYPE ? YR_TECHNO_UNIT : kind==RTTI_INFANTRYTYPE ?
            YR_TECHNO_INFANTRY : kind==RTTI_AIRCRAFTTYPE ? YR_TECHNO_AIRCRAFT : YR_TECHNO_BUILDING;
        uint32_t facts=type.IsGattling ? PH_FACT_GATTLING : 0;
        if (kind==RTTI_UNITTYPE && static_cast<const UnitTypeClass&>(type).IsSimpleDeployer) facts|=PH_FACT_SIMPLE;
        if (kind==RTTI_INFANTRYTYPE && static_cast<const InfantryTypeClass&>(type).IsCrawling) facts|=PH_FACT_CRAWLS;
        if (session.type_plan(&src,name,family,facts,&plan)!=1 || plan.struct_size<sizeof(plan)) plan={};
    }
    const auto supplied=[&](uint32_t bit,bool valid) {
        if (!valid || !(plan.present&bit)) return false;
        out.plans|=bit;
        any=true;
        return true;
    };
    if (kind==RTTI_UNITTYPE && plan.present && deployment.deploy_art_present==1 &&
        unsigned(deployment.keep_visible|deployment.reverse_undeploy|deployment.use_unit_drawer)<=1 &&
        std::memchr(deployment.deploying_anims,0,sizeof(deployment.deploying_anims))) {
        out.deploy_art=true;
        out.deploy_keep_visible=deployment.keep_visible!=0;
        out.deploy_reverse=deployment.reverse_undeploy!=0;
        out.deploy_unit_drawer=deployment.use_unit_drawer!=0;
        any=true;
        // One rules bind, configured animation names only. Direction lookups
        // later use one vector slot, without scanning types or live objects.
        std::string_view names=deployment.deploying_anims;
        constexpr char separators[]=", \t\r\n";
        while (!names.empty()) {
            const auto begin=names.find_first_not_of(separators);
            if (begin==names.npos) break;
            names.remove_prefix(begin);
            const auto end=names.find_first_of(separators);
            const auto id=AnimTypeClass::From_Name(std::string(names.substr(0,end)).c_str());
            auto* animation=unsigned(id)<unsigned(AnimTypes.Count()) ? AnimTypes[id] : nullptr;
            if (!animation) {out.deploying_anims.clear();break;}
            out.deploying_anims.push_back(animation);
            if (end==names.npos) break;
            names.remove_prefix(end+1);
        }
    }
    if (kind==RTTI_UNITTYPE && (session.movement_rules || plan.present)) {
        auto& a=out.ammoDeploy;
        if (supplied(PH_PLAN_AMMO,plan.auto_min>=-1 && plan.auto_max>=-1 &&
                     plan.unlock_min>=-1 && plan.unlock_max>=-1)) {
            a={plan.auto_min,plan.auto_max,plan.unlock_min,plan.unlock_max,plan.delta};
        } else if (session.movement_rules) {
            a.autoMin=local.integer("Ammo.AutoDeployMinimumAmount",-1);
            a.autoMax=local.integer("Ammo.AutoDeployMaximumAmount",-1);
            a.unlockMin=local.integer("Ammo.DeployUnlockMinimumAmount",-1);
            a.unlockMax=local.integer("Ammo.DeployUnlockMaximumAmount",-1);
            a.delta=local.integer("Ammo.AddOnDeploy",0);
        }
        if (a.automatic()) session.autoAmmoDeploy=true;
        if (a.automatic() || a.unlockMin>=0 || a.unlockMax>=0 || a.delta) any=true;
        const bool simple=static_cast<const UnitTypeClass&>(type).IsSimpleDeployer;
        if (simple && supplied(PH_PLAN_LAND,unsigned(plan.check_path|plan.block_buildings|plan.custom_land)<=1 &&
                !(uint64_t(plan.blocked_land)>>LAND_COUNT))) {
            out.checkPath=plan.check_path!=0;
            out.blockBuildings=plan.block_buildings!=0;
            out.customLand=plan.custom_land!=0;
            out.blockedLand=plan.blocked_land;
        } else if (simple && session.movement_rules) {
            out.checkPath=local.flag("IsSimpleDeployer.ConsiderPathfinding",false);
            out.blockBuildings=local.flag("IsSimpleDeployer.DisallowOnBuildings",false);
            // Parse only this type's two lists at bind time. An unknown token
            // rejects its entire layer without losing the previous mask.
            static_assert(LAND_COUNT<=32);
            auto bindLand=[&](const CCINIClass* ini) {
                char buffer[512],*next=nullptr;
                if (!ini || !ini->Get_String(name,"IsSimpleDeployer.DisallowedLandTypes","",buffer,sizeof(buffer)) ||
                    std::strlen(buffer)>=sizeof(buffer)-1) return;
                uint32_t mask=0;
                if (_stricmp(buffer,"<none>") && _stricmp(buffer,"none")) {
                    constexpr auto sep=", \t";
                    for (auto* p=strtok_s(buffer,sep,&next);p;p=strtok_s(nullptr,sep,&next)) {
                        const auto land=Land_From_Name(p);
                        if (unsigned(land)>=LAND_COUNT) return;
                        mask|=1u<<land;
                    }
                }
                out.customLand=true;
                out.blockedLand=mask;
            };
            bindLand(RuleINI);
            bindLand(local.map);
            if (out.checkPath || out.blockBuildings || out.customLand) any=true;
        }
    }
    if (kind==RTTI_INFANTRYTYPE) {
        const bool crawl=static_cast<const InfantryTypeClass&>(type).IsCrawling;
        if (supplied(PH_PLAN_PRONE,std::isfinite(plan.prone))) out.prone_speed=plan.prone;
        else if (session.movement_rules) out.prone_speed=local.real("ProneSpeed",crawl ? session.prone_crawl : session.prone_other);
        if (supplied(PH_PLAN_AUTO,unsigned(plan.auto_deploy)<=1)) out.infantry_auto_deploy=plan.auto_deploy!=0;
        else if (session.movement_rules) out.infantry_auto_deploy=local.flag("InfantryAutoDeploy",session.infantryAutoDeploy);
        if (out.prone_speed>=0 || out.infantry_auto_deploy) any=true;
    }
    if (kind==RTTI_AIRCRAFTTYPE || kind==RTTI_UNITTYPE) {
        if (supplied(PH_PLAN_SPIN,std::isfinite(plan.spin))) out.crash_spin=plan.spin;
        else if (session.movement_rules) out.crash_spin=float(local.real("CrashSpin.Multiplier",1.));
        if (out.crash_spin!=1.f) any=true;
    }
    if (kind==RTTI_UNITTYPE && supplied(PH_PLAN_DUMP,std::isfinite(plan.dump_limit) && plan.dump_limit>=0))
        out.dump_amount=plan.dump_limit;
    else if (session.facility_rules && kind==RTTI_UNITTYPE) {
        out.dump_amount=float(local.real("HarvesterDumpAmount",session.dump_amount));
        if (out.dump_amount>0) any=true;
    }
    if (kind==RTTI_AIRCRAFTTYPE && supplied(PH_PLAN_DROP,plan.drop>=0 && plan.drop_end>=-1)) {
        out.drop_delay=plan.drop;
        out.drop_end_delay=plan.drop_end;
    } else if (session.spawn_rules && kind==RTTI_AIRCRAFTTYPE) {
        out.drop_delay=local.integer("ParadropDelay",session.drop_delay);
        out.drop_end_delay=local.integer("ParadropEndDelay",session.drop_end_delay);
        if (out.drop_delay!=5 || out.drop_end_delay!=5) any=true;
    }
    if (Read(session.combat_rules,cfg,name,out.combat_rules)) any=true;
    if (Read(session.life_rules,cfg,name,out.life_rules)) any=true;
    if ((kind==RTTI_UNITTYPE || kind==RTTI_BUILDINGTYPE) &&
        supplied(PH_PLAN_PROTECTION,unsigned(plan.keep_iron|plan.keep_force)<=1)) {
        out.keep_force_shield=plan.keep_force!=0;
        out.life_rules.present|=1;
        out.life_rules.iron_curtain_kept_on_deploy=plan.keep_iron;
    } else if (session.life_rules && (kind==RTTI_UNITTYPE || kind==RTTI_BUILDINGTYPE)) {
        constexpr auto key="ForceShield.KeptOnDeploy";
        bool keep=RuleINI ? RuleINI->Get_Bool(name,key,session.keep_force_shield) : session.keep_force_shield;
        if (auto* map=ConfigView::Map(cfg.context)) keep=map->Get_Bool(name,key,keep);
        out.keep_force_shield=keep;
        if (keep!=session.keep_force_shield) any=true;
    }
    if (Read(session.movement_rules,cfg,name,out.movement_rules)) any=true;
    if (kind==RTTI_UNITTYPE && supplied(PH_PLAN_TARGET,unsigned(plan.keep_target|plan.no_pursuit)<=1 &&
            plan.weapon>=-1 && plan.weapon<TechnoTypeClass::MAX_WEAPONS &&
            plan.distance>=-16777216 && plan.distance<=16777216)) {
        out.movement_rules.present|=8u;
        out.movement_rules.keep_target_on_move=plan.keep_target;
        out.keepWeapon=plan.weapon;
        out.keepDistance=plan.distance;
        out.noMorePursuit=plan.no_pursuit!=0;
    } else if (kind==RTTI_UNITTYPE && (out.movement_rules.present&8u) && out.movement_rules.keep_target_on_move) {
        out.keepWeapon=local.integer("KeepTargetOnMove.Weapon",-1);
        out.noMorePursuit=local.flag("KeepTargetOnMove.NoMorePursuit",true);
        const double distance=local.real("KeepTargetOnMove.ExtraDistance",0.);
        if (distance>=-65536. && distance<=65536.) out.keepDistance=int(std::nearbyint(distance*256.));
    }
    if (Read(session.transport_rules,cfg,name,out.transport_rules)) any=true;
    if (supplied(PH_PLAN_OWNER,unsigned(plan.sync_owner|plan.revert_owner)<=1)) {
        out.transport_rules.present|=2;
        out.transport_rules.passengers_sync_owner=plan.sync_owner;
        out.revert_passenger_owner=plan.revert_owner!=0;
    } else if (session.transport_rules) {
        out.revert_passenger_owner=local.flag("Passengers.SyncOwner.RevertOnExit",session.revert_passenger_owner);
        if (out.revert_passenger_owner!=session.revert_passenger_owner) any=true;
    }
    if (Read(session.mount_rules,cfg,name,out.mount_rules)) any=true;
    if (supplied(PH_PLAN_SHARE,unsigned(plan.shared)<=1 && (!plan.shared || session.share))) {
        out.mount_rules.present|=16;
        out.mount_rules.ammo_shared=plan.shared;
        out.ammo_group=plan.group;
    } else if ((out.mount_rules.present&16u) && out.mount_rules.ammo_shared) {
        out.ammo_group=local.integer("Ammo.Shared.Group",-1);
    }
    if (type.IsGattling && supplied(PH_PLAN_DECAY,session.decay!=nullptr)) {
        out.mount_rules.present|=1;
        out.mount_rules.rate_down_delay=plan.delay;
        out.cover_ammo=plan.decay_key;
    } else if (session.mount_rules && type.IsGattling) {
        out.cover_ammo=local.integer("RateDown.Cover.AmmoBelow",-2);
        out.cover_value=local.integer("RateDown.Cover.Value",0);
        if (out.cover_ammo!=-2 || out.cover_value) any=true;
    }
    if (kind==RTTI_UNITTYPE && supplied(PH_PLAN_ORE,unsigned(plan.empty_hold)<=1))
        out.deploy_without_ore=plan.empty_hold!=0;
    else if (session.transport_rules && kind==RTTI_UNITTYPE) {
        constexpr auto key="Deploy.NoTiberium";
        out.deploy_without_ore=RuleINI && RuleINI->Get_Bool(name,key,false);
        if (auto* map=ConfigView::Map(cfg.context))
            out.deploy_without_ore=map->Get_Bool(name,key,out.deploy_without_ore);
        if (out.deploy_without_ore) any=true;
    }
    if (Read(session.spawn_rules,cfg,name,out.spawn_rules)) any=true;
    if (session.facility_rules && ReadSite(cfg,type,local,out.facility_rules)) {
        // The policy snapshot also owns the default (no flag). A map view
        // must never re-enable a factor disabled in the saved policy.
        if ((out.facility_rules.present & 1u) &&
            (TechnoPolicy::Capabilities() & PH_TECHNO_CAP_POWER_PLANT_DAMAGE))
            out.facility_rules.present &= ~1u;
        if (out.facility_rules.present) any=true;
    }
    BindGrid(type,local);
    if (type.SpawnsNumber>0) {
        Point2D step(0,0);
        const bool fromRules=PipSpacing::Read(RuleINI,name,"SpawnsPipSize",step);
        if (PipSpacing::Read(ConfigView::Map(cfg.context),name,"SpawnsPipSize",step) || fromRules) {
            out.spawn_step=true;
            out.spawn_step_x=step.X;
            out.spawn_step_y=step.Y;
            any=true;
        }
    }
    const auto offset=[](const auto& text,int& x,int& y) {
        const auto* end=static_cast<const char*>(std::memchr(text,0,sizeof(text)));
        const char* at=text;
        auto number=[&](int& value) {
            while (at<end && (*at==' ' || *at=='\t')) ++at;
            auto r=std::from_chars(at,end,value);
            at=r.ptr;
            while (at<end && (*at==' ' || *at=='\t')) ++at;
            return r.ec==std::errc{} && value>=-8192 && value<=8192;
        };
        int a{},b{};
        if (!end || !number(a) || at==end || *at++!=',' || !number(b) || at!=end) return false;
        x=a;
        y=b;
        return true;
    };
    if (out.facility_rules.present & (1u<<9))
        offset(out.facility_rules.engineer_progress_offset,out.capture_x,out.capture_y);
    if (kind==RTTI_BUILDINGTYPE && local.flag("HasSecondaryRallyPoint",false)) {
        out.secondary_rally=true;
        any=true;
    }
    if (kind==RTTI_BUILDINGTYPE && local.flag("JustHasRallyPoint",false)) {
        out.just_has_rally_point=true;
        any=true;
    }
    if (kind==RTTI_BUILDINGTYPE && session.factory_rules &&
        ReadBuilding(cfg,static_cast<const BuildingTypeClass&>(type),local,out.factory_rules)) {
        any=true;
        if (out.factory_rules.present&1u)
            out.has_exit=offset(out.factory_rules.barracks_exit_cell,out.exit_x,out.exit_y);
    }
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE && session.placement_rules) {
        PH_DeployPlacementV1 placement{};
        auto& view=placement.base;
        auto& forms=view.base;
        if (session.placement_rules(&cfg,name,&forms.base,sizeof(placement))==1 && forms.base.present) {
            out.placement_rules=forms.base;
            out.can_build_under_units=(forms.base.present&(1u<<9)) && placement.can_build_under_units==1;
            out.limbo_build=(forms.base.present&(1u<<10)) && placement.limbo_build==1;
            out.limbo_build_id=(forms.base.present&(1u<<11)) ? placement.limbo_build_id : -1;
            any=true;
            const auto& b=static_cast<const BuildingTypeClass&>(type);
            if (session.policy && (forms.base.present & 8) && forms.extra && !b.IsCanPlaceAnywhere) {
                // Resolve names at bind time. Mouse movement uses direct direction slots.
                auto& choices=session.directions[&b];
                const auto direction=unsigned(DirType(b.Deploy_Facing()).As_Dir32());
                choices.count=(forms.base.present&64) && view.count_as_main==1;
                if ((forms.base.present&128) && B2::Asset(view.direction_shape))
                    choices.shape=view.direction_shape;
                if ((forms.base.present&256) && B2::Asset(view.direction_palette))
                    choices.palette=view.direction_palette;
                choices.landFrames.fill(-1);
                choices.waterFrames.fill(-1);
                auto pick=[&](const char* list,auto& slots,auto& frames) -> BuildingTypeClass* {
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
                    std::vector<BuildingTypeClass*> options;
                    for (const auto& id:ids) {
                        const auto idx=BuildingTypeClass::From_Name(id.c_str());
                        auto* form=unsigned(idx)<unsigned(BuildingTypes.Count()) ? BuildingTypes[idx] : nullptr;
                        if (form && (form->BuildCat!=b.BuildCat || form->IsCanPlaceAnywhere ||
                            form->IsWall || form->ToOverlay || form->ToTile || *form->PowersUpBuilding)) form=nullptr;
                        options.push_back(form);
                        if (form) choices.valid.insert(form);
                    }
                    for (unsigned d=0;d<slots.size();++d)
                        {
                        const unsigned index=session.policy->form(d,unsigned(options.size()));
                        slots[d]=index<options.size() ? options[index] : nullptr;
                        if (slots[d]) frames[d]=short(index);
                    }
                    return slots[direction&31];
                };
                if (forms.base.present & 16) out.deploy_land=pick(forms.land,choices.land,choices.landFrames);
                if (forms.base.present & 32) out.deploy_water=pick(forms.water,choices.water,choices.waterFrames);
                if (choices.valid.empty()) session.directions.erase(&b);
            }
        }
    } else if (Read(session.placement_rules,cfg,name,out.placement_rules)) any=true;
    if (out.placement_rules.can_be_built_on) session.coverTechno=true;
    if (Read(session.visibility_rules,cfg,name,out.visibility_rules)) any=true;
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE && Read(session.relation_rules,cfg,name,out.relation_rules)) any=true;
    if (session.entry_style) {
        PH_EntryCameoV1 cameoStyle{};
        auto& style=cameoStyle.filters;
        if (session.entry_style(&cfg,name,&style.base,sizeof(cameoStyle))==1 && style.base.present) {
            any=true;
            out.entry_style=style.base;
            if (style.base.present&32) {
                out.cameo_always=cameoStyle.always_exist!=0;
                out.cameo_count=cameoStyle.should_count==UINT32_MAX ?
                    type.Fetch_RTTI()!=RTTI_BUILDINGTYPE || static_cast<const BuildingTypeClass&>(type).BuildCat!=5 ||
                    type.BuildLimit!=INT_MAX : cameoStyle.should_count!=0;
                out.cameo_statistics=cameoStyle.statistics!=0;
                const auto resolve=[&](const char* names,auto& list) {
                    std::string_view text=names;
                    while (!text.empty()) {
                        const auto end=text.find_first_of(", \t\r\n");
                        const auto name=text.substr(0,end);
                        if (!name.empty()) {
                            const auto* obj=ObjectTypeClass::From_Name(std::string(name).c_str());
                            if (obj && (obj->Fetch_RTTI()==RTTI_UNITTYPE || obj->Fetch_RTTI()==RTTI_INFANTRYTYPE ||
                                obj->Fetch_RTTI()==RTTI_AIRCRAFTTYPE || obj->Fetch_RTTI()==RTTI_BUILDINGTYPE)) {
                                const auto* t=static_cast<const TechnoTypeClass*>(obj);
                                if (std::find(list.begin(),list.end(),t)==list.end()) list.push_back(t);
                            }
                        }
                        if (end==text.npos) break;
                        text.remove_prefix(end+1);
                    }
                };
                resolve(cameoStyle.override_types,out.cameo_overrides);
                resolve(cameoStyle.count_types,out.cameo_alternatives);
                resolve(cameoStyle.count_water_types,out.cameo_alternatives);
            }
            out.low_deploy=(style.base.present&4) && style.low_deploy;
            out.high_deploy=(style.base.present&8) && style.high_deploy;
            session.haveDeployPriority|=out.low_deploy || out.high_deploy;
            session.haveLowSelection|=(style.base.present&2) && style.base.low_selection_priority;
            if ((style.base.present&16) && std::memchr(style.forbid,0,sizeof(style.forbid))) {
                // Resolve only the configured list at type bind, never at input time.
                std::string_view text=style.forbid;
                while (!text.empty()) {
                    const auto end=text.find_first_of(", \t\r\n");
                    const auto token=text.substr(0,end);
                    if (!token.empty()) {
                        const int key=RuleTypeKey(std::string(token).c_str());
                        if (key>=0) {
                            const auto slot=uint32_t(session.forbidKeys.size());
                            auto entry=session.forbidKeys.try_emplace(key,slot);
                            out.forbid.push_back(entry.first->second);
                        }
                    }
                    if (end==text.npos) break;
                    text.remove_prefix(end+1);
                }
            }
        }
    }
    if (any) session.types.insert_or_assign(&type,std::move(out));
    else session.types.erase(&type);
}
std::uint64_t EnhancerPreviewRevision() {
    return session.enhancerPreview && Active() ? session.enhancerPreview : 0;
}
bool AutoAmmoDeploy() { return session.autoAmmoDeploy && Active(); }
bool ShareRound(const TypeView& carrier,const TypeView& passenger) {
    if ((carrier.plans|passenger.plans)&PH_PLAN_SHARE)
        return (carrier.plans&passenger.plans&PH_PLAN_SHARE) && session.share &&
            session.share(carrier.ammo_group,passenger.ammo_group)==1;
    return carrier.ammo_group<0 || carrier.ammo_group==passenger.ammo_group;
}
bool DecayRate(const TypeView& view,int ammo,int& rate) {
    if (view.plans&PH_PLAN_DECAY) {
        int32_t selected=rate;
        if (!session.decay || session.decay(view.cover_ammo,ammo,rate,&selected)!=1) return false;
        rate=selected;
        return true;
    }
    if (ammo>view.cover_ammo) return false;
    rate=view.cover_value;
    return true;
}
float DumpAmount(const TechnoTypeClass* type,float available) {
    const auto* v=Type(type);
    return v && v->dump_amount>0 && v->dump_amount<available ? v->dump_amount : available;
}
bool StopPlanningOnEnter() { return session.stopPlanningOnEnter || !Active(); }
bool FilterBox() { return session.box && session.haveLowSelection && Active(); }
bool BuildingTypeSelectable() { return session.buildings && Active(); }
bool LowSelection(const TechnoTypeClass* type) {
    const auto* view=Type(type);
    return view && (view->entry_style.present&2) && view->entry_style.low_selection_priority;
}
DeployGroup::DeployGroup(int count) {
    if (count<=1 || !GameExtensions::RuleViews::Active()) return;
    priority=session.deploy && session.haveDeployPriority;
    restrictions=!session.forbidKeys.empty();
    if (session.forbidKeys.size()>64) extra.resize((session.forbidKeys.size()-1)/64);
}
void DeployGroup::Include(const TechnoTypeClass* type,bool eligible) {
    if (!type || !Active()) return;
    if (priority && eligible) {
        const auto* view=Type(type);
        if (view && view->high_deploy) rank=1;
        else if (rank<0 && (!view || !view->low_deploy)) rank=0;
    }
    if (!restrictions) return;
    const auto it=session.forbidKeys.find(RuleTypeKey(*type));
    if (it==session.forbidKeys.end()) return;
    const unsigned slot=it->second;
    (slot<64 ? first : extra[slot/64-1])|=uint64_t(1)<<(slot%64);
}
bool DeployGroup::Allows(const TechnoTypeClass* type) const {
    if (!Active() || !type) return true;
    const auto* view=Type(type);
    if (priority && ((rank>0 && (!view || !view->high_deploy)) ||
                     (rank>=0 && view && view->low_deploy))) return false;
    // An explicit forbid applies even if priority filtering was switched off.
    if (restrictions && view) for (unsigned slot:view->forbid) {
        const auto bits=slot<64 ? first : extra[slot/64-1];
        if (bits&(uint64_t(1)<<(slot%64))) return false;
    }
    return true;
}
int ParadropDelay(const TechnoTypeClass* type,bool loaded) {
    const auto* v=Type(type);
    if (!v) return 5;
    if (loaded) return v->drop_delay;
    return v->drop_end_delay<0 ? INT_MAX : v->drop_end_delay;
}
bool CanDeployHarvester(const TechnoTypeClass* type,bool dumping,bool carrying) {
    if (dumping || !Active()) return false;
    const auto* v=Type(type);
    if (!session.transport_rules && !(v && (v->plans&PH_PLAN_ORE))) return false;
    return !carrying || !v || !v->deploy_without_ore;
}
bool KeepProtection(const TechnoTypeClass* type,bool forceShield) {
    if (!Active()) return false;
    const auto* v=Type(type);
    if (!session.life_rules && !(v && (v->plans&PH_PLAN_PROTECTION))) return false;
    if (forceShield) return v ? v->keep_force_shield : session.keep_force_shield;
    const auto& life=v && (v->life_rules.present&1u) ? v->life_rules : session.protection;
    return !(life.present&1u) || life.iron_curtain_kept_on_deploy;
}
double DamagedSpeed(const TechnoTypeClass* type) {
    if (const auto* v=Type(type); v && (v->movement_rules.present&1u))
        return v->movement_rules.damaged_speed;
    const auto& fallback=session.movement_defaults;
    return Active() && (fallback.present&1u) ? fallback.damaged_speed : 0.75;
}
bool SyncPassengerOwner(const TechnoTypeClass* type,bool& revert) {
    if (!Active()) return false;
    const auto* v=Type(type);
    if (!session.transport_rules && !(v && (v->plans&PH_PLAN_OWNER))) return false;
    const auto& r=v && (v->transport_rules.present&2u) ? v->transport_rules : session.transport_defaults;
    revert=v ? v->revert_passenger_owner : session.revert_passenger_owner;
    return (r.present&2u) && r.passengers_sync_owner;
}
bool AmphibiousEnter(const TechnoTypeClass* type) {
    if (const auto* v=Type(type); v && (v->transport_rules.present&16u))
        return v->transport_rules.amphibious_enter!=0;
    const auto& r=session.transport_defaults;
    return Active() && (r.present&16u) && r.amphibious_enter;
}
bool IgnorePassengerRange(const TechnoTypeClass* type) {
    if (const auto* v=Type(type); v && (v->transport_rules.present&4u))
        return v->transport_rules.open_topped_ignore_rangefinding!=0;
    const auto& fallback=session.transport_defaults;
    return Active() && (fallback.present&4u) && fallback.open_topped_ignore_rangefinding;
}
bool SyncDockedOwner(const TechnoTypeClass* type) {
    if (const auto* v=Type(type); v && (v->relation_rules.present&1u))
        return v->relation_rules.building_radio_link_sync_owner!=0;
    const auto& fallback=session.relation_defaults;
    return !Active() || !(fallback.present&1u) || fallback.building_radio_link_sync_owner;
}
bool AllowWaterExit(const TechnoTypeClass* type,bool& allowed) {
    const auto* v=Type(type);
    const auto& r=v && (v->transport_rules.present&1u) ? v->transport_rules : session.transport_defaults;
    if (!Active() || !(r.present&1u)) return false;
    allowed=r.parasite_allow_water_exit!=0;
    return true;
}
bool AllowGrinding(const TechnoTypeClass* type,bool own) {
    const auto* v=Type(type);
    if (!v) return own;
    const auto& r=v->facility_rules;
    return own ? !(r.present&4u) || r.grinding_allow_owner :
                 (r.present&2u) && r.grinding_allow_allies;
}
bool AllowWheel(const PH_InputOptionsV1& r,bool tactical,bool forceMove,bool forceAttack,bool forceSelect) {
    return !(tactical && (r.present&1u) && !r.scroll_sidebar_strip_in_tactical) &&
           !(forceMove && (r.present&2u) && !r.hold_alt) &&
           !(forceAttack && (r.present&4u) && !r.hold_ctrl) &&
           !(forceSelect && (r.present&8u) && !r.hold_shift);
}
int BriefingTheme(int side) {
    if (!Active()) return -1;
    return session.briefingTheme>=0 ? session.briefingTheme :
        unsigned(side)<session.briefingSideThemes.size() ? session.briefingSideThemes[side] : -1;
}
bool AllowParticleAlpha(const char* particle,const char* warhead,int detail) {
    if (!Active()) return true;
    bool flash=false;
    if (warhead) {
        const auto it=session.alphaWarheads.find(warhead);
        flash=it==session.alphaWarheads.end() ? session.alphaDefault : it->second;
    } else if (particle) flash=session.alphaParticles.contains(particle);
    return !flash || (!session.hideAlphaFlash && detail>=session.alphaDetail);
}
int SelectionFlash() {
    const auto* o=Options();
    if (!o || !o->show_selection_flash || !(o->display_options.present&1u)) return 0;
    const auto duration=o->display_options.selection_flash_duration;
    return duration>0 ? duration : 0;
}
bool HaveWeapons() { return Active() && session.fire_rules; }
bool HaveImpacts() { return Active() && (session.damage_rules || session.impact_rules || session.research); }
void BindWeapon(const YR_SidebarConfigV2& cfg,const char* name,int32_t id) {
    WeaponView out{};
    if (HaveWeapons() && id>=0 && Read(session.fire_rules,cfg,name,out.fire_rules))
        session.weapons.insert_or_assign(id,out);
}
void BindImpact(const YR_SidebarConfigV2& cfg,const char* name) {
    if (!HaveImpacts() || !name) return;
    ImpactView out{};
    const Layers local{ConfigView::Map(cfg.context),name};
    out.above=std::clamp(local.real("AffectsAbovePercent",0.),0.,1.);
    out.below=std::clamp(local.real("AffectsBelowPercent",1.),0.,1.);
    const bool damage=Read(session.damage_rules,cfg,name,out.damage_rules);
    const bool impact=Read(session.impact_rules,cfg,name,out.impact_rules);
    if (session.impact_rules || session.research) {
        const auto src=Source(ConfigView::Map(cfg.context));
        if (session.impact_rules && session.policy) out.electric=session.policy->level(&src,name);
        int32_t mode=0;
        if (session.research && session.research(&src,name,&mode)==1 &&
            unsigned(mode)<=PH_RESEARCH_ATTACKER_OR_HOUSE) out.reverse=mode;
        else if (session.impact_rules && Layers{ConfigView::Map(cfg.context),name}.flag("ReverseEngineer",false))
            out.reverse=PH_RESEARCH_ATTACKER_OR_HOUSE;
    }
    if (damage || impact || out.reverse || out.electric!=1 || out.above!=0. || out.below!=1.)
        session.impacts.insert_or_assign(name,out);
    else session.impacts.erase(name);
}
bool ReadTrigger(const YR_SidebarConfigV2& cfg,const char* section,TriggerView& out) {
    out={};
    return Active() && Read(session.trigger_rules,cfg,section,out.trigger_rules);
}
const InterceptGuard* Interceptor(const TechnoTypeClass* type) {
    return session.guards.empty() ? nullptr : Find(session.guards,type);
}
const TypeView* Type(const TechnoTypeClass* type) { return Find(session.types,type); }
bool HasSecondaryRallyPoint(const BuildingTypeClass* type) {
    const auto* view=Type(type);
    return view && view->secondary_rally;
}
bool JustHasRallyPoint(const BuildingTypeClass* type) {
    const auto* view=Type(type);
    return view && view->just_has_rally_point;
}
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
