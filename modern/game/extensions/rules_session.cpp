// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "rules_session.h"
#include "../yrpp_module_protocol.h"
#include "shield_break.h"
#include "yrpp_a_guard.h"
#include "yrpp_unit_override_access.h"
#include "yrpp_b_native.h"
#include "yrpp_a.h"
#include "upgrade_work.h"
#include "optional_policies.h"
#include "heading.h"
#include "phase3_rules.h"
#include "rule_views.h"
#include "selected_display.h"
#include "placement_forms.h"
#include "environment_runtime.h"
#include "water_art.h"
#include "settlement_api.h"
#include "unit_policy.h"
#include "yrpp_b2_plans.h"
#include "yrpp_b2_gate.h"
#include "yrpp_b3_plans.h"
#include "control_policy.h"
#include "unit_runtime.h"
#include "sea_coverage.h"
#include "weapon_runtime.h"
#include "counter_runtime.h"
#include "synced_rules.h"
#include "power_enhancer.h"
#include "directional_hit.h"
#include "unit_spawn.h"
#include "observation_runtime.h"
#include "super_action.h"
#include "mission_actions.h"
#include "suprtype.h"
#include "weapon.h"
#include "_weapon.h"
#include <unordered_set>
#include "techno_policy.h"
#include "map_rules.h"
#include "techno_ref.h"
#include "game/spawn.h"
#include "game/spawn_playback.h"
#include "service_lookup.h"
#include "attach_effect.h"
#include "interceptor_policy.h"
#include "queue_policy.h"
#include "range_policy.h"
#include "site_policy.h"
#include "site.h"
#include "core_delivery.h"
#include "factory.h"
#include "range_extras.h"
#include "adjacency_api.h"
#include "unittype.h"
#include "infatype.h"
#include "airctype.h"
#include <unordered_map>
#include "build_range.h"
#include "placing.h"
#include "side.h"
#include "production_cash.h"
#include "production_dispatch.h"
#include "production_callbacks.h"
#include "production_lines.h"
#include "airport_exit.h"
#include "../production_admission.h"
#include "refund.h"
#include "reactor_power.h"
#include "production_gate.h"
#include "recruit_identity.h"
#include "engineer_rules.h"
#include "country_crew.h"
#include "build_speed.h"
#include "../production_index.h"
#include "../common_production.h"
#include "globals.h"
#include "_rules.h"
#include "session.h"
#include "ccini.h"
#include "house.h"
#include "builtype.h"
#include "airctype.h"
#include "houstype.h"
#include "building.h"
#include "cell.h"
#include "_map.h"
#include "mouse.h"
#include "yrpp_b2_settled.inc"
#include "shields.inc"
#include "target_effects.h"
#include <algorithm>

