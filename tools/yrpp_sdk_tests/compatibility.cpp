// SPDX-License-Identifier: GPL-3.0-or-later
#include <yrpp_catalog.hpp>
#include "spawn.h"
#include <cassert>
#include <type_traits>
#include <cstring>

template<class T> concept HasWaypoint = requires { &T::waypoint; };
using Waypoint=int32_t (__cdecl *)(uint64_t,int32_t,int32_t,YR_WorldCellV1*);
static_assert(std::is_same_v<decltype(YR_SpaceV1::waypoint),Waypoint>);
static_assert(!HasWaypoint<YR_WorldV1>);
static_assert(std::is_same_v<decltype(YR_BOperationsV1::waypoint),int32_t (__cdecl *)(int32_t,YR_BPointV1*)>);

static_assert(YR_CATALOG_SOUND==258 && YR_CATALOG_COUNTRY==259);
static_assert(YR_LAND_ID==4 && YR_BUILDING_ID==3 && sizeof(YR_BindSourceV1)==40);
static_assert(YR_BEAM_UNCLAMP_BOLT==512 && YR_BEAM_ANIM_UPDATE==256 && sizeof(YR_BeamRulesDataV1)==136);
static_assert(YR_B_LEVEL_GROUND==8 && YR_B_DEBRIS==7 && YR_B_PROJECTILE==5);
static_assert(sizeof(YR_BEventV1::data.pick)==40 && YR_B_PICK_ELIGIBLE==0x5049434B);
static_assert(offsetof(YR_BEventV1,data.pick.at)==136 && offsetof(YR_BEventV1,data.pick.eligible)==144);
static_assert(std::is_same_v<decltype(YR_BEventV1::data.pick.eligible),int32_t (__cdecl *)(int32_t,int32_t)>);
static_assert(offsetof(YR_BOperationsV1,asset)+sizeof(YR_BOperationsV1::asset)==216);
static_assert(YR_B_UI_LOCKED==17 && YR_B_UI_TYPE_MATCH==18);
static_assert(sizeof(YR_BEventV1::data.type_match)==24);
static_assert(YR_B_ENTER_VOICE==2 && YR_B_EMPTY_HOLD==7 && YR_B_GRINDER_VOICE==8);
static_assert(offsetof(YR_CarrierActionsV1,watch_cargo)==sizeof(YR_ActionsV1));
static_assert(offsetof(YR_PatientPlansV1,prefer)==sizeof(YR_UnitPlansV1));
static_assert(sizeof(YR_PatientV1)==24);

static_assert(YR_INI_AI==0x53504149 && YR_INI_ART==0x53504152 && YR_CATALOG_TEAM==260);
static_assert(YR_B_RULE_PROJECTILE_FALL==YR_B_RULE_DIRECT_INTERCEPT+1 && YR_B_CHUTE_NO_ART==-3);
static_assert(YR_PLAN_RETURN==19 && YR_PLAN_SQUAD_MARKER==20);
static_assert(sizeof(YR_TransferPlanV1)==132 && offsetof(YR_TransferPlanV1,sound)==68);
static_assert(YR_B_TARGET_BUILDING_FACTS==256 && YR_B_TARGET_STRANGE==512 && YR_B_TARGET_CAN_C4==1024);
static_assert(YR_B_AIR_POD_IMAGE==8 && YR_B_AIR_TARGET_TINT==9);
static_assert(YR_B_LAYER_PUBLISHED==YR_B_RULE_LAYER+1 && YR_B_LIMIT>YR_B_LAYER_PUBLISHED);
static_assert(YR_B_TIMING_FACTS==1 && YR_B_TIMING_NONZERO==2 &&
              YR_B_TIMING_WARPING==4 && YR_B_TIMING_VOXEL==8);
