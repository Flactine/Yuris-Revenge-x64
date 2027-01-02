// SPDX-License-Identifier: GPL-3.0-or-later
// Uses only public SDK services. Publish read-only counters to the fixture.
#include "yrpp_b_probe.h"
#include "yrpp_b2_pipeline.h"
#include "factory_bars.h"
#include "yrpp_a_api.h"
#include "yrpp_a_actions_api.h"
#include <cstddef>
#include <cstdlib>
#include <limits>
#include "yrpp_a_refs_api.h" // YR_TYPE_* is also used by operations.asset.
#include "attach_effect.h"
#ifdef YR_B_PROBE_REFS
#include "phobos_rule_views.h"
#include "observation_policy.h"
#include "phase3_rules_api.h"
#include "queue_policy.h"
#endif
#include <cstring>
namespace {
BattleResults stats{};
uint32_t crumbleSounds,landSiteCalls;
uint32_t timingCalls[179]{};
uint64_t marchActor{},marchSite{};
YR_TechnoRefV1 fallingCandidate{},fallingScanner{};
YR_BFieldHitV1 pendingField{};
struct PairSample {
    YR_TechnoRefV1 actor,target;
    YR_BHouseV1 owner,other;
    int request;
    bool held;
} pairSample{};;
YR_TechnoRefV1 sampleBody{};
int sampleTick{};
bool testImpact{};
uint32_t __cdecl Timing(uint32_t phase) { return phase<179 ? timingCalls[phase] : 0; }
const YR_BEventsV1* events;
const YR_BOperationsV1* ops;
const YR_BOperationsV1* linkOps;
const YR_ModulesV1* modules;
const YR_ActionsV1* actions;
const YR_ActionsV1* docks;
void __cdecl ConfigureLoss(void*,const YR_SidebarConfigV2* cfg,int32_t,int32_t,const char* name) {
    if (cfg && name && !std::strcmp(name,"B_ALIEN") && actions)
        actions->loss_rules(YR_LOSS_RANDOM_SEQUENCE,nullptr,0);
    if (cfg && name && !std::strcmp(name,"B_RESERVE") && docks)
        docks->reserve_dock(1);
}
#ifdef YR_B_PROBE_REFS
const YR_ReferencesV1* refs;
YR_ObjectRefV1 shot{};
struct TestInterception {
    YR_ObjectRefV1 incoming;
    YR_TechnoRefV1 actor;
    YR_BHouseV1 owner,other;
    bool issue;
} defense{};
YR_ObjectRefV1 targetsInField[2]{};
#endif
uint64_t handles[YR_B_LIMIT],last,animationGeneration;
YR_BHouseV1 owner;
YR_TechnoRefV1 recipient,invoker;
int32_t attachment=-1,building=-1,flight,deliveryType=-1,dependency=-1;
YR_BSuccessorV1 planRows[4];
PulseStats pulse{};
int32_t selection{},blocked{};
YR_TechnoRefV1 pending{};
YR_TechnoRefV1 charging{};
uint32_t firedAt{};
YR_TechnoRefV1 partial{};
YR_BHouseV1 partialOwner{};
int32_t partialTime{};
YR_TechnoRefV1 shieldActor{};
char shieldName[128]{};
bool shieldRestored{};
void __cdecl Mount(const YR_TechnoRefV1* who,const char* name) {
    shieldActor=who ? *who : YR_TechnoRefV1{};
    shieldRestored=false;
    std::memset(shieldName,0,sizeof(shieldName));
    if (name) strcpy_s(shieldName,name);
}
struct SavedProbe {
    int32_t flight;
    YR_SavedActorV1 site,charger;
    uint32_t firedAt;
    YR_SavedActorV1 partial;
    int32_t partialTime;
    YR_SavedActorV1 shield;
    char shieldName[128];
};
void __cdecl Pulse(int32_t choice,int32_t hold,PulseStats* out) {
    selection=choice;
    blocked=hold;
    pulse.pending=pending.id;
    if (out) *out=pulse;
}
void __cdecl Read(BattleResults* out) { *out=stats; }
int32_t __cdecl Receive(void*,const YR_BEventV1* e,YR_BReplyV1* r) {
    if (!e || e->struct_size<sizeof(*e) || !r || r->struct_size<sizeof(*r)) return YR_B_PASS;
    if ((e->stage==YR_B_SPAWN || e->stage==YR_B_DESTROY || e->stage==YR_B_UPDATE) &&
        e->kind==YR_B_PARTICLE && (!e->data.scene.type_name || std::strcmp(e->data.scene.type_name,"B_PARTICLE"))) return YR_B_PASS;
    if (e->stage<PROBE_BLAST) ++stats.calls[e->stage];
    if (e->stage==YR_B_CELL_PULSE && selection==8033 && e->kind==YR_B_ANIM_DIRECT) {
        // No target is intentional. Each submitted action gets a failed
        // receipt, so an invalid batch cannot hide partial execution.
        static YR_BPayloadV1 rows[YR_B_MAX_PULSE];
        const auto count=unsigned(blocked<0 ? -blocked : blocked);
        if (count<=YR_B_MAX_PULSE) {
            for (unsigned i=0;i<count;++i) rows[i]={sizeof(rows[i]),YR_B_DIRECT};
            if (blocked<0) rows[count-1].action=YR_B_SPLASH;
        }
        r->count=count;
        r->actions=rows;
        r->value=1;
        return YR_B_STOP;
    }
    if (selection==53010) {
        // Record the order of registered callbacks, including skipped paths.
        auto& sequence=timingCalls[175];
        switch (e->stage) {
        case YR_B_AREA:
            sequence=1;
            r->value=0;
            return YR_B_STOP;
        case YR_B_MAP_IMPACT:
            sequence=sequence*10+2;
            break;
        case YR_B_FIELD_AMMO:
            if (e->kind==YR_B_FIELD_QUERY) {
                sequence=sequence*10+3;
                if (e->data.impact_ammo.damage!=0 || (blocked!=1 && blocked!=3)) break;
                r->value=YR_B_FIELD_CYLINDER;
                return YR_B_STOP;
            }
            sequence=sequence*10+4;
            if (blocked==3) break;
            r->value=e->current+1;
            return YR_B_STOP;
        case YR_B_SPREAD_AMMO:
            sequence=sequence*10+5;
            r->value=blocked==2;
            return YR_B_STOP;
        case YR_B_AREA_VIEW:
            sequence=sequence*10+6;
            break;
        case YR_B_BLAST_SHAPE:
            sequence=sequence*10+7;
            break;
        case YR_B_IMPACT_AMMO:
            sequence=sequence*10+8;
            r->value=e->current+1;
            return YR_B_STOP;
        }
        return YR_B_PASS;
    }
    if (selection==53009) {
        static bool attributed=false, notified=false;
        if (e->stage==YR_B_ATTRIBUTION) {
            attributed=e->owner.slot>=0 && e->actor.registration && e->target.registration;
            notified=false;
            r->value=YR_B_NO_OWNER;
            return YR_B_STOP;
        }
        if (e->stage==YR_B_HIT) {
            notified=attributed && e->owner.slot<0 && e->original==16;
            r->value=999; // observation, never a second multiplier
            return YR_B_STOP;
        }
        if (e->stage==YR_B_HIT_POLICY && e->kind==YR_B_POLICY_DIRECT && !blocked &&
            notified && e->data.hit_policy.amount==16) {
            r->value=YR_B_POLICY_SINGLE;
            r->dx=0;
            return YR_B_STOP;
        }
        return YR_B_PASS;
    }
    if (selection==53008) {
        switch (e->stage) {
        case YR_B_INITIAL:
            r->value=YR_B_MANAGED;
            r->vx=e->data.flight.vx; r->vy=e->data.flight.vy; r->vz=e->data.flight.vz;
            return YR_B_STOP;
        case YR_B_SHRAPNEL:
            if (blocked<2) return YR_B_PASS;
            r->value=blocked==3 ? 3 : 1;
            return YR_B_STOP;
        case YR_B_FRAGMENT:
            if (!blocked) return YR_B_PASS;
            r->value=e->data.fragment.initial.registration && e->data.fragment.initial.id==e->actor.id &&
                (blocked==1 ? (!e->original && !e->data.fragment.building && !e->data.fragment.ordinal &&
                    e->data.fragment.limit==1) : (e->data.fragment.building && e->data.fragment.limit==2));
            return YR_B_STOP;
        default: return YR_B_PASS;
        }
    }
    if (selection==53007) {
        switch (e->stage) {
        case YR_B_INITIAL:
            r->value=YR_B_MANAGED;
            r->vx=e->data.flight.vx; r->vy=e->data.flight.vy; r->vz=e->data.flight.vz;
            return YR_B_STOP;
        case YR_B_CHILD:
            // Veto just the first child, not the remaining volley.
            r->value=blocked++!=0;
            return YR_B_STOP;
        case YR_B_CLUSTER_RANGE:
            r->value=(16<<16)|16;
            return YR_B_STOP;
        default: return YR_B_PASS;
        }
    }
    if (selection==53006) {
        static YR_BPointV1 initial{};
        switch (e->stage) {
        case YR_B_INITIAL:
            r->value=YR_B_MANAGED; r->vx=20.;
            return YR_B_STOP;
        case YR_B_PATH:
            initial=e->position;
            r->value=YR_B_END_SEGMENT;
            r->dx=e->position.x+20; r->dy=e->position.y; r->count=unsigned(e->position.z);
            r->vx=20.;
            return YR_B_STOP;
        case YR_B_TERMINAL:
            // A moving animation follows its last position unless fuel clipped
            // the original contact. A repeat terminal call fails the probe.
            blocked=(blocked==0 || blocked==1) && e->position.x==initial.x+(blocked ? 6 : 75) &&
                e->position.y==initial.y+(blocked ? 0 : 8) &&
                e->position.z==initial.z+(blocked ? 0 : 15) ? 2 : -1;
            r->value=2;
            return YR_B_STOP;
        case YR_B_UNIT_RULE:
            if (e->kind==YR_B_RULE_PURSUIT) {
                r->value=blocked==2;
                return YR_B_SET;
            }
            return YR_B_PASS;
        default: return YR_B_PASS;
        }
    }
    if (selection==53005) {
        // A 40-lepton step is first limited by fuel, then halved by the ray.
        // The second collision requests piercing too, but is out of fuel.
        switch (e->stage) {
        case YR_B_INITIAL:
            r->value=YR_B_MANAGED; r->vx=40.;
            return YR_B_STOP;
        case YR_B_PATH:
            r->value=YR_B_MANAGED;
            r->dx=e->position.x+40; r->dy=e->position.y; r->count=unsigned(e->position.z);
            r->vx=40.;
            return YR_B_STOP;
        case YR_B_RAY:
            r->value=500000;
            return YR_B_SET;
        case YR_B_COLLISION:
            r->value=YR_B_PIERCE;
            return YR_B_STOP;
        case YR_B_PATH_RESULT: {
            const auto& p=e->data.path;
            if (!blocked && e->original && !p.forced && !p.exhausted && p.range==12 &&
                e->position.x-p.source.x==20) blocked=1;
            else if (blocked==1 && !e->original && p.forced && p.exhausted && !p.range &&
                e->position.x-p.source.x==6) blocked=2;
            else blocked=-1;
            return YR_B_PASS;
        }
        case YR_B_TERMINAL:
            blocked=blocked==2 ? 3 : -1;
            r->value=2;
            return YR_B_STOP;
        case YR_B_UNIT_RULE:
            if (e->kind==YR_B_RULE_PURSUIT) {
                r->value=blocked==3;
                return YR_B_SET;
            }
            return YR_B_PASS;
        default: return YR_B_PASS;
        }
    }
#include "yrpp_b3_p5_peer.inc"
#include "yrpp_b3_final_peer.inc"
    if (e->stage==YR_B_RULE_LAYER && selection==5500) {
        r->value=blocked ? blocked : e->data.unit_rule.b;
        return YR_B_SET;
    }
    if (e->stage==YR_B_UNIT_RULE) {
        const auto& u=e->data.unit_rule;
        if (selection==5036 && e->kind==YR_B_RULE_PROJECTILE_FALL && !e->actor.registration &&
            e->instance>0 && e->type_index>=0 && u.a==-2 && u.x==0.0 && u.low==-32767 && u.high==0) {
            r->value=blocked;
            return YR_B_SET;
        }
        if (selection==5017 && e->kind==YR_B_RULE_DOCK_ALLOW) {
            r->value=u.a!=blocked;
            return YR_B_SET;
        }
        if ((selection==5072 && e->kind==YR_B_RULE_SEAT_QUOTE) ||
            (selection==5114 && e->kind==YR_B_RULE_SHARE_AMOUNT) ||
            (selection==5412 && e->kind==YR_B_RULE_LOAD_COUNT) ||
            (selection==5112 && e->kind==YR_B_RULE_RELEASE_INDEX && u.a==2 && u.b==1) ||
            (selection==5045 && e->kind==YR_B_RULE_TRAFFIC_ALLOW) ||
            (selection==5100 && e->kind==YR_B_RULE_DEPLOY_INTENT)) {
            r->value=blocked;
            return YR_B_SET;
        }
        if (e->kind==YR_B_RULE_REPAIR && e->type_index==703 && u.a==1000 &&
            u.b==125 && u.x==50 && u.y==.25 && e->original==100) {
            r->value=e->instance==1 ? 83 : 0;
            return YR_B_SET;
        }
        if (selection==412 && (e->kind==YR_B_RULE_GUARD_FOCUS || e->kind==YR_B_RULE_FRENZY_NAV ||
            e->kind==YR_B_RULE_AI_STRUCTURE || e->kind==YR_B_RULE_AFTER_HIT_SOURCE ||
            e->kind==YR_B_RULE_COUNTER_EVENT || e->kind==YR_B_RULE_EXTRA_ARC || e->kind==YR_B_RULE_WALK_PERIOD)) {
            r->value=blocked;
            return YR_B_SET;
        }
        if (e->kind==YR_B_RULE_RESCAN_GATE && u.a==YR_B_SCAN_HARVEST) {
            r->value=1;
            return YR_B_SET;
        }
        if (u.a!=412 || u.b!=117 || !e->owner.generation) return YR_B_PASS;
        r->value=u.x && u.high<INT32_MAX ? u.high+1 : u.low;
        return YR_B_SET;
    }
    if (e->stage==YR_B_INFANTRY_LOAD && e->data.scene.type_name &&
        !std::strcmp(e->data.scene.type_name,"B1_LOAD")) {
        r->value=e->original==3 ? 4 : e->original-1;
        return YR_B_SET;
    }
    if (e->stage==YR_B_FIRE_OWNER && e->data.scene.type_name &&
        !std::strcmp(e->data.scene.type_name,"B1_OWNER")) {
        r->value=e->kind==e->type_index;
        return YR_B_SET;
    }
    if (e->stage==YR_B_HARVEST_QUOTE && e->data.harvest.multiplier==1.25 &&
        e->data.harvest.price==10 && e->data.harvest.bonus==.5 &&
        e->data.harvest.purifiers==1 && e->data.harvest.available==4) {
        r->value=e->data.harvest.requested==1 ? 2 : 1;
        r->dx=e->data.harvest.requested==3 ? 4 : 1;
        r->dy=17;
        if (!e->data.harvest.requested) r->struct_size=0;
        return YR_B_SET;
    }
    if (e->stage==YR_B_SMUDGE_STAMP) {
        if (e->kind==7 && e->position.x==10 && e->position.y==10 && !e->data.scene.frame &&
            e->type_index>=0 && e->data.scene.type_name && !std::strcmp(e->data.scene.type_name,"B1_STAMP")) {
            ++timingCalls[148];
            timingCalls[149]=uint32_t(e->type_index)+1;
        }
        return YR_B_PASS;
    }
    if (sampleBody.registration && sampleBody.registration==e->actor.registration &&
        sampleBody.generation==e->actor.generation && (e->stage==YR_B_VOXEL ||
        e->stage==YR_B_SHADOW || e->stage==YR_B_PART_SHADOW || e->stage==YR_B_PIVOT)) {
        const int scale=selection==5062 ? blocked : uint32_t(e->tick)-uint32_t(sampleTick)>=3 ? 1000 :
            timingCalls[47]==1 ? 800 : 640;
        if (e->stage==YR_B_PIVOT) {
            r->value=1; r->dx=scale; r->vx=e->position.x;
        } else {
            r->value=e->stage==YR_B_PART_SHADOW ? 1 : e->original;
            r->vx=scale;
        }
        return YR_B_STOP;
    }
#include "yrpp_b2_page_peer.inc"
#include "yrpp_b3_rig_peer.inc"
#include "yrpp_b3_slots_peer.inc"
#include "yrpp_b3_extra_peer.inc"
#include "yrpp_b3_wreck_peer.inc"
#include "yrpp_b2_share_live_peer.inc"
    if (e->stage==YR_B_ECONOMY) {
#include "yrpp_b2_sample_peer.inc"
    }
    switch(e->stage) {
#include "yrpp_b2_ui_peer.inc"
#include "yrpp_b2_economy_peer.inc"
#include "yrpp_b2_schedule_peer.inc"
#include "yrpp_b2_intent_peer.inc"
#include "yrpp_b2_widget_peer.inc"
#include "yrpp_b2_overload_peer.inc"
#include "yrpp_b3_expiry_peer.inc"
#include "yrpp_b3_death_peer.inc"
#include "yrpp_b3_air_peer.inc"
#include "yrpp_b3_fire_peer.inc"
#include "yrpp_b3_special_peer.inc"
#include "yrpp_b3_pod_peer.inc"
#include "yrpp_b3_mount_peer.inc"
#include "yrpp_b3_delay_peer.inc"
#include "yrpp_b3_art_peer.inc"
#include "yrpp_b3_delivery_peer.inc"
    case YR_B_HIT_CREDITS:
    case YR_B_HIT_POSTED: {
        const auto* name=e->data.hit_policy.warhead;
        if (!name || !e->owner.generation) break;
        const int delta=!std::strcmp(name,"B_PAY") ? -31 : !std::strcmp(name,"B_INCOME") ? 17 : 0;
        if (!delta) break;
        if (e->stage==YR_B_HIT_POSTED) {
            if (e->data.hit_policy.amount==delta && e->position.x && e->position.y)
                ++timingCalls[e->original==delta ? (delta<0 ? 4 : 5) : 6];
            break;
        }
        r->value=delta;
        return YR_B_STOP;
    }
    case YR_B_HIT_CHANGE: {
        const auto& h=e->data.hit_policy;
        if (!h.warhead || !e->target.registration || std::strcmp(h.warhead,"B_CHANGE")) break;
        if (e->kind==1) r->value=h.amount;
        else if (e->kind==2) r->value=INT32_MAX;
        else if (e->kind==3 && h.amount==3) r->value=ops->asset(e->owner.generation,YR_TYPE_UNIT,"B_CHANGED",-1);
        else if (e->kind==3 && h.amount==4) r->value=INT32_MAX;
        else break;
        return YR_B_STOP;
    }
    case YR_B_HIT_RELEASE: {
        const auto& h=e->data.hit_policy;
        if (!h.warhead || !e->target.registration || std::strcmp(h.warhead,"B_FREE")) break;
        r->value=h.amount;
        return YR_B_STOP;
    }
    case YR_B_PARASITE_EXIT: {
        const auto& h=e->data.hit_policy;
        if (!h.warhead || !e->target.registration || e->instance<0 || std::strcmp(h.warhead,"B_FREE")) break;
        r->value=h.amount==-8 ? 0 : h.amount==9 ? 1 : 2;
        return YR_B_STOP;
    }
    case YR_B_TOOLTIP: {
        if (e->instance!=-401) break;
        static const uint16_t line[]{0x7532,0xd83d,0xde03,0,0xd800,0x49};
        r->value=1;
        r->tip_text=e->type_index==5 ? line+2 : e->type_index==6 ? line+4 : line;
        r->count=e->type_index==7 ? 513 : e->type_index==5 ? 1 : e->type_index==6 ? 2 : e->type_index;
        return YR_B_STOP;
    }
    case YR_B_PROTECTION: {
        const auto& h=e->data.hit_policy;
        if (!h.warhead || !e->target.registration || std::strcmp(h.warhead,"B_GUARD")) break;
        r->value=h.amount==99 ? 2 : e->kind==2 ? -1 : 1;
        return YR_B_STOP;
    }
    case YR_B_TEMPORAL_STEP: {
        const auto& h=e->data.hit_policy;
        if (!h.warhead || !e->target.registration || !e->actor.registration || std::strcmp(h.warhead,"B_WARP")) break;
        r->value=h.amount==10 ? YR_B_WARP_MULTIPLIERS : h.amount==20 ? YR_B_WARP_VERSUS : 4;
        return YR_B_STOP;
    }
    case YR_B_BLAST_DEPTH:
        if (!e->data.hit_policy.warhead || std::strcmp(e->data.hit_policy.warhead,"B_DEPTH")) break;
        r->value=e->data.hit_policy.amount-10;
        return YR_B_STOP;
    case YR_B_TARGET_TIMING: {
        const auto& h=e->data.hit_policy;
        if (!h.warhead || !e->target.registration || h.amount!=e->original || h.health<=0 ||
            h.distance<0 || !e->owner.generation) break;
        if (!std::strcmp(h.warhead,"B_TINY") && e->instance>=0 && (e->instance&YR_B_TIMING_FACTS))
            ++timingCalls[(e->instance&YR_B_TIMING_NONZERO) ? 163 : 164];
        if (e->kind==YR_B_AT_DETONATION) {
            if (!std::strcmp(h.warhead,"B_MERGED")) ++timingCalls[0];
            if (!std::strcmp(h.warhead,"B_SINGLE")) ++timingCalls[1];
            if (!std::strcmp(h.warhead,"B_MULTI")) ++timingCalls[3];
        } else if (e->kind==YR_B_AT_RECEIVE && !std::strcmp(h.warhead,"B_POLICY"))
            ++timingCalls[2];
        r->value=0;
        return YR_B_STOP;
    }
#include "yrpp_b2_settled_peer.inc"
    case YR_B_MAP_IMPACT: {
        const auto& h=e->data.map_impact;
        if (!h.warhead || std::strcmp(h.warhead,"B_MAPFX")) return YR_B_PASS;
        static YR_BMapChangeV1 change;
        change={sizeof(change),-1,-1,-1,-1,-1,-1};
        switch (h.damage) {
        case 20: change.ore=2; break;
        case 21: change.ore=0; break;
        case 22: change.ambient=72; change.blue=121; break;
        case 23: change.red=401; change.ambient=19; break;
        case 24: change.struct_size=4; break;
        case 25: change.crate=h.crate_count; break;
        case 26:
            if (e->current!=YR_B_ROLLS_READY) {
                r->value=YR_B_REQUEST_ROLLS;
                return YR_B_STOP;
            }
            change.crate=h.roll<.5 ? 1 : 2;
            break;
        case 27: change.ore=-2; break;
        default: return YR_B_PASS;
        }
        r->map_change=&change;
        r->value=1;
        return YR_B_STOP;
    }
    case YR_B_BLAST_SHAPE: {
        const auto& h=e->data.hit_policy;
        if (!h.warhead || std::strcmp(h.warhead,"B_SHAPE")) return YR_B_PASS;
        switch (h.amount) {
        case 20: r->value=YR_B_BLAST_CYLINDER; break;
        case 21: r->value=YR_B_BLAST_SKIP_GROUND; break;
        case 22: r->value=YR_B_BLAST_SKIP_AIR; break;
        case 23: r->value=YR_B_BLAST_CYLINDER|8; break;
        default: return YR_B_PASS;
        }
        return YR_B_STOP;
    }
    case YR_B_HIT_POLICY: {
        const auto& h=e->data.hit_policy;
        if (!h.warhead) break;
        if (e->kind==YR_B_POLICY_FOOTPRINT && !std::strcmp(h.warhead,"B_MERGED")) {
            r->value=YR_B_POLICY_MERGE;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_POLICY_DIRECT && !std::strcmp(h.warhead,"B_SINGLE")) {
            r->value=YR_B_POLICY_SINGLE;
            r->dx=h.amount==73 ? -1 : 16;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_POLICY_RECEIVE && !std::strcmp(h.warhead,"B_ANGLE")) {
            if (e->instance<0 || unsigned(h.incoming)>65535 || unsigned(h.facing)>65535) break;
            const unsigned side=unsigned(h.incoming-h.facing)&65535;
            r->value=YR_B_POLICY_SCALE|YR_B_POLICY_KEEP_ONE;
            r->vx=side==0 ? 2. : side==16384 ? .01 : side==32768 ? 0. : .5;
            return YR_B_SET;
        }
        if (!std::strcmp(h.warhead,"B_FILTER") && e->target.registration) {
            const bool denied=h.amount==4
                ? h.harmless || h.neutral || h.rank!=2 || h.maximum<=0 ||
                    int64_t(h.health)*4<=h.maximum || int64_t(h.health)*4>int64_t(h.maximum)*3
                : !e->actor.registration ? h.amount==3 : (h.amount==2)==bool(h.self);
            if (!denied) break;
            r->value=YR_B_POLICY_DENY;
            return YR_B_STOP;
        }
        if (std::strcmp(h.warhead,"B_POLICY") || !e->target.registration) break;
        if (h.harmless || (h.health && h.health<=25) || h.self || h.neutral ||
            (!e->actor.registration && !e->owner.generation)) {
            r->value=YR_B_POLICY_DENY;
            return YR_B_STOP;
        }
        if (e->kind!=YR_B_POLICY_RECEIVE || !h.maximum || !h.source_maximum) break;
        r->value=YR_B_POLICY_SCALE | YR_B_POLICY_ALLIED;
        if (h.distance==901) r->vx=-1.;
        else if (h.distance==902) r->vx=std::numeric_limits<double>::quiet_NaN();
        else if (h.distance==903) r->vx=std::numeric_limits<double>::infinity();
        else r->vx=(h.relation==1 ? 1. : h.relation==2 ? 2. : 3.)*
            (double(h.source_health)/h.source_maximum+double(h.health)/h.maximum)+(h.berserk?1.:0.);
        return YR_B_STOP;
    }
    case YR_B_LOCAL_LOSS: {
        const auto& s=e->data.local_loss;
        if (s.type_name && !std::strcmp(s.type_name,"B_LOCAL_CASUALTY") &&
            s.details && s.viewer.generation && s.viewer.id==e->owner.id && e->owner.id!=s.details->victim.id &&
            s.details->points==73 && s.details->veteran_rank==2 && !s.details->capture &&
            !s.details->mind_controlled) ++timingCalls[107];
        return YR_B_STOP;
    }
    case YR_B_LOCAL_CUE: {
        if (!timingCalls[107] || !e->data.notice.name || !e->owner.generation) break;
        static YR_BNoticeV1 cue;
        cue={sizeof(cue)};
        strcpy_s(cue.theme,"B_MISSING_CUE");
        const auto phase=++timingCalls[108];
        if (phase==1) --cue.struct_size;
        if (phase==2) cue.theme[31]='!';
        if (phase>4) break;
        r->value=phase==4 ? 2 : 1;
        r->notice=&cue;
        return YR_B_STOP;
    }
    case YR_B_AIR_RUN: {
        const auto& a=e->data.run;
        if (!a.type_name || std::strcmp(a.type_name,"B_RUN") || !a.weapon_name ||
            std::strcmp(a.weapon_name,"B_STRAFING") || e->instance) break;
        if (e->kind==YR_B_RUN_SPY_EXIT) { r->value=2; return YR_B_STOP; }
        r->value=1;
        r->dx=e->kind==YR_B_RUN_NEXT ? 6 : 1;
        r->dy=a.status==98 ? 0 : 6;
        r->air_delay=21;
        r->count=e->kind==YR_B_RUN_SPY_ENTER ? 0 : a.status==97 ? 8 :
            YR_B_RUN_ALTERNATE|YR_B_RUN_CELL|YR_B_RUN_SPEND;
        return YR_B_STOP;
    }
    case YR_B_AIR_RUN_RESULT:
        if (e->data.run.total==6 && e->actor.registration)
            ++timingCalls[e->original ? 115 : 116];
        return YR_B_STOP;
    case YR_B_FOLLOW_ROUTE: {
        const auto& route=e->data.route;
        if (!route.type_name || std::strcmp(route.type_name,"B_ROUTE")) break;
        if (!e->target.registration) {
            r->value=2;
            return YR_B_STOP;
        }
        YR_BRouteFactsV1 row{};
        row.base.detail.base.struct_size=sizeof(row);
        if (!ops->tactics(&e->target,nullptr,0,-1,&row.base.detail.base) ||
            row.base.detail.base.struct_size<sizeof(row) || !row.attack_move) break;
        r->target=e->target;
        r->value=1;
        return YR_B_STOP;
    }
    case YR_B_FOLLOW_RESULT:
        if (e->kind==1) ++timingCalls[e->original ? 110 : 111];
        else if (e->kind==2 && e->original) ++timingCalls[112];
        return YR_B_STOP;
    case YR_B_ORDER_POLICY: {
        const auto& p=e->data.order_policy;
        if (p.type_name && !std::strcmp(p.type_name,"B_RUN") && e->kind==YR_B_POLICY_STRAFE) {
            r->value=1;
            return YR_B_STOP;
        }
        if (p.type_name && !std::strcmp(p.type_name,"B_ROUTE")) {
            if (e->kind==YR_B_POLICY_CONTROLLED) { ++timingCalls[118]; r->value=0; return YR_B_STOP; }
            if (e->kind==YR_B_POLICY_DEPLETED) { r->value=1; return YR_B_STOP; }
            if (e->kind==YR_B_POLICY_SCORE) { ++timingCalls[119]; r->value=3; return YR_B_STOP; }
        }
        if (p.type_name && !std::strcmp(p.type_name,"B_ROUTE") && e->kind==YR_B_POLICY_AGGRESSIVE) {
            ++timingCalls[113];
            marchActor=e->actor.registration;
            marchSite=e->target.registration;
            r->value=1;
            return YR_B_STOP;
        }
        if (p.type_name && !std::strcmp(p.type_name,"B_TUNNEL_TEST")) {
            if (e->kind==YR_B_POLICY_BELOW) {
                ++timingCalls[120];
                r->value=p.projectile_name && !std::strcmp(p.projectile_name,"B_PROJECTILE") &&
                    p.weapon_name && !std::strcmp(p.weapon_name,"B_DEPTH_GUN") && e->target.registration;
            } else if (e->kind==YR_B_POLICY_FRIENDLY) { ++timingCalls[121]; r->value=1; }
            else if (e->kind==YR_B_POLICY_CURSOR) { ++timingCalls[122]; r->value=0; }
            else if (e->kind==YR_B_POLICY_HARVEST) r->value=2;
            else if (e->kind==YR_B_POLICY_STRAY) r->value=256;
            else if (e->kind==YR_B_POLICY_PURSUIT) r->value=0;
            else if (e->kind==YR_B_POLICY_SCAN_BELOW) {
                ++timingCalls[117];
                r->value=1;
            }
            else if (e->kind==YR_B_POLICY_FOLLOW_SELF) r->value=1;
            else if (e->kind==YR_B_POLICY_BERZERK) r->value=p.queued;
            else if (e->kind==YR_B_POLICY_RESCAN) r->value=p.context!=YR_B_SCAN_DAMAGED;
            else if (e->kind==YR_B_POLICY_DROP) r->value=p.estimated<=0 && p.health>0;
            else if (e->kind==YR_B_POLICY_SCORE) r->value=e->original/10;
            else if (e->kind==YR_B_POLICY_WALL) r->value=p.context==-2 ? 1 : 2;
            else if (e->kind==YR_B_POLICY_MIN_RANGE) r->value=p.rearm>=3 || p.context==1 ? 320 : e->original;
            else if (e->kind==YR_B_POLICY_MAX_RANGE) r->value=p.rearm>=3 || p.context==1 ? 768 : e->original;
            else return YR_B_PASS;
            return YR_B_STOP;
        }
        if (!p.type_name || std::strcmp(p.type_name,"B_ORDER_TEST")) break;
        ++timingCalls[109];
        r->value=p.context==998 ? INT_MAX : e->kind==YR_B_POLICY_HARVEST ? 2 :
            e->kind==YR_B_POLICY_STRAY ? 512 : e->kind==YR_B_POLICY_PSYCHIC ? 0 : 1;
        return YR_B_STOP;
    }
    case YR_B_NOTICE: {
        if (e->kind==YR_B_FRAME_NOTICE) {
            r->value=e->data.notice.fps<e->data.notice.threshold ? 3 : 0;
            return YR_B_STOP;
        }
        if (!e->owner.generation || !e->data.notice.viewer.generation || !e->data.notice.name ||
            e->data.notice.relation<YR_B_SELF || e->data.notice.relation>YR_B_ENEMY) return YR_B_PASS;
        static YR_BNoticeV1 cue;
        if (e->kind==YR_B_IMPACT_NOTICE) {
            if (!testImpact || e->original!=-15 || e->position.x<=0 ||
                std::strcmp(e->data.notice.name,"B_HIT_SUPER")) return YR_B_PASS;
            ++timingCalls[43];
            cue={sizeof(cue)};
            cue.text[0]='-'; cue.text[1]='1'; cue.text[2]='5';
            r->notice=&cue;
            r->dx=8; r->dy=-2; r->count=0xff0000;
            r->value=1;
            return YR_B_STOP;
        }
        cue={sizeof(cue),3,"B_ABSENT_THEME","B_ABSENT_EVA"};
        if (e->kind==YR_B_SUPER_NOTICE && std::strcmp(e->data.notice.name,"B_ROOT")) return YR_B_PASS;
        if (e->kind==YR_B_LOSS) cue.text[127]='x';
        if (e->data.notice.automatic) cue.duration=-1;
        r->notice=&cue;
        r->value=1;
        return YR_B_STOP;
    }
    case YR_B_EXTRA_SHADOW:
        if (!e->data.scene.type_name || std::strcmp(e->data.scene.type_name,"B_LAND")) return YR_B_PASS;
        r->value=0;
        return YR_B_STOP;
    case YR_B_DEBRIS_IMPACT: {
        const auto& d=e->data.scene;
        if (!d.type_name || std::strcmp(d.type_name,"B_LAND")) return YR_B_PASS;
        static YR_BLandingV1 plan;
        static int32_t ids[2];
        plan={sizeof(plan)};
        r->landing=&plan;
        if (d.resource==2) {
            plan.flags=YR_B_EXPLODE_WATER|YR_B_FULL_BLAST;
            plan.projectile=ops->asset(e->owner.generation,YR_TYPE_BULLET,"B_PROJECTILE",-1);
        } else if (d.resource==3) plan.wake_count=1;
        else if (d.resource==4) plan.flags=YR_B_RANDOM_SPLASH;
        else {
            ids[0]=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_SMALL_FX",-1);
            ids[1]=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_IMPACT_FX",-1);
            plan.wakes=plan.splashes=ids;
            plan.wake_count=(d.layer&2) ? 0 : 1;
            plan.splash_count=2;
        }
        return YR_B_SET;
    }
    case YR_B_IMPACT_STYLE: {
        const auto& d=e->data.scene;
        if (!d.type_name || std::strcmp(d.type_name,"B_HIT_ART")) return YR_B_PASS;
        const int asset=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_IMPACT_FX",-1);
        if (asset<0) return YR_B_PASS;
        static int32_t ids[2];
        static YR_BImpactStyleV1 p;
        static YR_BFragmentRangeV1 row;
        p={sizeof(p)};
        p.z_adjust=-27;
        r->impact_style=&p;
        ids[0]=ids[1]=asset;
        p.animations=ids;
        if (e->kind==YR_B_WATER_ART) {
            if (!(d.layer&YR_B_NATIVE_SPLASH)) return YR_B_PASS;
            p.mode=YR_B_ART_DAMAGE;
            p.count=2;
            ids[0]=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_SMALL_FX",-1);
            p.damage_step=35;
            if (d.resource==811) { p.mode=YR_B_ART_OMIT; p.count=0; }
            if (d.resource==812) { p.mode=YR_B_ART_PICK; ids[1]=INT32_MAX; }
            if (d.resource==813) { p.mode=YR_B_ART_PICK; p.count=1; }
            if (d.resource==814) p.mode=YR_B_ART_PICK;
            if (d.resource==815) p.damage_step=0;
        } else if (e->kind==YR_B_FRAGMENTS) {
            if (d.resource==4 && (d.layer&YR_B_WET_CELL)) p.mode=YR_B_ART_OMIT;
            else if (d.resource==4) { p.mode=YR_B_ART_PICK; p.count=1; }
            else if (d.resource==5 || d.resource==6) {
                row={0,1,1};
                p.mode=YR_B_ART_VOXELS;
                p.count=1;
                p.repeat=d.resource==6;
                p.ranges=&row;
            } else return YR_B_PASS;
        } else if (!e->actor.registration) return YR_B_PASS;
        else if (!d.resource) { p.mode=YR_B_ART_ALL; p.count=2; }
        else if (d.resource==1) p.z_adjust=0;
        else if (d.resource==2) { p.mode=YR_B_ART_ALL; p.count=2; ids[1]=INT32_MAX; }
        else if (d.resource==8) { p.mode=YR_B_ART_PICK; p.count=1; p.scatter_min=p.scatter_max=64; }
        else if (d.resource==9) { p.mode=YR_B_ART_ALL; p.count=YR_B_ART_CAP+1; }
        else p.mode=YR_B_ART_OMIT;
        return YR_B_SET;
    }
    case YR_B_LIGHT_STYLE:
        if (e->data.scene.resource==671) r->value=2;
        else if (e->data.scene.resource==672) { r->value=1; r->vx=1.; }
        else if (e->data.scene.resource==673) { r->value=2; r->vx=1.2; }
        else if (e->data.scene.resource==674) { r->value=1; r->vx=.5; }
        else return YR_B_PASS;
        return YR_B_STOP;
    case YR_B_RING:
        r->value=e->data.scene.observer || e->kind==0 || e->kind==1;
        return YR_B_STOP;
    case YR_B_VISUAL_ENDPOINT:
        if (!e->data.flight.weapon_name || std::strcmp(e->data.flight.weapon_name,"B_SECONDARY")) return YR_B_PASS;
        r->value=1;
        r->dx=e->kind*7;
        r->dy=e->position.x==445 ? 4097 : -3;
        return YR_B_STOP;
    case YR_B_BURST_CONTROL: {
        const auto& d=e->data.scene;
        if (!e->actor.registration) return YR_B_PASS;
        const bool sample=d.type_name && !std::strcmp(d.type_name,"B_EMP126");
        if (e->kind==YR_B_BURST_FIRED) {
            if (sample && d.layer==4) {
                partial=e->actor;
                partialOwner=e->owner;
                partialTime=e->tick;
            }
            return YR_B_PASS;
        }
        if (e->kind==YR_B_SKIP_CHARGE) {
            if (!sample) return YR_B_PASS;
            r->value=1;
            return YR_B_STOP;
        }
        if (partial.id!=e->actor.id || partial.generation!=e->actor.generation ||
            partial.registration!=e->actor.registration) return YR_B_PASS;
        if (partialOwner.generation && (partialOwner.id!=e->owner.id || partialOwner.slot!=e->owner.slot)) {
            partial={};
            return YR_B_PASS;
        }
        partialOwner=e->owner;
        r->value=1;
        r->dx=ops->asset(e->owner.generation,YR_TYPE_WEAPON,"B_EMP126",-1);
        r->dy=partialTime;
        return YR_B_STOP;
    }
    case YR_B_WEAPON_TIME: {
        const auto& d=e->data.scene;
        if (!e->actor.registration) return YR_B_PASS;
        if (e->kind==YR_B_RETARGET_SEQUENCE) {
            r->value=d.frame==5 ? 0 : 1;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_FIRE_SEQUENCE) {
            if (!d.type_name || std::strcmp(d.type_name,"B_SEQ")) return YR_B_PASS;
            r->value=(e->original<0 ? 1 : e->original)+d.frame;
            r->dy=1;
            r->dx=d.frame==0 ? 0 : 7;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_CHARGE_FRAME) {
            if (!charging.registration || charging.registration!=e->actor.registration ||
                charging.id!=e->actor.id || charging.generation!=e->actor.generation) return YR_B_PASS;
            const auto age=uint32_t(e->tick)-firedAt;
            if (age>=12) { charging={}; return YR_B_PASS; }
            r->value=int((11-age)*d.resource/12);
            return YR_B_STOP;
        }
        if (!d.type_name) return YR_B_PASS;
        if (e->kind==YR_B_CHARGED) {
            if (!std::strcmp(d.type_name,"B_EMP126") && d.frame==0) {
                charging=e->actor;
                firedAt=uint32_t(e->tick);
            }
            return YR_B_PASS;
        }
        if (std::strcmp(d.type_name,"B_SECONDARY")) return YR_B_PASS;
        r->value=1;
        if (e->kind==YR_B_JITTER) {
            r->dx=7;
            r->dy=d.layer==1 ? 7 : d.layer==2 ? 10 : 5;
        } else if (e->kind==YR_B_BURST_WAIT) {
            if (d.frame==1) return YR_B_PASS;
            r->dx=r->dy=d.frame==0 ? 0 : 13;
        } else return YR_B_PASS;
        return YR_B_STOP;
    }
    case YR_B_BOMB_CENTER:
    case YR_B_BOMB_MARKER:
        if (!e->data.scene.type_name || std::strcmp(e->data.scene.type_name,"B_IVAN")) return YR_B_PASS;
        r->value=e->kind==1 ? 1 : YR_B_MARK_SELF;
        return YR_B_STOP;
    case YR_B_RECOIL:
        if (!e->actor.registration || !e->data.scene.type_name ||
            std::strcmp(e->data.scene.type_name,"B_SECONDARY")) return YR_B_PASS;
        r->value=e->kind==1 ? 0 : 2;
        return YR_B_STOP;
    case YR_B_ROCK:
        if (e->original<901 || e->original>903) return YR_B_PASS;
        r->vx=e->original==901 ? 2.75 : e->original==902 ? 4.1 : -1.;
        r->value=1;
        return YR_B_STOP;
    case YR_B_FLASH:
        if (e->kind==YR_B_SHAKE && e->data.scene.resource==607) {
            r->value=e->data.scene.layer==1 && e->data.scene.palette==1;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_SHAKE || (e->kind==YR_B_COMBAT_LIGHT &&
            e->data.scene.flags==1 && e->data.scene.resource==108)) {
            r->value=0;
            return YR_B_STOP;
        }
        return YR_B_PASS;
    case YR_B_SPARKLES: {
        if (!e->actor.registration || e->type_index<0 || e->data.sparkle.slots!=2) return YR_B_PASS;
        static const YR_BPointV1 many[11]{};
        static const YR_BPointV1 bad[]={{0,0,0},{4097,0,0}};
        const int d=e->data.sparkle.delay;
        if (d==2) r->value=YR_B_OCCUPIED;
        else if (d==3) r->value=YR_B_SLOTS|YR_B_CENTER;
        else if (d==4) r->value=YR_B_SLOTS|YR_B_OCCUPIED;
        else {
            r->value=YR_B_OFFSETS;
            r->count=d==1 ? 2 : d==5 ? 257 : 11;
            r->offsets=d==1 ? bad : many;
        }
        return YR_B_STOP;
    }
    case YR_B_SCAN_DELAY: {
        const auto& c=e->data.cycle;
        if (e->type_index<0 || !e->actor.registration || c.base.weapon!=-1 ||
            c.normal_delay!=11 || c.guard_delay!=19 || c.jitter<0 ||
            (c.area ? c.guard_delay : c.normal_delay)+c.jitter!=e->current) return YR_B_PASS;
        r->value=(c.area ? 40 : 20)+c.jitter+c.human;
        return YR_B_STOP;
    }
    case YR_B_READY_VOICE:
        if (!e->actor.registration || !e->owner.generation) return YR_B_PASS;
        r->value=e->target.registration ? 65536 : 0;
        return YR_B_STOP;
    case YR_B_VOICE:
        if (e->kind==YR_B_GRINDER_VOICE) {
            ++timingCalls[159];
            if (ops->asset(e->owner.generation,YR_B_VOC_TYPE,"B_SILENT_VOC",-1)!=0) return YR_B_PASS;
            ++timingCalls[158];
            r->value=-1;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_EMPTY_HOLD) {
            ++timingCalls[58];
            r->value=-1;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_ANIM_VOICE) {
            const auto& sc=e->data.scene;
            if (!sc.type_name || std::strcmp(sc.type_name,"B_DETACHED") || e->type_index<0 ||
                sc.resource!=-1 || e->position.z!=48) return YR_B_PASS;
            r->value=e->owner.generation ? 99999 : 0;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_ATTACK_VOICE && e->target.registration && e->actor.registration) {
            r->value=e->data.combat.weapon==3 && e->data.combat.armor==1 ? 0 : 99999;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_MOVE_VOICE && e->target.registration && e->data.combat.weapon &&
            e->data.combat.armor) {
            r->value=0;
            return YR_B_STOP;
        }
        if (e->kind!=YR_B_FREE_VOICE || !e->actor.registration || !e->owner.generation ||
            e->data.combat.distance!=-1 || e->type_index<0 || e->position.z!=31) return YR_B_PASS;
        r->value=-1;
        return YR_B_STOP;
    case YR_B_WATER_SEQUENCE: {
        const auto& w=e->data.water;
        if (e->type_index<0 || !e->actor.registration || w.source_count!=5) return YR_B_PASS;
        r->value=w.weapon==1 ? 2 : w.weapon==0 || w.action==0 ? 1 : 3;
        return YR_B_STOP;
    }
    case YR_B_SEQUENCE_RATE:
        if (e->type_index<0 || e->data.sequence_rate.frames!=7) return YR_B_PASS;
        if (e->kind==9 && e->data.sequence_rate.normalized) { r->value=4; }
        else if (e->kind==10) { r->dx=1; r->value=6; }
        else if (e->kind==3 && e->original==3) { r->value=7; r->dx=2; }
        else if (e->kind==4) { r->value=0; }
        else if (e->kind==1) { r->value=7; r->dx=3; }
        else if (e->kind==2) { r->value=INT32_MAX; r->dx=2; }
        else return YR_B_PASS;
        return YR_B_STOP;
    case YR_B_INFANTRY_RATE:
        if (!e->actor.registration || e->type_index<0 || e->data.rate.stages!=1) return YR_B_PASS;
        r->value=e->data.rate.reason==2 ? 2 : e->data.rate.can_rise ? 1 : -1;
        return YR_B_STOP;
    case YR_B_PARALLEL_LINE:
        if (!e->actor.registration || e->type_index<0 || e->data.plan.candidate<0 ||
            e->data.plan.kind!=YR_TECHNO_UNIT || e->kind!=YR_TECHNO_UNIT) return YR_B_PASS;
        r->value=e->data.plan.reserved ? 2 : 1;
        return YR_B_STOP;
    case YR_B_GUARD_MODE:
        if (!e->actor.registration || e->type_index<0 ||
            e->data.guard.passengers!=(e->data.guard.mode==1)) return YR_B_PASS;
        r->value=e->data.guard.mode==1 ? 0 : 2;
        return YR_B_STOP;
    case YR_B_FALLBACK: {
        const auto& f=e->data.fallback;
        if (!e->target.registration || !e->actor.registration || f.primary==f.secondary ||
            f.projectile<=0 || f.cost!=3) return YR_B_PASS;
        r->value=f.airborne && f.aa;
        return YR_B_STOP;
    }
    case YR_B_SPLIT_TARGETS:
        r->value=2;
        return YR_B_STOP;
    case YR_B_FIELD_AMMO: {
        const auto& hit=e->data.impact_ammo;
        if (hit.damage || hit.warhead<0) return YR_B_PASS;
        if (e->kind==YR_B_FIELD_QUERY) {
            if (hit.spread==1.f/256) r->value=YR_B_FIELD_SPHERE;
            else if (hit.spread==2.f/256) r->value=YR_B_FIELD_CYLINDER;
            else return YR_B_PASS;
        } else if (hit.capacity==6 && e->target.registration && e->target.id==invoker.id &&
                   e->actor.id==recipient.id && hit.recipient.id!=e->owner.id &&
                   !hit.distance && !hit.airborne) r->value=e->current+1;
        else return YR_B_PASS;
        return YR_B_STOP;
    }
    case YR_B_SPREAD_AMMO:
        if (e->data.impact_ammo.spread!=0.001f || e->data.impact_ammo.damage) return YR_B_PASS;
        r->value=1;
        return YR_B_STOP;
    case YR_B_IMPACT_AMMO: {
        const auto& hit=e->data.impact_ammo;
        if (hit.capacity!=6 || !e->target.registration || e->target.id!=invoker.id ||
            e->actor.id!=recipient.id || hit.recipient.id==e->owner.id || hit.warhead<0)
            return YR_B_PASS;
        if (e->kind==YR_B_POINT_HIT && hit.damage==174 && !hit.spread &&
            hit.projectile.x==hit.location.x && hit.projectile.y==hit.location.y)
            r->value=e->current+2;
        else if (e->kind==YR_B_AREA_HIT && !hit.damage && hit.distance==0)
            r->value=e->current+1;
        else if (e->kind==YR_B_CONTACT && hit.damage==111)
            r->value=0;
        else return YR_B_PASS;
        return YR_B_STOP;
    }
    case YR_B_RELOAD_DURATION: {
        const auto& clip=e->data.reload;
        if (!e->actor.registration || !e->owner.generation || e->type_index<0 || clip.capacity!=6)
            return YR_B_PASS;
        if (e->kind && !clip.rounds && e->original==12 && clip.rank==2) r->value=4;
        else if (!e->kind && clip.rounds==4 && e->original==18 && clip.rank==1) r->value=7;
        else r->value=0; // malformed response must retain the incoming delay
        return YR_B_STOP;
    }
    case YR_B_BEACON_KEY:
        r->value=1;
        return YR_B_STOP;
    case YR_B_BEACON_SLOT:
        if (e->position.x==e->position.y || e->position.x==e->position.z ||
            e->position.y==e->position.z) return YR_B_PASS;
        r->value=e->position.x+1;
        return YR_B_STOP;
    case YR_B_SIDEBAR_WHEEL:
        if (e->position.y==99) { r->value=-1; return YR_B_STOP; }
        r->value=int(e->kind==0 || e->position.x>30);
        return YR_B_STOP;
    case YR_B_MOTION_PLAN: {
        const auto& d=e->data.motion;
        if (d.removed || !d.sample || !d.moving_order || !d.name || std::strcmp(d.name,"B_UNIT")) return YR_B_PASS;
        const auto asset=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_MOTION_FX",-1);
        if (asset<0) return YR_B_PASS;
        YR_BMotionSampleV1 s{sizeof(s)};
        if (d.sample({},0,&s) && !d.hovered && !d.selected && !s.observer && !s.allied &&
            !s.sensed && !s.shrouded && !s.fog) ++stats.calls[PROBE_EMIT_PRIVATE];
        static int32_t choices[3];
        static YR_BEmissionV1 rows[3];
        choices[0]=choices[1]=asset;
        choices[2]=-1;
        rows[0]={e->position,1,choices};
        rows[1]={e->position,2,choices+1};
        rows[2]={e->position,2,choices};
        r->value=1;
        r->count=3;
        r->emissions=rows;
        return YR_B_SET;
    }
    case YR_B_MOTION_RESULT:
        if (e->data.emission.status==YR_SIM_SAMPLED && e->data.emission.created>0)
            ++stats.calls[PROBE_EMIT];
        if (e->data.emission.status==YR_SIM_BAD_ARGUMENT && e->data.emission.ordinal==1)
            ++stats.calls[PROBE_EMIT_BAD];
        return YR_B_PASS;
    case YR_B_MOTION: {
        const auto& d=e->data.motion;
        if (!d.name || std::strcmp(d.name,"B_UNIT")) return YR_B_PASS;
        if (d.removed) {
            if (!d.sample && e->instance>0) ++stats.calls[PROBE_MOTION_CLEAR];
            return YR_B_PASS;
        }
        YR_BMotionSampleV1 s{sizeof(s)};
        if (!d.sample || !d.sample({0,0,12},0,&s) || s.point.z!=e->position.z+12) return YR_B_PASS;
        if (d.moving_order && d.hovered && d.cloaked && e->actor.id==e->instance)
            ++stats.calls[PROBE_MOTION];
        if (!d.moving_order && !d.cloaked && d.sample({8,4,2},3,&s))
            ++stats.calls[PROBE_MOTION_STOP];
        if (!d.sample({32768,0,0},0,&s) && !d.sample({},4,&s) && !d.sample({},0,nullptr))
            ++stats.calls[PROBE_MOTION_GUARD];
        return YR_B_STOP;
    }
    case YR_B_TURRET_FRAME:
        if (!e->actor.registration || e->data.scene.resource<=0) return YR_B_PASS;
        r->value=e->data.scene.layer==99 ? e->data.scene.resource : e->data.scene.layer%e->data.scene.resource;
        return YR_B_STOP;
    case YR_B_TURRET_IMAGE:
        if (!e->actor.registration || !e->data.scene.type_name) return YR_B_PASS;
        r->value=1;
        r->shape_file=e->data.scene.facing==1 ? "B_BADGE.shp" :
            e->data.scene.facing==2 ? "../bad.shp" : e->data.scene.facing==3 ? "B_MISSING.shp" : "B_TUR.shp";
        return YR_B_STOP;
    case YR_B_DEFAULT_VISUAL:
        r->value=e->kind==0 ? 5 : e->kind==1 ? 2 : 3;
        return YR_B_STOP;
    case YR_B_BADGE_POSITION:
        if (!(e->data.scene.flags&1)) { r->value=0; return YR_B_STOP; }
        r->dx=4;
        r->dy=e->data.scene.resource;
        r->count=e->data.scene.layer==98 ? 7 : e->actor.kind==YR_TECHNO_BUILDING ? 2 : 0;
        return YR_B_STOP;
    case YR_B_BOLT_STYLE:
        if (e->type_index<0) return YR_B_PASS;
        r->count=2;
        if (e->position.x==444) { r->value=12; r->dy=1; r->dx=-1; }
        else if (e->position.x==445) { r->value=13; r->dy=3; r->count=8; }
        else { r->value=0; r->dy=2; r->dx=66; }
        return YR_B_STOP;
    case YR_B_RANK_EFFECT: {
        if (!e->actor.registration || !e->data.scene.flags) return YR_B_PASS;
        const auto asset=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_ONESHOT",-1);
        if (asset<0) return YR_B_PASS;
        if (e->kind==1 && e->data.scene.frame==0) r->value=asset;
        else if (e->kind==2 && e->data.scene.frame==1) {
            static int32_t list[2];
            list[0]=list[1]=asset;
            r->count=2;
            r->animations=list;
        } else r->count=4097;
        return YR_B_STOP;
    }
    case YR_B_TRAILER_DELAY:
        if (!e->data.scene.type_name || std::strcmp(e->data.scene.type_name,"B_DEBRIS")) return YR_B_PASS;
        r->value=3;
        return YR_B_STOP;
    case YR_B_COLORIZE: {
        const auto& c=e->data.color;
        if (!e->actor.registration || c.owner_slot<0 || c.player_slot<0) return YR_B_PASS;
        if (e->original==77) { r->dx=4001; r->value=0; return YR_B_STOP; }
        if (c.effects.flags&YR_B_FORCE) r->value=0x001f;
        else if (c.effects.flags&YR_B_IRON) r->value=0xf800;
        else if (c.observer) r->value=0x07e0;
        else if (c.player_slot==c.owner_slot) r->value=0x4210;
        else return YR_B_PASS;
        r->dx=e->kind==YR_B_COLOR_TURRET ? -300 : 150;
        return YR_B_STOP;
    }
    case YR_B_TINT: {
        const auto& c=e->data.tint;
        if (!(c.flags&YR_B_BERSERK) || c.berserk<0 || c.iron!=-1) break;
        r->value=((c.berserk>>8)&0xf800)|((c.berserk>>5)&0x07e0)|((c.berserk>>3)&31);
        return YR_B_STOP;
    }
    case YR_B_ALPHA:
        if (e->kind!=YR_B_PARTICLE || !e->data.scene.type_name ||
            std::strcmp(e->data.scene.type_name,"B_PARTICLE") || e->data.scene.resource!=-1) return YR_B_PASS;
        r->value=0;
        return YR_B_STOP;
    case YR_B_ALERT:
        if (e->actor.id==e->instance && e->target.registration && e->data.alert.source.id==e->owner.id &&
            e->data.alert.damage==7 && e->data.alert.malicious && !e->data.alert.building && !e->kind)
            ++stats.calls[PROBE_ALERT];
        if (e->data.alert.building && e->data.alert.damage==8 && e->kind==0) stats.calls[PROBE_ALERT]|=2;
        if (e->data.alert.building && e->data.alert.damage==9 && e->kind==1) stats.calls[PROBE_ALERT]|=4;
        return YR_B_PASS;
    case YR_B_SPRITE:
        if (e->kind==YR_B_GROUND && e->data.picture.maximum==80 && e->position.z==2 && e->data.picture.image==16) {
            r->value=e->data.picture.health<=40 ? 3+e->original : e->original;
            return YR_B_STOP;
        }
        if (e->type_index==173 && (e->kind==0 || e->kind==YR_B_GROUND)) {
            r->value=e->original;
            r->count=YR_B_PALETTE_FILE;
            r->palette_file="b_test~~~.pal";
            r->owner.slot=e->data.picture.palette+1;
            r->dx=e->data.picture.owner_slot;
            r->dy=e->data.picture.health;
            return YR_B_STOP;
        }
        return YR_B_PASS;
    case YR_B_ORE_THRESHOLD:
        if (e->kind!=YR_B_ANIMATION) return YR_B_PASS;
        r->value=e->data.scene.resource==80 ? INT32_MIN : -40;
        return YR_B_STOP;
    case YR_B_ORE_COLOR:
        if (e->data.scene.frame!=3) return YR_B_PASS;
        r->value=0x5713ef;
        return YR_B_STOP;
    case YR_B_ORE_RAMP:
        r->value=e->data.scene.frame!=3;
        return YR_B_STOP;
    case YR_B_BADGE: {
        if (!e->actor.registration || e->data.badge.weapon<90) return YR_B_PASS;
        static YR_BBadgeV1 badge;
        badge={sizeof(badge)};
        if (e->data.badge.weapon==90) strcpy_s(badge.image,"B_BADGE.shp");
        if (e->data.badge.weapon==91) strcpy_s(badge.image,"../bad.shp");
        if (e->data.badge.weapon==92) std::memset(badge.image,'a',sizeof(badge.image));
        if (e->data.badge.weapon==93) --badge.struct_size;
        if (e->data.badge.weapon==94) strcpy_s(badge.image,"B_MISSING.shp");
        if (e->data.badge.weapon==95) strcpy_s(badge.palette,"../bad.pal");
        r->badge=&badge;
        r->value=e->data.badge.weapon==96 ? 12 : e->data.badge.passengers+e->data.badge.rank;
        if (e->data.badge.weapon==97) {
            if (e->kind<int(sizeof(YR_BBadgeInputV1)) || !e->data.badge.occupied) return YR_B_PASS;
            const int size=e->data.badge.occupied();
            if (size<0 || size!=e->data.badge.occupied()) return YR_B_PASS;
            r->value=size+e->data.badge.rank;
        }
        return YR_B_STOP;
    }
    case YR_B_UNIT_ART: {
        const auto& v=e->data.unit_art;
        if (v.struct_size<sizeof(v) || !e->actor.registration || v.maximum!=83 || v.health>41) return YR_B_PASS;
        if (e->kind==YR_TECHNO_AIRCRAFT) {
            r->value=e->type_index+2;
            return YR_B_STOP;
        }
        if (v.ammo==7 || v.ammo==8) {
            YR_BLayerInfoV1 layer{{sizeof(YR_BLayerInfoV1)}};
            if (!ops->effect_layer(&e->actor,0,&layer.base) || layer.state!=YR_B_LIVE_LAYER ||
                std::strcmp(layer.base.name,v.ammo==7 ? "B_ACTIVE" : "B_RIDE")!=0) return YR_B_PASS;
        }
        if (v.ammo<0 || v.passengers!=2 || v.rank!=1 || v.stored!=1.75) return YR_B_PASS;
        r->value=e->type_index+(v.water ? 3 : 2);
        r->count=e->type_index+2;
        return YR_B_STOP;
    }
    case YR_B_INSIGNIA: {
        const auto& v=e->data.picture_view;
        if (v.size<sizeof(v) || !e->actor.registration || v.base.maximum!=83) return YR_B_PASS;
        r->value=v.rank+3;
        return YR_B_STOP;
    }
    case YR_B_CRUMBLE:
        if (e->kind!=YR_B_GROUND) return YR_B_PASS;
        r->value=e->data.scene.frame==16 ? 6 : e->data.scene.frame/2;
        return YR_B_STOP;
    case YR_B_CRUMBLE_SOUND:
        ++crumbleSounds;
        return YR_B_PASS;
    case YR_B_TERRAIN_CYCLE:
        if (e->data.scene.flags==2) r->value=1;
        else if (e->data.scene.frame==16) r->value=3;
        else return YR_B_PASS;
        return YR_B_STOP;
    case YR_B_SOW: {
        static const YR_BPointV1 cells[]={{0,0,0},{1,0,0}};
        static YR_BSowV1 plan{sizeof(plan),2,0,2,2,3,3,-1,cells};
        plan.count=e->instance==-2 ? 262145 : 2;
        plan.resource=e->data.scene.resource-1;
        r->sow=&plan;
        r->value=1;
        return YR_B_STOP;
    }
    case YR_B_SW_BLOCK:
        if (!blocked || !e->owner.generation || e->data.super_state.struct_size<sizeof(YR_BSuperV1))
            return YR_B_PASS;
        r->value=blocked;
        return YR_B_STOP;
    case YR_B_PULSE_SLOT:
        if (!e->actor.registration || e->actor.id!=e->instance || !e->owner.generation ||
            e->type_index<0 || e->data.cannon.site_type<0) ++pulse.errors;
        if (e->kind==YR_B_PULSE_CANDIDATE) ++pulse.candidate;
        else if (e->kind==YR_B_PULSE_AIM) ++pulse.aim;
        else if (e->kind==YR_B_PULSE_FIRE) ++pulse.fire;
        else ++pulse.errors;
        r->value=selection;
        return YR_B_STOP;
    case YR_B_PULSE_RESULT:
        pulse.site=e->instance;
        pulse.slot=e->data.cannon.slot;
        pulse.weapon=e->data.cannon.weapon;
        if (e->kind==YR_B_PULSE_QUEUED) {
            if (pending.registration || !e->actor.registration) ++pulse.errors;
            ++pulse.queued;
            pending=e->actor;
        } else {
            if (pending.registration && pending.id!=e->instance) ++pulse.errors;
            pending={};
            if (e->kind==YR_B_PULSE_FIRED) ++pulse.fired;
            else if (e->kind==YR_B_PULSE_CANCELLED) ++pulse.cancelled;
            else ++pulse.errors;
        }
        return YR_B_STOP;
    case YR_B_SUPER_CYCLE:
        if (e->data.super_cycle.minimum!=7) return YR_B_PASS;
        r->value=e->data.super_cycle.iq==7 || e->data.super_cycle.iq==6;
        return YR_B_STOP;
    case YR_B_SUPER_DEPENDENCY:
        if (e->kind!=YR_TECHNO_UNIT || e->type_index<0 ||
            (e->data.dependency.delta!=1 && e->data.dependency.delta!=-1)) return YR_B_PASS;
        dependency=e->type_index;
        r->value=1;
        return YR_B_STOP;
    case YR_B_SW_ELIGIBLE: {
        if (e->data.eligibility.tech_level!=82 || dependency<0) return YR_B_PASS;
        YR_BPrerequisiteV1 p{sizeof(p)};
        r->value=ops->prerequisite(e->owner,YR_TECHNO_UNIT,dependency,&p)==1 &&
            p.tech_level==82 && p.owned>0 && p.active==0 && !p.virtual_count;
        return YR_B_STOP;
    }
    case YR_B_SW_PLAN: {
        if (testImpact) return YR_B_PASS;
        if (deliveryType<0 || e->type_index!=0 || e->position.y!=10) break;
        if (e->kind==YR_B_PLAN_DIRECT) {
            if (e->current!=YR_B_ROLLS_READY) {
                r->value=YR_B_REQUEST_ROLLS;
                r->count=e->position.x==10 ? 4 : 33;
                return YR_B_STOP;
            }
            if (e->data.rolls.count!=4 || !e->data.rolls.samples ||
                e->data.rolls.samples[3]<0 || e->data.rolls.samples[3]>1) ++stats.calls[PROBE_CHAIN_ERROR];
            planRows[0]={deliveryType,YR_B_PLAN_STORE,17};
            planRows[1]={deliveryType,YR_B_PLAN_STORE,18};
            planRows[2]={deliveryType,YR_B_PLAN_STORE,-2}; // -1 is now a valid ungrouped delivery
            planRows[3]={1,YR_B_PLAN_ADJUST,YR_B_GRANT_ONCE};
        } else if (e->kind==YR_B_PLAN_AFTER) {
            if (stats.calls[PROBE_BUDGET_SUCCESS]!=2) ++stats.calls[PROBE_CHAIN_ERROR];
            planRows[0]={1,YR_B_PLAN_ADJUST,YR_B_GRANT_ONCE|YR_B_RESET_CHARGE|YR_B_READY_CHARGE};
            planRows[1]={1,YR_B_PLAN_ADJUST,YR_B_READY_CHARGE};
            planRows[2]={1,YR_B_PLAN_ADJUST,YR_B_GRANT_ONCE|YR_B_RESET_NEW};
            planRows[3]={1,YR_B_PLAN_ADJUST,YR_B_READY_CHARGE};
        } else break;
        r->count=4;
        r->successors=planRows;
        return YR_B_STOP;
    }
    case YR_B_SW_PLAN_RESULT: {
        const auto& receipt=e->data.successor;
        const int store[]={YR_B_GRANTED,YR_B_AT_LIMIT,YR_SIM_BAD_ARGUMENT,YR_SIM_BAD_ARGUMENT};
        const int adjust[]={YR_SIM_BAD_ARGUMENT,YR_B_SW_ABSENT,1,1};
        if (unsigned(receipt.ordinal)>=4 ||
            receipt.status!=(e->kind==YR_B_PLAN_DIRECT ? store : adjust)[receipt.ordinal])
            ++stats.calls[PROBE_CHAIN_ERROR];
        std::memset(planRows,0,sizeof(planRows));
        return YR_B_STOP;
    }
    case YR_B_SUCCESSORS: {
        if (testImpact) return YR_B_PASS;
        if (e->position.y==11) {
            if (e->current==YR_B_ROLLS_READY) {
                auto& draws=e->data.rolls;
                if (draws.count==3 && draws.samples && draws.samples[0]>=0. &&
                    draws.samples[0]<=1. && draws.samples[1]>=0. && draws.samples[1]<=1. &&
                    draws.samples[2]>=0. && draws.samples[2]<=1.) ++stats.calls[PROBE_ROLLS];
                // No winners. No child or resampling on the second reply.
                return YR_B_STOP;
            }
            r->value=YR_B_REQUEST_ROLLS;
            r->count=e->position.x==10 ? 3 : 33;
            return YR_B_STOP;
        }
        if (e->position.y!=10) return YR_B_PASS;
        // Reuse the same storage for the child. The parent must already
        // have copied its entire list before submitting the first strike.
        static YR_BSuccessorV1 rows[32];
        if (stats.calls[YR_B_LAUNCH]) {
            // A formal root schedules three direct strikes. Each child
            // consumes 32 attempts on an absent type, including failures.
            r->count=e->kind ? 32 : 3;
            for (unsigned i=0;i<r->count;++i) rows[i]={e->kind ? 999 : 1,YR_B_SW_STRIKE,0};
            r->successors=rows;
            return YR_B_STOP;
        }
        if (e->type_index==0) {
            ++stats.calls[PROBE_PARENT];
            rows[0]={1,YR_B_SW_STRIKE,0};
            rows[1]={1,YR_B_SW_FIRE,0};
            rows[2]={1,YR_B_SW_STRIKE,0};
            rows[3]={0,YR_B_SW_CHARGE,0};
            r->count=e->position.x==10 ? 4 : 33;
        } else {
            ++stats.calls[PROBE_CHILD];
            rows[0]={0,YR_B_SW_STRIKE,0};
            rows[1]={1,YR_B_SW_STRIKE,0};
            r->count=2;
        }
        r->successors=rows;
        return YR_B_STOP;
    }
    case YR_B_SUCCESSOR_RESULT: {
        const auto& receipt=e->data.successor;
        if (stats.calls[YR_B_LAUNCH]) {
            if (receipt.status==YR_B_SW_BUSY) ++stats.calls[PROBE_BUDGET_BLOCKED];
            else if (receipt.status==YR_SIM_EXPIRED && e->kind) ++stats.calls[PROBE_BUDGET_USED];
            else if (receipt.status==1 && !e->kind) ++stats.calls[PROBE_BUDGET_SUCCESS];
            else ++stats.calls[PROBE_CHAIN_ERROR];
            break;
        }
        const int expected[]={YR_B_SW_BUSY,YR_B_SW_BUSY,1,YR_B_SW_ABSENT,
            YR_B_SW_BUSY,YR_B_SW_BUSY,1,YR_SIM_BAD_ARGUMENT};
        const int ordinals[]={0,1,0,1,0,1,2,3};
        auto n=stats.calls[PROBE_CHAIN_ORDER]++;
        if (n>=8 || receipt.status!=expected[n] || receipt.ordinal!=ordinals[n] ||
            e->type_index!=(n%4<2 ? 1 : 0) || !e->kind || e->position.x!=10 || e->position.y!=10)
            ++stats.calls[PROBE_CHAIN_ERROR];
        break;
    }
#ifdef YR_B_PROBE_REFS
    case YR_B_CREATE:
        if (e->data.flight.weapon_name && !std::strcmp(e->data.flight.weapon_name,"B_FIELD_TARGET") &&
            (e->data.flight.damage==45 || e->data.flight.damage==46))
            refs->find(YR_REF_BULLET,e->instance,&targetsInField[e->data.flight.damage-45]);
        if (e->data.flight.weapon_name && !std::strcmp(e->data.flight.weapon_name,"B_SECONDARY")) {
            YR_BParentV1 link{sizeof(link)};
            if (ops->parent(e->instance,&link) && link.instance>0 && link.phase==YR_B_TRAVEL &&
                link.ordinal==0 && link.destination.x==e->data.flight.destination.x &&
                link.destination.z==e->data.flight.destination.z && !ops->parent(-1,&link))
                ++stats.calls[PROBE_BIRTH];
        }
        if (stats.calls[YR_B_CREATE]==1) refs->find(YR_REF_BULLET,e->instance,&shot);
        break;
#endif
    case YR_B_LOAD_SETTINGS: {
        const auto& l=e->data.load;
        char temp[16]{};
        if (e->kind==800 && l.read && l.read(0,"LS800BriefLocX",temp,sizeof(temp))) {
            if (std::strcmp(temp,"-27") || l.read(2,"LS800BriefLocX",temp,sizeof(temp))) return YR_B_PASS;
            static const YR_BLayoutV1 wide{"../bad.pcx","b_wide.pal"};
            r->value=1; r->dx=-27; r->dy=l.y; r->layout=&wide;
            return YR_B_STOP;
        }
        if (!l.read || !l.read(1,"DefaultLS640BriefLocX",temp,sizeof(temp)) ||
            std::strcmp(temp,"58") || e->kind!=640) return YR_B_PASS;
        static const YR_BLayoutV1 layout{"b_load.pcx",nullptr};
        r->value=1; r->dx=58; r->dy=l.y; r->layout=&layout;
        return YR_B_STOP;
    }
    case YR_B_WEAPON_POINT:
        if (e->position.x>0 && e->position.y>0 && !e->target.registration) {
            r->value=1;
            return YR_B_SET;
        }
        return YR_B_PASS;
    case YR_B_PITCH:
        r->value=YR_B_VELOCITY;
        r->vx=e->data.flight.destination.x-e->position.x;
        r->vy=e->data.flight.destination.y-e->position.y;
        r->vz=e->kind ? 32768. : 0.5;
        return YR_B_STOP;
    case YR_B_INITIAL:
        if (e->data.flight.damage==174) {
            r->value=YR_B_MANAGED_ORIGIN;
            r->dx=e->position.x+11; r->dy=e->position.y; r->count=98;
            r->vx=37.; r->vy=0; r->vz=0;
            return YR_B_STOP;
        }
        r->value=YR_B_VELOCITY; r->vx=e->data.flight.vx; r->vy=e->data.flight.vy;
        r->vz=e->data.flight.vz; return YR_B_STOP;
    case YR_B_PIVOT:
        if (e->position.x!=31 && e->position.x!=32) return YR_B_PASS;
        r->value=1;
        r->vx=12;
        r->vy=-6;
        r->vz=e->position.x==32 ? 32768 : 8;
        r->dx=1500;
        return YR_B_SET;
    case YR_B_PART_SHADOW:
        r->vx=1500;
        r->value=1; r->dx=e->kind==1 ? 1 : -1; r->dy=-1; return YR_B_STOP;
    case YR_B_INSTANT: r->value=1; return YR_B_SET;
    case YR_B_VOXEL:
    case YR_B_SHP:
        if (e->actor.registration && e->actor.kind==YR_TECHNO_AIRCRAFT &&
            e->data.picture.maximum==100 && e->data.picture.health<50) {
            r->value=e->original;
            r->vz=e->data.picture.health<25 ? 3 : 2;
            return YR_B_STOP;
        }
        if (e->stage==YR_B_VOXEL) return YR_B_PASS;
        if (e->kind!=1 && e->kind!=2) return YR_B_PASS;
        r->value=e->original;
        r->vx=1500;
        if (e->kind==1) r->dx=-8;
        return YR_B_SET;
    case YR_B_SHADOW: {
        const auto& v=e->data.picture_view;
        if (v.size<sizeof(v) || !(v.flags&YR_B_ALTITUDE) || v.cruise!=461 ||
            v.base.frame!=e->original || e->instance!=e->actor.id) return YR_B_PASS;
        r->value=e->original;
        r->vx=675;
        r->dx=v.altitude;
        return YR_B_SET;
    }
    case YR_B_SHADOW_LAYERS: {
        if (e->kind==17) {
            static YR_BShadowLayerV1 many[17];
            for (int i=0;i<17;++i) many[i]={16-i,i%2};
            if (e->instance==4) many[16].layer=16;
            r->count=e->instance==5 ? 18 : 17;
            r->layers=many;
            return YR_B_STOP;
        }
        static const YR_BShadowLayerV1 layers[]={{1,0},{2,-1},{2,1}};
        r->count=2;
        r->layers=layers+(e->instance==2 ? 1 : 0);
        return YR_B_STOP;
    }
    case YR_B_FUSE: {
        YR_BBombV1 info{sizeof(info)};
        if (ops->bomb(0,&e->target,&info)!=1 || info.planter.id!=e->actor.id ||
            info.owner.id!=e->owner.id || info.lease!=e->instance) break;
        static YR_BFuseV1 choices[2];
        choices[0]=choices[1]={e->target,info.lease};
        r->fuses=choices;
        r->count=2;
        return YR_B_STOP;
    }
    case YR_B_DAMAGED:
        ++timingCalls[176];
        timingCalls[177]=timingCalls[178];
        timingCalls[178]=uint32_t(e->original);
        return YR_B_PASS;
    case YR_B_DAMAGE:
        recipient=e->target;
        invoker=e->actor;
        owner=e->owner;
        attachment=e->instance;
        r->value=e->current+1;
        return YR_B_SET;
    case YR_B_SIGHT: r->value=e->current+2; return YR_B_SET;
    case YR_B_QUEUE_BEGIN: r->value=0; return YR_B_STOP;
    case YR_B_UPGRADE_NODE:
        r->value=1;
        return YR_B_STOP;
    case YR_B_OFFER:
        if (!e->actor.registration || e->kind!=YR_TECHNO_UNIT) break;
        r->value=YR_TECHNO_UNIT;
        r->dx=INT32_MAX;
        return YR_B_STOP;
#include "yrpp_b2_planning_peer.inc"
    case YR_B_SITE:
        r->value=1;
        r->dx=INT32_MAX;
        r->dy=10;
        return YR_B_STOP;
    case YR_B_PRODUCTION: r->value=0; return YR_B_STOP;
    case YR_B_NODE: deliveryType=building=e->data.plan.candidate; r->value=0; return YR_B_STOP;
    case YR_B_ELIGIBLE:
        if (marchActor && marchActor==e->actor.registration && marchSite==e->target.registration) {
            marchActor=marchSite=0;
            ++timingCalls[114];
            return YR_B_PASS;
        }
        if (fallingCandidate.registration && e->target.registration==fallingCandidate.registration &&
            e->actor.registration==fallingScanner.registration) {
            ++timingCalls[83];
            return YR_B_PASS;
        }
        r->value=0;
        return YR_B_SET;
    case YR_B_PATH:
        if (selection==53004) {
            r->value=YR_B_MANAGED_ORIGIN;
            r->dx=e->position.x+12;
            r->dy=e->position.y;
            r->count=61;
            r->vx=r->vy=r->vz=0.;
            return YR_B_STOP;
        }
        if (e->data.path.damage!=174) return YR_B_PASS;
        r->value=YR_B_MANAGED;
        r->dx=e->position.x+19; r->dy=e->position.y; r->count=0;
        r->vx=19.; r->vy=0; r->vz=0;
        return YR_B_STOP;
    case YR_B_DROP_PLANE:
        if (!e->data.drop.name || e->data.drop.name[0]!='B') return YR_B_PASS;
        r->value=e->data.drop.name[1]=='X' ? INT32_MAX : 0;
        return YR_B_SET;
    case YR_B_TRIGGER_WEIGHT:
        if (!e->data.trigger.name) return YR_B_PASS;
        r->value=e->instance;
        return YR_B_SET;
    case YR_B_SITE_CHECK:
        r->value=e->position.x==10 && e->position.y==10 ? 0 : 1;
        return YR_B_SET;
    case YR_B_AREA_VIEW:
        if (e->instance!=191 && e->instance!=192) return YR_B_PASS;
        r->value=1; r->dx=0; r->dy=e->instance==191 ? 3 : 41;
        return YR_B_STOP;
    case YR_B_TERMINAL:
        if (e->data.flight.damage==176) { r->value=2; return YR_B_STOP; }
        if (e->data.flight.damage!=175) return YR_B_PASS;
        r->value=1; r->dx=2611; r->dy=2670; r->count=33;
        r->impact_damage=e->kind==YR_B_PROJECTILE ? 0 : INT32_MIN;
        return YR_B_STOP;
    case YR_B_DETONATE:
        if (e->data.flight.weapon_name && !std::strcmp(e->data.flight.weapon_name,"B_CRUSH_WEAPON") &&
            e->data.flight.damage==19) ++timingCalls[96];
        if (e->data.flight.weapon_name && !std::strcmp(e->data.flight.weapon_name,"B_DW_WEAPON") &&
            e->data.flight.damage==33 && e->target.registration && e->owner.generation) ++timingCalls[94];
        if (e->data.flight.damage==174 && e->actor.id==recipient.id && e->target.id==invoker.id &&
            e->owner.id==owner.id && e->data.flight.weapon==-1) ++stats.calls[PROBE_BLAST];
        if (e->position.x==2611 && e->position.y==2670 && e->position.z==33 && !e->data.flight.damage)
            ++stats.calls[PROBE_TERMINAL];
        return YR_B_PASS;
    case YR_B_FLIGHT:
        if (selection==53004) {
            r->value=YR_B_RETARGET;
            r->target=e->actor;
            if (blocked) ++r->target.generation;
            return YR_B_STOP;
        }
        if (e->data.flight.damage==177) return YR_B_PASS;
        if (e->data.flight.damage==174) {
            r->value=YR_B_RETARGET_POINT;
            r->dx=2612; r->dy=2675; r->count=47;
            return YR_B_STOP;
        }
        ++flight;
        if (flight==3) {
            r->value=YR_B_VELOCITY;
            r->vx=10;
            return YR_B_STOP;
        }
        r->value=flight==1 ? YR_B_REMOVE : YR_B_EXPLODE;
        return YR_B_STOP;
    case YR_B_EFFECT:
        if (e->owner.id==owner.id && e->actor.id==invoker.id && e->actor.id!=e->target.id &&
            e->data.combat.source.id==recipient.id && e->data.combat.items) ++stats.attribution;
        break;
    case YR_B_SEAT_HIT: {
        const auto& t=e->data.trigger_plan;
        if (!t.warhead_name || std::strcmp(t.warhead_name,"B_SEATS")) break;
        ++timingCalls[55];
        if (!actions || actions->struct_size<offsetof(YR_ActionsV1,read_seats)+sizeof(actions->read_seats) ||
            !actions->read_seats || e->instance<1 || e->instance>2) break;
        if (t.damage==63 && e->current!=YR_B_ROLLS_READY) {
            r->value=YR_B_REQUEST_ROLLS; r->count=3;
            return YR_B_STOP;
        }
        if (t.damage==63 && t.samples && t.count==3) ++timingCalls[56];
        YR_SeatInfoV1 rows[2]{};
        uint32_t seats=0;
        if (actions->read_seats(&e->target,rows,2,&seats)!=1 || seats!=unsigned(e->instance)) break;
        ++timingCalls[57];
        static YR_TechnoRefV1 keys[2];
        keys[0]=rows[0].member;
        keys[1]=rows[1].member;
        if (t.damage==61) ++keys[1].generation;
        if (t.damage==62 || t.damage==64) keys[0]={};
        r->selection=keys;
        r->count=seats;
        r->value=t.damage>=64 ? YR_B_SEAT_FATAL : YR_B_SEAT_DAMAGE;
        // DAMAGE adds one before ARMOR. Its positive control expects 15.
        r->dx=t.damage>=64 ? 0 : t.damage==59 ? 14 : 7;
        return YR_B_STOP;
    }
#ifdef YR_B_PROBE_REFS
    case YR_B_INTERCEPT_AREA: {
        const auto& i=e->data.intercept;
        if (!i.strike || i.incoming || !i.strike->weapon_name || i.spread!=1. ||
            std::strcmp(i.strike->weapon_name,"B_DEFENSE") || i.strike->damage<85) break;
        static YR_ObjectRefV1 keys[2];
        keys[0]=targetsInField[0];
        keys[1]=targetsInField[1];
        if (keys[1].registration<keys[0].registration) {
            auto swap=keys[0]; keys[0]=keys[1]; keys[1]=swap;
        }
        if (i.strike->damage==85) keys[1]=keys[0];
        if (i.strike->damage==86) ++keys[1].generation;
        ++timingCalls[66];
        r->projectiles=keys;
        r->count=2;
        r->value=1;
        return YR_B_STOP;
    }
    case YR_B_INTERCEPT: {
        const auto& i=e->data.intercept;
        if (!i.strike || !i.incoming || !i.strike->weapon_name ||
            std::strcmp(i.strike->weapon_name,"B_DEFENSE")) break;
        ++timingCalls[62];
        if (i.strike->damage==81) {
            defense={};
            defense.actor=e->actor; defense.owner=e->owner; defense.other=i.other;
            defense.issue=refs->find(YR_REF_BULLET,e->kind,&defense.incoming)==1;
            r->value=YR_B_INTERCEPT_CLAIM;
        } else {
            r->value=i.strike->damage==82 ? YR_B_INTERCEPT_REARM : YR_B_INTERCEPT_REPLACE;
            r->dx=ops->asset(i.generation,YR_TYPE_WEAPON,"B_REWRITE",-1);
            r->dy=i.strike->damage==82 ? i.incoming->damage+9 : 67;
            if (i.strike->damage==84) r->dy=INT32_MIN;
        }
        return YR_B_STOP;
    }
#endif
    case YR_B_SHIELD_PROFILE:
        if (!shieldActor.registration || e->actor.registration!=shieldActor.registration ||
            e->actor.generation!=shieldActor.generation || e->actor.id!=shieldActor.id) break;
        r->value=!shieldName[0] ? YR_B_SHIELD_REMOVE :
            shieldRestored ? YR_B_SHIELD_REBIND : YR_B_SHIELD_BIND;
        r->shield_name=shieldName;
        return YR_B_STOP;
    case YR_B_SHIELD_COVER: {
        const auto& p=e->data.shield_plan;
        if (!p.before || p.before->struct_size<sizeof(*p.before) || !p.warhead_name ||
            std::strcmp(p.warhead_name,"B_SKIP_SHIELD")) break;
        ++timingCalls[88];
        r->value=0;
        return YR_B_STOP;
    }
    case YR_B_SHIELD_COMMITTED: {
        const auto& p=e->data.shield_plan;
        YR_BShieldV1 now{sizeof(now)};
        if (p.before && p.before->struct_size>=sizeof(*p.before) &&
            ops->shield(&e->actor,-1,&now)==1 && now.points==p.points && now.due==p.due &&
            (now.points!=p.before->points || now.due!=p.before->due)) ++timingCalls[89];
        return YR_B_STOP;
    }
    case YR_B_SHIELD_PLAN: {
        const auto& p=e->data.shield_plan;
        if (p.warhead_name && std::strcmp(p.warhead_name,"B_WARHEAD")) break;
        if (!p.before || p.before->struct_size<sizeof(*p.before) || std::strcmp(p.before->name,"B_SHIELD")) break;
        YR_BShieldV1 at{sizeof(at)};
        if (ops->shield(&e->actor,-1,&at)==1 && at.points==p.before->points && at.armor==3) ++timingCalls[78];
        r->value=1;
        r->dx=p.raw==77 ? p.before->maximum+1 : 70;
        r->dy=p.raw==78 ? -1 : e->tick+5;
        r->count=p.raw==79 ? UINT32_MAX : e->kind==YR_B_SHIELD_RECOVER ? 0 : 3;
        if (p.raw==80) { r->dx=0; r->count=0; }
        if (e->kind==YR_B_SHIELD_RECOVER && p.before->points==0) { r->dx=100; r->dy=0; }
        return YR_B_STOP;
    }
    case YR_B_LAYER_INDEX: {
        const auto* row=e->data.ordered_layer;
        if (row && row->struct_size>=sizeof(*row) && row->serial && row->revision &&
            !std::strcmp(row->name,"B_WATCH")) {
            if (e->kind==YR_B_INDEX_ADD) ++timingCalls[167];
            if (e->kind==YR_B_INDEX_MOVE && e->target.registration) ++timingCalls[168];
            if (e->kind==YR_B_INDEX_REMOVE) ++timingCalls[169];
        }
        return YR_B_PASS;
    }
    case YR_B_LAYER_PUBLISHED: {
        YR_BLayerV1 head{sizeof(head)};
        if (e->instance>=0 && (e->instance&YR_B_TIMING_FACTS) && e->actor.registration &&
            ops->effect_layer(&e->actor,-1,&head)) {
            ++timingCalls[161];
            if (!head.count) ++timingCalls[162];
        }
        r->value=1;
        return YR_B_STOP; // Observers cannot abort the host commit.
    }
    case YR_B_LAYER_MOVED: {
        YR_BLayerV1 layer{sizeof(layer)};
        if (e->kind==1 && e->instance>=0 && e->actor.registration && e->target.registration &&
            ops->effect_layer(&e->target,e->instance,&layer) && !std::strcmp(layer.name,"B_WATCH") &&
            layer.invoker_id==e->target.id && layer.applied && layer.end-e->tick==37)
            ++timingCalls[77];
        return YR_B_STOP;
    }
    case YR_B_LAYER_POLICY: {
        const auto& p=e->data.layer_policy;
        if (!p.layer || p.layer->struct_size<sizeof(*p.layer) || std::strcmp(p.layer->name,"B_WATCH")) break;
        ++timingCalls[74];
        if (e->target.registration && e->target.id==p.layer->invoker_id) ++timingCalls[75];
        if (p.ammo==8 && p.sequence==-1 && p.health>0) r->value=1;
        else r->value=p.ammo==9 ? 3 : 0;
        return YR_B_STOP;
    }
    case YR_B_DISPLACE: {
        if (e->data.shift.type_name && !std::strcmp(e->data.shift.type_name,"B_SHIFT_ARC")) {
            static YR_BDisplaceV1 arc;
            arc={sizeof(arc),e->tick,e->owner,e->position,e->position};
            const auto n=++timingCalls[106];
            if (n==1 && !e->data.shift.falling) arc.to.z+=512;
            else if (n==2 && e->data.shift.falling) { arc.to.x-=256; arc.to.z-=256; }
            else if (n==3 && e->data.shift.falling) arc.to.z-=256;
            else if (n==4 && !e->data.shift.falling) arc.to.z+=65;
            else if (n==5) arc.to.x=-1;
            else return YR_B_PASS;
            r->value=YR_B_SHIFT_ARC;
            r->displace=&arc;
            return YR_B_STOP;
        }
        if (!e->data.shift.type_name || std::strcmp(e->data.shift.type_name,"B_SHIFT_TEST")) break;
        static YR_BDisplaceV1 sample;
        sample={sizeof(sample),e->tick,e->owner,e->position,e->position};
        sample.to.x-=256;
        switch (++timingCalls[99]) {
            case 1: sample.struct_size--; break;
            case 2: ++sample.owner.id; break;
            case 3: --sample.tick; break;
            case 4: ++sample.from.y; break;
            case 5: sample.to.x=-1; break;
            case 6: ++sample.to.z; break;
        }
        r->value=1;
        r->displace=&sample;
        return YR_B_STOP;
    }
    case YR_B_DISPLACE_RESULT:
        if (e->data.shift.type_name && !std::strcmp(e->data.shift.type_name,"B_SHIFT_TEST")) {
            ++timingCalls[e->original ? 100 : 101];
            if (e->original && e->position.x==9*256+128) ++timingCalls[102];
        }
        return YR_B_PASS;
    case YR_B_AIR_SPAWN: {
        if (!e->data.air_spawn.type_name || std::strcmp(e->data.air_spawn.type_name,"B_AIR_SPAWN")) break;
        const auto pass=++timingCalls[103];
        r->value=YR_B_SPAWN_DISTANCE|YR_B_SPAWN_HEIGHT|YR_B_SPAWN_FACE;
        r->dx=pass==1 ? 128 : pass==3 ? 200000 : -256;
        r->dy=pass==4 ? -1 : 579;
        return YR_B_STOP;
    }
    case YR_B_AIR_EDGE:
        if (e->data.edge.type_name && !std::strcmp(e->data.edge.type_name,"B_EDGE_ROUTE")) {
            ++timingCalls[e->kind ? 98 : 97];
            r->value=YR_B_EDGE_FIXED;
            r->dx=0;
            return YR_B_STOP;
        }
        if (!e->data.edge.type_name || std::strcmp(e->data.edge.type_name,"B_EDGE_TEST")) break;
        ++timingCalls[70];
        r->value=e->kind ? YR_B_EDGE_RANDOM : e->data.edge.default_edge==1 ? YR_B_EDGE_FIXED : YR_B_EDGE_CLOSEST;
        r->dx=e->data.edge.default_edge==1 ? 3 : 5;
        return YR_B_STOP;
    case YR_B_FALL_DAMAGE:
        if (!e->data.fall.type_name || std::strcmp(e->data.fall.type_name,"B_FEEDBACK_TYPE")) break;
        ++timingCalls[71];
        r->value=e->original==13 ? -1 : e->data.fall.water ? e->original/2 : e->data.fall.maximum/4;
        return YR_B_STOP;
    case YR_B_DEATH_GATE:
        if (e->kind==YR_B_DEATH_DESTROY_FX && e->data.death.type_name) {
            if (!std::strcmp(e->data.death.type_name,"B_DESTROY_ON")) {
                ++timingCalls[104]; r->value=1; return YR_B_STOP;
            }
            if (!std::strcmp(e->data.death.type_name,"B_DESTROY_OFF")) {
                ++timingCalls[105]; r->value=0; return YR_B_STOP;
            }
        }
        if (e->data.death.type_name && !std::strcmp(e->data.death.type_name,"B_CRUSH_TARGET") &&
            (e->kind==YR_B_DEATH_FOUNDATION || e->kind==YR_B_DEATH_CRUSHED || e->kind==YR_B_DEATH_GLOBAL_DAMAGE)) {
            ++timingCalls[95];
            r->value=1;
            return YR_B_STOP;
        }
        if (e->data.death.type_name && !std::strcmp(e->data.death.type_name,"B_DW_TEST")) {
            if (e->kind==YR_B_DEATH_EXPLODES) {
                ++timingCalls[91];
                r->value=e->data.death.warhead_name && std::strcmp(e->data.death.warhead_name,"B_DW_DENY")!=0;
                return YR_B_STOP;
            }
            if (e->kind==YR_B_DEATH_CARGO) {
                ++timingCalls[92]; r->value=0;
                return YR_B_STOP;
            }
        }
        if (!e->data.death.type_name || std::strcmp(e->data.death.type_name,"B_FEEDBACK_TYPE")) break;
        ++timingCalls[72];
        r->value=e->kind==YR_B_DEATH_CARGO ? 0 : 1;
        return YR_B_STOP;
    case YR_B_DEATH_LOADOUT: {
        if (e->data.death.type_name && !std::strcmp(e->data.death.type_name,"B_DW_TEST")) {
            ++timingCalls[93];
            r->dx=ops->asset(e->owner.generation,YR_TYPE_WEAPON,"B_DW_WEAPON",-1);
            YR_BActorV1 a{sizeof(a)};
            if (e->target.registration && ops->actor(&e->target,-1,&a)==1) {
                r->owner=a.owner; r->target=e->target;
            }
            r->value=1;
            return YR_B_STOP;
        }
        if (!e->data.death.type_name || std::strcmp(e->data.death.type_name,"B_FEEDBACK_TYPE")) break;
        const auto mode=++timingCalls[73];
        r->dx=ops->asset(e->owner.generation,YR_TYPE_WEAPON,"B_FEEDBACK",-1);
        if (mode==4) r->dx=INT32_MAX;
        if (mode>=2) {
            r->owner=e->owner;
            r->target=e->target;
            if (mode==5) ++r->owner.generation;
        }
        r->value=1;
        return YR_B_STOP;
    }
    case YR_B_SHOT_DAMAGE: {
        const auto& d=e->data.shot_damage;
        if (!d.weapon_name || std::strcmp(d.weapon_name,"B_FEEDBACK") || !d.gattling ||
            !e->actor.registration || !e->target.registration || e->instance || d.charge!=23) break;
        ++timingCalls[67];
        r->value=e->original==19 ? e->current+d.charge/2 : INT32_MIN;
        return YR_B_STOP;
    }
    case YR_B_JET_PROFILE: {
        const auto& j=e->data.jet;
        if (!j.warhead_name || std::strcmp(j.warhead_name,"B_JET") || !j.defaults ||
            j.defaults->struct_size<sizeof(*j.defaults) || !e->actor.registration || !e->target.registration) break;
        static YR_BJetV1 result;
        result={sizeof(result),8,40,700,12,1,6.,8.,.75,.02};
        if (j.defaults->turn==77) result.accel=0.;
        if (j.defaults->turn==78) --result.struct_size;
        ++timingCalls[68];
        r->jet=&result; r->value=1;
        return YR_B_STOP;
    }
    case YR_B_SW_PICK: {
        const auto& p=e->data.pick;
        if (!p.name || !p.at) break;
        YR_TechnoRefV1 row{};
        if (p.at(YR_TECHNO_AIRCRAFT,p.aircraft,&row) || p.at(YR_TECHNO_UNIT,-1,&row)) break;
        if (!std::strcmp(p.name,"B_CHILD") && e->kind==YR_B_PICK_ELIGIBLE) {
            if (e->struct_size<offsetof(YR_BEventV1,data.pick.eligible)+sizeof(p.eligible) ||
                !p.eligible || p.eligible(-1,0)!=0 || p.eligible(INT32_MAX,0)!=0 ||
                p.eligible(11,10)!=0 || p.eligible(10,10)!=1) break;
            r->value=1; r->dx=10; r->dy=10;
            return YR_B_STOP;
        }
        if (std::strcmp(p.name,"B_ROOT")) break;
        const auto mode=++timingCalls[69];
        if ((mode==4 || mode==5) && (e->kind!=YR_B_PICK_ELIGIBLE || !p.eligible ||
            p.eligible(10,10)!=(mode==5))) {
            --timingCalls[69];
            r->value=-1;
            return YR_B_STOP;
        }
        if (mode>=6) {
            // A tiny fixed test region. The SDK supplies live facts. The
            // test DLL chooses the radius, density and deterministic tie.
            YR_BAirSampleV1 rows[4]{};
            const auto n=ops->air_sample(e->owner,0,-1,nullptr);
            if (n!=4 || ops->air_sample(e->owner,400,-1,nullptr)!=YR_SIM_BAD_ARGUMENT) break;
            int count=0;
            for (int i=0;i<n;++i) {
                YR_BAirSampleV1 v{sizeof(v)};
                if (ops->air_sample(e->owner,0,i,&v)!=1 || v.allied || v.cloaked) continue;
                auto fromRef=v;
                if (ops->air_sample(e->owner,-1,0,&fromRef)!=1 ||
                    fromRef.x!=v.x || fromRef.y!=v.y) break;
                rows[count++]=v;
            }
            int score=0;
            r->value=-1;
            for (int i=0;i<count;++i) {
                const auto& c=rows[i];
                int density=0;
                for (int j=0;j<count;++j) {
                    const int x=rows[j].x-c.x,y=rows[j].y-c.y;
                    if (x*x+y*y<=1) ++density;
                }
                if (density>score || (density==score && (c.y<r->dy || (c.y==r->dy && c.x<r->dx)))) {
                    r->value=1; r->dx=c.x; r->dy=c.y;
                    score=density;
                }
            }
            return YR_B_STOP;
        }
        r->value=mode==3 ? -1 : 1;
        r->dx=mode==2 ? INT32_MAX : 10; r->dy=10;
        return YR_B_STOP;
    }
    case YR_B_FIELD_LIGHT: {
        if (!pendingField.struct_size || pendingField.owner.generation!=e->data.field.generation ||
            e->position.x!=pendingField.tile.x || e->position.y!=pendingField.tile.y) break;
        static YR_BFieldLightV1 delta;
        delta={sizeof(delta),60,-10,20,30};
        if (e->position.z==1) delta.blue=2001;
        if (e->position.z==2) --delta.struct_size;
        r->value=1; r->field_light=&delta;
        return YR_B_STOP;
    }
    case YR_B_FIELD_LEVEL: {
        const auto& f=e->data.field;
        if (!f.weapon_name || !e->actor.registration || f.generation!=e->owner.generation) break;
        if (!std::strcmp(f.weapon_name,"B_RAD_A")) r->value=f.level/3;
        else if (!std::strcmp(f.weapon_name,"B_RAD_B")) r->value=e->original==71 ? -2 : -1;
        else break;
        return YR_B_STOP;
    }
    case YR_B_FIELD_EMIT: {
        const auto& f=e->data.field;
        if (!f.weapon_name || std::strncmp(f.weapon_name,"B_RAD_",6)) break;
        if (f.level==77) { r->value=-7; return YR_B_STOP; }
        if (f.defaults && f.defaults->struct_size>=sizeof(*f.defaults) && f.defaults->interval==11 &&
            e->actor.registration && e->owner.generation==f.generation && f.radius==1 &&
            (!std::strcmp(f.weapon_name,"B_RAD_A") ? f.level==14 : f.level==28)) ++timingCalls[59];
        YR_BMemberV1 m{};
        auto get=[&](int deck) { return ops->members(f.generation,e->position,deck,&m,1,sizeof(m)); };
        if (ops->members(f.generation,e->position,0,nullptr,0,0)==1 &&
            get(0)==1 && m.ref.registration && m.owner.id!=e->owner.id && m.building &&
            !m.airborne && m.immune_to_radiation==(f.level==28)) ++timingCalls[60];
        if (f.level!=28 && !m.immune_to_radiation && m.building && m.ref.registration) {
            const auto action=f.level==31 ? YR_B_SPLASH : f.level==32 ? YR_B_FULL_WARHEAD : YR_B_DIRECT;
            const int bullet=action==YR_B_FULL_WARHEAD ?
                ops->asset(f.generation,YR_TYPE_BULLET,"B_PROJECTILE",-1) : -1;
            pendingField={sizeof(pendingField),uint32_t(action),e->actor,m.ref,e->owner,m.owner,
                e->position,0,ops->asset(f.generation,YR_TYPE_WARHEAD,"B_RAD_WH",-1),17,bullet};
            if (f.level==33 || f.level==34) pendingField.source={};
            if (f.level==34) pendingField.owner={-1,-1,f.generation};
        }
        if (get(1)==0 && get(2)==YR_SIM_BAD_ARGUMENT &&
            ops->members(f.generation+1,e->position,0,&m,1,sizeof(m))==YR_SIM_EXPIRED &&
            ops->members(f.generation,e->position,0,&m,1,sizeof(m)-1)==YR_SIM_BAD_ARGUMENT &&
            ops->members(f.generation,{-1,0,0},0,&m,1,sizeof(m))==YR_SIM_BAD_ARGUMENT) ++timingCalls[61];
        r->value=1;
        return YR_B_STOP;
    }
    case YR_B_WORLD_HIT: {
        const auto& w=e->data.world_hit;
        if (!w.warhead_name || std::strcmp(w.warhead_name,"B_WORLD") ||
            !w.at || !e->actor.registration || !e->target.registration) break;
        static YR_TechnoRefV1 item;
        if (w.at(YR_TECHNO_BUILDING,w.buildings,&item) || w.at(YR_TECHNO_UNIT,-1,&item)) break;
        // Exercise indexed reads in the test DLL only, until the known victim.
        for (int i=0;i<w.buildings;++i) {
            if (!w.at(YR_TECHNO_BUILDING,i,&item) || item.registration!=e->target.registration) continue;
            ++timingCalls[44];
            if (w.damage==25) ++item.generation;
            r->value=w.damage==22 ? YR_B_WORLD_FULL : YR_B_WORLD_AREA;
            r->selection=&item;
            r->count=w.damage==23 ? 0 : w.damage==24 ? w.limit+1 : 1;
            return YR_B_STOP;
        }
        break;
    }
    case YR_B_VOLLEY: {
        static YR_BPayloadV1 batch[33];
        if (e->data.ordnance.damage!=177) return YR_B_PASS;
        r->value=1;
        r->actions=batch;
        r->count=e->data.ordnance.range;
        if (r->count>33) return YR_B_STOP;
        for (unsigned i=0;i<r->count;++i) {
            auto& item=batch[i];
            item={sizeof(item),YR_B_SPAWN_POINT};
            item.index=ops->asset(e->owner.generation,YR_TYPE_WEAPON,"B_SECONDARY",-1);
            item.damage=177;
            item.owner=e->owner;
            if (i) ++item.owner.generation;
            item.source=e->actor;
            item.position=e->position;
            item.destination=e->data.ordnance.destination;
            item.vx=10.;
        }
        if (r->count==2) batch[1].action=YR_B_SPLASH;
        return YR_B_STOP;
    }
    case YR_B_ROCKET:
        if (!e->actor.registration || !e->data.scene.type_name) return YR_B_PASS;
        r->value=e->kind==0 ? 1 : e->kind==6 ? 9 : -1;
        return YR_B_SET;
    case YR_B_WAKE:
        if (!e->actor.registration || !e->data.scene.type_name) return YR_B_PASS;
        r->value=e->kind==YR_B_GRAPPLE ? -1 : e->kind==YR_B_SINKING ? INT32_MAX :
            ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_CHUTE",-1);
        return YR_B_SET;
    case YR_B_CHUTE:
        if (e->data.flight.damage!=177) return YR_B_PASS;
        if (selection==5036) { r->value=YR_B_CHUTE_NO_ART; return YR_B_SET; }
        animationGeneration=e->owner.generation;
        r->value=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_CHUTE",-1);
        return YR_B_SET;
    case YR_B_LAYER_INPUT: {
        const auto* name=e->data.edit.name;
        if (!name) return YR_B_PASS;
        static const YR_EffectItemV1 add[]={{"B_NEXT",23,0,-1,-1,0},{"UNDEFINED",1,0,-1,-1,0}};
        static const YR_BLayerDropV1 drop{"B_NEXT",2,1};
        static YR_BLayerEditV1 batch;
        batch={sizeof(batch),0,1,0,add,nullptr};
        if (e->kind==2 && !std::strcmp(name,"B_SITE") && e->actor.id==e->target.id &&
            e->owner.id!=e->data.edit.other.id) {}
        else if (!std::strcmp(name,"B_APPLY")) {}
        else if (!std::strcmp(name,"B_INVALID")) batch.add_count=2;
        else if (!std::strcmp(name,"B_TRIM")) batch={sizeof(batch),0,0,1,nullptr,&drop};
        else return YR_B_PASS;
        r->value=1;
        r->edits=&batch;
        return YR_B_SET;
    }
    case YR_B_LAYER_COMMIT:
        if (e->data.edit.status==YR_SIM_REJECTED && !e->data.edit.applied) ++stats.calls[PROBE_EDIT_BAD];
        if (e->data.edit.status==YR_SIM_SAMPLED && e->data.edit.applied==1)
            ++stats.calls[e->kind==2 ? PROBE_EDIT_SPY : PROBE_EDIT_OK];
        if (e->data.edit.removed==1) ++stats.calls[PROBE_EDIT_DROP];
        return YR_B_PASS;
    case YR_B_LAYER_CHANGE: {
        const auto& c=e->data.change;
        if (!c.layer || c.layer->struct_size!=sizeof(*c.layer)) return YR_B_PASS;
        if (!std::strcmp(c.layer->name,"B_WATCH")) {
            if (e->kind==YR_B_DISCARD_LAYER && c.last && !e->target.registration) ++timingCalls[76];
            return YR_B_PASS;
        }
        if (e->kind==YR_B_ACTIVATE_LAYER)
            ++stats.calls[c.first ? PROBE_BEGIN_LAYER : PROBE_STACK_LAYER];
        if (!std::strcmp(c.layer->name,"B_ACTIVE") &&
            (e->kind==YR_B_ACTIVATE_LAYER || e->kind==YR_B_REMOVE_LAYER)) {
            const auto asset=ops->asset(e->owner.generation,YR_TYPE_ANIM,"B_ONESHOT",-1);
            if (asset>=0) {
                r->value=1;
                r->dx=asset+1;
                return YR_B_SET;
            }
        }
        if (e->kind==YR_B_DEATH_LAYER) ++stats.calls[PROBE_DEATH_LAYER];
        if (e->kind==YR_B_REMOVE_LAYER) {
            ++stats.calls[PROBE_CANCEL_LAYER];
            if (c.last) ++stats.calls[PROBE_LAST_LAYER];
            r->value=1;
            r->next_layer="UNDEFINED";
            return YR_B_SET;
        }
        if (e->kind==YR_B_EXPIRE_LAYER) {
            ++stats.calls[PROBE_END_LAYER];
            if (!std::strcmp(c.layer->name,"B_DELAYED") && c.last) {
                r->value=1;
                r->next_layer="B_NEXT";
                r->dy=17;
                return YR_B_STOP;
            }
        }
        return YR_B_PASS;
    }
    case YR_B_LAYER_RESULT:
        if (e->data.change.successor==1) ++stats.calls[PROBE_NEXT_LAYER];
        if (e->data.change.successor==YR_SIM_REJECTED) ++stats.calls[PROBE_BAD_LAYER];
        return YR_B_PASS;
    case YR_B_INVOKER:
        if (e->data.scene.type_name && !std::strcmp(e->data.scene.type_name,"B_DRAW"))
            animationGeneration=e->owner.generation;
        return YR_B_PASS;
    case YR_B_ANIM_HIT:
        if (!animationGeneration || e->kind<1 || e->kind>4) return YR_B_PASS;
        r->value=e->kind==4 ? 16 : 3;
        r->owner=e->owner;
        r->owner.generation=animationGeneration+(e->kind==2);
        if (e->kind==3) ++r->owner.id;
        return YR_B_STOP;
    case YR_B_KEEP_ANIM:
    case YR_B_EXTEND_FRAME:
        if (!e->data.scene.type_name || std::strcmp(e->data.scene.type_name,"B_DRAW")) return YR_B_PASS;
        r->value=e->stage==YR_B_KEEP_ANIM || e->position.x<0;
        return YR_B_SET;
    case YR_B_ANCHOR:
        if (!e->actor.registration || !e->data.scene.type_name ||
            std::strcmp(e->data.scene.type_name,"B_DRAW")) return YR_B_PASS;
        r->value=e->target.registration ? 2 : 1;
        return YR_B_STOP;
    case YR_B_ANIM_DRAW: {
        const auto& d=e->data.anim_draw;
        if (!d.name || std::strcmp(d.name,"B_DRAW") || !e->actor.registration ||
            d.frames!=2 || !d.tiled || !d.parent_owner.generation) return YR_B_PASS;
        r->value=(d.cloaked || (e->kind&3)) ? 2 : 1;
        r->dx=d.level==6 ? -1 : 13;
        r->dy=d.level==7 ? 2 : 1;
        r->count=d.level==8 ? 5 : 3;
        return YR_B_STOP;
    }
    case YR_B_ANIM_SYSTEM:
        if (!e->data.scene.type_name || std::strcmp(e->data.scene.type_name,"B_CHUTE")) return YR_B_PASS;
        r->value=ops->asset(animationGeneration,YR_TYPE_SYSTEM,"B_DUST",-1);
        return YR_B_SET;
    case YR_B_CONTROL_CHANGE: {
        const auto& c=e->data.control;
        if (!e->target.registration || !e->actor.registration || !c.original_owner.generation) break;
        if (e->kind==YR_B_CONTROL_LINK && e->type_index==731) ++timingCalls[20];
        if (e->kind==YR_B_CONTROL_UNLINK) ++timingCalls[21];
        if (e->kind==YR_B_CONTROL_MOVE && c.previous.registration) ++timingCalls[22];
        if (e->kind==YR_B_CONTROL_LOST) ++timingCalls[25];
        return YR_B_PASS;
    }
    case YR_B_CONTROL_BUDGET: {
        const auto& c=e->data.control;
        if (!c.next_name || std::strcmp(c.next_name,"B_MC_WEIGHT")) break;
        r->value=c.capacity==3 ? 2 : 1;
        r->dx=c.capacity==6 ? -1 : 2*c.count;
        r->dy=c.capacity==5 ? INT32_MAX : 2;
        ++timingCalls[26];
        return YR_B_STOP;
    }
    case YR_B_CONTROL_RULE: {
        const auto& c=e->data.control;
        if (e->kind==YR_B_CONTROL_RESET && c.next_name && !std::strncmp(c.next_name,"B_MC_",5)) {
            ++timingCalls[23];
            r->value=!std::strcmp(c.next_name,"B_MC_DENY") ? 2 : 1;
            return YR_B_STOP;
        }
        if ((e->kind==YR_B_CONTROL_ACQUIRE || e->kind==YR_B_CONTROL_RETURN_FIRE) &&
            e->actor.registration && e->target.registration && c.previous.registration) {
            ++timingCalls[24];
            r->value=c.berserk;
            return YR_B_STOP;
        }
        break;
    }
    case YR_B_DESCENT:
        if (!e->data.descent.type_name || std::strcmp(e->data.descent.type_name,"B_SEARCH")) break;
        if (e->kind==1) { fallingCandidate=e->actor; ++timingCalls[80]; }
        else if (fallingCandidate.registration==e->actor.registration) { fallingCandidate=fallingScanner={}; ++timingCalls[81]; }
        return YR_B_STOP;
    case YR_B_FALL_TARGETS: {
        const auto& d=e->data.descent;
        if (!d.type_name || std::strcmp(d.type_name,"B_SEARCH") || !fallingCandidate.registration) break;
        static YR_TechnoRefV1 list[2];
        fallingScanner=d.range==509 ? YR_TechnoRefV1{} : e->actor;
        list[0]=list[1]=fallingCandidate;
        if (d.range==510) ++list[1].generation;
        r->selection=list;
        r->count=d.range==510 || d.range==511 ? 2 : 1;
        r->value=1;
        ++timingCalls[82];
        return YR_B_STOP;
    }
    case YR_B_SEARCH: {
        const auto& s=e->data.search;
        if (!s.type_name || std::strcmp(s.type_name,"B_SEARCH")) return YR_B_PASS;
        if (e->kind==YR_B_SEARCH_RANGE || (e->kind==YR_B_SEARCH_RANGE_RAW && s.distance>=0)) {
            r->value=e->instance==0 ? 640 : e->instance==1 ? 5120 : INT32_MAX;
        } else if (e->kind==YR_B_SEARCH_ZONE) {
            r->value=s.zone==60001 ? 1 : s.zone==60002 ? 0 : s.zone==60003 ? 2 :
                s.target_zone==8 ? 1 : s.target_zone==9 ? 2 : 3;
        } else if (e->kind==YR_B_SEARCH_REQUEST) {
            if (s.configured!=512) return YR_B_PASS;
            r->value=7;
        } else if (e->kind==YR_B_SEARCH_BONUS || e->kind==YR_B_SEARCH_BONUS_REAL) {
            if (s.in_range!=1 || s.reverse_slot!=0 || s.reverse_error || s.distance<=0) return YR_B_PASS;
            if (e->kind==YR_B_SEARCH_BONUS_REAL) { r->value=1; r->vx=s.native_score+317; }
            else r->value=317;
        } else if (e->kind==YR_B_SEARCH_FINAL) {
            if (!e->target.registration || s.slot!=0 || !s.weapon_name) break;
            if (e->original==19) r->value=-1;
            else if (e->original==20) r->value=0;
            else r->value=e->original+((s.bearing-s.primary)&65535);
        } else break;
        return YR_B_STOP;
    }
    case YR_B_AUTO_STRUCTURE:
        if (!e->data.scene.type_name || !e->actor.registration || !e->target.registration) break;
        if (!std::strcmp(e->data.scene.type_name,"B_FEEDBACK")) r->value=e->instance;
        else if (!std::strcmp(e->data.scene.type_name,"B_BAD_STRUCTURE")) r->value=3;
        else break;
        return YR_B_STOP;
    case YR_B_PROVOKE:
        if (!e->data.hit_policy.warhead || !e->actor.registration) break;
        if (!std::strcmp(e->data.hit_policy.warhead,"B_AI_ONLY")) {
            if (e->kind!=YR_B_RESPONSE_RETALIATE || e->instance) break;
        } else if (std::strcmp(e->data.hit_policy.warhead,"B_QUIET_HIT")) break;
        ++timingCalls[18];
        r->value=0;
        return YR_B_STOP;
    case YR_B_TARGET_REPEAT:
        if (e->actor.registration && e->target.registration) ++timingCalls[160];
        return YR_B_PASS;
    case YR_B_TARGET_WRITE:
        if (pairSample.actor.registration && pairSample.actor.registration==e->actor.registration &&
            pairSample.actor.generation==e->actor.generation) {
            ++timingCalls[48];
            pairSample.held=false;
        }
        return YR_B_PASS;
    case YR_B_TRIGGER_PLAN: {
        const auto& t=e->data.trigger_plan;
        if (e->kind==YR_B_AFTER_IMPACT && t.warhead_name && !std::strcmp(t.warhead_name,"B_SW_TEST")) {
            static YR_BPayloadV1 launch;
            launch={sizeof(launch),YR_B_IMPACT_STRIKE};
            if (t.damage==212) launch.action=YR_B_IMPACT_FIRE;
            if (t.damage==213) launch.distance=4;
            testImpact=true;
            r->actions=&launch;
            r->count=1;
            return YR_B_STOP;
        }
        if (testImpact && e->kind==YR_B_AFTER_SUPER) {
            static YR_BPayloadV1 rows[5];
            rows[0]={sizeof(rows[0]),YR_B_SPLASH};
            rows[0].damage=31;
            rows[0].index=ops->asset(e->owner.generation,YR_TYPE_WARHEAD,"B_SW_BLAST",-1);
            rows[1]=rows[0];
            rows[1].action=YR_B_FULL_WARHEAD;
            rows[1].damage=32;
            rows[1].distance=ops->asset(e->owner.generation,YR_TYPE_BULLET,"B_PROJECTILE",-1);
            rows[2]=rows[0];
            rows[2].action=YR_B_FULL_WEAPON;
            rows[2].damage=33;
            rows[2].index=ops->asset(e->owner.generation,YR_TYPE_WEAPON,"B_SW_WEAPON",-1);
            rows[3]=rows[0];
            rows[3].action|=YR_B_AT_PROVIDER;
            rows[4]=rows[0];
            rows[4].action=YR_B_IMPACT_FIRE;
            r->actions=rows;
            r->count=5;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_BEFORE_HIT && t.warhead_name) {
            if (!std::strcmp(t.warhead_name,"B_PAIR")) {
                pairSample.actor=e->target;
                pairSample.target=e->actor;
                pairSample.owner=t.victim_owner;
                pairSample.other=e->owner;
                pairSample.request=t.damage;
                return YR_B_PASS;
            }
            if (!std::strcmp(t.warhead_name,"B_SIZE_HIT") && e->target.kind==YR_TECHNO_UNIT) {
                sampleTick=e->tick;
                sampleBody=e->target;
                ++timingCalls[47];
                return YR_B_PASS;
            }
            if (!std::strcmp(t.warhead_name,"B_ORDER_TEST")) {
                static YR_BPayloadV1 order;
                order={sizeof(order),YR_B_ORDER_ATTACK};
                order.source=e->actor;
                order.target=e->target;
                order.owner=e->owner;
                order.destination=e->position;
                if (t.damage==202) order.target=e->actor;
                if (t.damage==203) ++order.source.registration;
                if (t.damage==204 || t.damage==205) order.action=YR_B_ORDER_SELL;
                if (t.damage==205) order.index=1;
                if (t.damage>=206) order.action=YR_B_ORDER_PACK;
                if (t.damage==207) order.destination.x=-1;
                r->actions=&order;
                r->count=1;
                return YR_B_STOP;
            }
            const bool spread=!std::strcmp(t.warhead_name,"B_SHARED_HIT");
            const bool point=!std::strcmp(t.warhead_name,"B_SINGLE") && t.damage==37;
            if (!spread && !point) break;
            if (e->current!=YR_B_ROLLS_READY) {
                ++timingCalls[27];
                r->value=YR_B_REQUEST_ROLLS;
                r->count=2;
                r->dx=t.damage==10 ? 1 : t.damage==12 ? 3 : t.damage==13 ? 4 : 0;
                return YR_B_STOP;
            }
            if (t.count!=2 || !t.samples || !e->actor.registration || !e->target.registration) break;
            ++timingCalls[28];
            static YR_BPayloadV1 pair[2];
            pair[0]={sizeof(pair[0]),YR_B_DIRECT};
            pair[0].source=e->actor;
            pair[0].target=e->target;
            pair[0].owner=e->owner;
            pair[0].damage=17;
            pair[0].index=ops->asset(e->owner.generation,YR_TYPE_WARHEAD,"B_WARHEAD",-1);
            pair[1]=pair[0];
            pair[1].source=e->target;
            pair[1].target=e->actor;
            pair[1].owner=t.victim_owner;
            pair[1].damage=9;
            r->actions=pair;
            r->count=point ? 1 : 2;
            return YR_B_STOP;
        }
        if (e->kind==YR_B_AFTER_SHOT && t.weapon_name && !std::strcmp(t.weapon_name,"B_FEEDBACK")) {
            if (!e->actor.registration || !e->target.registration || t.damage!=(timingCalls[13] ? 30 : 19))
                return YR_B_PASS;
            ++timingCalls[13];
            static YR_BPayloadV1 feedback;
            feedback={sizeof(feedback),YR_B_FULL_WEAPON};
            feedback.source=feedback.target=e->actor;
            feedback.owner=e->owner;
            feedback.index=ops->asset(e->owner.generation,YR_TYPE_WEAPON,"B_FEEDBACK",-1);
            feedback.position=e->position;
            feedback.damage=12;
            static YR_BPayloadV1 batch[3];
            batch[0]=feedback;
            batch[1]={sizeof(batch[1]),YR_B_RESET_GATTLING};
            batch[1].owner=e->owner;
            batch[1].source=e->actor;
            batch[2]=batch[1];
            ++batch[2].source.generation;
            r->actions=batch;
            r->count=3;
            return YR_B_STOP;
        }
        if ((e->kind==YR_B_AFTER_KILL || e->kind==YR_B_AFTER_HIT) && t.warhead_name &&
            !std::strcmp(t.warhead_name,"B_KILL_TEST") && t.victim_owner.generation) {
            if (e->kind==YR_B_AFTER_HIT) ++timingCalls[15];
            else if (e->actor.registration) ++timingCalls[14];
            else ++timingCalls[16];
            static YR_BPayloadV1 response;
            response={sizeof(response),YR_B_FULL_WEAPON};
            response.owner=e->kind==YR_B_AFTER_HIT ? t.victim_owner : e->owner;
            response.source=e->kind==YR_B_AFTER_HIT ? e->target : e->actor;
            if (e->kind==YR_B_AFTER_HIT) response.target=e->actor;
            response.position=e->position;
            response.index=ops->asset(e->owner.generation,YR_TYPE_WEAPON,"B_FEEDBACK",-1);
            response.damage=7;
            r->actions=&response;
            r->count=1;
            return YR_B_STOP;
        }
        if (e->kind!=YR_B_AFTER_IMPACT || !t.warhead_name || std::strcmp(t.warhead_name,"B_SINGLE") ||
            t.damage<121 || t.damage>124) break;
        if (e->current!=YR_B_ROLLS_READY) {
            ++timingCalls[7];
            r->value=YR_B_REQUEST_ROLLS;
            r->count=t.damage==122 ? 33 : 2;
            return YR_B_STOP;
        }
        if (t.count!=2 || !t.samples || !(t.samples[0]>=0 && t.samples[0]<=1) ||
            !(t.samples[1]>=0 && t.samples[1]<=1)) break;
        ++timingCalls[8];
        if (t.damage==123) return YR_B_PASS;
        static YR_BPayloadV1 row[4];
        row[0]={sizeof(row[0]),YR_B_FULL_WARHEAD};
        row[0].source=e->actor;
        row[0].target=e->target;
        row[0].position=e->position;
        row[0].owner=e->owner;
        row[0].damage=124;
        row[0].index=ops->asset(e->owner.generation,YR_TYPE_WARHEAD,"B_SINGLE",-1);
        row[0].distance=ops->asset(e->owner.generation,YR_TYPE_BULLET,"B_PROJECTILE",-1);
        row[1]=row[0];
        ++row[1].target.generation;
        row[2]=row[0];
        row[2].distance=-1;
        row[3]=row[0];
        row[3].action=YR_B_FULL_WEAPON;
        row[3].distance=0;
        row[3].index=ops->asset(e->owner.generation,YR_TYPE_WEAPON,"B_FEEDBACK",-1);
        r->actions=row;
        r->count=4;
        return YR_B_STOP;
    }
    case YR_B_TRIGGER_RESULT: {
        const auto& o=e->data.ordnance;
        if (testImpact && e->kind==YR_B_AFTER_SUPER) {
            if (o.status==YR_SIM_SAMPLED) {
                ++timingCalls[37];
                if (e->actor.registration) ++timingCalls[40];
            } else if (o.status==YR_SIM_REJECTED && o.ordinal==3) ++timingCalls[38];
            else if (o.status==YR_SIM_BAD_ARGUMENT && o.ordinal==4) ++timingCalls[39];
            return YR_B_PASS;
        }
        if (testImpact && e->kind==YR_B_AFTER_IMPACT) {
            testImpact=false;
            ++timingCalls[o.status==YR_SIM_SAMPLED ? 33 : o.status==YR_B_SW_ABSENT ? 34 :
                o.status==YR_SIM_BAD_ARGUMENT ? 35 : o.status==YR_B_SW_COST ? 36 :
                o.status==YR_B_SW_SUSPENDED ? 41 : 42];
            return YR_B_PASS;
        }
        if (e->kind==YR_B_BEFORE_HIT) {
            if (o.damage>=201 && o.damage<=207) {
                ++timingCalls[o.status==YR_SIM_SAMPLED && o.result==1 ? 31 : 32];
                return YR_B_PASS;
            }
            if (o.status==YR_SIM_SAMPLED && o.ordinal==0) ++timingCalls[29];
            if (o.status==YR_SIM_SAMPLED && o.ordinal==1) ++timingCalls[30];
            return YR_B_PASS;
        }
        if (e->kind==YR_B_AFTER_SHOT) {
            if (o.ordinal==0 && o.status==YR_SIM_SAMPLED) ++timingCalls[19];
            if (o.ordinal==1 && o.status==YR_SIM_SAMPLED && o.result==1) ++timingCalls[45];
            if (o.ordinal==2 && o.status==YR_SIM_EXPIRED) ++timingCalls[46];
            return YR_B_PASS;
        }
        if (e->kind==YR_B_AFTER_KILL || e->kind==YR_B_AFTER_HIT) {
            if (o.status==YR_SIM_SAMPLED) ++timingCalls[17];
            return YR_B_PASS;
        }
        if (o.ordinal==0 && o.status==YR_SIM_SAMPLED) ++timingCalls[9];
        if (o.ordinal==1 && o.status==YR_SIM_EXPIRED) ++timingCalls[10];
        if (o.ordinal==2 && o.status==YR_SIM_BAD_ARGUMENT) ++timingCalls[11];
        if (o.ordinal==3 && o.status==YR_SIM_SAMPLED) ++timingCalls[12];
        return YR_B_PASS;
    }
    case YR_B_ORDNANCE: {
        if (e->data.ordnance.damage==174) return YR_B_PASS;
        if (e->kind==YR_B_TRAVEL && e->data.ordnance.damage==173) {
            static YR_BPayloadV1 command;
            command={sizeof(command),YR_B_SPAWN_POINT};
            command.owner=e->owner;
            command.source=e->actor;
            command.index=ops->asset(e->owner.generation,YR_TYPE_WEAPON,"B_SECONDARY",-1);
            command.position=e->position;
            command.destination=e->data.ordnance.destination;
            command.vx=10.;
            r->actions=&command; r->count=1;
            return YR_B_STOP;
        }
        if (e->kind!=YR_B_IMPACT) break;
#ifdef YR_B_PROBE_REFS
        if (linkOps && refs && e->instance>0) {
            YR_ObjectRefV1 ref{},other{};
            int factor=-1;
            if (refs->find(YR_REF_BULLET,e->instance,&ref)!=1) ++timingCalls[174];
            else if (linkOps->projectile_link(&ref,&other,&factor)==1) {
                ++timingCalls[172];
                timingCalls[173]=factor;
            }
        }
#endif
        YR_BSurfaceV1 ground{sizeof(ground)};
        stats.calls[PROBE_SURFACE]=ops->surface(e->owner.generation,e->position,&ground) &&
            !ops->surface(e->owner.generation+1,e->position,&ground);
        static YR_BPayloadV1 rows[2];
        rows[0]={sizeof(rows[0]),YR_B_DIRECT};
        rows[0].index=-1;
        rows[1]={sizeof(rows[1]),YR_B_SPLASH};
        rows[1].index=-1;
        r->actions=rows;
        r->count=2;
        return YR_B_STOP;
    }
    case YR_B_RECEIPT:
        if (e->kind==YR_B_TRAVEL)
            stats.calls[PROBE_RESULT]=e->data.ordnance.status==YR_SIM_SAMPLED ? e->data.ordnance.result : e->data.ordnance.status;
        if (e->data.ordnance.status==YR_SIM_BAD_ARGUMENT &&
            unsigned(e->data.ordnance.ordinal)==stats.calls[PROBE_REJECTED]) ++stats.calls[PROBE_REJECTED];
        break;
    case YR_B_COLLISION: r->value=YR_B_REMOVE; return YR_B_STOP;
    case YR_B_CAMPAIGN:
        if (e->kind==1) {
            if (e->instance==3 && e->data.campaign.set_key) e->data.campaign.set_key("B_TITLE");
            r->value=e->instance<3 ? 21+e->instance : 0;
        } else r->value=e->kind==2 ? e->data.campaign.retry : 2;
        return YR_B_SET;
    case YR_B_BRIEFING: r->value=1; r->dx=41; r->dy=-10; return YR_B_STOP;
    case YR_B_RADAR_ORIGIN:
        if (e->position.y!=140 || e->position.x!=172) return YR_B_PASS;
        r->value=e->type_index==3 ? 31 : e->type_index==4 ? 33 : e->original-(e->kind ? 2 : 3);
        return YR_B_SET;
    case YR_B_KEY_RESULT: {
        const auto& input=e->data.input;
        if (!input.at || !input.describe || input.selection) return YR_B_PASS;
        YR_BSelectionV1 row{};
        YR_BSelectionInfoV1 info{sizeof(info)};
        if (input.count==1 && input.at(0,&row) && !input.at(1,&row) &&
            input.describe(&row.object,0,&info) && info.ordinal==-1 && info.selected) {
            ++stats.calls[e->original ? PROBE_KEY_COMMIT : PROBE_KEY_REJECT];
        }
        if (e->original && !input.count && !input.at(0,&row)) {
            if (e->kind==YR_B_HOLD_KEY && input.key==94 && input.modifiers==8)
                ++stats.calls[PROBE_HOLD_COMMIT];
            else ++stats.calls[PROBE_KEY_EMPTY];
        }
        return YR_B_STOP;
    }
    case YR_B_KEY_RELEASE:
        if (e->data.input.key==94 && e->data.input.modifiers==8 && e->kind==1 &&
            !e->data.input.count && !e->data.input.next_owned) ++stats.calls[PROBE_KEY_CANCEL];
        return YR_B_PASS;
    case YR_B_KEY:
        if (e->data.input.key==94) {
            r->value=YR_B_HOLD_KEY;
            return YR_B_STOP;
        }
        if (e->data.input.key>=88 && e->data.input.key<=93) {
            const auto& in=e->data.input;
            if (e->type_index<int32_t(sizeof(in)) || !in.traits || !in.next_owned || !in.harvesting)
                return YR_B_PASS;
            uint64_t cursor=0;
            YR_BSelectionV1 row{};
            if (!in.next_owned(&cursor,&row)) return YR_B_PASS;
            static YR_TechnoRefV1 pick;
            pick=row.object;
            const int flags=in.traits(&pick);
            ++row.object.generation;
            if (flags<0 || in.traits(&row.object)!=-1 || in.traits(nullptr)!=-1) return YR_B_PASS;
            const int control=YR_B_CONTROLLED|YR_B_ON_SCREEN;
            switch (in.key) {
            case 88: // actual dock inventory, not the mission alone
                if (!(flags&YR_B_DEFAULT_HARVESTER) || in.harvesting(&pick)!=1) return YR_B_PASS;
                break;
            case 89:
                if (!(flags&YR_B_DEFAULT_HARVESTER) || in.harvesting(&pick)!=0) return YR_B_PASS;
                break;
            case 90:
                if ((flags&(control|YR_B_PERMANENT))!=control) return YR_B_PASS;
                r->value=YR_B_SELECT_GROUP;
                r->selection=&pick;
                r->count=1;
                return YR_B_STOP;
            case 91:
                if ((flags&(control|YR_B_PERMANENT))!=(control|YR_B_PERMANENT)) return YR_B_PASS;
                break;
            case 92:
                if ((flags&control)!=YR_B_CONTROLLED) return YR_B_PASS;
                break;
            case 93:
                if (flags&YR_B_CONTROLLED) return YR_B_PASS;
                break;
            }
            r->value=YR_B_REPLACE; // consume without editing the selection
            return YR_B_STOP;
        }
        if (e->data.input.key>=84 && e->data.input.key<=87) {
            const auto& in=e->data.input;
            if (e->type_index<int32_t(sizeof(in)) || !in.next_owned || !in.harvesting) return YR_B_PASS;
            uint64_t cursor=0;
            YR_BSelectionV1 row{};
            static YR_TechnoRefV1 pick{};
            if (in.key==86) {
                r->value=YR_B_FOCUS_SELECTION; // missing target must fall through
                return YR_B_STOP;
            }
            if (in.key==87) {
                if (in.harvesting(&pick)!=-1) return YR_B_PASS;
                r->value=YR_B_FOCUS_SELECTION;
                r->selection=&pick;
                r->count=1;
                return YR_B_STOP;
            }
            if (!in.next_owned(&cursor,&row)) {
                if (in.key!=85 || in.next_owned(&cursor,&row) || !in.localized ||
                    in.localized(nullptr) || in.localized("NOSTR:literal") ||
                    in.localized("MSG:B_Missing")) return YR_B_PASS;
                ++stats.calls[PROBE_MISS];
                r->value=YR_B_SELECTION_MISS;
                return YR_B_STOP;
            }
            YR_BSelectionInfoV1 info{sizeof(info)};
            if (in.key!=84 || !in.describe || !in.describe(&row.object,0,&info) ||
                !info.eligible || std::strcmp(info.name,"B_UNIT") || in.harvesting(&row.object)!=0)
                return YR_B_PASS;
            pick=row.object;
            ++row.object.generation;
            if (in.harvesting(&row.object)!=-1 || in.harvesting(nullptr)!=-1 ||
                in.next_owned(&cursor,&row) || in.next_owned(&cursor,&row)) return YR_B_PASS;
            ++stats.calls[PROBE_IDLE];
            r->value=YR_B_FOCUS_SELECTION;
            r->selection=&pick;
            r->count=1;
            return YR_B_STOP;
        }
        if (e->data.input.describe && e->data.input.count) {
            auto ref=e->data.input.selection[0].object;
            YR_BSelectionInfoV1 info{sizeof(info)};
            const auto describe=e->data.input.describe;
            if (describe(&ref,1,&info) && info.ordinal>=0 && info.selected && info.cost==123 &&
                !std::strcmp(info.group,"B_GROUP") && !std::strcmp(info.name,"B_UNIT")) {
                ++ref.generation;
                if (!describe(&ref,0,&info)) ++stats.calls[PROBE_GROUP];
            }
        }
        r->value=e->data.input.key==83 ? YR_B_REMOVE_SELECTION : int(e->data.input.key==81);
        if (r->value && e->data.input.count) {
            static YR_TechnoRefV1 retained;
            retained=e->data.input.selection[e->data.input.count-1].object;
            if (e->data.input.modifiers) ++retained.generation;
            r->selection=&retained;
            r->count=1;
        }
        return YR_B_STOP;
    case YR_B_DRAW: r->value=4; return YR_B_SET;
    case YR_B_FOG: r->value=1; return YR_B_SET;
    case YR_B_DELIVERED: stats.blocked=ops->revoke(last,e->owner,e->type_index,5,1); break;
    case YR_B_SCRIPT: r->value=e->data.action.space==YR_B_SCRIPT_ID && e->data.action.number==606; return YR_B_SET;
    case YR_B_REMEMBER_RADAR: r->value=e->type_index==6 ? 0 : 1; return YR_B_SET;
    case YR_B_HOME:
        if (!e->data.flight.weapon_name || std::strcmp(e->data.flight.weapon_name,"B_SECONDARY")) return YR_B_PASS;
        r->value=1;
        return YR_B_SET;
    case YR_B_FRAGMENT:
        r->value=e->data.fragment.legal && e->data.fragment.versus!=0.0 &&
            (!e->target.registration || e->target.id!=e->data.fragment.initial.id);
        return YR_B_SET;
    case YR_B_DISPERSION:
        if (e->data.dispersion.distance!=100.f) return YR_B_PASS;
        r->value=e->data.dispersion.range==333 ? 1 : 2;
        r->count=e->data.dispersion.range==200 ? 101 : 100;
        r->dx=10;
        r->dy=e->data.dispersion.range==123 ? 8 : 20;
        return YR_B_STOP;
    case YR_B_SECONDARY:
        if (e->data.flight.damage==177) { r->value=0; return YR_B_SET; }
        if (e->kind!=YR_B_PAYLOAD_CHILD || !e->data.flight.weapon_name ||
            std::strcmp(e->data.flight.weapon_name,"B_SECONDARY")) return YR_B_PASS;
        r->value=e->owner.slot<0 ? YR_B_FX_LASER :
            YR_B_FX_LASER|YR_B_FX_BOLT|YR_B_FX_RAD|YR_B_FX_SYSTEM;
        return YR_B_SET;
    case YR_B_SIGHT_SHARE:
    case YR_B_POINTER: {
        const auto& a=e->data.audience;
        if (!a.type_name || !a.country || !a.viewer.generation ||
            std::strcmp(a.type_name,"B_UNIT")) return YR_B_PASS;
        if (e->stage==YR_B_POINTER) r->value=a.relation!=1;
        else r->value=a.relation==1 && a.viewer.id==a.subject.id;
        return YR_B_SET;
    }
    case YR_B_REVEAL_RADIUS:
        if (!e->data.scene.type_name || std::strcmp(e->data.scene.type_name,"B_SITE")) return YR_B_PASS;
        r->value=e->data.scene.resource;
        return YR_B_SET;
    case YR_B_RECRUIT_MATCH: {
        const auto& m=e->data.match;
        if (e->kind!=YR_TECHNO_UNIT || e->type_index<0 || m.requested<0 ||
            e->type_index==m.requested || !m.actual_name || !m.requested_name) return YR_B_PASS;
        r->value=!std::strcmp(m.actual_name,"B_UNIT") &&
            (!std::strcmp(m.requested_name,"B_ALIAS1") || !std::strcmp(m.requested_name,"B_ALIAS2"));
        return YR_B_SET;
    }
    case YR_B_RECRUIT_CHECK: {
        const auto& q=e->data.recruit;
        r->value=q.active && q.strength>0 && !q.sinking && q.autocreate &&
            !q.entering && !q.draining && !q.bunker && !q.locomotor;
        return YR_B_SET;
    }
    case YR_B_SCAN_INITIAL:
        if (e->data.scan.remaining==31) r->value=1;
        else if (e->data.scan.remaining==32) r->value=2;
        else return YR_B_PASS;
        return YR_B_SET;
    case YR_B_PATROL: {
        const auto& s=e->data.step;
        YR_TechnoRefV1 first{};
        if (!s.next || !s.next(s.context,&first) || first.id!=e->actor.id) return YR_B_PASS;
        r->value=s.argument==-2 ? 2 : 1;
        r->dx=s.argument==-3 ? INT32_MAX : 10;
        r->dy=10;
        return YR_B_SET;
    }
    case YR_B_SIGNED_ARMOR:
        r->value=e->data.signed_damage.amount==-4 ? 0 : 1;
        return YR_B_SET;
    case YR_B_ARMOR:
        // Let the scaled allied psychedelic hit reach native armor unchanged.
        // Every other positive value still exercises the signed override.
        if (e->original<0 || e->original==15) return YR_B_PASS;
        r->value=-4; return YR_B_SET;
    default: break;
    }
    return YR_B_PASS;
}
#include "yrpp_b2_harvest_peer.inc"
void __cdecl Tick(void*,uint64_t token,const YR_SimNoticeV1*) {
    if (pendingField.struct_size) {
        auto hit=pendingField;
        pendingField={};
        const auto generation=hit.owner.generation;
        const int x=hit.tile.x/256,y=hit.tile.y/256;
        if (ops->refresh_light(0,generation,x,y)==YR_SIM_DENIED &&
            ops->refresh_light(token,generation+1,x,y)==YR_SIM_EXPIRED &&
            ops->refresh_light(token,generation,-1,y)==YR_SIM_BAD_ARGUMENT &&
            ops->refresh_light(token,generation,x,y)==YR_SIM_SAMPLED) ++timingCalls[90];
        int32_t answer=-123;
        auto attempt=[&](YR_BFieldHitV1 probe) { return ops->field_hit(token,&probe,&answer); };
        auto shortRow=hit,wrong=hit,stale=hit,bad=hit;
        --shortRow.struct_size;
        ++wrong.expected.generation;
        ++stale.owner.generation;
        bad.damage=INT32_MIN;
        if (ops->field_hit(0,&hit,&answer)==YR_SIM_DENIED && attempt(shortRow)==YR_SIM_BAD_ARGUMENT &&
            attempt(bad)==YR_SIM_BAD_ARGUMENT && attempt(wrong)==YR_SIM_EXPIRED &&
            attempt(stale)==YR_SIM_EXPIRED && answer==-123) ++timingCalls[84];
        const auto rc=attempt(hit);
        if (rc==YR_SIM_SAMPLED && answer!=-123) ++timingCalls[85];
        if (rc==YR_SIM_EXPIRED && answer==-123) ++timingCalls[86];
        if (rc==YR_SIM_REJECTED && answer==-123) ++timingCalls[87];
        return;
    }
#ifdef YR_B_PROBE_REFS
    if (defense.issue) {
        const auto d=defense;
        defense={};
        auto use=[&](uint64_t grant,int release,YR_BHouseV1 expected) {
            return ops->intercept(grant,&d.actor,d.owner,&d.incoming,expected,release);
        };
        auto wrong=d.other; ++wrong.generation;
        if (use(0,0,d.other)==YR_SIM_DENIED && use(token,0,wrong)==YR_SIM_EXPIRED &&
            use(token,2,d.other)==YR_SIM_BAD_ARGUMENT) ++timingCalls[63];
        const int rc=use(token,0,d.other);
        if (rc==YR_SIM_SAMPLED && use(token,0,d.other)==YR_SIM_REJECTED &&
            use(token,1,d.other)==YR_SIM_SAMPLED && use(token,1,d.other)==YR_SIM_EXPIRED)
            ++timingCalls[64];
        if (rc==YR_SIM_EXPIRED) ++timingCalls[65];
        return;
    }
#endif
#include "yrpp_b2_harvest_tick.inc"
    ++stats.ticks;
    last=token;
    if (pairSample.request) {
        auto& p=pairSample;
        const auto request=p.request;
        p.request=0;
        auto call=[&](uint64_t grant,uint32_t mode,YR_BHouseV1 ownerKey) {
            return ops->override_target(grant,mode,&p.actor,ownerKey,&p.target,p.other);
        };
        YR_BActorStateV1 state{};
        state.launcher.base.struct_size=sizeof(state);
        if (ops->actor(&p.actor,-1,&state.launcher.base) &&
            state.launcher.base.struct_size==sizeof(state) && state.active &&
            state.launcher.base.owner.id==p.owner.id && !state.limbo) ++timingCalls[49];
        auto bad=p.owner;
        ++bad.id;
        if (call(0,YR_B_OVERRIDE_ATTACK,p.owner)==YR_SIM_DENIED &&
            call(token,YR_B_OVERRIDE_ATTACK,bad)==YR_SIM_EXPIRED) ++timingCalls[50];
        if (request==51) {
            const int rc=call(token,YR_B_OVERRIDE_ATTACK,p.owner);
            if (rc==YR_SIM_SAMPLED) { ++timingCalls[51]; p.held=true; }
            if (rc==YR_SIM_REJECTED) ++timingCalls[52];
        } else {
            const bool held=p.held;
            const int rc=call(token,YR_B_RELEASE_ATTACK,p.owner);
            if (held && rc==YR_SIM_SAMPLED && !p.held) ++timingCalls[53];
            if (!held && rc==YR_SIM_EXPIRED) ++timingCalls[54];
        }
        return;
    }
#ifdef YR_B_PROBE_REFS
    if (stats.restores && recipient.registration && ops->detonate) {
        YR_BMagazineV1 state{sizeof(state)};
        if (ops->magazine(token,&recipient,&state)!=YR_SIM_SAMPLED || state.target.id!=invoker.id) return;
        YR_BPayloadV1 hit{sizeof(hit),YR_B_SPLASH};
        hit.source=recipient;
        hit.owner=owner;
        hit.position=state.position;
        hit.index=ops->asset(owner.generation,YR_TYPE_WARHEAD,"B_WARHEAD",-1);
        hit.damage=174;
        const int type=ops->asset(owner.generation,YR_TYPE_BULLET,"B_PROJECTILE",-1);
        auto bad=hit;
        ++bad.owner.id;
        hit.target=invoker;
        if (ops->detonate(token,&bad,type,0)==YR_SIM_EXPIRED &&
            ops->detonate(token,&hit,type,1)==YR_SIM_BAD_ARGUMENT &&
            ops->detonate(0,&hit,type,0)==YR_SIM_DENIED &&
            ops->detonate(token,&hit,-1,0)==YR_SIM_BAD_ARGUMENT) ++stats.calls[PROBE_BLAST_BAD];
        hit.target={};
        if (ops->detonate(token,&hit,type,1)==YR_SIM_SAMPLED) ++stats.calls[PROBE_BLAST_OK];
        return;
    }
    if (stats.ticks==1 && ops->magazine && ops->set_ammo) {
        YR_BMagazineV1 clip{sizeof(clip)};
        if (ops->magazine(token,&recipient,&clip)==YR_SIM_SAMPLED && clip.rounds==3 && clip.capacity==6) {
            auto old=clip;
            ++old.owner.id;
            if (ops->set_ammo(token,&old,0,0)==YR_SIM_EXPIRED &&
                ops->set_ammo(0,&clip,0,0)==YR_SIM_DENIED &&
                ops->set_ammo(token,&clip,clip.capacity+1,0)==YR_SIM_BAD_ARGUMENT &&
                ops->set_ammo(token,&clip,clip.rounds,0)==YR_SIM_REJECTED &&
                ops->set_ammo(token,&clip,1,YR_B_START_RELOAD)==YR_SIM_BAD_ARGUMENT &&
                ops->set_ammo(token,&clip,0,4)==YR_SIM_BAD_ARGUMENT) ++stats.calls[PROBE_AMMO_REJECT];
            if (ops->set_ammo(token,&clip,0,YR_B_START_RELOAD|YR_B_RESET_REARM)==YR_SIM_SAMPLED)
                ++stats.calls[PROBE_AMMO];
            if (ops->set_ammo(token,&clip,0,YR_B_START_RELOAD)==YR_SIM_EXPIRED &&
                ops->magazine(token,&recipient,&clip)==YR_SIM_SAMPLED &&
                !clip.rounds && clip.reload==12 && !clip.rearm) ++stats.calls[PROBE_AMMO_EXPIRED];
        }
    }
    if (shot.registration) {
        YR_BTacticsV1 snapshot{sizeof(snapshot)};
        if (ops->tactics(&invoker,&recipient,0,-1,&snapshot) && snapshot.unit_id==invoker.id &&
            snapshot.opponent_id==recipient.id && snapshot.team==-1 && snapshot.owner.id!=owner.id) {
            ++stats.calls[PROBE_SNAPSHOT];
            auto old=snapshot;
            --old.tick;
            if (ops->direct(0,YR_B_STAND_DOWN,&invoker,&snapshot,nullptr,nullptr)==YR_SIM_DENIED &&
                ops->direct(token,YR_B_STAND_DOWN,&invoker,&old,nullptr,nullptr)==YR_SIM_EXPIRED)
                ++stats.calls[PROBE_DIRECT_DENIED];
            if (ops->direct(token,YR_B_STAND_DOWN,&invoker,&snapshot,nullptr,nullptr)>0 &&
                ops->direct(token,YR_B_STAND_DOWN,&invoker,&snapshot,nullptr,nullptr)==YR_SIM_EXPIRED)
                ++stats.calls[PROBE_DIRECT];
        }
        const char* name="B_ACTIVE";
        YR_BLayerFilterV1 pred{sizeof(pred),YR_B_ORIGIN_HOUSE,-1,-1,-1,owner.generation};
        int32_t changed=0;
        bool filters=ops->detach_from(token,&recipient,&pred,YR_EFFECT_TYPE,&name,1,&changed)==1 && changed==0;
        ++pred.generation;
        filters=filters && ops->detach_from(token,&recipient,&pred,YR_EFFECT_TYPE,&name,1,&changed)==YR_SIM_EXPIRED;
        YR_EffectItemV1 item{name,8,0,-1,-1,0};
        const YR_BOriginV1 houseSource{sizeof(houseSource),YR_B_ORIGIN_HOUSE,nullptr,{},owner};
        const YR_BHouseV1 nobody{-1,-1,owner.generation};
        --pred.generation;
        pred.house_id=0;
        pred.origin_id=owner.id;
        filters=filters && ops->attach_from(token,&recipient,nobody,nullptr,&houseSource,0,&item,1,&changed)==1 &&
            changed==1 && ops->detach_from(token,&recipient,&pred,YR_EFFECT_TYPE,&name,1,&changed)==1 && changed==1;
        auto bad=shot;
        ++bad.generation;
        YR_BEventV1 e{sizeof(e)};
        YR_BPointV1 end{};
        const bool passed=filters && ops->projectile(&shot,&e) && e.owner.id==owner.id &&
            ops->endpoint(nullptr,&shot,-1,&end) && end.x==e.position.x &&
            !ops->endpoint(nullptr,&bad,-1,&end) && !ops->endpoint(&recipient,&shot,-1,&end) &&
            ops->set_firer_owner(0,&shot,nullptr)==YR_SIM_DENIED &&
            ops->set_firer_owner(token,&bad,&owner)==YR_SIM_EXPIRED &&
            ops->set_firer_owner(token,&shot,&owner)==1 &&
            ops->set_firer_owner(token,&shot,nullptr)==1 &&
            ops->projectile(&shot,&e) && e.owner.slot==-1 && e.actor.registration;
        if (!passed) ops->set_firer_owner(token,&shot,&owner);
        shot={};
        return;
    }
    if (stats.calls[PROBE_DIRECT] && !stats.calls[PROBE_RESTORE]) {
        static int32_t priorScript=-1;
        YR_BResponderV1 row{{{sizeof(row)}}};
        auto& s=row.detail.base;
        if (!ops->tactics(&invoker,&recipient,0,-1,&s) || s.struct_size!=sizeof(row) ||
            s.team<=0 || s.script<=0 || row.detail.script_type<0 || row.action!=0 ||
            row.argument!=4 || (row.team_flags&YR_B_TEAM_REFORM) ||
            row.first_member.id!=invoker.id || row.next_member.registration) return;
        if (!stats.calls[PROBE_FOCUS]) {
            priorScript=s.script;
            if (ops->direct(token,YR_B_REDIRECT,&invoker,&s,&recipient,nullptr)>0 &&
                ops->direct(token,YR_B_REDIRECT,&invoker,&s,&recipient,nullptr)==YR_SIM_EXPIRED)
                ++stats.calls[PROBE_FOCUS];
        } else {
            auto stale=s;
            stale.script=priorScript;
            if (ops->direct(token,YR_B_RESTORE_FOCUS,&invoker,&stale,nullptr,nullptr)==YR_SIM_EXPIRED)
                ++stats.calls[PROBE_SWITCH];
            if (s.focus_id==recipient.id && s.mission_target_id==recipient.id &&
                ops->direct(token,YR_B_RESTORE_FOCUS,&invoker,&s,nullptr,nullptr)>0)
                ++stats.calls[PROBE_RESTORE];
        }
        return;
    }
#endif
    if (attachment>0) {
        stats.bomb=ops->detonate_attached(token,&recipient,attachment);
        stats.second=ops->detonate_attached(token,&recipient,attachment);
        attachment=-1;
    }
    YR_BActorV1 facts{sizeof(facts)};
    stats.calls[PROBE_ACTOR]=ops->actor(&recipient,-1,&facts) && facts.owner.id==owner.id &&
        facts.strength==100 && !facts.driver_killed;
    auto stale=recipient;
    ++stale.generation;
    stats.calls[PROBE_EXPIRED]=!ops->actor(&stale,-1,&facts);
    if (building>=0) {
        YR_BProductionV1 req{sizeof(req),YR_B_AI_QUERY,owner,YR_TECHNO_BUILDING,building};
        YR_BProductionStateV1 state{sizeof(state)};
        YR_BFactoryV1 factory{sizeof(factory)};
        stats.calls[PROBE_QUERY]=ops->production(0,&req,&state)==1 && !state.current_id &&
            ops->factory(&req,nullptr,YR_B_SHARED,-1,0,&factory)==1 && !factory.current_id &&
            ops->factory(&req,nullptr,YR_B_SHARED,0,0,&factory)==YR_SIM_BAD_ARGUMENT &&
            ops->factory(&req,&recipient,YR_B_MAIN,-1,0,&factory)==YR_SIM_EXPIRED;
        --state.struct_size;
        stats.calls[PROBE_PREFIX]=ops->production(0,&req,&state)==YR_SIM_BAD_ARGUMENT;
        ++state.struct_size;
        req.action=YR_B_AI_START;
        stats.calls[PROBE_PERMISSION]=ops->production(0,&req,&state)==YR_SIM_DENIED;
        auto bad=owner;
        ++bad.generation;
        stats.expired=ops->deliver(token,bad,building,5);
        stats.delivery=ops->deliver(token,owner,building,5);
        stats.removed=ops->revoke(token,owner,building,5,1);
        building=-1;
    }
    int32_t n=0;
    YR_EffectItemV1 invalid{"",0,0,0,0,0};
    stats.malformed=ops->attach(token,&recipient,owner,nullptr,nullptr,1,0,&invalid,1,&n);
    YR_EffectItemV1 items[]={{"B_ACTIVE",40,3,-1,-1,0},{"UNDEFINED",1,0,-1,-1,0},
                              {"B_DELAYED",40,3,-1,-1,1}};
    stats.strict=ops->attach(token,&recipient,owner,&invoker,&recipient,1,0,items,2,&n);
    stats.skip=ops->attach(token,&recipient,owner,&invoker,&recipient,0,1,items,2,&stats.applied);
    const YR_BOriginV1 origin{sizeof(origin),YR_B_ORIGIN_TECHNO,nullptr,recipient};
    stats.delayed=ops->attach_from(token,&recipient,owner,&invoker,&origin,YR_B_DELAY,items+2,1,&n);
    YR_BLayerV1 layer{sizeof(layer)};
    stats.calls[PROBE_LAYER]=ops->effect_layer(&recipient,1,&layer) && layer.count==2 &&
        layer.source_kind==YR_B_ORIGIN_TECHNO && layer.origin_id==recipient.id &&
        layer.invoker_id==invoker.id && layer.house_id==owner.id && !std::strcmp(layer.name,"B_DELAYED") &&
        !ops->effect_layer(&recipient,2,&layer);
}
int32_t __cdecl Save(void*,uint8_t* p,uint32_t size) {
    if (!p || size!=sizeof(SavedProbe)) return 0;
    SavedProbe saved{flight,{}};
    if (partial.registration) {
        if (!modules->persist || !modules->persist(&partial,&saved.partial)) return 0;
        saved.partialTime=partialTime;
    }
    if (charging.registration) {
        if (!modules->persist || !modules->persist(&charging,&saved.charger)) return 0;
        saved.firedAt=firedAt;
    }
    if (shieldActor.registration) {
        if (!modules->persist || !modules->persist(&shieldActor,&saved.shield)) return 0;
        strcpy_s(saved.shieldName,shieldName);
    }
    if (pending.registration && (!modules->persist || !modules->persist(&pending,&saved.site))) return 0;
    std::memcpy(p,&saved,size);
    return 1;
}
int32_t __cdecl Validate(void*,const uint8_t* p,uint32_t n) {
    if (!p || n!=sizeof(SavedProbe)) return 0;
    SavedProbe saved{};
    std::memcpy(&saved,p,n);
    if (!std::memchr(saved.shieldName,0,sizeof(saved.shieldName)) || saved.shield.id<0 ||
        (saved.shield.id ? saved.shield.kind!=YR_TECHNO_UNIT : saved.shield.kind || saved.shieldName[0]) ||
        (saved.shieldName[0] && std::strcmp(saved.shieldName,"B_SAVED_GUARD"))) return 0;
    if (saved.partial.id<0 || (saved.partial.id ? saved.partial.kind!=YR_TECHNO_BUILDING :
        saved.partial.kind!=0 || saved.partialTime!=0)) return 0;
    if (saved.charger.id<0 || (saved.charger.id ? saved.charger.kind!=YR_TECHNO_BUILDING :
        saved.charger.kind!=0 || saved.firedAt!=0)) return 0;
    return saved.site.id>0 ? saved.site.kind==YR_TECHNO_BUILDING : !saved.site.id && !saved.site.kind;
}
int32_t __cdecl Restore(void* ctx,const uint8_t* p,uint32_t n,YR_RebindActorV1 bind) {
    if (!Validate(ctx,p,n)) return 0;
    SavedProbe saved{};
    std::memcpy(&saved,p,n);
    YR_TechnoRefV1 restored{};
    if (saved.site.id && (!bind || !bind(saved.site,&restored))) return 0;
    YR_TechnoRefV1 active{};
    if (saved.charger.id && (!bind || !bind(saved.charger,&active))) return 0;
    YR_TechnoRefV1 rebound{};
    if (saved.partial.id && (!bind || !bind(saved.partial,&rebound))) return 0;
    YR_TechnoRefV1 guard{};
    if (saved.shield.id && (!bind || !bind(saved.shield,&guard))) return 0;
    Mount(&guard,saved.shieldName);
    shieldRestored=guard.registration!=0;
    partial=rebound;
    partialTime=saved.partialTime;
    partialOwner={};
    charging=active;
    firedAt=saved.firedAt;
    pending=restored;
    if (pending.registration) ++pulse.rebound;
    flight=saved.flight;
    ++stats.restores;
    return 1;
}
void __cdecl Clear(void*) {
    Mount(nullptr,nullptr);
    pendingField={};
    fallingCandidate=fallingScanner={};
    pairSample={}; sampleBody={}; sampleTick=0;
    charging={}; firedAt=0; partial={}; partialOwner={}; partialTime=0;
    pending={};
    blocked=selection=0;
    ++stats.clears;
    flight=0; dependency=deliveryType=attachment=building=-1; owner={}; recipient={}; last=0;
}
int32_t __cdecl Start(const YR_ExtensionHostV1*,void** state) { *state=&stats; return 0; }
void __cdecl Stop(void*) {}
// Named definitions from the independent provider. All staging, source
// tracking, timing and lifecycle decisions run inside the real native engine.
bool bound;
void __cdecl Reset() { bound=false; }
void __cdecl Begin(const YR_SidebarConfigV2*,YR_AttachHasV1,YR_ListEntriesV1) { bound=true; }
void __cdecl Bind(const YR_SidebarConfigV2*,YR_AttachHasV1,const char*,uint32_t) {}
const YR_AttachRuleV1* __cdecl RuleFor(const char* name) {
    static const YR_AttachRuleV1 normal{sizeof(normal),"B_ACTIVE",40,1,0,0,0,0,1.,1.,1.,1.,1.};
    static const YR_AttachRuleV1 delayed{sizeof(delayed),"B_DELAYED",40,1,0,0,0,0,1.,1.,1.,1.,1.};
    static const YR_AttachRuleV1 next=[] {
        auto rule=normal;
        rule.name="B_NEXT";
        rule.cumulative=1;
        rule.limit=3;
        return rule;
    }();
    static const YR_AttachRuleV1 rider=[] {
        auto rule=normal;
        rule.name="B_RIDE";
        rule.powered=1;
        rule.firepower=1.25;
        return rule;
    }();
    static const YR_AttachRuleV1 watch=[] {
        auto rule=normal;
        rule.name="B_WATCH";
        rule.discard=YR_B_WATCH_LAYER;
        return rule;
    }();
    static const auto deny=[] {auto r=normal;r.name="B1_REJECT";return r;}();
    static const auto gain=[] {auto r=normal;r.name="B1_GAIN";r.speed=1.5;r.limit=3;r.cumulative=1;return r;}();
    if (!std::strcmp(name,deny.name)) return &deny;
    if (!std::strcmp(name,gain.name)) return &gain;
    if (!std::strcmp(name,watch.name)) return &watch;
    if (!std::strcmp(name,rider.name)) return &rider;
    if (!std::strcmp(name,next.name)) return &next;
    return !std::strcmp(name,normal.name) ? &normal : !std::strcmp(name,delayed.name) ? &delayed : nullptr;
}
const YR_AttachBindingV1* __cdecl Binding(const char* name,uint32_t kind) {
    static const YR_AttachItemV1 item{"B_RIDE",-1,0,-1,-1};
    static const YR_AttachBindingV1 data{sizeof(data),{},{},{&item,1}};
    return kind==YR_AE_UNIT && !std::strcmp(name,"B_RIDER") ? &data : nullptr;
}
uint32_t __cdecl Enabled() { return bound; }
#ifdef YR_B_PROBE_REFS
#include "yrpp_b1_plan_peer.inc"
#include "yrpp_b1_effect_peer.inc"
#endif
int32_t __cdecl Publish(void*,const YR_ServicesV1* s) {
    static const BattleProbe probe{sizeof(probe),Read,Pulse,[](){return crumbleSounds;},[](){return landSiteCalls;},Timing,HarvestProbe,Mount};
    if (!s || s->struct_size<sizeof(*s) || s->abi_version!=1 || !s->publish) return 1;
    static const YR_AttachDecisionsV1 rules{{{sizeof(rules),Reset,Begin,Bind,RuleFor,Binding,Enabled},
        [](const char* name,int count,int,int,int,int) {
            if (!std::strcmp(name,"B1_GAIN") && count) return 2;
            if (!std::strcmp(name,"B1_REJECT")) return 0;
            return 1;
        },
        [](const char* name,double,double) {
            if (std::strcmp(name,"B1_GAIN")) return -1.;
            ++timingCalls[155];
            return 2.5;
        }},
        [](const YR_AttachCandidateV1* v)->int32_t {
            if (selection!=6001 || !v || v->struct_size<sizeof(YR_AttachTimingV1) ||
                std::strcmp(v->effect,"B1_GAIN")) return -1;
            if (reinterpret_cast<const YR_AttachTimingV1*>(v)->pending!=0) return 0;
            if (v->binding || v->item || v->limit!=3 || v->count!=v->eligible_count) return 0;
            if (v->duration==41) return !v->count && !v->remaining ? 1 : 0;
            if (v->duration==22) return v->count==1 && !v->source_count && !v->same_source && v->remaining==41 ? 1 : 0;
            if (v->duration==36) return v->count==2 && v->source_count==1 && v->same_source && v->remaining==22 ? 3 : 0;
            if (v->duration==9) return 2;
            if (v->duration==10) throw 1;
            return blocked;
        }};
#ifdef YR_B_PROBE_REFS
    char prefix[32]{};
    size_t required{};
    if (getenv_s(&required,prefix,sizeof(prefix),"YR_B1_TEST_PREFIX")) return 1;
    const bool registered=!std::strcmp(prefix,"registered");
    const bool advertised=!std::strcmp(prefix,"advertised");
    static YR_ProgressBarsV1 progress{{sizeof(progress),[](const YR_SidebarConfigV2*,YR_FactoryStyleV1*){}},
        [](const YR_SidebarConfigV2*,int32_t kind,YR_FactoryStyleV1* out) {
            if (selection==6128 && kind==YR_PROGRESS_UNIT_FORCE) throw 1;
            out->enabled=1;
            out->visibility=1;
            out->frame=kind;
            if (selection==6128 && kind==YR_PROGRESS_UNIT_IRON) std::memset(out->shape,'x',sizeof(out->shape));
        }};
    progress.base.struct_size=advertised ? sizeof(progress.base) : sizeof(progress);
    if (s->publish(s->context,YR_FACTORY_BARS_SERVICE,1,&progress,
                   registered ? sizeof(progress.base) : sizeof(progress))) return 1;
    static YR_ObservationStepV1 obsTable{observations,
        [](const char*,uint32_t age,int base,int,uint32_t,uint32_t prior,int done,
           int* height,uint32_t* phase,int* pulse)->int32_t {
            if (done) {
                if (age==3 && prior==2048) ++timingCalls[157];
                *pulse=0;
                return 1;
            }
            if (!age) return 0;
            if (age==1 && prior==1024) ++timingCalls[156];
            *height=base+88;
            *phase=2048;
            *pulse=0;
            return 1;
        }};
    static auto typeTable=typePlans;
    static auto attachTable=rules;
    obsTable.base.base.base.struct_size=advertised ? sizeof(YR_ObservationCycleV1) : sizeof(obsTable);
    typeTable.base.base.struct_size=advertised ? sizeof(PhobosTypeRulesV1) : sizeof(typeTable);
    attachTable.base.base.struct_size=advertised ? sizeof(YR_AttachEffectV1) : sizeof(attachTable);
    if (s->publish(s->context,YR_OBSERVATION_POLICY_SERVICE,1,&obsTable,
            registered ? sizeof(YR_ObservationCycleV1) : sizeof(obsTable))) return 1;
    if (s->publish(s->context,PH_TECHNO_POLICY_SERVICE,1,&typeTable,
            registered ? sizeof(PhobosTypeRulesV1) : sizeof(typeTable))) return 1;
    static const PH_ShieldBreakPlansV1 shield{{{{
        {sizeof(shield),[](const YR_SidebarConfigV2* c,YR_ListEntriesV1)->int32_t { return c!=nullptr; },
        [](const YR_SidebarConfigV2*,const char* id,YR_ShieldRuleV1* out)->int32_t {
            if (!std::strcmp(id,"B_SOURCE_GUARD")) {
                *out={"B_SAVED_GUARD",160,120,4,12,60,10,1000};
                return 1;
            }
            if (!std::strcmp(id,"B_SOURCE_REPLACE")) {
                *out={"B_REPLACED",60,40,1,4,30,12,1000};
                return 1;
            }
            if (std::strcmp(id,"B_RECEIVER") && std::strcmp(id,"B_KEEP_ARMOR")) return 0;
            *out={"B_SHIELD",100,100,1,5,50,10,1000};
            return 1;
        }},
        [](const YR_SidebarConfigV2*,const char* name,PH_BindDefenseV1* out,uint32_t size)->int32_t {
            if (size<sizeof(*out) || std::strcmp(name,"B_SHIELD")) return 0;
            *out={};
            out->present=32|8|16;
            out->inherit_armor_from_techno=out->powered=1;
            strcpy_s(out->armor,"heavy");
            strcpy_s(out->inherit_from,"b_donor");
            return 1;
        }},
        [](const YR_SidebarConfigV2*,const char* name,int* key) {
            *key=!std::strcmp(name,"B1_PIERCE") ? 1 : !std::strcmp(name,"B1_BREAK") || !std::strcmp(name,"B_BAD_BREAK") ? 2 : 0;
            return int(*key!=0);
        },
        [](int key,const char* shieldName) { return !std::strcmp(shieldName,"B_SHIELD") ? key : 0; }},
        [](const char* name,const char* carrier,int current) {
            return current==1 && !std::strcmp(name,"B_SHIELD") && !std::strcmp(carrier,"B_RECEIVER") ? 0 : 9;
        }},
        [](int stage,const char* wh,const char* name,PH_ShieldBreakV1* out,uint32_t bytes) {
            if (!wh || (std::strcmp(wh,"B1_BREAK") && std::strcmp(wh,"B_BAD_BREAK"))) return 0;
            if (stage==PH_SHIELD_PROBE) return int(!name && !out && !bytes);
            if (!name || std::strcmp(name,"B_SHIELD") || !out || bytes!=sizeof(*out)) return -1;
            ++timingCalls[stage==PH_SHIELD_DETONATE ? 165 : 166];
            if (!std::strcmp(wh,"B_BAD_BREAK")) std::memset(out->weapon,'!',sizeof(out->weapon));
            else strcpy_s(out->weapon,"B_FEEDBACK");
            return 1;
        }};
    static auto shieldTable=shield;
    shieldTable.base.base.base.base.struct_size=advertised ? sizeof(PhobosShieldRulesV1) : sizeof(shieldTable);
    if (!std::strncmp(prefix,"shield-",7)) {
        static PH_ShieldFullV1 partial{};
        partial.base.base.base.base=shield;
        partial.base.base.base.base.base.base.base.base.struct_size=sizeof(partial);
        if (std::strcmp(prefix,"shield-type")) partial.type=[](const YR_SidebarConfigV2*,const char*,PH_ShieldTypeV1* v) {
            v->rule={"B_SHIELD",100,37,1,5,50,10,1000};
            return 1;
        };
        if (std::strcmp(prefix,"shield-effects")) partial.effects=[](const YR_SidebarConfigV2*,const char*,PH_ShieldEffectsV1* v) {
            v->cookie=v->detonate=1;
            v->heal.duration=60;
            return 1;
        };
        if (std::strcmp(prefix,"shield-matches")) partial.matches=[](int32_t,const char*) {return int(PH_SHIELD_MATCH_HEAL);};
        if (s->publish(s->context,YR_SHIELD_POLICY_SERVICE,1,&partial,sizeof(partial))) return 1;
    } else if (s->publish(s->context,YR_SHIELD_POLICY_SERVICE,1,&shieldTable,
            registered ? sizeof(PhobosShieldRulesV1) : sizeof(shieldTable))) return 1;
    static const YR_QueuePolicyV1 queue{sizeof(queue),
        [](const YR_SidebarConfigV2* cfg)->int32_t { return cfg!=nullptr; }};
    if (s->publish(s->context,YR_QUEUE_POLICY_SERVICE,1,&queue,sizeof(queue))) return 1;
    static const YR_ProjectileRulesV1 projectile{sizeof(projectile),1,nullptr,
        [](const YR_RuleSourceV1* src,YR_ProjectilePayloadDataV1* out,uint32_t n)->int32_t {
            if (!src || src->struct_size<sizeof(*src) || !src->section ||
                std::strcmp(src->section,"B_AA_ONLY") || !out || n<sizeof(*out)) return 0;
            *out={YR_PAYLOAD_AA_ONLY};
            return 1;
        }};
    if (s->publish(s->context,YR_PROJECTILE_RULES_SERVICE,1,&projectile,sizeof(projectile))) return 1;
    static const YR_WorldRulesV1 world{sizeof(world),1,
        [](const YR_RuleSourceV1* src,YR_ScenarioRulesDataV1* out,uint32_t n)->int32_t {
            if (!src || src->struct_size<sizeof(*src) || !src->config || !out || n<128) return 0;
            YR_ScenarioRulesDataV1 v{};
            v.present=YR_SCENARIO_KEEP_BUILDINGS;
            if (n>=132) { v.present|=YR_SCENARIO_KEEP_DEFENSES; v.keep_defenses=1; }
            if (n>=136) { v.present|=YR_SCENARIO_KEEP_INFANTRY; v.keep_infantry=1; }
            if (n>=140) { v.present|=YR_SCENARIO_KEEP_UNITS; v.keep_units=1; }
            if (n>=144) { v.present|=YR_SCENARIO_KEEP_AIRCRAFT; v.keep_aircraft=2; }
            std::memcpy(out,&v,n>=144 ? 144 : n&~3u);
            return 1;
        },nullptr,nullptr};
    if (s->publish(s->context,YR_WORLD_RULES_SERVICE,1,&world,sizeof(world))) return 1;
#include "yrpp_b2_p5_peer.inc"
#else
    const auto& attachTable=rules;
    constexpr bool registered=false;
#endif
    return s->publish(s->context,"test.battle.results",1,&probe,sizeof(probe)) ||
        s->publish(s->context,YR_ATTACH_EFFECT_SERVICE,1,&attachTable,
            registered ? sizeof(YR_AttachEffectV1) : sizeof(attachTable));
}
int32_t __cdecl Connect(void*,const YR_ServicesV1* s) {
    if (!s || s->struct_size<sizeof(*s) || s->abi_version!=1 || !s->find) return 1;
    events=static_cast<const YR_BEventsV1*>(s->find(s->context,YR_B_EVENTS_SERVICE,1,sizeof(*events)));
    ops=static_cast<const YR_BOperationsV1*>(s->find(s->context,YR_B_OPERATIONS_SERVICE,1,offsetof(YR_BOperationsV1,projectile_link)));
    constexpr auto linkSize=offsetof(YR_BOperationsV1,projectile_link)+sizeof(ops->projectile_link);
    linkOps=static_cast<const YR_BOperationsV1*>(s->find(s->context,YR_B_OPERATIONS_SERVICE,1,linkSize));
    if (linkOps && (linkOps->struct_size<linkSize || !linkOps->projectile_link)) linkOps=nullptr;
    modules=static_cast<const YR_ModulesV1*>(s->find(s->context,YR_MODULES_SERVICE,1,sizeof(*modules)));
    if (!events || events->struct_size<sizeof(*events) || !events->subscribe || !events->unsubscribe ||
        !ops || ops->struct_size<offsetof(YR_BOperationsV1,projectile_link) || !ops->shield || !ops->step || !ops->field_hit || !ops->air_sample || !ops->refresh_light || !ops->intercept || !ops->members || !ops->override_target || !ops->actor || !ops->asset || !ops->deliver || !ops->revoke || !ops->attach ||
        !ops->factory || !ops->bomb || !ops->shorten_fuse || !ops->surface || !ops->actor || !ops->production || !ops->effect_layer || !ops->attach_from ||
        !ops->detonate_attached || !ops->prerequisite || !ops->harvest_cell || !modules || modules->struct_size<sizeof(*modules) || !modules->subscribe) return 1;
#ifdef YR_B_PROBE_REFS
    refs=static_cast<const YR_ReferencesV1*>(s->find(s->context,YR_REFERENCES_SERVICE,1,sizeof(*refs)));
    if (!ops->caption || !ops->tactics || !ops->direct || !ops->target_facts || !ops->parent || !ops->grid || !ops->endpoint || !ops->detach_from || !ops->projectile || !ops->set_firer_owner || !refs || refs->struct_size<sizeof(*refs) ||
        !refs->track || !refs->find || !refs->track((1u<<(YR_REF_BULLET-1))|(1u<<(YR_REF_ANIM-1)))) return 1;
#endif
    YR_SimModuleV1 module{sizeof(module),2,9701,9704,0,sizeof(SavedProbe),nullptr,Tick,Save,Validate,Restore,Clear};
    constexpr auto lossSize=offsetof(YR_ActionsV1,loss_rules)+sizeof(actions->loss_rules);
    actions=static_cast<const YR_ActionsV1*>(s->find(s->context,YR_ACTIONS_SERVICE,1,lossSize));
    if (actions && actions->struct_size>=lossSize && actions->loss_rules) module.configure=ConfigureLoss;
    else actions=nullptr;
    constexpr auto dockSize=offsetof(YR_ActionsV1,reserve_dock)+sizeof(docks->reserve_dock);
    docks=static_cast<const YR_ActionsV1*>(s->find(s->context,YR_ACTIONS_SERVICE,1,dockSize));
    if (docks && docks->struct_size>=dockSize && docks->reserve_dock) module.configure=ConfigureLoss;
    else docks=nullptr;
    if (!modules->subscribe(&module)) return 1;
#ifdef YR_B_PROBE_REFS
    if (actions && actions->struct_size>=sizeof(YR_RetirementActionsV1)) {
        const auto watch=reinterpret_cast<const YR_RetirementActionsV1*>(actions)->watch_retirement;
        const YR_RetiredV1 retired=[](void*,int32_t id) { ++timingCalls[170]; timingCalls[171]=id; };
        if (!watch || watch(module.key,nullptr) || !watch(module.key,retired) || watch(module.key,retired)) return 1;
    }
#endif
#ifdef YR_B_PROBE_REFS
    if (!actions || actions->struct_size<offsetof(YR_ActionsV1,parameters)+sizeof(actions->parameters) ||
        !actions->parameters || !actions->parameters(module.key,1u<<(YR_PARAM_KEEP_WARP_CELLS-1),
        [](void*,const YR_ParameterV1* q,int32_t* value)->int32_t {
            if (!q || q->struct_size<sizeof(*q) || q->parameter!=YR_PARAM_KEEP_WARP_CELLS || !value) return 0;
            *value=2;
            return 1;
        })) return 1;
#endif
    // Test all service stages, once per DLL connection.
    for (unsigned i=1;i<YR_B_LIMIT;++i) {
        if (i==YR_B_MARKER)
            handles[i]=events->subscribe(YR_B_MARKER_WITH_DETAILS,0,9701,Receive,nullptr);
        else if (i==YR_B_CELL_PULSE)
            handles[i]=events->subscribe(YR_B_CELL_PULSE_DIRECT,0,9701,Receive,nullptr);
        if (!handles[i])
            handles[i]=events->subscribe(i,0,9701,Receive,nullptr);
        if (!handles[i]) return 1;
        if (i==YR_B_RULE_LAYER) {
            constexpr auto size=offsetof(YR_BOperationsV1,set_layer)+sizeof(ops->set_layer);
            const auto* config=static_cast<const YR_BOperationsV1*>(s->find(s->context,YR_B_OPERATIONS_SERVICE,1,size));
            if (config && config->struct_size>=size && config->set_layer) {
                auto declare=config->set_layer;
                if (declare(handles[YR_B_UNIT_RULE],1,0) || declare(handles[i],0,0) ||
                    declare(handles[i],1,8) || declare(handles[i],2,-1) || declare(handles[i],4,4) ||
                    !declare(handles[i],1,6) || declare(handles[i],1,7) || !declare(handles[i],2,0) ||
                    !declare(handles[i],3,-3) || !declare(handles[i],4,2)) return 1;
            }
        }
    }
    return 0;
}
void __cdecl Disconnect(void*) {
    pendingField={};
    fallingCandidate=fallingScanner={};
    pairSample={}; sampleBody={}; sampleTick=0;
    charging={}; firedAt=0; partial={}; partialOwner={}; partialTime=0;
    pending={};
    blocked=selection=0;
    if (events && events->struct_size>=sizeof(*events) && events->unsubscribe)
        for(auto& h:handles) if(h) { events->unsubscribe(h); h=0; }
#ifdef YR_B_PROBE_REFS
    refs=nullptr;
    shot={};
#endif
    docks=nullptr; actions=nullptr; modules=nullptr; linkOps=ops=nullptr; events=nullptr;
}
}
extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t v) {
    static const YR_ExtensionApiV1 api{sizeof(api),1,Start,Stop};
    return v==1 ? &api : nullptr;
}
extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t v) {
    static const YR_ServiceHooksV1 svc{sizeof(svc),1,Publish,Connect,Disconnect};
    return v==1 ? &svc : nullptr;
}