namespace GameExtensions {
namespace Modules {
bool CounterReplayProvider() noexcept;
bool SharedRulesConfirmed() noexcept;
bool EffectProvider(uint64_t,uint64_t) noexcept;
}
void SeedScenarioObservations();
namespace {
uint64_t revision{};
const YR_CounterPolicyV1* CounterApi() {
    const auto* service=Counters::Policy();
    return service && service->begin && service->section && service->events && service->apply ? service : nullptr;
}
std::unordered_set<const SuperWeaponTypeClass*> saveActions;
const YR_SuperActionV1* Actions() { return Lookup<YR_SuperActionV1>(YR_SUPER_ACTION_SERVICE,1); }
bool aliases{};
bool queueBuildings{};
bool allowGreyQueue{};
int maxAdjacent=-1;
const YR_RangePolicyV1* Range() { return Lookup<YR_RangePolicyV1>(YR_RANGE_POLICY_SERVICE,1); }
const YR_RangeFilterV1* Providers() { return Lookup<YR_RangeFilterV1>(YR_RANGE_FILTER_SERVICE,1); }
const YR_SitePolicyV1* Sites() { return Lookup<YR_SitePolicyV1>(YR_SITE_POLICY_SERVICE,1); }
bool siteEnabled{};
bool rangeEnabled{}, adjacencyEnabled{};
const PhobosAdjacencyV1* Adjacency() { return Lookup<PhobosAdjacencyV1>(PH_ADJACENCY_SERVICE,1); }
bool useExtras{}, checkUnits{}, trackBuildings{}, trackFeet{};
std::unordered_map<const TechnoTypeClass*,int> extraTypes;
std::unordered_map<TechnoClass*,int> extraUnits;
const YR_RangeExtrasV1* Extras() { return Lookup<YR_RangeExtrasV1>(YR_RANGE_EXTRAS_SERVICE,1); }
// Native type registries have overlapping heap IDs.
int extraKey(const TechnoTypeClass& t) {
    switch (t.Fetch_RTTI()) {
        case RTTI_UNITTYPE: return static_cast<const UnitTypeClass&>(t).HeapID;
        case RTTI_INFANTRYTYPE: return int(static_cast<const InfantryTypeClass&>(t).HeapID)|(1<<28);
        case RTTI_AIRCRAFTTYPE: return int(static_cast<const AircraftTypeClass&>(t).HeapID)|(2<<28);
        case RTTI_BUILDINGTYPE: return int(static_cast<const BuildingTypeClass&>(t).HeapID)|(3<<28);
        default: return -1;
    }
}
int32_t __cdecl findExtra(const char* id) {
    if (const int i=UnitTypeClass::From_Name(id);i>=0) return i;
    if (const int i=InfantryTypeClass::From_Name(id);i>=0) return i|(1<<28);
    if (const int i=AircraftTypeClass::From_Name(id);i>=0) return i|(2<<28);
    if (const int i=BuildingTypeClass::From_Name(id);i>=0) return i|(3<<28);
    return -1;
}
BuildRange::Coverage cursorArea,rangeWork;
BuildRange::DisplayLayer displayLayer;
void resetRange() {
    cursorArea={};
    rangeWork={};
    displayLayer={};
    Core::ResetRules();
    extraUnits.clear();
    extraTypes.clear();
    useExtras=checkUnits=trackBuildings=trackFeet=false;
    if (auto* e=Extras(); e && e->begin) e->begin(nullptr);
    siteEnabled=false;
    if (auto* s=Sites(); s && s->reset) s->reset();
    rangeEnabled=adjacencyEnabled=false;
    maxAdjacent=-1;
    if (auto* r=Range(); r && r->reset) r->reset();
    if (auto* f=Providers(); f && f->reset) f->reset();
}
const YR_DispatchV1* DispatchService() {
    return Lookup<YR_DispatchV1>(YR_DISPATCH_SERVICE,1);
}
template<bool Keys>
void __cdecl VisitSection(void* context,uint32_t source,const char* section,YR_EntryVisitV1 visit,void* data) {
    auto* ini = source == YR_INI_MAP ? ConfigView::Map(context) :
        source == YR_INI_RULES ? RuleINI : source == YR_INI_ART ? &ArtINI : nullptr;
    if (!ini || !section || !visit) return;
    ini->Reset();
    if (auto* bucket = ini->Find_Section(section))
        for (auto* entry = bucket->EntryList.First(); entry && entry->Is_Valid(); entry = entry->Next())
            if (const auto* text = Keys ? entry->Entry : entry->Value) visit(data,text);
    ini->Reset();
}
constexpr YR_ListEntriesV1 Entries = VisitSection<false>;
const YR_RefundV1* Refunds() {
    return Lookup<YR_RefundV1>(YR_REFUND_SERVICE,1);
}
const YR_ProductionCashV1* Income() {
    return Lookup<YR_ProductionCashV1>(YR_PRODUCTION_CASH_SERVICE,1);
}
const YR_ReactorPowerV1* Reactor() {
    return Lookup<YR_ReactorPowerV1>(YR_REACTOR_POWER_SERVICE,1);
}
const YR_QueuePolicyV1* QueuePolicy() {
    return Lookup<YR_QueuePolicyV1>(YR_QUEUE_POLICY_SERVICE,1);
}
const YR_RecruitIdentityV1* Recruitment() {
    return Lookup<YR_RecruitIdentityV1>(YR_RECRUIT_IDENTITY_SERVICE, 1);
}
uint32_t Category(const TechnoTypeClass& type) {
    switch (type.Fetch_RTTI()) {
    case RTTI_UNITTYPE: return YR_RECRUIT_VEHICLE;
    case RTTI_AIRCRAFTTYPE: return YR_RECRUIT_AIRCRAFT;
    case RTTI_INFANTRYTYPE: return YR_RECRUIT_INFANTRY;
    default: return YR_RECRUIT_KINDS;
    }
}
const YR_ProductionGateV1* Gate() {
    return Lookup<YR_ProductionGateV1>(YR_PRODUCTION_GATE_SERVICE, 1);
}
const YR_CountryCrewV1* Crew() {
    return Lookup<YR_CountryCrewV1>(YR_COUNTRY_CREW_SERVICE, 1);
}
const YR_EngineerRulesV1* Engineer() {
    return Lookup<YR_EngineerRulesV1>(YR_ENGINEER_RULES_SERVICE, 1);
}
const YR_BuildSpeedV1* Speed() {
    return Lookup<YR_BuildSpeedV1>(YR_BUILD_SPEED_SERVICE, 1);
}
int32_t __cdecl FindBuilding(const char* name) {
    return BuildingTypeClass::From_Name(name);
}
int32_t __cdecl HasEntry(void* context, uint32_t source, const char* section, const char* key) {
    auto* ini = source == YR_INI_MAP ? ConfigView::Map(context) :
        source == YR_INI_RULES ? RuleINI : nullptr;
    if (!ini || !section || !key) return 0;
    ini->Reset();
    const bool present = ini->Is_Present(section,key);
    ini->Reset();
    return present;
}
// Only providers with an explicit simulation declaration participate.
// The ordinary offline services, including their UI input, stay unbound.
uint64_t counterRevision{};
struct SharedEffects {
    uint64_t revision{};
    bool behavior{}, attributes{}, pending{};
    bool current() const noexcept {
        return revision && revision==GameModule().ServiceRevision();
    }
} sharedEffects;
const YR_SyncedRulesV1* synced{};
const YR_SyncedRulesV1* SharedProvider() {
    const auto* api=Lookup<YR_SyncedRulesV1>(YR_SYNCED_RULES_SERVICE,1);
    const auto* base=Lookup<YR_CounterReplayV1>(YR_COUNTER_REPLAY_SERVICE,1);
    if (!api || !base || api->reserved || !api->configure || api->provider!=base->provider ||
        api->configuration!=base->configuration || api->counters!=base->policy) return nullptr;
    const auto* obs=Lookup<YR_ObservationPolicyV1>(YR_OBSERVATION_POLICY_SERVICE,1);
    const auto* units=Lookup<YR_UnitPolicyV1>(YR_UNIT_POLICY_SERVICE,1);
    if (!obs || api->observation!=obs || !obs->extra || !obs->burst || !obs->filter ||
        !obs->index || !obs->rule || !obs->source || !obs->advance ||
        !units || api->units!=units || !units->traits || !units->lift) return nullptr;
    return api;
}
namespace CP = ModuleProtocol;
struct CounterView {
    const YR_SidebarConfigV2& original;
    bool effects=false;
    YR_SidebarConfigV2 view{"",this,Read,nullptr};
    static bool Shared(uint32_t source) { return source==YR_INI_RULES || source==YR_INI_MAP; }
    static int32_t __cdecl Read(void* raw,uint32_t src,const char* sec,const char* key,char* out,uint32_t cap) {
        auto& cfg=static_cast<CounterView*>(raw)->original;
        if ((!Shared(src) && !(synced && src==YR_INI_ART)) || !cfg.read) { if (out && cap) out[0]=0; return 0; }
        const int32_t n=cfg.read(cfg.context,src,sec,key,out,cap);
        CP::Mix(1); CP::Mix(src); CP::Text(sec); CP::Text(key); CP::Mix(uint32_t(n));
        // Hash only the returned prefix, never a buffer tail or a pointer.
        if (n>0 && out) for (uint32_t i=0;i<cap && i<uint32_t(n);++i) CP::Mix(uint8_t(out[i]));
        return n;
    }
    static int32_t __cdecl Has(void* raw,uint32_t src,const char* sec,const char* key) {
        if (!Shared(src)) return 0;
        const int32_t result=HasEntry(static_cast<CounterView*>(raw)->original.context,src,sec,key);
        CP::Mix(2); CP::Mix(src); CP::Text(sec); CP::Text(key); CP::Mix(result);
        return result;
    }
    static void __cdecl Keys(void* raw,uint32_t src,const char* sec,YR_EntryVisitV1 visit,void* user) {
        // ART is available only through an active synchronized provider, just
        // like Read. Player settings, AI and other local sources stay closed.
        if ((!Shared(src) && !(synced && src==YR_INI_ART)) || !visit) return;
        // Restrict the shared registry to explicit opt-ins. Old names can
        // refer to unrelated rules in the two private catalogues.
        if (static_cast<CounterView*>(raw)->effects && sec &&
            (!_stricmp(sec,"AttachEffectTypes") || !_stricmp(sec,"ObservationTypes") ||
             !_stricmp(sec,"TelescopeObservationTypes") || !_stricmp(sec,"SharedDamageTypes"))) return;
        struct Call { YR_EntryVisitV1 visit; void* user; } callback{visit,user};
        CP::Mix(3); CP::Mix(src); CP::Text(sec);
        VisitSection<true>(static_cast<CounterView*>(raw)->original.context,src,sec,
            +[](void* p,const char* key) {
                auto& c=*static_cast<Call*>(p);
                CP::Text(key);
                c.visit(c.user,key);
            },&callback);
        CP::Mix(257);
    }
};
bool BeginCounterReplay(const YR_SidebarConfigV2& cfg,bool network=false) {
    if (!Modules::NetworkState() || Session.Play || Session.Record || !cfg.read) return false;
    const auto* policy=CounterApi();
    const auto* provider=SharedProvider();
    if (!policy || (network && !provider) || !Modules::CounterReplayProvider()) return false;
    synced=provider;
    if (synced) CP::Mix(0x53520102u); // shared protocol reward type lookup
    CounterView reader{cfg};
    policy->begin(&reader.view,CounterView::Has,CounterView::Keys);
    counterRevision=GameModule().ServiceRevision();
    return true;
}
void CounterSection(const YR_SidebarConfigV2& cfg,const char* name) {
    if (!counterRevision || counterRevision!=GameModule().ServiceRevision()) return;
    const auto* api=CounterApi();
    if (!api) return;
    CounterView reader{cfg};
    CP::Text(name);
    api->section(&reader.view,name,CounterView::Has,CounterView::Keys);
}
// ConfigureWeapons already has the final weapon index. Keep the decision
// about cooldown eligibility in the provider, identical for both rule passes.
void CounterWeapon(const YR_SidebarConfigV2& cfg,const char* name,int32_t index) {
    if (counterRevision && counterRevision!=GameModule().ServiceRevision()) return;
    const auto* api=CounterApi();
    if (!api) return;
    const auto* tail=Policies::Tail<YR_CounterWeaponV1>(YR_COUNTER_SERVICE);
    if (!tail || static_cast<const void*>(tail)!=api || !tail->weapon_section) {
        if (counterRevision) CounterSection(cfg,name);
        else api->section(&cfg,name,HasEntry,VisitSection<true>);
        return;
    }
    const auto& gun=*Weapons[index];
    const uint32_t facts=(gun.Bullet ? YR_CW_PROJECTILE : 0u) |
        (gun.DiskLaser ? YR_CW_DISK_LASER : 0u) | (gun.Spawner ? YR_CW_SPAWNER : 0u);
    if (counterRevision) {
        CounterView reader{cfg};
        CP::Text(name);
        CP::Mix(0x43570100u);
        CP::Mix(facts);
        tail->weapon_section(&reader.view,name,CounterView::Has,CounterView::Keys,facts);
    } else tail->weapon_section(&cfg,name,HasEntry,VisitSection<true>,facts);
}
uint32_t CounterReplayMask() {
    // The extended provider consumes synchronized commands only. No local input
    // is admitted to the simulation, including when playing a recorded match.
    const uint32_t choices=synced ? ((1u<<YR_CT_TICK)|(1u<<YR_CT_PANEL)|(1u<<YR_CT_PICK)|
        (1u<<YR_CT_MONEY)|(1u<<YR_CT_CAPTURE)|(1u<<YR_CT_LOSS)|(1u<<YR_CT_PRODUCED)|
        (1u<<YR_CT_SUPER_CHECK)|(1u<<YR_CT_SUPER)|(1u<<YR_CT_BALANCE)|(1u<<YR_CT_SPY)) : 0;
    return choices|(1u<<YR_CT_CAN_FIRE)|(1u<<YR_CT_SHOT)|(1u<<YR_CT_RELOAD)|
        (1u<<YR_CT_HIT)|(1u<<YR_CT_CHARGE)|(1u<<YR_CT_RECOVER)|
        (1u<<YR_CT_DAMAGE)|(1u<<YR_CT_HEAL)|(1u<<YR_CT_REBATE)|
        (1u<<YR_CT_ACTION)|(1u<<YR_CT_KILL)|(1u<<YR_CT_QUOTE);
}
bool SinglePlayer() {
    return !Session.Play && !Session.Record &&
        (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH);
}
bool Offline() {
    return SinglePlayer() && !YR::Spawn::Replay::Playing();
}
bool LocalRuleMode() {
    using namespace YR::Spawn::Replay;
    return SinglePlayer() && (!Playing() || playback == Playback::Offline);
}

// Bind local hotkeys once on scenario start or restore. Keep the player
// reader out of coordinated configuration and discard all gameplay filters.
void BindPlayerInput(const YR_SidebarConfigV2& config) {
    if (!PlayerPtr || !config.read || YR::Spawn::Replay::Playing()) return;
    const auto* hud=Policies::Tail<PhobosHudRulesV1>("Phobos.HUD");
    if (!hud || !hud->input_options) return;
    const auto* source=&config;
    YR_SidebarConfigV2 local{};
    local.context=&source;
    local.read=[](void* context,uint32_t layer,const char* section,const char* key,
                  char* buffer,uint32_t size) -> int32_t {
        if (!buffer || !size) return 0;
        *buffer=0;
        if (!context || layer!=YR_INI_PLAYER || !section || !key) return 0;
        const auto* view=*static_cast<const YR_SidebarConfigV2* const*>(context);
        return view->read(view->context,layer,section,key,buffer,size);
    };
    PH_InputFiltersV1 ignored{};
    ReadOnlyScope guard;
    hud->input_options(&local,"Phobos",&ignored.base,sizeof(ignored));
}

// V1 reads MAP then RULES on zero length. The legacy engineer parser treats
// an explicitly empty map field exactly like an invalid percentage: use
// General for that field, without falling back to the earlier building rule.
int32_t __cdecl ReadEngineer(void* raw, uint32_t source, const char* section, const char* key,
    char* buffer, uint32_t capacity) {
    const auto& config = *static_cast<const YR_SidebarConfigV2*>(raw);
    if (source == YR_INI_RULES && HasEntry(config.context, YR_INI_MAP, section, key)) {
        if (buffer && capacity) *buffer = 0;
        return 0;
    }
    return config.read(config.context, source, section, key, buffer, capacity);
}
}

int RuleTypeKey(const TechnoTypeClass& type) { return extraKey(type); }
int RuleTypeKey(const char* name) { return findExtra(name); }
int32_t __cdecl ConfigEntryExists(void* context,uint32_t source,const char* section,const char* key) {
    return HasEntry(context,source,section,key);
}
const YR_IniKeysV1* IniKeys() noexcept {
    static const YR_IniKeysV1 api{sizeof(api),VisitSection<true>};
    return &api;
}
bool OfflineSession() noexcept { return Offline(); }
bool LocalRulesSession() noexcept {
    if (!LocalRuleMode()) return false;
    // During early INI reads the launcher may already know the lobby while
    // Session.Type still describes a local game. Never opt a peer into local rules.
    const auto* cfg=YR::Spawn::Current();
    return !cfg || B2::LauncherAllowed(cfg->mode==YR::Spawn::Mode::Network,
        cfg->replayFile[0]!=0,YR::Spawn::Replay::Playing());
}
bool CounterReplayActive() noexcept {
    return counterRevision && counterRevision==GameModule().ServiceRevision() &&
        Modules::Coordinated();
}
bool SyncedRulesActive() noexcept { return synced && CounterReplayActive(); }
bool ObservationRulesActive() noexcept {
    return RulesActive() || (sharedEffects.behavior && sharedEffects.current() && Modules::SharedRulesConfirmed());
}
bool AttachRulesActive() noexcept {
    return RulesActive() || (sharedEffects.attributes && sharedEffects.current() && Modules::SharedRulesConfirmed());
}
bool PendingSharedEffects() noexcept { return sharedEffects.pending; }
void StartSharedEffects(bool restored) noexcept {
    if (restored) { sharedEffects.pending=false; return; }
    if (!sharedEffects.pending || !sharedEffects.current() || !Modules::SharedRulesConfirmed()) return;
    sharedEffects.pending=false;
    SeedScenarioObservations();
}
bool LiftRulesActive() noexcept {
    return RulesActive() || (synced && counterRevision==GameModule().ServiceRevision() &&
        Modules::SharedRulesConfirmed());
}
bool RulesActive() noexcept {
    return revision && revision == GameModule().ServiceRevision() && LocalRuleMode();
}
bool QueueBuildings() noexcept {
    return queueBuildings && RulesActive();
}
static const YR_AttachEffectV1* AttachAPI() {
    const auto* api=Lookup<YR_AttachEffectV1>(YR_ATTACH_EFFECT_SERVICE,1);
    return api && api->reset && api->begin && api->bind && api->rule && api->binding && api->enabled ? api : nullptr;
}
static const YR_AttachEffectV1* ObservationCatalog() {
    const auto* table=Policies::Tail<YR_ObservationLayersV1>(YR_OBSERVATION_LAYERS_SERVICE);
    const auto* a=table ? &table->base : nullptr;
    return a && a->reset && a->begin && a->bind && a->enabled && a->rule && a->binding ? a : nullptr;
}
static bool BeginSharedRules(const YR_SidebarConfigV2& cfg,bool network=false) {
    const bool counters=BeginCounterReplay(cfg,network);
    if (!Modules::NetworkState() || Session.Play || Session.Record || !cfg.read) return counters;
    // The two catalogues may be supplied independently. Match each table to
    // its own declared simulation module. Do not rely on DLL load order.
    const auto* full=Policies::Tail<YR_AttachSyncV1>(YR_ATTACH_EFFECT_SERVICE);
    const auto* companion=Policies::Tail<YR_ObservationLayerSyncV1>(YR_OBSERVATION_LAYERS_SERVICE);
    const auto* a=full && Modules::EffectProvider(full->provider,full->configuration) ? AttachAPI() : nullptr;
    const auto* k=companion && synced && companion->provider==synced->provider &&
        companion->configuration==synced->configuration && Modules::EffectProvider(companion->provider,
            companion->configuration) ? ObservationCatalog() : nullptr;
    if (!a && !k) return counters;
    CounterView reader{cfg,true};
    CP::Mix(0x41450001u);
    CP::Mix((a ? 1u : 0u) | (k ? 2u : 0u) |
            (a && Policies::Tail<YR_AttachEditsV1>(YR_ATTACH_EFFECT_SERVICE) ? 4u : 0u) |
            (k && Policies::Tail<YR_ObservationGrowthV1>(YR_OBSERVATION_POLICY_SERVICE) ? 8u : 0u));
    if (a) {
        CP::Mix(full->provider); CP::Mix(full->configuration);
        a->begin(&reader.view,CounterView::Has,CounterView::Keys);
        sharedEffects.attributes=a->enabled()!=0;
    }
    if (k) {
        CP::Mix(companion->provider); CP::Mix(companion->configuration);
        k->begin(&reader.view,CounterView::Has,CounterView::Keys);
        sharedEffects.behavior=k->enabled()!=0;
    }
    CP::Mix(sharedEffects.attributes); CP::Mix(sharedEffects.behavior);
    if (sharedEffects.attributes || sharedEffects.behavior) {
        sharedEffects.revision=GameModule().ServiceRevision();
        // New-map objects precede rule binding. Seed once at Ready, after
        // agreement, in the same phase for recording, peers and playback.
        sharedEffects.pending=true;
    }
    return counters || sharedEffects.pending;
}
// One phase for DetonateOnOneUnit, including warheads with no AE.
struct EffectTiming { bool blast,attach; };
static std::map<std::string,EffectTiming,Shield::CaseLess> attachmentTiming;
static void BindTargetTiming(const YR_SidebarConfigV2& cfg,const char* name,bool shared,bool attach) {
    bool blast=true;
    auto w=Shield::overrides.find(name);
    if (!shared && w!=Shield::overrides.end() && w->second.complete) blast=w->second.full.detonate!=0;
    else {
        const auto flag=[&](const char* section,bool fallback) {
            constexpr auto key="ApplyPerTargetEffectsOnDetonate";
            bool value=RuleINI ? RuleINI->Get_Bool(section,key,fallback) : fallback;
            if (auto* map=ConfigView::Map(cfg.context)) value=map->Get_Bool(section,key,value);
            return value;
        };
        blast=flag(name,flag("CombatDamage",true));
    }
    if (shared) { CP::Mix(0x41450002u); CP::Mix(blast); }
    if (attach || !blast) attachmentTiming.insert_or_assign(name,EffectTiming{blast,attach});
    else if (auto i=attachmentTiming.find(name);i!=attachmentTiming.end()) attachmentTiming.erase(i);
}
static void BindSharedEffects(const YR_SidebarConfigV2& cfg,const char* id,unsigned kind) {
    if (!id || !sharedEffects.current()) return;
    CounterView reader{cfg,true};
    CP::Mix(kind); CP::Text(id);
    const auto* full=sharedEffects.attributes ? AttachAPI() : nullptr;
    if (full) full->bind(&reader.view,CounterView::Has,id,kind);
    const auto* companion=sharedEffects.behavior ? ObservationCatalog() : nullptr;
    if (companion) companion->bind(&reader.view,CounterView::Has,id,kind);
    if (kind==YR_AE_WARHEAD) {
        const bool bound=(full && full->binding(id,kind)) || (companion && companion->binding(id,kind));
        BindTargetTiming(cfg,id,true,bound);
    }
}
bool Battle::AttachmentDue(const WarheadTypeClass& wh,bool blast) {
    if (attachmentTiming.empty()) return false;
    const auto at=attachmentTiming.find(wh.Name());
    return at!=attachmentTiming.end() && at->second.attach && at->second.blast==blast && (AttachRulesActive() || ObservationRulesActive());
}
bool Battle::OnReceipt(const WarheadTypeClass& wh) {
    if (attachmentTiming.empty()) return false;
    const auto at=attachmentTiming.find(wh.Name());
    return at!=attachmentTiming.end() && !at->second.blast;
}
static void BindEffects(const YR_SidebarConfigV2& config,const char* id,unsigned kind) {
    const auto* full=AttachAPI();
    if (full && full->enabled()) full->bind(&config,HasEntry,id,kind);
    // Populate both provider catalogues. Resolve the one binding for a
    // particular grant at use time, independently of module load order.
    const auto* companion=ObservationCatalog();
    if (companion && companion->enabled()) companion->bind(&config,HasEntry,id,kind);
    if (kind==YR_AE_WARHEAD) {
        const bool bound=(full && full->enabled() && full->binding(id,kind)) ||
            (companion && companion->enabled() && companion->binding(id,kind));
        BindTargetTiming(config,id,false,bound);
    }
}
// Country grants publish only through the provider's AttachOnOwnerChange
// gate, so binding every house type stays cheap.
void ConfigureRuleHouse(const YR_SidebarConfigV2& config, const HouseTypeClass& type) {
    BindEffects(config,type.Name(),YR_AE_HOUSE);
}
static const YR_InterceptorV1* Interceptors() {
    auto* a=Lookup<YR_InterceptorV1>(YR_INTERCEPTOR_SERVICE,1);
    return a && a->reset && a->configure && a->weapon ? a : nullptr;
}
static bool HaveTypeRules() {
    if (Modules::NeedsTypes() || Phase3Rules::Available()) return true;
    if (Interceptors()) return true;
    // Standalone providers share the scenario pass. BeginRules gates the
    // pass before binding any local service.
    if (const auto* p=B3::UnitOverride(true); p && (p->bind || p->decide)) return true;
    if (const auto* p=Policies::Tail<YR_UnitPlansV1>(YR_UNIT_POLICY_SERVICE);
        p && p->semantics==1 && (p->bind || p->decide)) return true;
    if (const auto* p=Policies::Tail<YR_WeaponPlansV1>(YR_WEAPON_POLICY_SERVICE);
        p && p->semantics==1 && p->choose) return true;
    if (const auto* p=Policies::Tail<YR_AirportPlansV1>(PH_AIRPORT_EXIT_SERVICE);
        p && p->base.base.semantics==1 && p->base.base.configure && p->proxy) return true;
    if (const auto* p=Lookup<YR_EnvironmentV1>(YR_ENVIRONMENT_SERVICE,1);
        p && p->begin && p->bind && p->mix && p->trace) return true;
    if (AttachAPI() || ObservationCatalog() || Shield::Api()) return true;
    return CounterApi() || TechnoPolicy::Available() || (Providers() && Adjacency()) || Gate() || Crew() || Engineer() || Speed() || Recruitment() ||
        QueuePolicy() || Refunds() || Income() || Reactor() || DispatchService() || Sites();
}
static bool HaveControl() {
    const auto* policy=Lookup<YR_ControlPolicyV1>(YR_CONTROL_POLICY_SERVICE,1);
    return policy && policy->decide;
}
bool HaveRulesServices() {
    return HaveControl() || Modules::Registered() || HaveTypeRules() || Actions() || Lookup<YR_SettlementEventsV1>(YR_SETTLEMENT_SERVICE,1);
}
bool HaveSuperActions() {
    if (counterRevision) return synced && counterRevision==GameModule().ServiceRevision();
    if (!RulesActive()) return false;
    const auto* plans=Policies::Tail<YR_SuperPlansV1>(YR_SUPER_RULES_SERVICE);
    return (plans && plans->base.semantics==1 && (plans->tab || plans->weeds)) ||
        Phase3Rules::HasDelivery() || Phase3Rules::HasLimboKill() || CounterApi() || (Actions() && Actions()->action);
}
void ConfigureSuperAction(const YR_SidebarConfigV2& config,const SuperWeaponTypeClass& type) {
    if (counterRevision) {
        if (synced && counterRevision==GameModule().ServiceRevision()) {
            Counters::Bind(type.Name(),type.HeapID,false);
            CounterSection(config,type.Name());
        }
        return;
    }
    Phase3Rules::Super(config,HasEntry,type);
    if (type.Type==SUPER_SPY_PLANE || type.Type==SUPER_PARA_DROP || type.Type==SUPER_AMER_PARA_DROP) {
        YR_AirRouteV1 route{};
        if (Policies::AirRoute(config,HasEntry,type.Name(),route)) Heading::BindRoute(type,route);
    }
    Environment::Bind(config,HasEntry,type.Name());
    if (const auto* c=CounterApi()) {
        Counters::Bind(type.Name(),type.HeapID,false);
        Counters::BindSuperLinks(config,type.Name(),type.HeapID);
        c->section(&config,type.Name(),HasEntry,VisitSection<true>);
        Counters::mask=c->events();
    }
    if (Actions() && Actions()->action && Actions()->action(&config,type.Name(),HasEntry) == YR_SUPER_SAVE)
        saveActions.insert(&type);
}
bool IsSaveAction(const SuperWeaponTypeClass& type) {
    return !saveActions.empty() && RulesActive() && saveActions.contains(&type);
}
bool BeginRules(const YR_SidebarConfigV2& config) {
    attachmentTiming.clear();
    SelectedDisplay::UniqueClear();
    sharedEffects={};
    synced=nullptr;
    counterRevision=0;
    UpgradeWork::Clear();
    RuleViews::Clear();
    Phase3Rules::Clear();
    TechnoRefs::ClearTypes();
    Counters::Reset();
    Units::ResetTypes();
    if (const auto* e=Lookup<YR_PowerEnhancerV1>(YR_POWER_ENHANCER_SERVICE,1);e && e->reset) e->reset();
    ResetObservationWeapons();
    WeaponPolicy::ResetPursuit();
    saveActions.clear();
    MissionActions::CancelSuperSave();
    Placing::Clear();
    resetRange();
    Lines::Clear();
    AirportExit::Clear();
    ProductionAdmission::ResetPlanning();
    TechnoPolicy::Clear();
    revision = 0;
    aliases = false;
    queueBuildings = false;
    ProductionIndex::ConfigurePreorderDocks(false);
    if (auto* recruit = Recruitment(); recruit && recruit->reset) recruit->reset(recruit->state);
    const bool policy = TechnoPolicy::Begin();
    if (policy) MapRules::Configure(ConfigView::Map(config.context));
    // Share the existing type pass without enabling legacy offline services.
    const bool coordinated=Modules::NetworkState() && Modules::NeedsTypes() && !Session.Play && !Session.Record;
    if (!LocalRulesSession()) {
        if (YR::Spawn::Replay::Playing()) {
            if (BeginSharedRules(config,YR::Spawn::Replay::PlayingNetwork())) return true;
        } else if (Session.Type==GAME_IPX) {
            if (coordinated) BindPlayerInput(config);
            if (BeginSharedRules(config,true)) return true;
        }
        return policy || (coordinated && (Session.Type==GAME_IPX || YR::Spawn::Replay::Playing()));
    }
    // The YRRP writer is an observer. Bind once, with the same configuration
    // and type pass for ordinary play, capture and revision 5 playback.
    const auto* launch=YR::Spawn::Current();
    if (Modules::NetworkState() && (YR::Spawn::Replay::Playing() ||
        (launch && launch->recordReplay && launch->mode!=YR::Spawn::Mode::Load))) {
        // Full bindings can read typed INI values directly, outside CounterView.
        // Use the engine's cached IDs once per bind, never per type or frame.
        // Player UI choices must not participate in the simulation digest.
        CP::Mix(0x4C4F4305u);
        CP::Mix(RuleINI ? uint32_t(RuleINI->Get_Unique_ID()) : 0);
        CP::Mix(uint32_t(RulesClass::Get_Art_Unique_ID()));
        CP::Mix(uint32_t(RulesClass::Get_AI_Unique_ID()));
        const auto* map=ConfigView::Map(config.context);
        CP::Mix(map ? uint32_t(map->Get_Unique_ID()) : 0);
    }
    if (!HaveTypeRules()) {
        // Event-only providers need the session guard, not a type registry pass.
        if (HaveControl() || Modules::Registered() || Actions() || Lookup<YR_SettlementEventsV1>(YR_SETTLEMENT_SERVICE,1))
            revision = GameModule().ServiceRevision();
        return policy;
    }
    if (auto* refund = Refunds(); refund && refund->configure) refund->configure(refund->state,&config);
    auto* range=Range();
    auto* filter=Providers();
    const bool filtered=filter && filter->reset && filter->configure && filter->test;
    const auto* adjacency=Adjacency();
    adjacencyEnabled=filtered && adjacency && adjacency->flags;
    rangeEnabled=filtered && range && range->reset && range->configure && range->policy;
    auto* sites=Sites();
    siteEnabled=sites && sites->reset && sites->configure && sites->enabled;
    if (rangeEnabled || siteEnabled) {
        for (int i=0;i<Sides.Count();++i) if (Sides[i]) {
            if (rangeEnabled) range->configure(&config,HasEntry,1,i,Sides[i]->Name());
            if (siteEnabled) sites->configure(&config,HasEntry,FindBuilding,1,i,Sides[i]->Name());
        }
    }
    if (rangeEnabled || adjacencyEnabled) {
        auto* extras=Extras();
        useExtras=extras && extras->begin && extras->unit && extras->target && extras->distance && extras->accept;
        checkUnits=useExtras && extras->begin(&config);
    }
    if (auto* cash = Income(); cash && cash->reset) cash->reset(cash->state);
    if (auto* reactor = Reactor(); reactor && reactor->reset) reactor->reset(reactor->state);
    // Global Phobos setting. Only an active Phobos cameo binding can opt a
    // type in. Resolve the rules/map layers once, never during a queue probe.
    constexpr auto queueKey="Cameo.AlwaysExistAllowQueue";
    allowGreyQueue=!RuleINI || RuleINI->Get_Bool("AudioVisual",queueKey,true);
    if (auto* map=ConfigView::Map(config.context))
        allowGreyQueue=map->Get_Bool("AudioVisual",queueKey,allowGreyQueue);
    if (auto* queue = QueuePolicy(); queue && queue->queue_buildings)
        queueBuildings = queue->queue_buildings(&config) != 0;
    if (auto* d = DispatchService(); d && d->configure) d->configure(d->state,&config,Entries,queueBuildings);
    if (auto* crew = Crew(); crew && crew->configure) crew->configure(crew->state, &config);
    if (auto* gate = Gate(); gate && gate->reset) gate->reset(gate->state);
    revision = GameModule().ServiceRevision();
    if (const auto* effects=AttachAPI()) effects->begin(&config,HasEntry,VisitSection<true>);
    if (const auto* effects=ObservationCatalog()) effects->begin(&config,HasEntry,VisitSection<true>);
    if (auto* a=Interceptors()) a->reset();
    if (const auto* counters=CounterApi()) counters->begin(&config,HasEntry,VisitSection<true>);
    Environment::Begin(config,HasEntry,VisitSection<true>);
    // Initialize the armor request set before RuleViews registers InheritArmor.From.
    Shield::Begin(config,Entries);
    Phase3Rules::Begin(config,HasEntry);
    RuleViews::Begin(config,Entries);
    if (const auto* api=Directional::Service()) api->begin(&config);
    ProductionAdmission::ConfigurePlanning(RuleINI,ConfigView::Map(config.context));
    Placing::Configure(ConfigView::Map(config.context));
    return true;
}
void ConfigureRuleType(const YR_SidebarConfigV2& config, const TechnoTypeClass& type) {
    type.CounterUpdates=0;
    if (revision && type.Fetch_RTTI()==RTTI_BUILDINGTYPE) {
        ProductionAdmission::AddSuper(static_cast<const BuildingTypeClass&>(type));
        UpgradeWork::Configure(config,HasEntry,static_cast<const BuildingTypeClass&>(type));
        Core::BindEffects(config,static_cast<const BuildingTypeClass&>(type),HasEntry);
    }
    Phase3Rules::Type(config,HasEntry,type);
    RuleViews::BindType(config,type);
    if (revision && allowGreyQueue && type.Fetch_RTTI()==RTTI_AIRCRAFTTYPE &&
        static_cast<const AircraftTypeClass&>(type).IsAirportBound) {
        if (const auto* view=RuleViews::Type(&type); view && view->cameo_always)
            ProductionIndex::ConfigurePreorderDocks(true);
    }
    SelectedDisplay::UniqueBind(config,type);
    // Physical plant discounts must work with Phobos alone.
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE)
        Counters::BindFactoryPlant(static_cast<const BuildingTypeClass&>(type),config);
    TechnoPolicy::Configure(config,type);
    if (!revision) {
        if (counterRevision) CounterSection(config,type.Name());
        BindSharedEffects(config,type.Name(),YR_AE_UNIT);
        if (synced && counterRevision==GameModule().ServiceRevision()) {
            CounterView reader{config};
            // Reuse the rules pass for synchronized purchases and retries.
            // Supply depot rules remain local to BindProduct.
            Counters::BindRewardType(type);
            synced->configure(&reader.view,type.Name(),CounterView::Has,CounterView::Keys);
            Units::BindSharedLift(type,reader.view);
        }
        if (Modules::NetworkState() && Modules::NeedsTypes() && !Session.Play && !Session.Record &&
            (Session.Type==GAME_IPX || YR::Spawn::Replay::Playing() || Offline()))
            TechnoRefs::BindType(config,type);
        return;
    }
    TechnoRefs::BindType(config,type);
    BindEffects(config,type.Name(),YR_AE_UNIT);
    if (auto* a=Interceptors()) a->configure(&config,type.Name(),HasEntry);
    if (siteEnabled && type.Fetch_RTTI()==RTTI_BUILDINGTYPE)
        Sites()->configure(&config,HasEntry,FindBuilding,0,type.Fetch_Heap_ID(),type.Name());
    if ((rangeEnabled || adjacencyEnabled) && type.Fetch_RTTI()==RTTI_BUILDINGTYPE) {
        const auto& b=static_cast<const BuildingTypeClass&>(type);
        if (rangeEnabled) {
            maxAdjacent=(std::max)(maxAdjacent,b.Adjacent);
            Range()->configure(&config,HasEntry,0,b.HeapID,b.Name());
        }
        Providers()->configure(&config,HasEntry,FindBuilding,b.HeapID,b.Name());
        if (useExtras) Extras()->target(&config,HasEntry,findExtra,b.HeapID,b.Name());
    }
    if (checkUnits && (adjacencyEnabled || type.Fetch_RTTI()!=RTTI_BUILDINGTYPE)) {
        const int key=extraKey(type);
        if (key>=0 && Extras()->unit(&config,key,type.Name())) {
            extraTypes.emplace(&type,key);
            if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE) trackBuildings=true;
            else trackFeet=true;
        }
    }
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE || type.Fetch_RTTI()==RTTI_AIRCRAFTTYPE || type.Fetch_RTTI()==RTTI_UNITTYPE)
        AirportExit::Configure(config,type,HasEntry);
    if (auto* d = DispatchService(); d && d->add_type) {
        const auto kind = type.Fetch_RTTI();
        d->add_type(d->state,&config,type.Name(),
            kind == RTTI_BUILDINGTYPE ? 1 : (kind == RTTI_UNITTYPE || kind == RTTI_AIRCRAFTTYPE ? 2 : 0),HasEntry);
        Lines::Configure(type);
    }
    if (auto* refund = Refunds(); refund && refund->configure_type)
        refund->configure_type(refund->state,&config,type.Name());
    if (type.Fetch_RTTI() == RTTI_INFANTRYTYPE)
        if (auto* reactor = Reactor(); reactor && reactor->configure_type)
            reactor->configure_type(reactor->state,&config,type.Name(),HasEntry);
    if (Category(type) < YR_RECRUIT_KINDS)
        if (auto* cash = Income(); cash && cash->configure_type)
            cash->configure_type(cash->state,&config,type.Name());
    if (auto* recruit = Recruitment(); recruit && recruit->add) {
        const auto kind = Category(type);
        if (kind < YR_RECRUIT_KINDS)
            recruit->add(recruit->state,&config,type.Name(),kind,type.Fetch_Heap_ID(),HasEntry);
    }
    if (auto* gate = Gate(); gate && gate->configure_type)
        gate->configure_type(gate->state,&config,type.Name(),FindBuilding,HasEntry);
    Units::IndexType(type,config);
    Placing::BindVisual(config,type);
    if (type.Fetch_RTTI()==RTTI_UNITTYPE)
        if (const auto* api=Directional::Service()) api->vehicle(&config,type.Name());
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE)
        if (const auto* e=Lookup<YR_PowerEnhancerV1>(YR_POWER_ENHANCER_SERVICE,1);e && e->configure)
            e->configure(&config,RuleViews::UnitGrid() ? RuleViews::GridType : FindBuilding,type.Fetch_Heap_ID(),type.Name());
    if (type.Fetch_RTTI()==RTTI_BUILDINGTYPE) Environment::BindFoundation(config,HasEntry,static_cast<const BuildingTypeClass&>(type));
    Environment::Bind(config,HasEntry,type.Name(),true);
    Shield::Bind(config,type);
    if (const auto* c=CounterApi()) {
        Counters::BindProduct(type,config,HasEntry);
        c->section(&config,type.Name(),HasEntry,VisitSection<true>);
        Counters::BindUpdates(type);
    }
    if (type.Fetch_RTTI()==RTTI_INFANTRYTYPE) WeaponPolicy::BindInfantry(config,type);
    if (auto* speed = Speed(); speed && speed->configure_type)
        speed->configure_type(speed->state,&config,type.Name());
    if (type.Fetch_RTTI() == RTTI_BUILDINGTYPE)
        if (auto* engineer = Engineer(); engineer && engineer->configure_type && config.read) {
            auto view = config;
            const YR_SidebarConfigV2 overlay{config.side, &view, ReadEngineer, nullptr};
            engineer->configure_type(engineer->state,&overlay,type.Name());
        }
}
void FinalizeRules(const YR_SidebarConfigV2& config) {
    UpgradeWork::Finalize();
    Sea::Configure(config);
    const auto* weapon = revision ? Lookup<YR_WeaponPolicyV1>(YR_WEAPON_POLICY_SERVICE,1) : nullptr;
    const auto* counters=(revision || counterRevision) ? CounterApi() : nullptr;
    const auto* unit=revision ? Units::Policy() : nullptr;
    const auto warhead=+[](const YR_SidebarConfigV2* view,const char* name,int32_t index) {
        if (CounterApi()) Counters::BindWarhead(index);
        if (counterRevision || sharedEffects.revision) {
            CounterSection(*view,name);
            BindSharedEffects(*view,name,YR_AE_WARHEAD);
            return;
        }
        RuleViews::BindImpact(*view,name);
        Shield::Warhead(*view,name);
        BindEffects(*view,name,YR_AE_WARHEAD);
        if (const auto* api=Directional::Service()) api->warhead(view,name);
        if (const auto* api=Units::Policy();api && api->warhead) api->warhead(view,name);
        Environment::Bind(*view,HasEntry,name);
        if (const auto* api=WeaponPolicy::Service(); api && api->warhead) api->warhead(view,name);
        if (const auto* api=CounterApi()) api->section(view,name,HasEntry,VisitSection<true>);
    };
    const auto bind=+[](const YR_SidebarConfigV2* view,const char* name,int32_t range,int32_t index) {
        if (counterRevision || sharedEffects.revision) {
            CounterWeapon(*view,name,index);
            BindSharedEffects(*view,name,YR_AE_WEAPON);
            if (synced) BindExtraWeapon(name,index);
            return;
        }
        Sea::Weapon(*view,name,index);
        Phase3Rules::Weapon(*view,HasEntry,name,index);
        RuleViews::BindWeapon(*view,name,index);
        BindEffects(*view,name,YR_AE_WEAPON);
        Environment::Bind(*view,HasEntry,name);
        if (const auto* api=Units::Policy(); api && api->weapon) api->weapon(view,name,range);
        const bool indexWeapon=WeaponPolicy::Service() || CounterApi();
        if (indexWeapon || Phase3Rules::HasBeam()) BindObservationWeapon(view,name,index,indexWeapon);
        CounterWeapon(*view,name,index);
    };
    const auto* effects=revision ? AttachAPI() : nullptr;
    const auto* neutral=revision ? ObservationCatalog() : nullptr;
    const bool attachEnabled=sharedEffects.current() || (effects && effects->enabled()) || (neutral && neutral->enabled());
    TechnoPolicy::ConfigureWarheads(config,unit || weapon || counters || attachEnabled || Shield::HasCatalog() || RuleViews::HaveImpacts() || (revision && Directional::Service()) ? warhead : nullptr);
    TechnoPolicy::ConfigureWeapons(config,unit || weapon || counters || attachEnabled || RuleViews::HaveWeapons() || Phase3Rules::HasBeam() ? bind : nullptr);
    if (counters) {
        Counters::mask=counters->events();
        if (counterRevision) {
            Counters::mask &= CounterReplayMask();
            ModuleProtocol::Mix(Counters::mask);
        }
    }
    TechnoPolicy::Finalize();
    ProductionIndex::RulesChanged();
    if (!revision) return;
    auto* api = Recruitment();
    aliases = api && api->add && api->finalize && api->same && api->finalize(api->state);
    RuleViews::FinalizeForms();
    RuleViews::PrepareGrid();
    WaterArt::Prepare();
    Lines::Ready();
}
bool RecruitAliases(const HouseClass* house) {
    return ((aliases && RulesActive()) || Battle::Enabled(YR_B_RECRUIT_MATCH)) &&
        house && !house->Is_Human_Player();
}
bool SameRecruit(const TechnoTypeClass* a, const TechnoTypeClass* b) {
    if (!a || !b || a == b) return false;
    const auto kind = Category(*a);
    if (kind >= YR_RECRUIT_KINDS || kind != Category(*b)) return false;
    const auto* api = aliases && RulesActive() ? Recruitment() : nullptr;
    const bool same=api && api->same && api->same(api->state,kind,a->Fetch_Heap_ID(),b->Fetch_Heap_ID());
    return Battle::RecruitMatch(a,b,same);
}
void EndRules() {
    SelectedDisplay::UniqueClear();
    sharedEffects={};
    synced=nullptr;
    counterRevision=0;
    Units::ClearHubTimers();
    RuleViews::Clear();
    Phase3Rules::Clear();
    if (const auto* api=Directional::Service()) api->begin(nullptr);
    Environment::Clear();
    UpgradeWork::Clear();
    attachmentTiming.clear();
    Shield::Clear();
    Counters::Reset();
    Units::ResetTypes();
    if (const auto* e=Lookup<YR_PowerEnhancerV1>(YR_POWER_ENHANCER_SERVICE,1);e && e->reset) e->reset();
    ResetObservationWeapons();
    WeaponPolicy::ResetPursuit();
    saveActions.clear();
    MissionActions::CancelSuperSave();
    Placing::Clear();
    resetRange();
    Lines::Clear();
    AirportExit::Clear();
    ProductionAdmission::ResetPlanning();
    TechnoPolicy::Clear();
    if (auto* d = DispatchService(); d && d->configure) d->configure(d->state,nullptr,nullptr,0);
    queueBuildings = false;
    ProductionIndex::ConfigurePreorderDocks(false);
    revision = 0;
    ProductionIndex::RulesChanged();
    TechnoRefs::ClearTypes();
    if (auto* effects=AttachAPI()) effects->reset();
    if (auto* effects=ObservationCatalog()) effects->reset();
    if (auto* a=Interceptors()) a->reset();
    aliases = false;
    if (auto* recruit = Recruitment(); recruit && recruit->reset) recruit->reset(recruit->state);
    if (auto* crew = Crew(); crew && crew->configure) crew->configure(crew->state,nullptr);
    if (auto* refund = Refunds(); refund && refund->configure) refund->configure(refund->state,nullptr);
    if (auto* cash = Income(); cash && cash->reset) cash->reset(cash->state);
    if (auto* reactor = Reactor(); reactor && reactor->reset) reactor->reset(reactor->state);
    if (auto* gate = Gate(); gate && gate->reset) gate->reset(gate->state);
}
bool ProductionAllowed(const HouseClass& owner, const TechnoTypeClass& type) {
    if (!RulesActive()) return true;
    auto* gate = Gate();
    return !gate || !gate->allows ||
        ProductionCallbacks::Allows(*gate,type.Name(),owner,BuildingTypes.Count());
}
void ActiveBuildingChanged(HouseClass& owner, int index) {
    if (!RulesActive()) return;
    if (auto* gate = Gate(); gate && gate->watches && gate->watches(gate->state,index))
        owner.Production_Status_Changed();
}
bool KeepEmptyRule(const char* key) {
    if (Phase3Rules::KeepEmptyLimboKill(key)) return true;
    if (key && CounterApi() && (!_stricmp(key,"Super.ResetRecharge") || !_stricmp(key,"Super.SetReady"))) return true;
    if (key && (!_stricmp(key,"EngineerCaptureLevel") || !_stricmp(key,"EngineerDamage") ||
        !_stricmp(key,"EngineerDetected.EVA")) && Engineer()) return true;
    if (auto* s=Sites(); s && s->keep_empty && s->keep_empty(key)) return true;
    if (auto* r=Range(); r && r->keep_empty && r->keep_empty(key)) return true;
    if (auto* f=Providers(); f && f->keep_empty && f->keep_empty(key)) return true;
    if (auto* d = DispatchService(); d && d->keep_empty && d->keep_empty(key)) return true;
    if (auto* reactor = Reactor(); reactor && reactor->keep_empty && reactor->keep_empty(key)) return true;
    auto* gate = Gate();
    if (gate && gate->keep_empty && gate->keep_empty(key)) return true;
    auto* recruit = Recruitment();
    return recruit && recruit->keep_empty && recruit->keep_empty(key);
}

