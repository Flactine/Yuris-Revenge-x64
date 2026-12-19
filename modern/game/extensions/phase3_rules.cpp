// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "phase3_rules.h"
#include "limbo_kill.h"
#include "phase3_rule_prefix.h"
#include "rules_session.h"
#include "extension_host.h"
#include "globals.h"
#include "techtype.h"
#include "bullettype.h"
#include "suprtype.h"
#include "terrtype.h"
#include "overtype.h"
#include "animtype.h"
#include "ptype.h"
#include "psystype.h"
#include "house.h"
#include "houstype.h"
#include "counter_runtime.h"
#include <unordered_map>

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
struct Config {
    ByType<const BulletTypeClass*,YR_TrajectoryDataV1> trajectory;
    ByType<const BulletTypeClass*,YR_ProjectilePayloadDataV1> payload;
    ByType<const SuperWeaponTypeClass*,YR_SuperDeliveryDataV1> delivery;
    ByType<const SuperWeaponTypeClass*,YR_LimboKillDataV1> limboKill;
    ByType<const TerrainTypeClass*,YR_TerrainRulesDataV1> terrain;
    ByType<const OverlayTypeClass*,YR_OverlayRulesDataV1> overlay;
    ByType<const TechnoTypeClass*,YR_TechnoArtDataV1> art;
    ByType<const AnimTypeClass*,YR_AnimationRulesDataV1> animation;
    ByType<const ObjectTypeClass*,YR_ParticleRulesDataV1> particle;
    ByType<int32_t,YR_BeamRulesDataV1> beam;
    ByType<const TechnoTypeClass*,YR_AudioRulesDataV1> audio;
    YR_ScenarioRulesDataV1 scenario{};
    YR_BaseSiegeRulesV1 base{};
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
    const auto& p = Tables();
    return p.projectile.trajectory || p.projectile.payload || p.super.delivery || p.super.limbo_kill ||
           p.world.scenario || p.world.terrain || p.world.overlay ||
           p.ai.base_rules || p.ai.task_budget || p.ai.support_rules ||
           p.art.type_art || p.art.animation || p.art.particle ||
           p.art.beam || p.art.audio || p.art.scene;
}

bool HasDelivery() { return RulesActive() && Tables().super.delivery; }
// Map INI parsing precedes binding the session revision. Keep explicit empty
// overrides only when this service epoch supplies the optional rule.
bool KeepEmptyLimboKill(const char* key) {
    return key && !_strnicmp(key,"LimboKill.",10) && Tables().super.limbo_kill &&
        (!_stricmp(key+10,"IDs") || !_stricmp(key+10,"Counts") ||
         !_stricmp(key+10,"AffectsHouse") || !_stricmp(key+10,"Affected"));
}
bool HasLimboKill() { return RulesActive() && Tables().super.limbo_kill; }
bool HasBeam() { return RulesActive() && Tables().art.beam; }

void Clear() {
    tables = {};
    data = {};
}

void Begin(const YR_SidebarConfigV2& cfg, YR_EntryExistsV1 has) {
    if (!RulesActive() || !Available()) return;
    const auto& p = Tables();
    const YR_RuleSourceV1 global{sizeof(YR_RuleSourceV1),&cfg,has,nullptr,nullptr};
    Global(data.scenario,global,p.world.scenario);
    if (!p.ai.base_rules || p.ai.base_rules(&global,&data.base.base,sizeof(data.base))!=1)
        data.base={};
    Global(data.budget,global,p.ai.task_budget);
    Global(data.support,global,p.ai.support_rules);
    Global(data.scene,global,p.art.scene);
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
            data.payload.load(t,src,p.projectile.payload);
            data.particle.load(t,src,p.art.particle);
        });
    if (p.world.terrain)
        visit(TerrainTypes,[&](auto* t,const auto& src){ data.terrain.load(t,src,p.world.terrain); });
    if (p.world.overlay)
        visit(OverlayTypes,[&](auto* t,const auto& src){ data.overlay.load(t,src,p.world.overlay); });
    if (p.art.animation)
        visit(AnimTypes,[&](auto* t,const auto& src){ data.animation.load(t,src,p.art.animation); });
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
    data.delivery.load(&type,{sizeof(YR_RuleSourceV1),&cfg,has,type.Name(),nullptr},Tables().super.delivery);
    const auto fn=Tables().super.limbo_kill;
    if (!fn) data.limboKill.values.erase(&type);
    else data.limboKill.load(&type,{sizeof(YR_RuleSourceV1),&cfg,has,type.Name(),nullptr},fn);
}

void Weapon(const YR_SidebarConfigV2& cfg, YR_EntryExistsV1 has, const char* name, int32_t index) {
    if (!RulesActive() || index < 0) return;
    data.beam.load(index,{sizeof(YR_RuleSourceV1),&cfg,has,name,nullptr},Tables().art.beam);
}

const YR_TrajectoryDataV1* Trajectory(const BulletTypeClass* t) { return data.trajectory.find(t); }
const YR_ProjectilePayloadDataV1* Payload(const BulletTypeClass* t) { return data.payload.find(t); }
const YR_SuperDeliveryDataV1* Delivery(const SuperWeaponTypeClass* t) { return data.delivery.find(t); }
const YR_LimboKillDataV1* LimboKill(const SuperWeaponTypeClass* t) { return data.limboKill.find(t); }
void ApplyLimboKill(HouseClass& owner,const SuperWeaponTypeClass& type) {
    const auto* rule=LimboKill(&type);
    if (!rule || !HasLimboKill()) return;
    const auto snapshot=*rule;
    LimboKillPlan::Apply(snapshot,owner,[](auto visit) {
        for (int i=0;i<Houses.Count();++i) if (auto* house=Houses[i]) visit(*house);
    },[](HouseClass& source,HouseClass& target) { return source.Is_Ally(&target); },
    [](HouseClass& target) { return target.Class && !_stricmp(target.Class->IniName,"Neutral"); },
    [](HouseClass& house,int group,int amount) { return Counters::RevokeVirtualGroup(house,group,amount); });
}
const YR_ScenarioRulesDataV1* Scenario() { return Current(data.scenario); }
const YR_TerrainRulesDataV1* Terrain(const TerrainTypeClass* t) { return data.terrain.find(t); }
const YR_OverlayRulesDataV1* Overlay(const OverlayTypeClass* t) { return data.overlay.find(t); }
const YR_BaseRulesDataV1* Base() { return Current(data.base.base); }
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
const YR_ParticleRulesDataV1* Particle(const ObjectTypeClass* t) { return data.particle.find(t); }
const YR_BeamRulesDataV1* Beam(int32_t index) { return data.beam.find(index); }
const YR_AudioRulesDataV1* Audio(const TechnoTypeClass* t) { return data.audio.find(t); }
const YR_SceneRulesDataV1* Scene() { return Current(data.scene); }

}