int main() {
    constexpr auto valid=[](int32_t flags) {
        return flags>=0 && (flags&YR_B_TIMING_FACTS)!=0;
    };
    static_assert(!valid(-1) && !valid(0) && !valid(YR_B_TIMING_VOXEL));
    static_assert(valid(YR_B_TIMING_FACTS|YR_B_TIMING_NONZERO));
    using namespace YRpp::Services;
    static_assert(sizeof(YR_CarrierActionsV1)==312 && sizeof(YR_RetirementActionsV1)==320);
    static_assert(offsetof(YR_RetirementActionsV1,watch_retirement)==sizeof(YR_CarrierActionsV1));
    static_assert(sizeof(YR_QuickActionsV1)==328 && sizeof(YR_QuickCashV1)==20);
    static_assert(offsetof(YR_QuickActionsV1,quick_quote)==sizeof(YR_RetirementActionsV1));
    {
        struct Entry { YR_QuickActionsV1 table{}; uint32_t size{}; } entry;
        auto& size=entry.table.base.base.base.struct_size;
        entry.size=size=sizeof(entry.table);
        YR_ServicesV1 registry{sizeof(registry),1,&entry,nullptr,
            [](void* ctx,const char* id,uint32_t abi,uint32_t need)->const void* {
                const auto* p=static_cast<Entry*>(ctx);
                return p && abi==1 && !std::strcmp(id,YR_ACTIONS_SERVICE) &&
                    need<=p->size ? &p->table : nullptr;
            }};
        auto lookup=[&]{return Callback<&YR_QuickActionsV1::quick_quote>(&registry);};
        if (lookup()) return 121;
        entry.table.quick_quote=[](YR_QuickReceiptV1,YR_QuickQuoteFnV1,void*)->int32_t{return 1;};
        if (!lookup()) return 122;
        --entry.size;
        if (lookup() || !Find<YR_RetirementActionsV1>(&registry)) return 123;
        ++entry.size;
        --size;
        if (lookup() || !Find<YR_RetirementActionsV1>(&registry)) return 124;
        ++size;
        registry.context=nullptr;
        if (lookup()) return 125;
    }
    static_assert(sizeof(YR_FormationV1)==48 && sizeof(YR_FormationSlotV1)==8);
    static_assert(offsetof(YR_FormationV1,layout)==sizeof(YR_DirectionalDragV1));
    static_assert(YR_B_READY_NEW==16 && YR_B_CAN_READY_NEW==1);
    static_assert(offsetof(YR_AIPlacementV1,overlap)==offsetof(YR_AIPlansV1,weight));
    static_assert(!std::is_same_v<decltype(YR_AIPlacementV1::overlap),decltype(YR_AIPlansV1::weight)>);
    {
        struct Registry {
            YR_TeamPlansV1 routes{};
            YR_AIPlacementV1 placement{};
            uint32_t routeBytes{},plotBytes{};
        } entries;
        YR_ServicesV1 reg{sizeof(reg),1,&entries,nullptr,
            [](void* ctx,const char* id,uint32_t abi,uint32_t need)->const void* {
                auto* p=static_cast<Registry*>(ctx);
                if (!p || abi!=1) return nullptr;
                if (!std::strcmp(id,YR_AI_ROUTES_SERVICE) && p->routeBytes>=need) return &p->routes;
                if (!std::strcmp(id,YR_AI_PLANNING_SERVICE) && p->plotBytes>=need) return &p->placement;
                return nullptr;
            }};
        auto routes=[&]{return Callback<&YR_AIPlansV1::weight>(&reg);};
        auto plot=[&]{return Callback<&YR_AIPlacementV1::overlap>(&reg);};
        entries.placement.base.struct_size=entries.plotBytes=sizeof(entries.placement);
        entries.placement.base.semantics=1;
        entries.placement.overlap=[](const YR_PlotV1*,const YR_PlotV1*,int32_t){return 13;};
        if (!plot() || routes() || Find<YR_TeamPlansV1>(&reg)) return 131;
        auto& root=entries.routes.base.base;
        root.struct_size=entries.routeBytes=sizeof(entries.routes);
        root.semantics=1;
        if (routes()) return 132;
        entries.routes.base.weight=[](const char*,const char*,const char*,int32_t*){return 17;};
        if (!routes() || routes()(nullptr,nullptr,nullptr,nullptr)!=17 ||
            !plot() || plot()(nullptr,nullptr,0)!=13 || !Find<YR_TeamPlansV1>(&reg)) return 133;
        entries.plotBytes=0;
        if (!routes() || plot() || Find<YR_AIPlanningV1>(&reg)) return 134;
        entries.routeBytes=sizeof(YR_AIPlansV1);
        if (!routes() || Find<YR_TeamPlansV1>(&reg)) return 135;
        entries.routeBytes=sizeof(YR_AIPlacementV1)-1;
        if (routes()) return 136;
        entries.routeBytes=sizeof(entries.routes);
        root.struct_size=sizeof(YR_AIPlacementV1)-1;
        if (routes()) return 137;
        root.struct_size=sizeof(entries.routes);
        root.semantics=2;
        if (routes()) return 138;
        root.semantics=1;
        reg.context=nullptr;
        if (routes() || plot()) return 139;
        reg.context=&entries;
        if (!routes() || plot()) return 140;
    }
    static_assert(sizeof(YR_CounterSlotsV1)==32 && sizeof(YR_SeatPolicyV1)==40);
    static_assert(sizeof(YR_ThresholdPolicyV1)==48 && offsetof(YR_ThresholdPolicyV1,reached)==40);
    {
        struct Actions {YR_RetirementActionsV1 table{}; uint32_t size{};} a;
        YR_ServicesV1 registry{sizeof(registry),1,&a,nullptr,
            [](void* ctx,const char* id,uint32_t v,uint32_t min)->const void* {
                auto* host=static_cast<Actions*>(ctx);
                return host && v==1 && !std::strcmp(id,YR_ACTIONS_SERVICE) &&
                    min<=host->size ? &host->table : nullptr;
            }};
        auto lookup=[&]{return Callback<&YR_RetirementActionsV1::watch_retirement>(&registry);};
        auto& size=a.table.base.base.struct_size;
        a.size=size=sizeof(a.table);
        if (lookup()) return 89;
        a.table.watch_retirement=[](uint64_t,YR_RetiredV1)->int32_t{return 1;};
        if (!lookup()) return 90;
        --a.size;
        if (lookup() || !Find<YR_CarrierActionsV1>(&registry)) return 91;
        a.size=sizeof(a.table);
        size=sizeof(a.table.base);
        if (lookup() || !Find<YR_CarrierActionsV1>(&registry)) return 92;
        size=a.size;
        a.table.watch_retirement=[](uint64_t,YR_RetiredV1)->int32_t{return 0;};
        if (!lookup() || lookup()(1,nullptr)) return 93;
        registry.context=nullptr;
        if (lookup()) return 94;
        YR_ThresholdPolicyV1 policy{};
        auto threshold=[&] {
            return policy.base.base.struct_size>=sizeof(policy) && policy.reached ?
                policy.reached(2.,1.,1) : -1;
        };
        policy.base.base.struct_size=sizeof(policy);
        if (threshold()!=-1) return 95;
        policy.reached=[](double,double,int32_t explicitTarget)->int32_t{return explicitTarget;};
        if (threshold()!=1) return 96;
        --policy.base.base.struct_size;
        if (threshold()!=-1) return 97;
    }
    static_assert(YR_B_LAYER_INDEX==YR_B_LAYER_PUBLISHED+1 && YR_B_BAR_LOCAL==YR_B_LAYER_INDEX+1);
    static_assert(YR_B_VISIBLE_ART==YR_B_BAR_LOCAL+1 && YR_B_CLUSTER_RANGE==YR_B_VISIBLE_ART+1 && YR_B_GRIND_RESULT==YR_B_CLUSTER_RANGE+1 &&
        YR_B_AIRBURST_FX==YR_B_GRIND_RESULT+1 && YR_B_ANIM_POLICY==YR_B_AIRBURST_FX+1 &&
        YR_B_FLIGHT_RULES==YR_B_ANIM_POLICY+1 && YR_B_EXTRA_WARHEADS==YR_B_FLIGHT_RULES+1 &&
        YR_B_EXTRA_THREAT==YR_B_EXTRA_WARHEADS+1 && YR_B_TRAIL_PLAN==YR_B_EXTRA_THREAT+1 &&
        YR_B_TRAIL_RESULT==YR_B_TRAIL_PLAN+1 && YR_B_LIMIT==YR_B_TRAIL_RESULT+1);
    static_assert(YR_MODULE_STATE==2097152 && YR_MODULE_STATE_TOTAL==33554432);
    static_assert(YR_MOVE_AMPHIBIOUS_UNLOAD==13 && YR_MOVE_BUILDING_ENTER==14 &&
        YR_MOVE_BUILDING_EXIT==15 && YR_SEAT_RELATION_VALID==32 && YR_SEAT_PASSIVE==64);
    static_assert(YR_B_ECON_FIRST_ALLY==20 && YR_B_ECON_DROP_NODE==21 && YR_B_ECON_COLLECT==22);
    static_assert(YR_B_MAX_ACTIONS==32 && YR_B_MAX_PULSE==256 && YR_B_CELL_PULSE_DIRECT>65535);
    static_assert(sizeof(YR_AnimationOriginV1)==152 && offsetof(YR_AnimationOriginV1,flags)==sizeof(YR_AnimationEndV1));
    static_assert(sizeof(YR_BLayerArmorV1)==208 && offsetof(YR_BLayerArmorV1,known)==sizeof(YR_BLayerInfoV1));
    static_assert(sizeof(PH_ShieldSignedV1)==80 && offsetof(PH_ShieldSignedV1,bind_signed)==72);
    static_assert(sizeof(YR_ScenarioVariablesV1)==24 && sizeof(YR_ScenarioUpsertV1)==40 &&
        offsetof(YR_ScenarioUpsertV1,get_or_zero)==24 && offsetof(YR_ScenarioUpsertV1,put)==32);
    {
        struct Entry { YR_ScenarioUpsertV1 vars{}; uint32_t bytes{}; } entry;
        YR_ServicesV1 registry{sizeof(registry),1,&entry,nullptr,
            [](void* ctx,const char* id,uint32_t abi,uint32_t need)->const void* {
                const auto* p=static_cast<Entry*>(ctx);
                return p && abi==1 && !std::strcmp(id,YR_SCENARIO_VARIABLES_SERVICE) &&
                    need<=p->bytes ? &p->vars : nullptr;
            }};
        auto get=[&]{return Callback<&YR_ScenarioUpsertV1::get_or_zero>(&registry);};
        auto put=[&]{return Callback<&YR_ScenarioUpsertV1::put>(&registry);};
        auto& size=entry.vars.base.struct_size;
        size=entry.bytes=sizeof(entry.vars);
        if (get() || put()) return 131;
        entry.vars.get_or_zero=[](uint64_t,int32_t,int32_t,int32_t* out)->int32_t {
            if (!out) return YR_SIM_BAD_ARGUMENT;
            *out=0;
            return YR_VARIABLE_MISSING;
        };
        entry.vars.put=[](uint64_t,int32_t,int32_t,int32_t)->int32_t {return 1;};
        int32_t value=9;
        if (!get() || !put() || get()(1,0,7,&value)!=YR_VARIABLE_MISSING || value) return 132;
        size=32;
        if (!get() || put()) return 133;
        size=40; entry.bytes=31;
        if (get() || put() || !Find<YR_ScenarioVariablesV1>(&registry)) return 134;
        entry.bytes=40; registry.context=nullptr;
        if (get() || put()) return 135;
    }
    static_assert(offsetof(YR_BEventV1,data.grind_result.weapon_rof)==120 &&
        offsetof(YR_BEventV1,data.grind_result.credits)==112);
    static_assert(sizeof(YR_BEventV1)==192 && offsetof(YR_BEventV1,data)==112 &&
        sizeof(YR_BFlightV1)==80);
    static_assert(sizeof(YR_BBarLocalV1)==16 && sizeof(YR_BVisibleArtV1)==32 &&
        sizeof(YR_BLocalShapeV1)==144 && offsetof(YR_BVisibleArtV1,stamp)==24);
    if (!YR_BarFillValid(YR_BarFill(0,0),17) || YR_BarFillValid(1,17) ||
        YR_BarFillValid(3,17) || YR_BarFillValid(-1,17) || YR_BarFillValid(4,0) ||
        YR_BarFillValid(YR_BarFill(18,0),17) || YR_BarFill(0,25)!=-1 ||
        YR_BarFill(1,-25)!=-1 || YR_BarFill(2,10)!=-1 || YR_BarFill(1,100)!=-1 ||
        YR_BarFill(-1,0)!=-1 || YR_BarFill(0x20000000,0)!=-1 ||
        YR_BarFill(0x1fffffff,75)!=0x7fffffff) return 81;
    for (int alpha=0;alpha<=75;alpha+=25) {
        const int packed=YR_BarFill(17,alpha);
        if (!YR_BarFillValid(packed,17) || packed/4!=17 || (packed%4)*25!=alpha) return 82;
    }
    {
        YR_BVisibleArtV1 art{};
        YR_BEventV1 event{};
        auto stamp=[&](const YR_BLocalShapeV1& shape) {
            const auto* view=event.data.visible_art;
            return view && view->struct_size>=sizeof(*view) && view->stamp &&
                   shape.struct_size>=sizeof(shape) && view->stamp(&shape)==1;
        };
        YR_BLocalShapeV1 shape{};
        shape.struct_size=sizeof(shape);
        if (stamp(shape)) return 83;
        event.data.visible_art=&art;
        art.struct_size=sizeof(art);
        if (stamp(shape)) return 84;
        art.stamp=[](const YR_BLocalShapeV1*) -> int32_t {return 1;};
        --art.struct_size;
        if (stamp(shape)) return 85;
        ++art.struct_size;
        if (!stamp(shape)) return 86;
        art.stamp=[](const YR_BLocalShapeV1*) -> int32_t {return 0;};
        if (stamp(shape)) return 87;
        event.data.visible_art=nullptr;
        if (stamp(shape)) return 88;
    }
    static_assert(sizeof(YR_BOperationsV1)==432 && sizeof(YR_BOrderedLayersV1)==440);
    static_assert(offsetof(YR_BOrderedLayersV1,ordered_layer)==sizeof(YR_BOperationsV1));
    static_assert(offsetof(YR_BCritOperationsV1,crit_chance)==sizeof(YR_BOrderedLayersV1));
    static_assert(offsetof(YR_BCritOperationsV1,set_critical_rule)==448 &&
        offsetof(YR_BCritOperationsV1,critical_context)==456 && sizeof(YR_BCritOperationsV1)==464);
    static_assert(offsetof(YR_BTargetDetailsV1,verses_nonzero)==sizeof(YR_BTargetFactsV1));
    static_assert(offsetof(YR_BTargetDetailsV1,base)==0);
    {
        struct Host { YR_BOrderedLayersV1 table{}; uint32_t published{}; } host;
        YR_ServicesV1 svc{sizeof(svc),1,&host,nullptr,
            [](void* ctx,const char* id,uint32_t version,uint32_t need)->const void* {
                const auto* h=static_cast<const Host*>(ctx);
                return h && version==1 && !std::strcmp(id,YR_B_OPERATIONS_SERVICE) &&
                    need<=h->published ? &h->table : nullptr;
            }};
        auto query=[&]{return Callback<&YR_BOrderedLayersV1::ordered_layer>(&svc);};
        auto& bytes=host.table.base.struct_size;
        host.published=bytes=sizeof(host.table);
        assert(!query());
        host.table.ordered_layer=[](int32_t index,YR_BLayerRecordV1* out)->int32_t {
            if (!out || out->struct_size<sizeof(*out) || index< -1 || index>0) return 0;
            *out={sizeof(*out),1,index<0 ? 0ULL : 0x100000001ULL,7};
            return 1;
        };
        bytes=sizeof(YR_BOperationsV1);
        assert(Find<YR_BOperationsV1>(&svc) && !query());
        bytes=sizeof(host.table);
        --host.published;
        assert(Find<YR_BOperationsV1>(&svc) && !query());
        ++host.published;
        YR_BLayerRecordV1 row{sizeof(row)-1};
        assert(query() && !query()(0,&row));
        row.struct_size=sizeof(row);
        assert(query()(-1,&row)==1 && row.count==1 && row.revision==7 && !row.serial);
        assert(query()(0,&row)==1 && row.serial==0x100000001ULL);
        assert(!query()(1,&row) && !query()(-2,&row));
        svc.context=nullptr;
        assert(!query());
    }
    {
        struct Host { YR_BCritOperationsV1 table{}; uint32_t published{}; } host;
        YR_ServicesV1 svc{sizeof(svc),1,&host,nullptr,
            [](void* ctx,const char* id,uint32_t version,uint32_t need)->const void* {
                const auto* h=static_cast<const Host*>(ctx);
                return h && version==1 && !std::strcmp(id,YR_B_OPERATIONS_SERVICE) &&
                    need<=h->published ? &h->table : nullptr;
            }};
        auto context=[&]{return Callback<&YR_BCritOperationsV1::critical_context>(&svc);};
        auto& bytes=host.table.base.base.struct_size;
        host.published=bytes=sizeof(host.table);
        assert(!context());
        host.table.critical_context=[](int32_t field,double* out)->int32_t {
            if (!out || field!=0) return 0;
            *out=0.375;
            return 1;
        };
        bytes=sizeof(YR_BOrderedLayersV1);
        assert(Find<YR_BOrderedLayersV1>(&svc) && !context());
        bytes=sizeof(host.table);
        --host.published;
        assert(!context());
        ++host.published;
        double chance=0.;
        assert(context() && context()(0,&chance)==1 && chance==0.375);
        svc.context=nullptr;
        assert(!context());
    }
    static_assert(offsetof(PH_ShieldCarrierV1,inherit)==sizeof(PH_ShieldPlansV1));
    static_assert(sizeof(PH_ShieldCarrierV1)==56);
    static_assert(offsetof(PH_ShieldArtV1,break_art)==sizeof(PH_ShieldBreakPlansV1));
    static_assert(sizeof(PH_ShieldArtV1)==72 && sizeof(YR_BRangeV1)==12);
    static_assert(offsetof(YR_BReplyV1,ranges)==offsetof(YR_BReplyV1,selection));
    {
        PH_ShieldArtV1 art{};
        auto& declared=art.base.base.base.base.base.struct_size;
        struct Entry { PH_ShieldArtV1* ptr; uint32_t bytes; } entry{&art,sizeof(art)};
        YR_ServicesV1 svc{sizeof(svc),1,&entry,nullptr,
            [](void* p,const char* id,uint32_t abi,uint32_t need)->const void* {
                auto s=static_cast<Entry*>(p);
                return s && abi==1 && !std::strcmp(id,YR_SHIELD_POLICY_SERVICE) &&
                       need<=s->bytes ? s->ptr : nullptr;
            }};
        auto lookup=[&]{return Callback<&PH_ShieldArtV1::break_art>(&svc);};
        declared=sizeof(art);
        assert(!lookup());
        art.break_art=[](const char*,const char*,const char* const** names,uint32_t* n)->int32_t {
            static const char* const ids[]={"A","B"};
            *names=ids;
            *n=2;
            return 1;
        };
        declared=sizeof(art)-1;
        assert(!lookup() && Find<PH_ShieldBreakPlansV1>(&svc));
        ++declared;
        entry.bytes=sizeof(art)-1;
        assert(!lookup() && Find<PH_ShieldBreakPlansV1>(&svc));
        ++entry.bytes;
        const char* const* names=nullptr;
        uint32_t n=0;
        assert(lookup() && lookup()(nullptr,"S",&names,&n)==1 && n==2 && !std::strcmp(names[1],"B"));
        svc.context=nullptr;
        assert(!lookup());
    }
    static_assert(offsetof(PH_ShieldBreakPlansV1,fracture)==sizeof(PH_ShieldCarrierV1));
    static_assert(sizeof(PH_ShieldBreakPlansV1)==64 && sizeof(PH_ShieldBreakV1)==128);
    {
        PH_ShieldBreakPlansV1 plans{};
        auto& bytes=plans.base.base.base.base.struct_size;
        // The registry's published length and the provider's own size
        // are independent. Never infer one from the other in this test.
        struct Slot {
            const PH_ShieldBreakPlansV1* table;
            uint32_t published;
        } slot{&plans,sizeof(plans)};
        YR_ServicesV1 svc{sizeof(svc),1,&slot,nullptr,
            [](void* ctx,const char* id,uint32_t abi,uint32_t need)->const void* {
                const auto* entry=static_cast<const Slot*>(ctx);
                return entry && abi==1 && !std::strcmp(id,YR_SHIELD_POLICY_SERVICE) &&
                    need<=entry->published ? entry->table : nullptr;
            }};
        auto lookup=[&]{return Callback<&PH_ShieldBreakPlansV1::fracture>(&svc);};
        bytes=sizeof(plans);
        assert(!lookup());
        plans.fracture=[](int32_t stage,const char* wh,const char* name,PH_ShieldBreakV1* out,uint32_t n)->int32_t{
            if (wh ? !*wh : stage!=PH_SHIELD_BROKEN) return -1;
            if (stage==PH_SHIELD_PROBE) return !name && !out && !n;
            if (!out || n<sizeof(*out) || !name || !*name) return -1;
            if (stage!=PH_SHIELD_DETONATE && stage!=PH_SHIELD_BROKEN) return -1;
            if (stage==PH_SHIELD_BROKEN) std::memcpy(out->weapon,"TEST",5);
            return 1;
        };
        bytes=sizeof(plans.base);
        assert(!lookup() && Find<PH_ShieldCarrierV1>(&svc));
        bytes=sizeof(plans)-1;
        assert(!lookup());
        ++bytes;
        slot.published=sizeof(plans.base);
        assert(!lookup() && Find<PH_ShieldCarrierV1>(&svc));
        slot.published=sizeof(plans)-1;
        assert(!lookup());
        ++slot.published;
        PH_ShieldBreakV1 answer{};
        assert(lookup() && lookup()(PH_SHIELD_PROBE,"WH",nullptr,nullptr,0)==1);
        assert(lookup()(PH_SHIELD_PROBE,nullptr,nullptr,nullptr,0)==-1);
        assert(lookup()(PH_SHIELD_DETONATE,nullptr,"S",&answer,sizeof(answer))==-1);
        assert(lookup()(PH_SHIELD_BROKEN,nullptr,nullptr,&answer,sizeof(answer))==-1 && !*answer.weapon);
        assert(lookup()(PH_SHIELD_BROKEN,"WH","S",&answer,sizeof(answer)-1)==-1 && !*answer.weapon);
        assert(lookup()(PH_SHIELD_DETONATE,"WH","S",&answer,sizeof(answer))==1 && !*answer.weapon);
        assert(lookup()(PH_SHIELD_BROKEN,"WH","S",&answer,sizeof(answer))==1 && !std::strcmp(answer.weapon,"TEST"));
        answer={};
        assert(lookup()(PH_SHIELD_BROKEN,nullptr,"S",&answer,sizeof(answer))==1 && !std::strcmp(answer.weapon,"TEST"));
        assert(lookup()(99,"WH","S",&answer,sizeof(answer))==-1);
        svc.context=nullptr;
        assert(!lookup());
        auto replacement=plans;
        replacement.fracture=[](int32_t,const char*,const char*,PH_ShieldBreakV1*,uint32_t)->int32_t{return 0;};
        slot.table=&replacement;
        svc.context=&slot;
        answer={};
        assert(lookup()==replacement.fracture && lookup()(PH_SHIELD_BROKEN,"WH","S",&answer,sizeof(answer))==0);
        assert(!*answer.weapon);
        svc.abi_version=2;
        assert(!lookup());
        svc.abi_version=1;
        svc.find=[](void*,const char*,uint32_t,uint32_t)->const void*{throw 1;};
        assert(!lookup());
    }
    {
        PH_ShieldCarrierV1 shield{};
        auto& size=shield.base.base.base.struct_size;
        YR_ServicesV1 svc{sizeof(svc),1,&shield,nullptr,
            [](void* ctx,const char* id,uint32_t abi,uint32_t need)->const void* {
                auto* t=static_cast<PH_ShieldCarrierV1*>(ctx);
                return t && abi==1 && !std::strcmp(id,YR_SHIELD_POLICY_SERVICE) &&
                    need<=t->base.base.base.struct_size ? ctx : nullptr;
            }};
        auto lookup=[&]{return Callback<&PH_ShieldCarrierV1::inherit>(&svc);};
        size=sizeof(shield);
        assert(!lookup());
        shield.inherit=[](const char* id,const char* type,int32_t current)->int32_t{
            return id && type && *id && *type ? current : -1;
        };
        size=sizeof(PH_ShieldPlansV1);
        assert(!lookup() && Find<PH_ShieldPlansV1>(&svc));
        size=sizeof(shield)-1;
        assert(!lookup());
        ++size;
        assert(lookup() && lookup()("S","T",1)==1 && lookup()("S","",1)==-1);
        svc.context=nullptr;
        assert(!lookup());
        svc.context=&shield;
        shield.inherit=[](const char*,const char*,int32_t){return 0;};
        assert(lookup()("S","T",1)==0);
    }
    static_assert(sizeof(YR_AttachCandidateV1)==64 && offsetof(YR_AttachCandidateV1,remaining)==56);
    static_assert(offsetof(YR_AttachDecisionsV1,decide)==sizeof(YR_AttachPlansV1));
    static_assert(sizeof(YR_AttachDecisionsV1)==80);
    {
        YR_AttachDecisionsV1 table{};
        auto& bytes=table.base.base.struct_size;
        YR_ServicesV1 svc{sizeof(svc),1,&table,nullptr,
            [](void* ctx,const char* id,uint32_t abi,uint32_t need)->const void* {
                auto* t=static_cast<YR_AttachDecisionsV1*>(ctx);
                return t && abi==1 && !std::strcmp(id,YR_ATTACH_EFFECT_SERVICE) &&
                    need<=t->base.base.struct_size ? ctx : nullptr;
            }};
        auto lookup=[&]{return Callback<&YR_AttachDecisionsV1::decide>(&svc);};
        bytes=sizeof(table);
        assert(!lookup());
        table.base.insert=[](const char*,int32_t,int32_t,int32_t,int32_t,int32_t){return 1;};
        table.decide=[](const YR_AttachCandidateV1* q)->int32_t{
            if (!q || q->struct_size<sizeof(*q)) return -1;
            return q->eligible_count && q->source_count==2 && q->remaining==-1 ? 3 : 0;
        };
        bytes=sizeof(YR_AttachPlansV1);
        assert(!lookup() && Callback<&YR_AttachPlansV1::insert>(&svc));
        bytes=sizeof(table)-1;
        assert(!lookup());
        ++bytes;
        YR_AttachCandidateV1 q{};
        assert(lookup() && lookup()(&q)==-1);
        q.struct_size=sizeof(q);
        q.count=q.eligible_count=q.source_count=2;
        q.remaining=-1;
        assert(lookup()(&q)==3);
        q.eligible_count=0;
        assert(!lookup()(&q));
        svc.context=nullptr;
        assert(!lookup());
        svc.context=&table;
        table.decide=[](const YR_AttachCandidateV1*) { return 2; };
        assert(lookup()(&q)==2);
        static_assert(offsetof(YR_AttachTimingV1,pending)==sizeof(q));
        static_assert(sizeof(YR_AttachTimingV1)==72);
        table.decide=[](const YR_AttachCandidateV1* c)->int32_t{
            if (!c || c->struct_size<sizeof(*c)) return -1;
            auto left=c->remaining;
            if (c->struct_size>=sizeof(YR_AttachTimingV1) && left>0) {
                auto wait=reinterpret_cast<const YR_AttachTimingV1*>(c)->pending;
                if (wait<0 || wait>=left) return -1;
                left-=wait;
            }
            return c->duration>=left ? 2 : 0;
        };
        YR_AttachTimingV1 timed{};
        timed.base.struct_size=sizeof(q);
        timed.base.duration=40;
        timed.base.remaining=65;
        timed.pending=25;
        assert(lookup()(&timed.base)==0);
        timed.base.struct_size=sizeof(timed);
        assert(lookup()(&timed.base)==2);
        timed.pending=65;
        assert(lookup()(&timed.base)==-1);
        timed.base.remaining=-1;
        assert(lookup()(&timed.base)==2);
    }
    assert(!std::strcmp(Contract<YR_SpaceV1>::id,"yr.simulation.space"));
    YR_SpaceV1 space{};
    space.struct_size=sizeof(space);
    space.waypoint=[](uint64_t,int32_t id,int32_t,YR_WorldCellV1*) { return id; };
    YR_ServicesV1 registry{sizeof(registry),1,&space,nullptr,
        [](void* context,const char* id,uint32_t version,uint32_t n)->const void* {
            return version==1 && !std::strcmp(id,YR_SPACE_SERVICE) && n<=sizeof(YR_SpaceV1) ? context : nullptr;
        }};
    auto query=Callback<&YR_SpaceV1::waypoint>(&registry);
    assert(query && query(2,INT32_MAX,0,nullptr)==INT32_MAX);
    space.struct_size=offsetof(YR_SpaceV1,waypoint)+sizeof(Waypoint)-1;
    assert(!Callback<&YR_SpaceV1::waypoint>(&registry));

    // A C++ registry must not unwind through the noexcept SDK wrappers.
    registry.find=[](void*,const char*,uint32_t,uint32_t)->const void* { throw 1; };
    registry.publish=[](void*,const char*,uint32_t,const void*,uint32_t)->int32_t { throw 2; };
    assert(!Callback<&YR_SpaceV1::waypoint>(&registry));
    assert(!YRpp::FindV1<YR_IniKeysV1>(&registry,YR_INI_KEYS_SERVICE));
    YR_PipelineV1 plans{sizeof(plans),1};
    assert(!Publish(&registry,plans));
    registry.context=&plans;
    registry.find=[](void* ctx,const char*,uint32_t,uint32_t)->const void* {return ctx;};
    assert(Find<YR_PipelineV1>(&registry)==&plans && !Callback<&YR_PipelineV1::choose>(&registry));
    plans.semantics=2;
    assert(!Find<YR_PipelineV1>(&registry));
    static_assert(offsetof(YR_ProgressBarsV1,style)==sizeof(YR_FactoryBarsV1));
    struct Bars { YR_ProgressBarsV1 table{}; uint32_t bytes{}; } bars;
    bars.table.base.struct_size=sizeof(bars.table);
    bars.bytes=sizeof(bars.table);
    registry.context=&bars;
    registry.find=[](void* ctx,const char* id,uint32_t version,uint32_t bytes)->const void* {
        auto* source=static_cast<Bars*>(ctx);
        return source && version==1 && !std::strcmp(id,YR_FACTORY_BARS_SERVICE) &&
            source->bytes>=bytes ? &source->table : nullptr;
    };
    auto lookup=[&] { return Callback<&YR_ProgressBarsV1::style>(&registry); };
    assert(!lookup());
    bars.table.style=[](const YR_SidebarConfigV2*,int32_t kind,YR_FactoryStyleV1* out) {
        if (kind==YR_PROGRESS_BUILDING_TEMPORAL) out->enabled=1;
    };
    YR_FactoryStyleV1 style{};
    assert(lookup());
    lookup()(nullptr,99,&style);
    assert(!style.enabled);
    lookup()(nullptr,7,&style);
    assert(style.enabled);
    --bars.bytes;
    assert(!lookup() && Find<YR_FactoryBarsV1>(&registry));
    ++bars.bytes;
    bars.table.base.struct_size=sizeof(YR_FactoryBarsV1);
    assert(!lookup() && Find<YR_FactoryBarsV1>(&registry));
    registry.context=nullptr;
    assert(!lookup());
    static_assert(offsetof(YR_UpgradeQueueV1,select_v2)==sizeof(YR_UpgradeDecisionV1));
    YR_UpgradeQueueV1 queue{};
    queue.base.base.base.struct_size=sizeof(queue);
    registry.context=&queue;
    registry.find=[](void* ctx,const char* id,uint32_t abi,uint32_t bytes)->const void* {
        return abi==1 && !std::strcmp(id,YR_UPGRADE_POLICY_SERVICE) &&
            bytes<=sizeof(YR_UpgradeQueueV1) ? ctx : nullptr;
    };
    auto select=[&] { return Callback<&YR_UpgradeQueueV1::select_v2>(&registry); };
    assert(!select());
    queue.select_v2=[](YR_UpgradeSelectionV1* v,YR_UpgradeFactV1 facts) {
        return !facts ? -2 : facts(v->context,0)==YR_UPGRADE_READY ? 0 : -1;
    };
    YR_UpgradeSelectionV1 choice{};
    assert(select() && select()(&choice,nullptr)==-2);
    assert(select()(&choice,[](void*,int32_t)->int32_t {return YR_UPGRADE_WAIT;})==-1);
    assert(select()(&choice,[](void*,int32_t)->int32_t {return YR_UPGRADE_READY;})==0);
    queue.base.base.base.struct_size=sizeof(queue.base);
    assert(!select() && Find<YR_UpgradeDecisionV1>(&registry));
    registry.context=nullptr;
    assert(!select());
    static_assert(offsetof(YR_AIPlacementV1,overlap)==sizeof(YR_AIPlanningV1));
    static_assert(sizeof(YR_PlotSpanV1)==12 && sizeof(YR_PlotV1)==32);
    YR_AIPlacementV1 plot{{sizeof(plot),1}};
    registry.context=&plot;
    registry.find=[](void* ctx,const char* id,uint32_t abi,uint32_t bytes)->const void* {
        return abi==1 && !std::strcmp(id,YR_AI_PLANNING_SERVICE) &&
            bytes<=sizeof(YR_AIPlacementV1) ? ctx : nullptr;
    };
    auto overlap=[&] {return Callback<&YR_AIPlacementV1::overlap>(&registry);};
    assert(!overlap());
    plot.overlap=[](const YR_PlotV1* left,const YR_PlotV1*,int32_t gap) {
        return left->count==1 && left->spans[0].end==3 && gap==2 ? 1 : -1;
    };
    const YR_PlotSpanV1 span{0,1,3};
    const YR_PlotV1 left{0,0,3,2,0,1,&span},right{2,0,2,2,0,0,nullptr};
    assert(overlap() && overlap()(&left,&right,2)==1 && overlap()(&left,&right,0)==-1);
    plot.base.semantics=2;
    assert(!overlap());
    plot.base.semantics=1;
    plot.base.struct_size=sizeof(plot.base);
    assert(!overlap() && Find<YR_AIPlanningV1>(&registry));
    registry.context=nullptr;
    assert(!overlap());
    static_assert(offsetof(PH_DeployViewV1,base)==0);
    static_assert(offsetof(PH_DeployViewV1,count_as_main)==sizeof(PH_DeployFormsV1));
    static_assert(sizeof(PH_DeployViewV1)==sizeof(PH_DeployFormsV1)+260);
    auto configure=[](PH_PlacementRulesV1* out,uint32_t bytes) {
        if (bytes<sizeof(PH_PlacementRulesV1)) return;
        out->present=1;
        if (bytes<sizeof(PH_DeployViewV1)) return;
        auto* input=reinterpret_cast<PH_DeployViewV1*>(out);
        input->count_as_main=1;
        out->present|=64;
    };
    PH_DeployViewV1 view{};
    configure(&view.base.base,sizeof(view)-1);
    assert(view.base.base.present==1 && !view.count_as_main);
    configure(&view.base.base,sizeof(view));
    assert(view.base.base.present==65 && view.count_as_main==1);
    static_assert(offsetof(YR_ObservationStepV1,lift_step)==sizeof(YR_ObservationPlansV1));
    static_assert(offsetof(YR_DispatchQueueV1,priority)==sizeof(YR_DispatchUpgradeV1));
    YR_DispatchQueueV1 dispatchQueue{};
    registry.context=&dispatchQueue;
    registry.find=[](void* ctx,const char* id,uint32_t abi,uint32_t bytes)->const void* {
        return abi==1 && !std::strcmp(id,YR_DISPATCH_SERVICE) &&
            bytes<=sizeof(YR_DispatchQueueV1) ? ctx : nullptr;
    };
    dispatchQueue.priority=[](const YR_PlanItemV1*,uint32_t n,int32_t* pos) {*pos=int(n-1);return 1;};
    auto priority=[&]{return Callback<&YR_DispatchQueueV1::priority>(&registry);};
    dispatchQueue.base.base.struct_size=sizeof(dispatchQueue)-1;
    assert(!priority());
    dispatchQueue.base.base.struct_size=sizeof(dispatchQueue);
    YR_PlanItemV1 items[16]{};
    int32_t index=-1;
    assert(priority() && priority()(items,16,&index)==1 && index==15);
    assert(!Callback<&YR_ObservationStepV1::lift_step>(&registry));
    static_assert(offsetof(YR_UpgradeBatchV1,bind)==sizeof(YR_UpgradeQueueV1));
    static_assert(sizeof(YR_UpgradeCandidateV1)==16 && YR_UPGRADE_BATCH_LIMIT==4096);
    YR_UpgradeBatchV1 batch{};
    registry.context=&batch;
    registry.find=[](void* ctx,const char* id,uint32_t abi,uint32_t bytes)->const void* {
        return abi==1 && !std::strcmp(id,YR_UPGRADE_POLICY_SERVICE) &&
            bytes<=sizeof(YR_UpgradeBatchV1) ? ctx : nullptr;
    };
    auto batchSelect=[&]{return Callback<&YR_UpgradeBatchV1::select_v3>(&registry);};
    batch.base.base.base.base.struct_size=sizeof(batch);
    assert(!batchSelect());
    batch.select_v3=[](const YR_UpgradeSelectionV1* in,YR_UpgradeFactV1,
                        uint64_t* bits,uint32_t n,int32_t sampled,int32_t* delay) {
        if (!in || in->count!=65 || unsigned(in->cursor)>65 || n!=2 || !sampled) return -2;
        *delay=15;
        return bits[1]==1 ? 64 : -1;
    };
    batch.base.base.base.base.struct_size=sizeof(batch)-1;
    assert(!batchSelect());
    batch.base.base.base.base.struct_size=sizeof(batch);
    YR_UpgradeSelectionV1 request{};
    request.count=65;
    request.cursor=65; // Last catalog index + 1 is valid.
    uint64_t pending[2]={0,1};
    int32_t delay=0;
    assert(batchSelect() && batchSelect()(&request,nullptr,pending,2,0,&delay)==-2 && !delay);
    assert(batchSelect()(&request,nullptr,pending,2,1,&delay)==64 && delay==15);
    request.cursor=66;
    assert(batchSelect()(&request,nullptr,pending,2,1,&delay)==-2 && pending[1]==1);
    request.cursor=0;
    pending[1]=0;
    assert(batchSelect()(&request,nullptr,pending,2,1,&delay)==-1);
    YR_CarrierActionsV1 carrier{};
    registry.context=&carrier;
    registry.find=[](void* ctx,const char* id,uint32_t abi,uint32_t bytes)->const void* {
        return abi==1 && !std::strcmp(id,YR_ACTIONS_SERVICE) && bytes<=sizeof(YR_CarrierActionsV1) ? ctx : nullptr;
    };
    carrier.base.struct_size=sizeof(YR_ActionsV1);
    carrier.watch_cargo=[](YR_CargoWatchV1 fn){return fn?1:0;};
    assert(!Callback<&YR_CarrierActionsV1::watch_cargo>(&registry));
    carrier.base.struct_size=sizeof(carrier);
    auto watch=Callback<&YR_CarrierActionsV1::watch_cargo>(&registry);
    assert(watch && !watch(nullptr) && watch([](void*,const YR_CargoNoticeV1*){}));
    assert(!Callback<&YR_PatientPlansV1::prefer>(&registry));
    YR_WorldOverrideV1 extra{sizeof(extra),1};
    static_assert(sizeof(extra)==24);
    assert(std::strcmp(Contract<YR_WorldRulesV1>::id,Contract<YR_WorldOverrideV1>::id));
    registry.context=&extra;
    registry.find=[](void* ctx,const char* id,uint32_t abi,uint32_t bytes)->const void* {
        return abi==1 && !std::strcmp(id,YR_WORLD_OVERRIDE_SERVICE) &&
            bytes<=sizeof(YR_WorldOverrideV1) ? ctx : nullptr;
    };
    auto choose=[&] {return Callback<&YR_WorldOverrideV1::choose>(&registry);};
    assert(!Find<YR_WorldRulesV1>(&registry) && !choose());
    extra.choose=[](int32_t op,int32_t,int32_t,int32_t,int32_t,int32_t* out) {
        if (op!=YR_B2_PREFER_NODE) return 0;
        *out=0;
        return 1;
    };
    int32_t answer=-1;
    assert(choose() && !choose()(77,0,0,0,0,&answer) && answer==-1);
    assert(choose()(YR_B2_PREFER_NODE,0,0,0,0,&answer)==1 && answer==0);
    extra.semantics=2;
    assert(!choose());
    extra.semantics=1;
    --extra.struct_size;
    assert(!choose());
    registry.context=nullptr;
    assert(!choose());
    static_assert(std::is_same_v<decltype(YR_UnitOverrideV1::bind),decltype(YR_UnitPlansV1::bind)>);
    static_assert(std::is_same_v<decltype(YR_UnitOverrideV1::decide),decltype(YR_UnitPlansV1::decide)>);
    YR_UnitOverrideV1 units{sizeof(units),1};
    registry.context=&units;
    registry.find=[](void* ctx,const char* id,uint32_t abi,uint32_t bytes)->const void* {
        return abi==1 && !std::strcmp(id,YR_UNIT_OVERRIDE_SERVICE) &&
            bytes<=sizeof(YR_UnitOverrideV1) ? ctx : nullptr;
    };
    assert(!Find<YR_UnitPlansV1>(&registry) && Find<YR_UnitOverrideV1>(&registry)==&units);
    auto decide=[&] { return Callback<&YR_UnitOverrideV1::decide>(&registry); };
    assert(!decide());
    units.decide=[](const YR_UnitFactsV1*,YR_UnitChoiceV1*) { return 0; };
    assert(decide());
    units.decide=[](const YR_UnitFactsV1* in,YR_UnitChoiceV1* out) {
        if (in->operation!=YR_DECIDE_AIM) return 0;
        out->value=in->data.choice.a==0;
        return 1;
    };
    YR_UnitFactsV1 aim{};
    aim.operation=YR_DECIDE_AIM;
    YR_UnitChoiceV1 picked{sizeof(picked),-1};
    assert(decide()(&aim,&picked)==1 && picked.value==1);
    aim.operation=YR_DECIDE_PATROL;
    assert(!decide()(&aim,&picked));
    units.semantics=2;
    assert(!decide());
    units.semantics=1;
    --units.struct_size;
    assert(!decide());
    registry.context=nullptr;
    assert(!decide());
    YR::Spawn::Config roster{};
    roster.playerCount=2;
    roster.aiPlayers=6;
    roster.slots[0].spectator=true;
    assert(!roster.ShowOnObserverSidebar(0,true) && roster.ShowOnObserverSidebar(1,true));
    assert(!roster.ShowOnObserverSidebar(2,false));
    roster.observerShowAI=true;
    assert(roster.ShowOnObserverSidebar(7,false) && !roster.ShowOnObserverSidebar(8,true));
    roster.observerShowAI=false;
    roster.replaySpectator=true;
    assert(roster.ShowOnObserverSidebar(7,false) && !roster.ShowOnObserverSidebar(0,true));
    roster={};
    assert(!roster.ShowOnObserverSidebar(7,false));
}