namespace Preorder {
static bool Permanent(const HouseClass& h,const TechnoTypeClass& t) {
    if (!h.Is_Human_Player() || !RulesActive()) return false;
    const auto* rule=RuleViews::Type(&t);
    return rule && rule->cameo_always;
}
bool Enabled(const HouseClass& h,const TechnoTypeClass& t) {
    return allowGreyQueue && Permanent(h,t);
}
Decision Check(HouseClass& h,const TechnoTypeClass& t) {
    const bool permanent=Permanent(h,t);
    if (!permanent && !(h.Is_Human_Player() && Site::UsesSiteClock(h,t))) return Decision::Start;
    const int build=h.Can_Build(&t,false,false);
    if (build>0) return Decision::Start;
    // Only a missing prerequisite can be waived for the waiting list. Tech
    // level, house restrictions, caps and invisible types still reject orders.
    return build==0 && permanent && allowGreyQueue && YR::Common::Production::CameoPreview(h,t)
        ? Decision::Wait : Decision::Reject;
}
}

namespace Site {
bool Enabled(const HouseClass& h,const BuildingTypeClass& t) {
    if (const auto* view=RuleViews::Type(&t);view && view->limbo_build) return false;
    if (!siteEnabled || !RulesActive() || !h.Class || t.IsWall || t.IsFirestormWall ||
        t.ToOverlay || t.PowersUpBuilding[0] || Units::Universal(t.Name())) return false;
    if (h.Is_Human_Player()) return Sites()->enabled(int(h.Class->Side),t.HeapID);
    auto* ai=Lookup<YR_SiteAIV1>(YR_SITE_AI_SERVICE,1);
    return ai && ai->enabled && ai->enabled(int(h.Class->Side),t.HeapID);
}
bool UsesSiteClock(HouseClass& h,const TechnoTypeClass& t) {
    return t.Fetch_RTTI()==RTTI_BUILDINGTYPE &&
        (Enabled(h,static_cast<const BuildingTypeClass&>(t)) || Core::UsesCarrier(h,t));
}
void BindAI(FactoryClass& f) {
    auto* h=f.Get_House();
    auto* obj=f.Get_Object();
    if (!h || h->Is_Human_Player() || !obj || !obj->IsInLimbo ||
        obj->House!=h || obj->Fetch_RTTI()!=RTTI_BUILDING || f.Completion()!=0) return;
    auto* t=static_cast<BuildingClass*>(obj)->Class;
    if (t && Enabled(*h,*t)) f.Bind_AI_Site();
    else if (t) Core::BindYard(f);
}
// Use the saved product link once placed, even on a rules reload.
FactoryClass* Order(const BuildingClass& b) {
    if (!b.Class || !b.House || b.IsInLimbo) return nullptr;
    auto* f=b.House->Fetch_Factory(RTTI_BUILDINGTYPE,b.Class->Naval,b.Class->BuildCat);
    if (f && f->Get_Object()==&b) return f!=ReadyPlacement::current ? f : nullptr;
    if (auto* retiring=Cancelling::current; retiring && retiring->Get_Object()==&b) return retiring;
    if (b.ActuallyPlacedOnMap) return nullptr;
    if (auto* yard=ProductionIndex::ProductFactory(b); yard && (yard->Is_AI_Site() || Core::Delivery(*yard)) &&
        yard->Get_House()==b.House && yard->Get_Object()==&b) return yard;
    f=Lines::FoundationFactory(b);
    return f!=ReadyPlacement::current ? f : nullptr;
}
static unsigned Effects(const BuildingClass& b) {
    if (RulesActive()) {
        auto* api=Lookup<YR_SiteEffectsV1>(YR_SITE_EFFECTS_SERVICE,1);
        if (api && api->flags) return api->flags(b.Class->HeapID);
    }
    return YR_SITE_DEATH_WEAPON; // Older provider: keep the native explosion.
}
bool DeathWeapon(const BuildingClass& b) {
    return !Order(b) || (Effects(b)&YR_SITE_DEATH_WEAPON)!=0;
}
bool ContinuousParticles(const BuildingClass& b) {
    return b.Class && b.Class->NaturalParticleSystem && (Effects(b)&YR_SITE_CONTINUOUS_PARTICLES)!=0;
}
static unsigned Display(const BuildingClass& b) {
    if (!RulesActive()) return YR_SITE_SIDEBAR;
    const auto* api=Lookup<YR_SiteDisplayV1>(YR_SITE_DISPLAY_SERVICE,1);
    return api && api->flags ? api->flags(b.Class->HeapID) : unsigned(YR_SITE_SIDEBAR);
}
bool SidebarClock(FactoryClass* f) {
    auto* obj=f ? f->Get_Object() : nullptr;
    if (!obj || obj->IsInLimbo || obj->Fetch_RTTI()!=RTTI_BUILDING) return true;
    auto& b=*static_cast<BuildingClass*>(obj);
    return Order(b)!=f || (Display(b)&YR_SITE_SIDEBAR)!=0;
}
int BuildingClock(const BuildingClass& b) {
    if (!PlayerPtr || b.House!=PlayerPtr || b.ActuallyPlacedOnMap || !b.IsActive || b.Strength<=0) return 0;
    auto* f=Order(b);
    return f && !f->Has_Completed() && (Display(b)&YR_SITE_BUILDING) ?
        std::clamp(f->Completion(),0,53)+1 : 0;
}
BuildingClass* Waiting(FactoryClass* f) {
    auto* obj=f ? f->Get_Object() : nullptr;
    if (!obj || !obj->IsInLimbo || obj->Fetch_RTTI()!=RTTI_BUILDING || f->Completion()!=0) return nullptr;
    auto* b=static_cast<BuildingClass*>(obj);
    if (f->Is_AI_Site()) return b->House==f->Get_House() ? b : nullptr;
    if (!b->House || !b->Class || b->House!=f->Get_House() || !b->House->Is_Human_Player() ||
        (b->House->Fetch_Factory(RTTI_BUILDINGTYPE,b->Class->Naval,b->Class->BuildCat)!=f &&
         Lines::FoundationFactory(*b)!=f)) return nullptr;
    return (Core::NeedsPlacement(*f) || Enabled(*b->House,*b->Class)) ? b : nullptr;
}
BuildingClass* ForTab(const HouseClass& h,FactoryClass* f,bool defense) {
    if (!f || f->Get_House()!=&h || f->Is_Suspended()) return nullptr;
    auto* b=Waiting(f);
    return b && b->Class && (b->Class->BuildCat==5)==defense ? b : nullptr;
}
bool RecallTab(bool defense) {
    // Right-click only dismisses the cursor. Resolve the live order again:
    // the sidebar's completed-product pointer is never set for a foundation.
    if (!PlayerPtr || !PlayerPtr->Is_Human_Player() || Map.PendingObject || Map.PendingObjectPtr) return false;
    auto& h=*PlayerPtr;
    auto* primary=h.Fetch_Factory(RTTI_BUILDINGTYPE,false,defense ? 5 : 0);
    if (auto* b=ForTab(h,primary,defense); b && Prompt(primary,b->Class->HeapID)) return true;
    for (const auto& card:Lines::Cards(h)) {
        if (auto* b=ForTab(h,card.factory,defense); b && Prompt(card.factory,b->Class->HeapID)) return true;
    }
    return false;
}
bool Prompt(FactoryClass* f,int id) {
    auto* b=Waiting(f);
    if (!b || b->Class->HeapID!=id || b->House!=PlayerPtr || f->Is_Suspended()) return false;
    if (Lines::FoundationFactory(*b)==f) {
        const auto placement=Lines::ReadyBuilding(*b->House,b->Fetch_ID());
        return placement.factory==f && placement.producer->Fetch_RTTI()==RTTI_BUILDING &&
            b->House->Manual_Place(static_cast<BuildingClass*>(placement.producer),b);
    }
    return b->House->Manual_Place(b->Who_Can_Build_Me(false,false),b);
}
}

