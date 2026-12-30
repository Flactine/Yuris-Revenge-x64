// SPDX-License-Identifier: GPL-3.0-or-later
// Test DLL. Compile with only the distributed SDK and the test contract.
#include "yrpp_a_probe.h"
#include <yrpp_services.hpp>
#include <unit_policy.h>
#include <yrpp_a_sync_api.h>
#include <yrpp_a_space_api.h>
#include <yrpp_a_actions_api.h>
#include <cstring>
#include <bit>
namespace {
YR_TestInput input{};
YR_TestResult result{};
int seatedType=-1,seatedReload=-1,medType=-1;
const YR_ModulesV1* modules;
const YR_ModuleSyncV1* syncApi;
void __cdecl Key(void*,const YR_SyncInputV1* n) {
    if (n->key==78) {
        uint8_t byte=77;
        if (syncApi->submit_selection(2,&byte,1)!=YR_SIM_BAD_ARGUMENT ||
            syncApi->submit_selection(1,nullptr,1)!=YR_SIM_BAD_ARGUMENT) ++result.errors;
        result.accepted=syncApi->submit_selection(1,&byte,1);
        if (result.accepted>0 && syncApi->submit(1,&byte,1)!=YR_SIM_DENIED) ++result.errors;
        return;
    }
    if (n->key!=77) return;
    uint8_t byte=77;
    if (syncApi->submit(2,&byte,1)!=YR_SIM_BAD_ARGUMENT || syncApi->submit(1,&byte,1)!=YR_SIM_QUEUED ||
        syncApi->submit(1,&byte,1)!=YR_SIM_DENIED) ++result.errors;
}
const YR_WorldV1* world;
const YR_SpaceV1* spaceApi;
const YR_ActionsV1* actions;
const YR_QuickActionsV1* quickActions;
int32_t __cdecl PlanExpiry(void*,const YR_AnimationEndV1* e,YR_PlacementV1* request) {
    // Offline placement may append YR_AnimationOriginV1 to this prefix.
    if (!e || e->struct_size<sizeof(*e)) { ++result.errors; return 0; }
    if (input.command!=TestExpiry || e->type!=input.scene.id) return 0;
    if (request->owner.id!=input.owner.id ||
        request->cell.x!=input.cell.x || request->cell.y!=input.cell.y) ++result.errors;
    request->type=input.type;
    request->facing=192;
    request->strength=29;
    return 1;
}
void __cdecl EndExpiry(void*,const YR_AnimationEndV1*,int32_t code,const YR_TechnoRefV1* out) {
    ++result.expiryCalls;
    result.accepted=code;
    result.ref=*out;
}
int32_t __cdecl ScatterParent(void*,const YR_TechnoRefV1* child,YR_TechnoRefV1* parent) {
    if (input.command!=TestScatter || child->id!=input.rider.id ||
        child->registration!=input.rider.registration || child->generation!=input.rider.generation) return 0;
    *parent=input.actor;
    return YR_SCATTER_PARENT | YR_SCATTER_OCCUPIES;
}
int32_t __cdecl Crew(void*,const char* country,int32_t owner,int32_t fallback) {
    if (!country || owner<=0 || std::strcmp(country,"TESTHOUSE")) return -1;
    return fallback==0 ? 1 : INT32_MAX;
}
int32_t __cdecl Warp(void*,const YR_WarpStageV1* q,YR_WarpEffectV1* out) {
    if (!q || !out || q->struct_size!=sizeof(*q) || out->struct_size!=sizeof(*out) ||
        !q->actor.registration || q->type<0 || q->actor.kind!=YR_TECHNO_UNIT) return 0;
    if (q->choice>=0) {
        if (q->stage!=YR_SHIFT_IN || q->choice>=2) return 0;
        out->animation=q->choice;
        return 1;
    }
    if (q->stage==YR_SHIFT_IN) out->choices=2;
    if (q->stage==YR_WARP_OUT) ++result.departures;
    if (q->stage==YR_WARP_IN) ++result.arrivals;
    result.lastDistance=q->distance;
    out->animation=0;
    if (q->stage==YR_WARP_OUT && q->distance<q->threshold) out->animation=-2;
    if (q->stage==YR_WARP_IN && q->distance>=q->threshold) out->weapon=INT32_MAX;
    if (q->distance==64 && (q->stage==YR_WARP_OUT || q->stage==YR_WARP_IN)) {
        out->animation=-1;
        out->weapon=q->stage==YR_WARP_IN ? 1 : 0;
        out->flags=q->stage==YR_WARP_IN ? YR_WARP_DAMAGE_CELLS : 0;
    }
    if (q->stage==YR_WARP_IN && q->distance==513) {
        out->weapon=0;
        out->flags=YR_WARP_DAMAGE_CELLS;
    }
    if (q->stage==YR_SHIFT_OUT) out->flags=YR_WARP_DAMAGE_CELLS;
    if (q->stage==YR_WARP_AWAY) --out->struct_size;
    return 1;
}
int32_t __cdecl Rate(void*,const YR_ParameterV1* q,YR_RateV1* out) {
    if (q->parameter==YR_RATE_IDLE && q->actor.kind==YR_TECHNO_UNIT && q->frame>0) {
        out->lower_bits=std::bit_cast<uint64_t>(25.);
        out->upper_bits=std::bit_cast<uint64_t>(88.5);
    } else if (q->parameter==YR_RATE_DUMP) {
        out->lower_bits=out->upper_bits=std::bit_cast<uint64_t>(14.5);
    } else {
        out->lower_bits=std::bit_cast<uint64_t>(78.);
        out->upper_bits=std::bit_cast<uint64_t>(1.);
    }
    return 1;
}
int32_t __cdecl Parameter(void*,const YR_ParameterV1* q,int32_t* out) {
    switch (q->parameter) {
    case YR_PARAM_SEATED_RELOAD:
        if (q->actor.kind!=YR_TECHNO_INFANTRY || q->type!=seatedType || seatedReload<0) return 0;
        *out=seatedReload;
        return 1;
    case YR_PARAM_DEPLOY_TYPE: case YR_PARAM_UNDEPLOY_TYPE:
        if (q->actor.kind!=YR_TECHNO_INFANTRY) return 0;
        *out=q->type+(q->parameter==YR_PARAM_DEPLOY_TYPE?1:-1);
        return 1;
    case YR_PARAM_CURLEY_SHUFFLE:
        if (q->actor.kind!=YR_TECHNO_AIRCRAFT) return 0;
        *out=q->value ? 2 : 1;
        return 1;
    case YR_PARAM_OPEN_WARP_CELLS: *out=2; return 1;
    case YR_PARAM_KEEP_WARP_CELLS: *out=1; return 1;
    case YR_PARAM_TUNNEL_DISTANCE: *out=6; return 1;
    case YR_PARAM_TUNNEL_PATH: *out=9; return 1;
    case YR_PARAM_DIG_START_TICKS: *out=7; return 1;
    case YR_PARAM_DIG_END_TICKS: *out=11; return 1;
    case YR_PARAM_TUNNEL_BASE: *out=41; return 1;
    case YR_PARAM_DIG_DOWN_BASE: *out=31; return 1;
    case YR_PARAM_DIG_UP_BASE: *out=24; return 1;
    case YR_PARAM_TUNNEL_Z: *out=-451; return 1;
    case YR_PARAM_DIG_UP: *out=-8; return 1;
    case YR_PARAM_WARP_CLEAR_TICKS: *out=12; return 1;
    case YR_PARAM_WARP_SPHERE_TICKS: *out=22; return 1;
    case YR_PARAM_WARP_MIN_TICKS: *out=4; return 1;
    case YR_PARAM_WARP_TRIGGER: *out=1; return 1;
    case YR_PARAM_WARP_FACTOR: *out=3; return 1;
    case YR_PARAM_WARP_MIN_DISTANCE: *out=60; return 1;
    case YR_PARAM_PRONE_CRAWL: *out=q->value; return 1;
    case YR_PARAM_PRONE_STILL: *out=-3; return 1;
    }
    if (q->parameter==YR_PARAM_HARVEST_RATE) { *out=7; return 1; }
    if (q->parameter!=YR_PARAM_MAX_SPEED || q->value!=31) return 0;
    *out=37;
    return 1;
}
const YR_SimulationV1* sim;
uint64_t prior;
const YR_ReferencesV1* refs;
const YR_DictionaryV1* dictionary;
struct Saved {
    YR_SavedActorV1 actor,family[4];
    YR_SavedObjectV1 scene,extra[4];
    YR_SavedTypeV1 type,types[YR_TYPE_SUPER+1];
    YR_SavedHouseV1 owner;
} saved{};
static_assert(sizeof(Saved)==116+4*sizeof(YR_SavedActorV1)+12*sizeof(YR_SavedTypeV1));
void __cdecl Dispatch(void*,uint64_t token,const YR_SimNoticeV1* event) {
    int32_t sample=-1;
    if (!token || sim->random_range(prior,2,2,&sample)!=YR_SIM_DENIED) result.errors|=2;
    if (sim->random_range(token,2,2,&sample)!=1 || sample!=2) result.errors|=4;
    prior=token;
    if (event->event) {
        if (event->size!=1 || event->data[0]!=77 || modules->variable(token,YR_DYNAMIC_READ,4,&result.value)!=1)
            ++result.errors;
        int32_t fromSave{};
        if (dictionary->access(token,0,YR_DYNAMIC_READ,-5,&fromSave)!=1 || fromSave!=42) result.errors|=128;
        if (event->struct_size>=sizeof(YR_SyncNoticeV1)) {
            auto& ext=*reinterpret_cast<const YR_SyncNoticeV1*>(event);
            if (ext.source_slot!=-1) {
                if (ext.source_id!=input.owner.id || ext.source_slot!=input.owner.slot || !ext.sequence)
                    ++result.errors;
                if (ext.selected.registration) result.ref=ext.selected;
                else if (ext.sequence!=1) ++result.errors;
                ++result.inputs;
            }
        }
        if (dictionary->access(token,1,YR_DYNAMIC_GET_OR_ZERO,-5,&fromSave)!=1 || fromSave!=-55) result.errors|=256;
        ++result.events;
        return;
    }
    ++result.calls;
    if (result.calls==1 && !result.restores) {
        uint8_t n=77;
        int32_t value=42;
        if (modules->variable(token,YR_DYNAMIC_DEFINE,4,&value)!=1) result.errors|=8;
        if (modules->enqueue(token,1,&n,1)!=YR_SIM_QUEUED) result.errors|=16;
        if (modules->persist(&input.actor,&saved.actor)!=1) result.errors|=32;
        if (dictionary->access(token,0,YR_DYNAMIC_PUT,-5,&value)!=1 ||
            dictionary->access(token,0,YR_DYNAMIC_DEFINE,-5,&value)!=YR_SIM_REJECTED ||
            dictionary->access(token,1,YR_DYNAMIC_READ,-5,&value)!=YR_SIM_REJECTED ||
            dictionary->access(token,1,YR_DYNAMIC_GET_OR_ZERO,-5,&value)!=YR_SIM_REJECTED || value!=0) result.errors|=64;
        value=-55;
        if (dictionary->access(token,1,YR_DYNAMIC_PUT,-5,&value)!=1) result.errors|=256;
    }
    YR_WorldOrderV1 order{sizeof(order),YR_ORDER_GUARD,input.actor,{},input.cell,input.owner.id,input.type.index};
    YR_SweepV1 sweep{sizeof(sweep),1,input.actor,input.owner.id,input.type.index,&input.cell};
    uint32_t index{};
    switch (input.command) {
    case TestBuildQuery: case TestBuildBegin: case TestBuildPause:
    case TestBuildResume: case TestBuildCancel: case TestBuildPlace: {
        YR_BuildOrderV1 request{sizeof(request),input.command-TestBuildQuery,input.owner,
            input.type.index,input.rider.id,input.cell};
        YR_BuildResultV1 reply{sizeof(reply)};
        result.accepted=actions->build_order(token,&request,&reply);
        result.value=int(reply.state);
        result.ref.id=reply.product_id;
        break;
    }
    case TestMobile: {
        YR_MobileSlotV1 slot{sizeof(slot)};
        result.accepted=spaceApi->mobile(input.actor.generation,-1,&slot);
        if (result.accepted==1 && slot.total>0)
            result.accepted=spaceApi->mobile(input.actor.generation,slot.total-1,&slot);
        result.ref=slot.object;
        break;
    }
    case TestDock: case TestUndock: {
        YR_DockV1 d{sizeof(d),7,input.actor,input.rider,input.owner.id,input.owner.id};
        result.accepted=spaceApi->dock(token,&d,input.command==TestUndock);
        break;
    }
    case TestTrack: case TestBadTrack: case TestResetTrack: {
        int track=input.command==TestTrack ? 0 : input.command==TestResetTrack ? -1 : 3;
        YR_TrackOrderV1 req{sizeof(req),track,input.owner.id,input.type.index,input.actor,input.cell,16,-32};
        result.accepted=spaceApi->force_track(token,&req);
        break;
    }
    case TestPlan: case TestCancelPlan:
        result.accepted=actions->plan_deploy(token,&input.actor,input.owner.id,input.type.index,input.cell,
            input.command==TestPlan?120u:0u);
        break;
    case TestChecked:
        result.accepted=actions->convert_checked(token,&input.actor,input.owner.id,input.rider.id,input.type,&result.ref);
        break;
    case TestStop: order.action=YR_ORDER_STOP; result.accepted=world->order(token,&order); break;
    case TestSettle: {
        uint32_t n=0;
        YR_SeatInfoV1 seat{};
        seat.cost=-1;
        if (actions->read_seats(&input.actor,nullptr,0,&n)!=1 || n!=1 ||
            actions->read_seats(&input.actor,&seat,0,&n)!=YR_SIM_BAD_ARGUMENT || n!=1 || seat.cost!=-1 ||
            actions->read_seats(&input.actor,&seat,1,&n)!=1 || n!=1 ||
            seat.member.registration!=input.rider.registration || seat.member.id!=input.rider.id ||
            seat.member_owner!=input.scene.id || seat.carrier_owner!=input.owner.id ||
            seat.cost!=133 || seat.size!=2.5 || !(seat.flags&YR_SEAT_PARASITE)) ++result.errors;
        YR_CargoSettlementV1 s{{sizeof(YR_TransportRequestV1),YR_CARGO_SETTLE,input.actor,input.rider,
            input.owner.id,input.scene.id,input.cell},0.5,50,1};
        if (actions->transport(token,&s.request)!=YR_SIM_BAD_ARGUMENT) ++result.errors;
        s.request.struct_size=sizeof(s);
        s.factor=-1;
        if (actions->transport(token,&s.request)!=YR_SIM_BAD_ARGUMENT) ++result.errors;
        s.factor=1.0e100;
        if (actions->transport(token,&s.request)!=YR_SIM_REJECTED) ++result.errors;
        s.factor=.5;
        result.accepted=actions->transport(token,&s.request);
        break;
    }
    case TestConsume: case TestConsumeCredit: {
        YR_TransportRequestV1 t{sizeof(t),uint32_t(input.command==TestConsume ? YR_CARGO_CONSUME : YR_CARGO_CONSUME_CREDIT),
            input.actor,input.rider,input.owner.id,input.scene.id,input.cell};
        result.accepted=actions->transport(token,&t);
        break;
    }
    case TestReloadPassenger: {
        YR_TransportRequestV1 t{sizeof(t),YR_CARGO_RELOAD,input.actor,input.rider,input.owner.id,input.scene.id,input.cell};
        result.accepted=actions->transport(token,&t);
        if (result.accepted==1 && actions->transport(token,&t)!=YR_SIM_REJECTED) ++result.errors;
        break;
    }
    case TestBoardOwned: case TestUnloadOwned: {
        YR_TransportRequestV1 t{sizeof(t),uint32_t(input.command==TestBoardOwned ? YR_CARGO_BOARD : YR_CARGO_UNLOAD),
            input.actor,input.rider,input.owner.id,input.scene.id,input.cell};
        result.accepted=actions->transport(token,&t);
        break;
    }
    case TestGarrison: case TestEvacuate: {
        YR_TransportRequestV1 t{sizeof(t),uint32_t(input.command==TestGarrison?YR_CARGO_GARRISON:YR_CARGO_EVACUATE),
            input.actor,input.rider,input.owner.id,input.scene.id,input.cell};
        result.accepted=actions->transport(token,&t);
        break;
    }
    case TestEnter: case TestAbort: {
        YR_TransportRequestV1 t{sizeof(t),uint32_t(input.command==TestEnter?YR_CARGO_ENTER:YR_CARGO_ABORT_ENTER),
            input.actor,input.rider,input.owner.id,input.owner.id,input.cell};
        result.accepted=actions->transport(token,&t);
        break;
    }
    case TestLift: case TestCancelLift: {
        YR_TransportRequestV1 t{sizeof(t),uint32_t(input.command==TestLift?YR_CARGO_LIFT:YR_CARGO_CANCEL_LIFT),
            input.actor,input.rider,input.owner.id,input.owner.id,input.cell};
        result.accepted=actions->transport(token,&t);
        break;
    }
    case TestDrop: case TestBooking: case TestRescue: {
        YR_TransportRequestV1 t{sizeof(t),uint32_t(input.command==TestBooking?YR_CARGO_RESERVE:input.command==TestDrop?YR_CARGO_DROP:YR_CARGO_RELEASE),
            input.actor,input.rider,input.owner.id,input.owner.id,input.cell};
        result.accepted=actions->transport(token,&t);
        break;
    }
    case TestSweep: {
        YR_WorldCellV1 turn[]{input.cell,input.cell,input.cell};
        --turn[1].x;
        ++turn[2].x;
        sweep.count=3;
        sweep.cells=turn;
        result.accepted=spaceApi->reserve(token,&sweep,&index);
        break;
    }
    case TestReserve: result.accepted=spaceApi->reserve(token,&sweep,&index); break;
    case TestFree: result.accepted=spaceApi->release(token,&input.actor); break;
    case TestMove: order.action=YR_ORDER_MOVE; [[fallthrough]];
    case TestGuard: result.accepted=world->order(token,&order); break;
    case TestConvert: result.accepted=world->convert(token,&input.actor,input.type,&result.ref); break;
    case TestBoard: result.accepted=world->board(token,&input.actor,&input.rider); break;
    case TestRelease: result.accepted=world->release_boarding(token,&input.actor,&input.rider); break;
    case TestUnload: result.accepted=world->unload(token,&input.actor,&input.rider,input.cell); break;
    case TestPlace: case TestShortPlace: {
        YR_PlacementV1 req{sizeof(req),233,input.type,input.owner,input.cell,37,-28,42};
        if (input.command==TestShortPlace) --req.struct_size;
        result.accepted=actions->place(token,&req,&result.ref);
        break;
    }
    case TestSpawn: result.accepted=world->spawn(token,input.type,input.owner,input.cell,64,&result.ref); break;
    }
}
void __cdecl After(void*,uint64_t token,int32_t) {
    int32_t number{};
    if (token==prior || modules->variable(prior,YR_DYNAMIC_READ,4,&number)!=YR_SIM_DENIED ||
        modules->variable(token,YR_DYNAMIC_READ,4,&number)!=1 || number!=42) ++result.errors;
    ++result.post;
}
void __cdecl Mission(void*,const YR_MissionNoticeV1* n) {
    if (!n->actor.registration || world->order(prior,nullptr)!=YR_SIM_DENIED) ++result.errors;
    ++result.missions;
}
int32_t __cdecl Save(void*,uint8_t* data,uint32_t size) {
    if (size!=sizeof(saved)) return 0;
    if (input.scene.registration && (!refs->persist(&input.scene,&saved.scene) ||
        !refs->save_type(input.type,&saved.type) || !refs->save_house(input.owner,&saved.owner))) return 0;
    if (input.scene.registration) {
        for (int k=YR_TYPE_INFANTRY;k<=YR_TYPE_SUPER;++k) {
            YR_WorldTypeV1 type{input.type.generation,k,input.typeSlots[k]};
            if (!refs->save_type(type,&saved.types[k])) return 0;
            auto stale=type;
            --stale.generation;
            if (refs->save_type(stale,&saved.types[k])) return 0;
        }
        for (int k=0;k<4;++k) {
            if (input.family[k].kind!=k || !modules->persist(&input.family[k],&saved.family[k])) return 0;
        }
        auto invalid=input.owner;
        ++invalid.id;
        if (refs->save_house(invalid,&saved.owner)) return 0;
    }
    for (int i=0;i<4;++i) {
        saved.extra[i]={};
        if (input.extra[i].registration && !refs->persist(input.extra+i,saved.extra+i)) return 0;
    }
    std::memcpy(data,&saved,sizeof(saved));
    return size==sizeof(saved);
}
int32_t __cdecl Validate(void*,const uint8_t*,uint32_t size) { return size==sizeof(saved); }
int32_t __cdecl Restore(void*,const uint8_t* data,uint32_t,YR_RebindActorV1 bind) {
    std::memcpy(&saved,data,sizeof(saved));
    ++result.restores;
    if (!bind(saved.actor,&result.ref)) return 0;
    if (saved.scene.kind) {
        auto bad=saved.scene;
        ++bad.ordinal;
        if (refs->bind(&bad,&result.scene) || !refs->bind(&saved.scene,&result.scene) ||
            !refs->valid(&result.scene) || !refs->bind_house(&saved.owner,&input.owner) ||
            !refs->bind_type(&saved.type,&input.type)) return 0;
        auto wrong=saved.type;
        wrong.name[0]^=7;
        if (refs->bind_type(&wrong,&input.type)) return 0;
        for (int k=0;k<4;++k) {
            if (!bind(saved.family[k],&input.family[k]) || input.family[k].kind!=k ||
                input.family[k].generation!=input.owner.generation || input.family[k].id!=saved.family[k].id)
                return 0;
            auto invalid=saved.family[k];
            invalid.kind=(k+1)%4;
            if (bind(invalid,&input.family[k]) || input.family[k].kind!=k) return 0;
        }
        auto badOwner=saved.owner;
        ++badOwner.id;
        if (refs->bind_house(&badOwner,&input.owner) || input.owner.id!=saved.owner.id) return 0;
        for (int k=YR_TYPE_INFANTRY;k<=YR_TYPE_SUPER;++k) {
            auto foreign=saved.types[k];
            YR_WorldTypeV1 rebound{};
            if (!refs->bind_type(&foreign,&rebound) || rebound.generation!=input.owner.generation ||
                rebound.kind!=k || rebound.index!=foreign.index) return 0;
            input.typeSlots[k]=rebound.index;
            foreign.index=-1;
            if (refs->bind_type(&foreign,&rebound) || rebound.index!=saved.types[k].index) return 0;
            foreign=saved.types[k];
            std::memset(foreign.name,'X',sizeof(foreign.name));
            if (refs->bind_type(&foreign,&rebound)) return 0;
        }
        input.scene=result.scene;
        for (int i=0;i<4;++i) if (saved.extra[i].kind) {
            auto invalid=saved.extra[i];
            ++invalid.identity;
            if (refs->bind(&invalid,result.extra+i) || !refs->bind(saved.extra+i,result.extra+i)) return 0;
            input.extra[i]=result.extra[i];
        }
    }
    return 1;
}
int32_t __cdecl Transition(void* context,const YR_TransitionInputV1* q) {
    if (context!=&result || !q || q->struct_size<sizeof(*q) || !q->actor.registration ||
        q->actor.kind!=YR_TECHNO_UNIT || q->owner<0 || q->max_strength<=0 ||
        actions->transitions(0,nullptr,nullptr)) { ++result.errors; return -1; }
    if (q->reason==YR_TRANSITION_CAPTURE)
        return q->previous_owner>=0 && q->previous_owner!=q->owner && q->human!=q->previous_human ?
            q->type+(q->human ? -1 : 1) : -1;
    if (q->previous_owner!=-1) ++result.errors;
    if (q->reason==YR_TRANSITION_AMMO)
        return q->ammo==9 ? INT32_MAX : (q->ammo>=1 && q->ammo<=3 ? q->type+1 : -1);
    if (q->reason==YR_TRANSITION_HEALTH)
        return q->strength*4>q->max_strength && q->strength*2<=q->max_strength ? q->type+1 : -1;
    ++result.errors;
    return -1;
}
void __cdecl ObserveCargo(void*,const YR_CargoNoticeV1* notice) {
    if (!notice || notice->struct_size<sizeof(*notice)) { ++result.errors; return; }
    if (notice->reason==YR_CARGO_RETIRED) return;
    if (notice->reason!=YR_CARGO_TICK || !notice->actor.registration) ++result.errors;
    ++result.cargoTicks;
    result.cargoType=notice->type;
    result.cargoSeats=notice->passengers;
}
void __cdecl Configure(void*,const YR_SidebarConfigV2* cfg,int32_t kind,int32_t index,const char* name) {
    if (!cfg) { result.configs=0; seatedType=seatedReload=medType=-1; return; }
    if (kind==YR_TECHNO_INFANTRY && name && !std::strcmp(name,"A_RELOAD")) {
        char value[8]{};
        seatedType=index;
        seatedReload=-1;
        if (cfg->read && cfg->read(cfg->context,YR_INI_MAP,name,"TestAutoReload",value,sizeof(value)) &&
            (value[0]=='0' || value[0]=='1') && !value[1]) seatedReload=value[0]-'0';
    }
    if (kind==YR_TECHNO_INFANTRY && name && !std::strcmp(name,"A_OCCUPANT")) medType=index;
    if (name && (!std::strcmp(name,"A_MED_EXCEPT") || !std::strcmp(name,"A_MED_ONLY"))) {
        const auto heal=actions->boarding_heal;
        const int count=actions->catalog(YR_TYPE_INFANTRY,-1,nullptr,0);
        const bool except=!std::strcmp(name,"A_MED_EXCEPT");
        if (medType<0 || medType>=count || !heal(YR_TECHNO_INFANTRY,-1,except) ||
            !heal(YR_TECHNO_INFANTRY,medType,except) || !heal(YR_TECHNO_INFANTRY,medType,!except) ||
            heal(YR_TECHNO_INFANTRY,medType,2) || heal(YR_TECHNO_INFANTRY,count,1) ||
            heal(YR_TECHNO_INFANTRY,-2,1) || heal(YR_TECHNO_BUILDING,-1,1)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_KEEP_SEATS")) {
        if (!actions->survivors(YR_SURVIVOR_DEFAULT) ||
            !actions->survivors(YR_DRIVER_KEEP_PASSENGERS|YR_DRIVER_KILL_PASSENGERS|YR_SURVIVOR_TAG_PASSENGERS) ||
            actions->survivors(32)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_NO_TAG") && !actions->survivors(0)) ++result.errors;
    if (name && !std::strncmp(name,"A_FREE_",7)) {
        if (actions->survivors(0)) ++result.errors;
        const auto mode=uint32_t(name[7]-'0');
        if (!actions->slave_release(YR_SLAVE_NATIVE) || !actions->slave_release(mode) ||
            actions->slave_release(YR_SLAVE_SUICIDE+1)) ++result.errors;
    }
    if (name && (!std::strcmp(name,"A_SYNC") || !std::strcmp(name,"A_KEEP") || !std::strcmp(name,"A_UNSYNC"))) {
        YR_CabinV1 c{sizeof(c),YR_CABIN_SYNC_OWNER,0,0,1.,1.};
        if (!std::strcmp(name,"A_KEEP")) c.flags|=YR_CABIN_KEEP_OWNER;
        if (!std::strcmp(name,"A_UNSYNC")) c.flags=YR_CABIN_NO_SYNC_OWNER;
        if (!actions->cabin(&c)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_SEATED")) {
        YR_CabinV1 c{sizeof(c),YR_CABIN_STOP_RIDER,0,1,1.,.5};
        if (!actions->cabin(&c)) ++result.errors;
    }
    if (name && (!std::strcmp(name,"A_POWER") || !std::strcmp(name,"A_ARMOR"))) {
        YR_CrushLevelsV1 row{{sizeof(row),YR_CRUSH_LEVELS|YR_CRUSH_NATIVE_MOTION,0,0,0},
            {-1,5,11},{5,6,10},{12,3,11},4,10,5};
        if (!actions->crush(&row.motion)) ++result.errors;
        row.motion.struct_size=sizeof(row.motion);
        if (actions->crush(&row.motion)) ++result.errors;
        row.motion.struct_size=sizeof(row);
        row.attack[1]=-2;
        if (actions->crush(&row.motion)) ++result.errors;
        row.attack[1]=0;
        row.deployed[2]=-1;
        if (actions->crush(&row.motion)) ++result.errors;
        row.deployed[2]=0;
        row.wall=-1;
        if (actions->crush(&row.motion)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_LEECH")) {
        const int wh=actions->catalog(YR_TYPE_WARHEAD,-1,nullptr,0)-1;
        const int sys=actions->catalog(YR_TYPE_SYSTEM,-1,nullptr,0)-1;
        const int anim=actions->catalog(YR_TYPE_ANIM,-1,nullptr,0)-1;
        YR_ParasiteV1 row{sizeof(row),0,-1,YR_PARASITE_OFF,YR_PARASITE_OFF};
        if (!actions->parasite(&row)) ++result.errors;
        row={sizeof(row),YR_CULL_UNIT|YR_CULL_AIRCRAFT,wh,sys,anim};
        if (wh<1 || sys<0 || anim<0 || !actions->parasite(&row)) ++result.errors;
        row.struct_size--;
        if (actions->parasite(&row)) ++result.errors;
        row.struct_size++;
        row.cull=8;
        if (actions->parasite(&row)) ++result.errors;
        row.cull=0;
        row.warhead=wh+1;
        if (actions->parasite(&row)) ++result.errors;
        row.warhead=wh;
        row.system=sys+1;
        if (actions->parasite(&row)) ++result.errors;
        row.system=-3;
        if (actions->parasite(&row)) ++result.errors;
        row.system=-1;
        row.grapple=anim+1;
        if (actions->parasite(&row)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_NOSLOW")) {
        YR_CrushV1 crush{sizeof(crush),YR_CRUSH_SKIP|YR_CRUSH_OVERLAY,0.f,.1f,1.};
        if (!actions->crush(&crush)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_MOTION")) {
        YR_CrushV1 crush{sizeof(crush),YR_CRUSH_VEHICLE|YR_CRUSH_CUSTOM_STEP,-.125f,.03125f,.625};
        if (!actions->crush(nullptr) || !actions->crush(&crush)) ++result.errors;
        crush.cap=1.1;
        if (actions->crush(&crush)) ++result.errors;
        crush.cap=0.;
        crush.struct_size=0;
        if (actions->crush(&crush)) ++result.errors;
        const int n=actions->catalog(YR_TYPE_ANIM,-1,nullptr,0);
        int32_t ids[]={n-1,n-2};
        YR_CloakV1 hide{sizeof(hide),YR_HIDE_BLOCKED|YR_HIDE_LOW_HP|YR_HIDE_CRUSH|YR_HIDE_EJECT,ids,ids+1,2,1};
        if (n<2 || !actions->cloak(nullptr) || !actions->cloak(&hide)) ++result.errors;
        ids[1]=n;
        if (actions->cloak(&hide)) ++result.errors;
        hide.enter=nullptr;
        if (actions->cloak(&hide)) ++result.errors;
        hide.struct_size=0;
        if (actions->cloak(&hide)) ++result.errors;
        YR_CabinV1 c{sizeof(c)-1,95,3,0,1.5,1.};
        if (actions->cabin(&c)) ++result.errors;
        ++c.struct_size;
        if (!actions->cabin(nullptr) || !actions->cabin(&c)) ++result.errors;
        // Bit 10 now enables transport range modifiers. Keep the working
        // cabin rules installed while probing an actually unsupported bit.
        c.flags |= YR_CABIN_TRANSPORT_RANGE_MODIFIERS;
        if (!actions->cabin(&c)) ++result.errors;
        c.flags=0x80000000u;
        if (actions->cabin(&c)) ++result.errors;
        c.flags=YR_CABIN_KEEP_OWNER;
        if (actions->cabin(&c)) ++result.errors;
        c.flags=YR_CABIN_SYNC_OWNER|YR_CABIN_NO_SYNC_OWNER;
        if (actions->cabin(&c)) ++result.errors;
        YR_JetTiltV1 tilt{sizeof(tilt),1,1,1,1};
        if (!actions->jet_tilt(nullptr) || !actions->jet_tilt(&tilt)) ++result.errors;
        tilt.struct_size=0;
        if (actions->jet_tilt(&tilt)) ++result.errors;
        const auto set=actions->movement;
        if (set(YR_MOVE_COUNT,0) || set(YR_MOVE_JET_SPEED_TYPE,512) || set(YR_MOVE_SINK_SPEED,0) ||
            set(YR_MOVE_SINKABLE,2) || set(YR_MOVE_FLIGHT_CLIMB,1) || !set(YR_MOVE_JET_SPEED_TYPE,4) ||
            !set(YR_MOVE_BALLOON_PATH,1) || !set(YR_MOVE_JET_PREDICT,1) || !set(YR_MOVE_JET_NO_STOP,1) || !set(YR_MOVE_JET_IGNORE_BUILDINGS,1) ||
            !set(YR_MOVE_SINK_SPEED,11) || !set(YR_MOVE_SINKABLE,0) || !set(YR_MOVE_SQUID_SINK,0)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_FIXED_SHOT") && !actions->movement(YR_MOVE_TRACE_MISSILE,0)) ++result.errors;
    if (name && !std::strcmp(name,"A_CRUISE")) {
        const auto set=actions->movement;
        if (set(YR_MOVE_SINKABLE,0) || set(YR_MOVE_FLIGHT_CLIMB,-2) || set(YR_MOVE_FLIGHT_DESCENT,65536) ||
            !set(YR_MOVE_FLIGHT_CLIMB,0) || !set(YR_MOVE_FLIGHT_CLIMB,-1) || !set(YR_MOVE_FLIGHT_CLIMB,23) ||
            !set(YR_MOVE_FLIGHT_DESCENT,8) || !set(YR_MOVE_ATTACK_SCATTER,0) || !set(YR_MOVE_TRACE_MISSILE,1)) ++result.errors;
    }
    if (name && !std::strncmp(name,"A_PITCH",7)) {
        const int count=actions->catalog(YR_TYPE_BULLET,-1,nullptr,0);
        if (count<=0 || actions->initial_facing(-1,1) || actions->initial_facing(count,1) ||
            actions->initial_facing(count-1,3) || !actions->initial_facing(count-1,name[7]-'1')) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_DOCK")) {
        if (!actions->reserve_dock(0) || !actions->reserve_dock(1) || actions->reserve_dock(2)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_QUOTE")) {
        if (!quickActions || &quickActions->base.base.base!=actions ||
            actions->struct_size<sizeof(*quickActions) || !quickActions->quick_quote ||
            !quickActions->quick_quote([](void*,const YR_QuickUnloadV1* r) {
                ++result.unloads;result.cash=r->cash_delta;result.completed=r->completed;
            },[](void*,const YR_QuickQuoteV1* q,YR_QuickCashV1* a)->int32_t {
                if (!q || !a || q->struct_size!=sizeof(*q) || a->struct_size!=sizeof(*a) ||
                    !q->vehicle.registration || !q->dock.registration || q->multiplier!=.5) {
                    ++result.errors;return 0;
                }
                for (int i=0;i<4;++i) if (q->amount[i]>0) {
                    if (q->price[i]!=10) ++result.errors;
                    if (q->amount[i]==2) return 0;
                    a->cash[i]=q->amount[i]==3 ? -1 : 123;
                }
                return 1;
            },&result)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_QUICK")) {
        if (actions->slave_release(YR_SLAVE_MASTER)) ++result.errors;
        if (actions->quick_unload(nullptr,&result) || !actions->quick_unload(nullptr,nullptr) ||
            !actions->quick_unload([](void* ctx,const YR_QuickUnloadV1* r) {
                if (ctx!=&result || !r || r->struct_size<sizeof(*r) ||
                    !r->vehicle.registration || !r->dock.registration) { ++result.errors; return; }
                ++result.unloads;
                result.completed=r->completed;
                result.cash=r->cash_delta;
                std::memcpy(result.removed,r->removed,sizeof(result.removed));
            },&result)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_FAST")) {
        if (!actions->fast_board(0) || !actions->fast_board(384) ||
            actions->fast_board(-1) || actions->fast_board(131073)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_OMNI")) {
        const int last=actions->catalog(YR_TYPE_WEAPON,-1,nullptr,0)-1;
        if (last<2 || !actions->omni_aim(-1,YR_OMNI_BODY|YR_OMNI_REARM|YR_OMNI_TURRET) ||
            !actions->omni_aim(last-1,YR_OMNI_BODY) || !actions->omni_aim(last,0) ||
            actions->omni_aim(last+1,0) || actions->omni_aim(-2,0) ||
            actions->omni_aim(-1,YR_OMNI_REARM) || actions->omni_aim(-1,8)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_IMPACT")) {
        const int last=actions->catalog(YR_TYPE_WARHEAD,-1,nullptr,0)-1;
        if (last<2 || !actions->hit_rule(-1,YR_DURATION_ADD,0) ||
            !actions->hit_rule(last-1,YR_DURATION_SUBTRACT,0) ||
            !actions->hit_rule(last,YR_DURATION_NATIVE,1) ||
            actions->hit_rule(-2,YR_DURATION_MAX,0) || actions->hit_rule(last+1,0,0) ||
            actions->hit_rule(-1,YR_DURATION_DIVIDE+1,0) || actions->hit_rule(-1,0,2)) ++result.errors;
    }
    if (name && !std::strncmp(name,"A_HP_",5)) {
        if (kind==YR_TECHNO_BUILDING) {
            const bool range=!std::strcmp(name,"A_HP_RANGE");
            const bool zero=!std::strcmp(name,"A_HP_ZERO");
            const double low=zero ? 0 : (range ? 0.25 : 0.375);
            if (!actions->initial_health(44,low,range ? 0.75 : low) ||
                actions->initial_health(-1,0,1) || actions->initial_health(0,0.75,0.25) ||
                actions->initial_health(0,0,1.01) || actions->initial_health(0,-1,1) ||
                actions->initial_health(0,std::bit_cast<double>(0x7ff8000000000000ull),1)) ++result.errors;
        } else {
            if (!actions->initial_health(21+kind,-1,-1) || actions->initial_health(12,0,1)) ++result.errors;
        }
    }
    if (name && (!std::strcmp(name,"A_HALF") || !std::strcmp(name,"A_FULL"))) {
        if (!quickActions || !quickActions->base.base.watch_cargo ||
            !quickActions->base.base.watch_cargo(ObserveCargo) ||
            quickActions->base.base.watch_cargo(ObserveCargo)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_CAPTURE_ONLY") &&
        !actions->transitions(YR_TRANSITION_CAPTURE,Transition,&result)) ++result.errors;
    if (name && (!std::strcmp(name,"A_LOW") || !std::strcmp(name,"A_HALF"))) {
        const auto reason=!std::strcmp(name,"A_LOW") ? YR_TRANSITION_AMMO : YR_TRANSITION_HEALTH;
        if (!actions->transitions(reason|YR_TRANSITION_CAPTURE,Transition,&result) ||
            actions->transitions(8,Transition,&result) || actions->transitions(1,nullptr,nullptr) ||
            actions->transitions(0,Transition,nullptr)) ++result.errors;
    }
    if (name && (!std::strcmp(name,"A_CRUISE") || !std::strcmp(name,"A_HANGAR"))) {
        YR_SpawnSlotsV1 slots{sizeof(slots),uint32_t(kind==YR_TECHNO_BUILDING ?
            YR_SPAWN_POWER_LOSS : YR_SPAWN_INTERCEPT_DEATH),-1,-1,0,nullptr,nullptr};
        if (!actions->spawn_slots(&slots)) ++result.errors;
    }
    if (name && (!std::strcmp(name,"A_LOSS") || !std::strcmp(name,"A_EVAC"))) {
        const int w=actions->catalog(YR_TYPE_WARHEAD,-1,nullptr,0)-1;
        const uint32_t common=kind==YR_TECHNO_INFANTRY ? YR_LOSS_RANDOM_SEQUENCE : 0u;
        YR_LossRuleV1 pair[]{{w,YR_LOSS_NO_CREW|YR_LOSS_NO_OCCUPANTS,17},{w-1,YR_LOSS_NO_PASSENGERS,2}};
        if (w<1 || actions->loss_rules(common,pair,2)!=1) ++result.errors;
        pair[0].warhead=w-1;
        if (actions->loss_rules(0,pair,2)) ++result.errors;
        pair[0].warhead=w+1;
        if (actions->loss_rules(0,pair,1) || actions->loss_rules(0,nullptr,1) ||
            actions->loss_rules(16,nullptr,0) || actions->loss_rules(0,pair,65537)) ++result.errors;
        pair[0].warhead=w;
        pair[0].sequence=-1;
        if (actions->loss_rules(0,pair,1)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_BAYS_LAST")) {
        const int n=actions->catalog(YR_TYPE_AIRCRAFT,-1,nullptr,0);
        int32_t ids[]{n-2,n-2,n-1,-1};
        YR_SpawnSlotsV1 slots{sizeof(slots),YR_SPAWN_LAST_MISSING,1,7,4,ids};
        if (n<3 || !actions->spawn_slots(&slots)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_OVERRIDE")) {
        const int w=actions->catalog(YR_TYPE_WARHEAD,-1,nullptr,0)-1;
        YR_LossRuleV1 replacement{w,YR_LOSS_REPLACE_FLAGS|YR_LOSS_NO_OCCUPANTS,3};
        if (w<1 || actions->loss_rules(YR_LOSS_REPLACE_FLAGS,nullptr,0) ||
            !actions->loss_rules(YR_LOSS_RANDOM_SEQUENCE|YR_LOSS_NO_CREW,&replacement,1)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_BAYS")) {
        const int n=actions->catalog(YR_TYPE_AIRCRAFT,-1,nullptr,0);
        int32_t ids[]{n-2,n-2,n-1,-1};
        YR_SpawnSlotsV1 slots{sizeof(slots),YR_SPAWN_PROMOTE|YR_SPAWN_RECALL_GREEN|
            YR_SPAWN_BURST_OFFSETS|YR_SPAWN_ATTACK_NOW|YR_SPAWN_TURRET_FACING,1,7,4,ids};
        YR_SpawnRecoveryV1 recovery{sizeof(recovery),0,0,81,5,0,nullptr};
        slots.recovery=&recovery;
        slots.flags|=YR_SPAWN_LIMIT_RANGE;
        slots.normal_range=256;
        slots.elite_range=768;
        YR_FiringPortV1 port{2,0,0,66};
        if (n<3 || actions->spawn_slots(&slots)!=1 || actions->firing_ports(&port,1,0)!=1) ++result.errors;
        ids[0]=n;
        if (actions->spawn_slots(&slots)) ++result.errors;
        slots.count=0;
        recovery.range=-2;
        if (actions->spawn_slots(&slots)) ++result.errors;
        recovery.range=5;
        recovery.count=1;
        if (actions->spawn_slots(&slots)) ++result.errors;
        recovery.count=0;
        slots.flags=512;
        if (actions->spawn_slots(&slots)) ++result.errors;
        slots.flags=0;
        slots.delay=-2;
        if (actions->spawn_slots(&slots)) ++result.errors;
        slots.delay=-1;
        slots.initial=-2;
        if (actions->spawn_slots(&slots)) ++result.errors;
        slots.initial=0;
        slots.struct_size=offsetof(YR_SpawnSlotsV1,recovery)-1;
        if (actions->spawn_slots(&slots)) ++result.errors;
    }
    if (name && (!std::strcmp(name,"A_NEXT") || !std::strcmp(name,"A_NETWORK"))) {
        YR_FiringPortV1 ports[]{{0,64,0,37},{7,0,0,83},{65535,0,0,-12}};
        if (actions->firing_ports(ports,3,YR_PORT_ON_BODY|YR_PORT_VEHICLES)!=1 ||
            actions->firing_ports(nullptr,1,0) || actions->firing_ports(ports,1,4) ||
            actions->firing_ports(ports,65537,0)) ++result.errors;
        ports[1].slot=0;
        if (actions->firing_ports(ports,2,0)) ++result.errors;
        ports[1].slot=65536;
        if (actions->firing_ports(ports,2,0)) ++result.errors;
        ports[1].slot=5;
        ports[1].height=-32769;
        if (actions->firing_ports(ports,2,0)) ++result.errors;
    }
    if (name && (!std::strcmp(name,"A_MASK") || !std::strcmp(name,"A_NETWORK"))) {
        const int t=actions->catalog(YR_TYPE_TERRAIN,-1,nullptr,0);
        const int choices[]{t-1,t-2,t-1};
        const int n=t>1 ? 3 : 1;
        if (actions->disguises(kind,index,choices,n)!=1 ||
            actions->disguises(YR_TECHNO_INFANTRY,index,nullptr,-1) ||
            actions->disguises(kind,-1,&t,1) || actions->disguises(kind,INT32_MAX,nullptr,0) ||
            actions->disguises(kind,index,nullptr,1) || actions->disguises(kind,index,nullptr,-2)) ++result.errors;
    }
    if (name && !std::strcmp(name,"A_MASK") && !actions->movement(YR_MOVE_DISGUISE_SPEED,1)) ++result.errors;
    if (name && !std::strcmp(name,"A_EMPTY") && actions->disguises(kind,-1,nullptr,0)!=1) ++result.errors;
    if (name && !std::strcmp(name,"A_AGENT") &&
        (actions->disguises(kind,index,nullptr,-1)!=1 || actions->disguises(kind,index,nullptr,0))) ++result.errors;
    if (!name || std::strcmp(name,"A_NETWORK")) return;
    char bound[32]{'!'};
    const int count=actions->catalog(YR_TYPE_ANIM,-1,nullptr,0);
    const int terrain=actions->catalog(YR_TYPE_TERRAIN,-1,nullptr,0);
    if (count<1 || terrain<1 || actions->catalog(YR_TYPE_ANIM,count,nullptr,0)!=-1 ||
        actions->catalog(YR_TYPE_ANIM,count-1,bound,2)!=-1 || bound[0]!='!' ||
        actions->catalog(YR_TYPE_ANIM,count-1,bound,sizeof(bound))!=1 || std::strcmp(bound,"A_CFG_FX") ||
        actions->catalog(YR_TYPE_TERRAIN,terrain-1,bound,sizeof(bound))!=1 || std::strcmp(bound,"A_CFG_TREE") ||
        actions->catalog(YR_CATALOG_TIBERIUM,-1,nullptr,0)<0 ||
        actions->catalog(YR_CATALOG_OVERLAY,-1,nullptr,0)<0 ||
        actions->catalog(YR_CATALOG_SOUND,-1,nullptr,0)<0 ||
        actions->catalog(-1,-1,nullptr,0)!=-1) ++result.errors;
    char out[8]{};
    if (kind<0 || index<0 || cfg->side || cfg->localize || !cfg->read ||
        cfg->read(cfg->context,YR_INI_PLAYER,name,"Test",out,sizeof(out)) ||
        !cfg->read(cfg->context,YR_INI_RULES,name,"Test",out,sizeof(out)) || out[0]!='7') ++result.errors;
    else ++result.configs;
}
void __cdecl Clear(void*) { seatedType=seatedReload=-1; ++result.clears; saved={}; result.ref={}; input={}; result.scene={};
    for (auto& old:result.extra) old={}; }
void __cdecl Set(const YR_TestInput* i) { input=*i; }
int32_t __cdecl Read(YR_TestResult* out) {
    *out=result;
    return modules->enqueue(prior,1,nullptr,0)==YR_SIM_DENIED && world->order(prior,nullptr)==YR_SIM_DENIED;
}
int32_t __cdecl Start(const YR_ExtensionHostV1*,void** state) { *state=&result;return 0; }
void __cdecl Stop(void*) {}
int32_t __cdecl Publish(void*,const YR_ServicesV1* s) {
    static const YR_TestProbe table{sizeof(table),Set,Read};
    auto publish=s->publish;
    static const YR_GroupOrderV1 group{sizeof(group),[](uint32_t stage,uint32_t count,int32_t type,
                                                        int32_t own,int32_t airborne)->int32_t {
        if (airborne) return 2; // out-of-contract answers cannot redirect clicks
        return (stage==YR_GROUP_HOVER || stage==YR_GROUP_CLICK) && count>=2 && type>=0 && own;
    }};
    if (auto err=publish(s->context,YR_GROUP_ORDER_SERVICE,1,&group,sizeof(group))) return err;
    static const YR_DisguiseViewV1 disguise{sizeof(disguise),[](const char* name)->int32_t {
        if (!std::strcmp(name,"TESTHOUSE")) return YR_BLINK_OWNER;
        if (!std::strcmp(name,"A_MASK_NONE")) return 0;
        if (!std::strcmp(name,"A_MASK_NEUTRAL")) return YR_BLINK_NEUTRAL;
        return 16;
    }};
    if (auto err=publish(s->context,YR_DISGUISE_VIEW_SERVICE,1,&disguise,sizeof(disguise))) return err;
    static const YR_LocalSessionV1 debug{sizeof(debug),
        [](uint32_t key,uint32_t modifiers,int32_t held)->int32_t {
            if (modifiers) return 0;
            if (key==120) return YR_LOCAL_TOGGLE;
            if (key==121) return YR_LOCAL_INSPECT;
            if (key==122) return YR_LOCAL_TOOL;
            if (key==123) return YR_LOCAL_INSPECT_SELECTED;
            if (key==124) return YR_LOCAL_TOOL_SELECTED;
            return held ? int32_t(key) : 0;
        },
        [](int32_t command,const YR_LocalObjectV1* v)->int32_t {
            return v && v->struct_size>=sizeof(*v) && v->actor.registration && v->name &&
                ((command==YR_LOCAL_TOOL && ((v->hovered && v->health==41) || (!v->hovered && v->health==42))) ||
                 (command==YR_LOCAL_INSPECT && !v->hovered && v->health==40));
        },
        [](int32_t frame,int32_t native,int32_t campaign)->int32_t {
            if (native==6) return 7;
            return campaign ? 3 : (frame%2 ? 0 : 5);
        }};
    if (auto err=publish(s->context,YR_LOCAL_SESSION_SERVICE,1,&debug,sizeof(debug))) return err;
    static const YR_ExperienceDisplayV1 xp{sizeof(xp),[](const char* name,int32_t cost,double ratio,
            double progress,double cap,int32_t* current,int32_t* maximum)->int32_t {
        if (!name || !current || !maximum || std::strcmp(name,"A_XP")) return 0;
        if (cost<0 || ratio!=3.) return 0;
        if (progress<0 || progress==1.25) { *current=10; *maximum=9; return 1; }
        const auto points=[](double rank) { return int(rank<=1. ? 100.*rank : 100.+200.*(rank-1.)); };
        *current=points(progress<cap ? progress : cap);
        *maximum=points(cap);
        return 1;
    }};
    if (auto err=publish(s->context,YR_EXPERIENCE_DISPLAY_SERVICE,1,&xp,sizeof(xp))) return err;
    static const YR_UnitPolicyV1 policy=[] {
        YR_UnitPolicyV1 p{sizeof(p)};
        p.traits=[](const char* name,uint32_t bytes)->const YR_UnitTraitsV1* {
            static const YR_UnitTraitsV1 traits=[] {
                YR_UnitTraitsV1 t{};
                t.flags=YR_LIFT_ENABLE|YR_LIFT_VEHICLES;
                t.lift_limit=2;
                t.lift_speed=1.;
                return t;
            }();
            return bytes==sizeof(traits) && name && !std::strcmp(name,"A_NEXT") ? &traits : nullptr;
        };
        p.gift=[](const char* name,int32_t elite,uint32_t bytes)->const YR_UnitGiftV1* {
            if (!name || bytes!=sizeof(YR_UnitGiftV1)) return nullptr;
            static const auto timed=[] {
                YR_UnitGiftV1 g{};
                g.plan.kind=YR_SPAWN_GIFT;
                g.plan.flags=YR_GIFT_EXPERIENCE|YR_GIFT_AMMO|YR_GIFT_REARM|YR_GIFT_TRANSFORM|YR_GIFT_GUARD;
                g.plan.count=g.plan.maximum=g.plan.delay=1;
                strcpy_s(g.plan.names[0],"A_REWARD");
                g.chance[0]=g.cumulative[0]=1.;
                g.health_number=37;
                return g;
            }();
            static const auto dying=[] {
                auto g=timed;
                g.plan.flags=YR_GIFT_DEATH;
                return g;
            }();
            static const auto selected=[] {
                auto g=timed;
                g.plan.delay=0;
                g.health_number=73;
                return g;
            }();
            static const auto unresolved=[] {
                auto g=selected;
                strcpy_s(g.plan.names[0],"A_GIFT_MISSING");
                return g;
            }();
            if (!std::strcmp(name,"A_GIFT_PICK")) return elite ? &selected : &timed;
            if (!std::strcmp(name,"A_GIFT_FAIL")) return elite ? &unresolved : &timed;
            if (elite) return nullptr;
            return !std::strcmp(name,"A_BOX") ? &timed : !std::strcmp(name,"A_DYING") ? &dying : nullptr;
        };
        p.spawn=[](const char* name,uint32_t bytes)->const YR_UnitSpawnV1* {
            if (!name || bytes!=sizeof(YR_UnitSpawnV1) || std::strcmp(name,"A_SQUAD")) return nullptr;
            static const auto squad=[] {
                YR_UnitSpawnV1 g{};
                g.kind=YR_SPAWN_SQUAD;
                g.flags=YR_SPAWN_CONTROL|YR_SQUAD_SUCCESSOR|YR_SQUAD_INHERIT_REFILL;
                g.count=2;
                g.retry=1;
                g.respawn=2;
                for (unsigned i=0;i<g.count;++i) strcpy_s(g.names[i],"A_REWARD");
                return g;
            }();
            return &squad;
        };
        p.lift=[](const YR_UnitTraitsV1* t,double size,int32_t allowed,int32_t ally,
                  int32_t occupied,int32_t busy,int32_t airborne)->int32_t {
            return allowed && ally && !occupied && !busy && !airborne && size<=t->lift_limit;
        };
        return p;
    }();
    if (auto err=publish(s->context,YR_UNIT_POLICY_SERVICE,1,&policy,sizeof(policy))) return err;
    return publish(s->context,"test.modules",1,&table,sizeof(table));
}
int32_t __cdecl Connect(void*,const YR_ServicesV1* s) {
    dictionary=YRpp::FindV1<YR_DictionaryV1>(s,YR_DICTIONARY_SERVICE);
    if (!dictionary || !dictionary->access || dictionary->access(0,0,YR_DYNAMIC_READ,1,nullptr)!=YR_SIM_DENIED) return 1;
    refs=YRpp::FindV1<YR_ReferencesV1>(s,YR_REFERENCES_SERVICE);
    if (!refs || !refs->track || !refs->valid || !refs->persist || !refs->bind ||
        !refs->save_type || !refs->bind_type || !refs->save_house || !refs->bind_house ||
        refs->track(0) || refs->track(0x80000000u) || !refs->track(YR_REF_ALL)) return 1;
    modules=YRpp::FindV1<YR_ModulesV1>(s,YR_MODULES_SERVICE);
    sim=YRpp::FindV1<YR_SimulationV1>(s,YR_SIMULATION_SERVICE);
    spaceApi=YRpp::FindV1<YR_SpaceV1>(s,YR_SPACE_SERVICE);
    if (!spaceApi || !spaceApi->mobile || !spaceApi->dock || !spaceApi->check || !spaceApi->reserve || !spaceApi->release ||
        spaceApi->reserve(0,nullptr,nullptr)!=YR_SIM_DENIED) return 1;
    world=YRpp::FindV1<YR_WorldV1>(s,YR_WORLD_SERVICE);
    if (!modules || !sim || !world || !modules->subscribe || !modules->enqueue ||
        !modules->persist || !modules->variable || !sim->random_range || !world->board ||
        !world->unload || !world->release_boarding || !world->spawn || !world->convert || !world->order) return 1;
    YR_SimModuleV1 a{sizeof(a),5,0x414141,42,1,sizeof(saved),nullptr,Dispatch,Save,Validate,Restore,Clear,Configure,Mission};
    --a.struct_size;
    if (modules->subscribe(&a)) return 1;
    ++a.struct_size;
    syncApi=YRpp::FindV1<YR_ModuleSyncV1>(s,YR_MODULE_SYNC_SERVICE);
    if (!syncApi || !syncApi->enable || !syncApi->submit || !syncApi->submit_selection ||
        syncApi->submit_selection(1,nullptr,0)!=YR_SIM_DENIED || syncApi->submit(1,nullptr,0)!=YR_SIM_DENIED) return 1;
    YR_SyncOptionsV1 opt{sizeof(opt),1,a.key,314,Key};
    const auto checksum=[](void*) -> uint64_t { return uint32_t(saved.actor.id); };
    actions=YRpp::FindV1<YR_ActionsV1>(s,YR_ACTIONS_SERVICE);
    quickActions=static_cast<const YR_QuickActionsV1*>(s->find(s->context,YR_ACTIONS_SERVICE,1,sizeof(YR_QuickActionsV1)));
    if (!actions || !actions->parasite || actions->parasite(nullptr) || !actions->read_seats || !actions->crush || actions->crush(nullptr) || !actions->cloak || actions->cloak(nullptr) ||
        !actions->cabin || actions->cabin(nullptr) || !actions->jet_tilt || actions->jet_tilt(nullptr) ||
        !actions->movement || actions->movement(0,1) || !actions->initial_facing || actions->initial_facing(0,1) ||
        !actions->reserve_dock || actions->reserve_dock(1) || !actions->boarding_heal || actions->boarding_heal(YR_TECHNO_INFANTRY,-1,1) ||
        !actions->survivors || actions->survivors(0) || !actions->slave_release || actions->slave_release(0) || !actions->quick_unload || actions->quick_unload(nullptr,nullptr) || !actions->fast_board || actions->fast_board(384) || !actions->omni_aim || actions->omni_aim(-1,0) || !actions->hit_rule || actions->hit_rule(-1,0,0) ||
        !actions->initial_health || actions->initial_health(1,-1,-1) ||
        !actions->transitions || actions->transitions(1,Transition,&result) ||
        !actions->loss_rules || actions->loss_rules(0,nullptr,0) || !actions->spawn_slots || actions->spawn_slots(nullptr) || !actions->disguises || actions->disguises(0,-1,nullptr,-1) || !actions->firing_ports || actions->firing_ports(nullptr,0,0) || !actions->catalog || actions->catalog(YR_TYPE_UNIT,-1,nullptr,0)!=-1 ||
        !actions->plan_deploy || !actions->parameters || !actions->transport || !actions->state || !actions->type_name ||
        actions->parameters(a.key,1,Parameter) || actions->transport(0,nullptr)!=YR_SIM_DENIED) return 1;
    if (syncApi->enable(&opt) || !modules->subscribe(&a) || modules->subscribe(&a) ||
        !actions->animation_placement || actions->animation_placement(a.key,nullptr,EndExpiry) ||
        actions->animation_placement(a.key,PlanExpiry,nullptr) || actions->animation_placement(a.key+1,PlanExpiry,EndExpiry) ||
        !actions->animation_placement(a.key,PlanExpiry,EndExpiry) || actions->animation_placement(a.key,PlanExpiry,EndExpiry) ||
        !actions->scatter_parent || actions->scatter_parent(a.key,nullptr) || actions->scatter_parent(a.key+1,ScatterParent) ||
        !actions->scatter_parent(a.key,ScatterParent) || actions->scatter_parent(a.key,ScatterParent) ||
        !actions->crew || actions->crew(a.key,nullptr) || actions->crew(a.key+1,Crew) ||
        !actions->crew(a.key,Crew) || actions->crew(a.key,Crew) ||
        !actions->warp || actions->warp(a.key,nullptr) || actions->warp(a.key+1,Warp) ||
        !actions->warp(a.key,Warp) || actions->warp(a.key,Warp) ||
        actions->parameters(a.key+1,1,Parameter) || actions->parameters(a.key,0x80000000u,Parameter) ||
        !actions->parameters(a.key,(1u<<(YR_PARAM_COUNT-1))-1,Parameter) ||
        actions->parameters(a.key,1,Parameter) || !actions->rates ||
        actions->rates(a.key,4,Rate) || !actions->rates(a.key,3,Rate) ||
        actions->rates(a.key,3,Rate) || !actions->after_logic || actions->after_logic(a.key+1,After) ||
        !actions->after_logic(a.key,After) || actions->after_logic(a.key,After) || syncApi->enable(&opt)) return 1;
    opt.state_word=checksum;
    return !syncApi->enable(&opt) || syncApi->enable(&opt);
}
void __cdecl Disconnect(void*) { quickActions=nullptr; actions=nullptr; spaceApi=nullptr; syncApi=nullptr; dictionary=nullptr; refs=nullptr; modules=nullptr;world=nullptr;sim=nullptr; }
}
extern "C" __declspec(dllexport) const YR_ExtensionApiV1* __cdecl YR_Extension_Query(uint32_t v) {
    static const YR_ExtensionApiV1 table{sizeof(table),1,Start,Stop};
    return v==1 ? &table : nullptr;
}
extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t v) {
    static const YR_ServiceHooksV1 hooks{sizeof(hooks),1,Publish,Connect,Disconnect};
    return v==1 ? &hooks : nullptr;
}