namespace BuildRange {
bool TrackUnits() { return trackFeet || RuleViews::SpatialGrid(); }
bool TrackBuildings() { return trackBuildings; }
void Register(TechnoClass& unit) {
    RuleViews::GridRegister(unit);
    if (extraTypes.empty() || !RulesActive()) return;
    const auto it=extraTypes.find(unit.Techno_Type_Class());
    if (it!=extraTypes.end()) extraUnits.insert_or_assign(&unit,it->second);
    else if (!extraUnits.empty()) extraUnits.erase(&unit);
}
void Remove(TechnoClass& unit) {
    RuleViews::GridRemove(unit);
    if (!extraUnits.empty()) extraUnits.erase(&unit);
}
unsigned Policy(const HouseClass* owner,const BuildingTypeClass* target) {
    if (!rangeEnabled || !owner || !target || !RulesActive()) return 0;
    return Range()->policy(owner->Class ? int(owner->Class->Side) : -1,target->HeapID);
}
bool Unlimited(const HouseClass* owner,const BuildingTypeClass* target) {
    return (Policy(owner,target)&YR_UNLIMITED_PLACEMENT)!=0;
}
// Use the map's occupied cells, so capture, custom foundations and removals are
// observed immediately. Clamp before adding one even for INT_MAX Adjacent.
template<bool projecting=false>
static bool Nearby(const HouseClass& owner,const BuildingTypeClass& target,int x,int y,
                   bool providerRadius,bool veto,Coverage* area=nullptr) {
    const auto* extras=useExtras ? Extras() : nullptr;
    const int overrideRadius=veto && extras ? extras->distance(target.HeapID) : 0;
    const int normal=providerRadius ? maxAdjacent : (std::max)(-1,target.Adjacent);
    const int limit=overrideRadius>0 ? (std::max)(normal,overrideRadius) : normal;
    const int maxRadius=1+(std::min)(limit,int(MAP_CELL_H));
    const int right=x+(projecting ? area->w : target.Width())-1;
    const int bottom=y+(projecting ? area->h : target.Height())-1;
    const int left=(std::max)(0,x-maxRadius), top=(std::max)(0,y-maxRadius);
    const int endX=(std::min)(int(MAP_CELL_W)-1,right+maxRadius);
    const int endY=(std::min)(int(MAP_CELL_H)-1,bottom+maxRadius);
    const auto* filter=Providers();
    bool found=false;
    for (int row=top;row<=endY;++row) {
        const int dy=(std::max)(y-row,row-bottom);
        const int offset=row*MAP_CELL_H;
        for (int col=left;col<=endX;++col) {
            // A target cannot provide its own adjacency. Preserve the companion's
            // original provider-radius behavior for occupied footprint cells.
            if (!projecting && !providerRadius && dy<=0 && col>=x && col<=right) continue;
            const int pos=offset+col;
            auto* cell=pos<Map.Array.Length()?Map.Array[pos]:nullptr;
            if (!cell) continue;
            const auto* b=cell->Cell_Building();
            if (!b || b->DeliveryNoBase || b->IsInLimbo || !b->Class || !b->House) continue;
            const int distance=(std::max)(dy,(std::max)(x-col,col-right));
            const int radius=providerRadius ? b->Class->Adjacent : target.Adjacent;
            const bool inRange=radius>=0 && distance-1<=radius;
            const bool inVeto=overrideRadius>0 ? distance-1<=overrideRadius : inRange;
            if (!inRange && !inVeto) continue;
            const bool own=b->House==&owner;
            if (!own && (!Session.Options.BuildOffAlly || !b->House->Is_Ally(&owner))) continue;
            const int answer=filter->test(target.HeapID,b->Class->HeapID,own,b->CurrentMission==MISSION_CONSTRUCTION);
            if (answer<0 && inVeto) {
                if constexpr (!projecting) return false;
                area->mark(col,row,overrideRadius>0 ? overrideRadius : radius,true);
                continue;
            }
            // Outside a positive override the disallowed list is skipped,
            // but a normal exclusion (whitelist or buildup) still applies.
            if (!inRange || answer==0) continue;
            const bool eligible=own ? (b->Class->IsBase || (!providerRadius &&
                Session.Options.BuildOffAlly && b->Class->EligibleForAllyBuilding)) : b->Class->EligibleForAllyBuilding;
            if (!eligible) continue;
            if constexpr (projecting) area->mark(col,row,radius,false);
            else {
                if (!veto) return true;
                found=true;
            }
        }
    }
    if (found || !extras || extraUnits.empty() || target.Adjacent<0) return found;
    // Extra providers always use the target's radius and their anchor cell.
    // Only types opting in are registered, never the entire object pool.
    for (const auto& [unit,key]:extraUnits) {
        if (!unit->IsActive || unit->IsInLimbo || unit->Strength<=0 || !unit->House ||
            unit->Deactivated || unit->TemporalTargetingMe || unit->IsBeingWarpedOut() || unit->IsUnderEMP() ||
            unit->Transporter || unit->IsInTransport) continue;
        const auto at=unit->Get_Cell();
        if (at==CELL_NONE) continue;
        const int distance=(std::max)({x-at.X,at.X-right,y-at.Y,at.Y-bottom,0});
        if (distance-1>target.Adjacent) continue;
        const bool own=unit->House==&owner;
        if (!own && (!Session.Options.BuildOffAlly || !unit->House->Is_Ally(&owner))) continue;
        if (unit->Fetch_RTTI()==RTTI_BUILDING) {
            const auto& building=*static_cast<const BuildingClass*>(unit);
            if (!building.Class || building.DeliveryNoBase || Site::Order(building)) continue;
            if (building.CurrentMission==MISSION_CONSTRUCTION &&
                (Adjacency()->flags(building.Class->HeapID)&PH_ADJ_NO_BUILDUP)) continue;
        }
        if (extras->accept(target.HeapID,key,own)) {
            if constexpr (projecting) area->mark(at.X,at.Y,target.Adjacent,false);
            else return true;
        }
    }
    return false;
}

// Difference rectangles make each qualifying provider O(1), even when its
// radius covers the viewport. The prefix sum touches each preview tile once.
void Coverage::mark(int col,int row,int radius,bool veto) {
    if (radius<0) return;
    const int r=1+(std::min)(radius,int(MAP_CELL_H));
    const int a=(std::max)(x,col-r), b=(std::max)(y,row-r);
    const int c=(std::min)(x+w,col+r+1), d=(std::min)(y+h,row+r+1);
    if (c<=a || d<=b) return;
    auto add=[&](int i,int j,int delta) {
        auto& v=at(i,j);
        (veto ? v.deny : v.allow)+=delta;
    };
    add(a,b,1);
    if (c<x+w) add(c,b,-1);
    if (d<y+h) add(a,d,-1);
    if (c<x+w && d<y+h) add(c,d,1);
}
void Project(Coverage& area,const HouseClass& owner,const BuildingTypeClass& target,int x,int y,int w,int h) {
    area.w=area.h=0;
    if ((!rangeEnabled && !adjacencyEnabled) || !RulesActive() || w<1 || h<1 ||
        w>MAP_CELL_W || h>MAP_CELL_H) return;
    const auto policy=Policy(&owner,&target);
    if (policy&YR_UNLIMITED_PLACEMENT) return;
    area.x=x; area.y=y; area.w=w; area.h=h;
    area.cells.assign(size_t(w)*h,{});
    const bool veto=!adjacencyEnabled || (Adjacency()->flags(target.HeapID)&PH_ADJ_VETO);
    Nearby<true>(owner,target,x,y,(policy&YR_PROVIDER_RADIUS)!=0,veto,&area);
    for (int row=0;row<h;++row) {
        Coverage::Values sum;
        for (int col=0;col<w;++col) {
            const int i=row*w+col;
            auto& value=area.cells[i];
            sum.allow+=value.allow;
            sum.deny+=value.deny;
            value=sum;
            if (row) {
                value.allow+=area.cells[i-w].allow;
                value.deny+=area.cells[i-w].deny;
            }
        }
    }
}
#include "range_tiles.inc"
void PrepareGrid(const HouseClass& owner,const BuildingTypeClass& target,int x,int y) {
    Project(cursorArea,owner,target,x,y,target.Width(),target.Height());
}
bool Direct(int x,int y) {
    if (!cursorArea.contains(x,y)) return true;
    const auto v=cursorArea.at(x,y);
    return v.allow && !v.deny;
}
Decision Proximity(const HouseClass& owner,const BuildingTypeClass& target,int x,int y) {
    if ((!rangeEnabled && !adjacencyEnabled) || !RulesActive()) return Decision::Native;
    const auto policy=rangeEnabled ? Range()->policy(owner.Class ? int(owner.Class->Side) : -1,target.HeapID) : 0u;
    if (policy&YR_UNLIMITED_PLACEMENT) return Decision::Allow;
    const bool providerRadius=(policy&YR_PROVIDER_RADIUS)!=0;
    // Older filter services only participate in the companion path. They
    // cannot advertise short-circuit safety, so always finish their scan.
    const auto flags=adjacencyEnabled ? Adjacency()->flags(target.HeapID) : 0u;
    if (!providerRadius && (!adjacencyEnabled || (!(flags&PH_ADJ_FILTER) && extraUnits.empty())))
        return Decision::Native;
    const bool veto=!adjacencyEnabled || (flags&PH_ADJ_VETO)!=0;
    return Nearby(owner,target,x,y,providerRadius,veto) ? Decision::Allow : Decision::Deny;
}
}
}
