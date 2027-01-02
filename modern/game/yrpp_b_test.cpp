// SPDX-License-Identifier: GPL-3.0-or-later
#include "extensions/extension_host.h"
#include "extensions/yrpp_b.h"
#include "extensions/selection_art.h"
#include "extensions/yrpp_a_guard.h"
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace GameExtensions;
using namespace GameExtensions::Battle;
#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr,"failed %d %s\n",__LINE__,#expr); std::exit(1); } } while (0)
namespace {
int32_t mode;
int32_t __cdecl Publish(const YR_ServicesV1* s) {
    auto p=Service();
    static const YR_BEventsV1 shortTable{4};
    if (mode==1) return 0;
    return s->publish(s->context,YR_B_EVENTS_SERVICE,mode==2 ? 2 : 1,
        mode==3 ? &shortTable : p,mode==4 ? 4 : sizeof(*p));
}
int32_t __cdecl CheckGuard(void*,const YR_BEventV1* e,YR_BReplyV1* r) {
    CHECK(InCallback() && ReadOnlyScope::Active() && Reduce(*e)==e->original);
    r->value=-99;
    return YR_B_STOP;
}
int32_t __cdecl CountRetire(void* counter,const YR_BEventV1* e,YR_BReplyV1* r) {
    CHECK(e->original==e->current);
    ++*static_cast<int*>(counter);
    r->value=123;
    return YR_B_STOP;
}
void __cdecl Log(void*,const char* msg) { std::puts(msg); }
int draws,fallthroughs;
double Sample() { return ++draws/10.; }
enum Trial { Valid, Decline, Short, Retry, BadSpeed, Fail, TooMany, Empty, Pass };
int32_t __cdecl Trajectory(void* next,const YR_BEventV1* e,YR_BReplyV1* r) {
    CHECK(ReadOnlyScope::Active() && e->instance==123);
    if (next) {
        ++fallthroughs;
        r->value=YR_B_MANAGED;
        return YR_B_STOP;
    }
    if (e->current!=YR_B_ROLLS_READY) {
        if (e->kind==Pass) return YR_B_PASS;
        r->value=YR_B_REQUEST_ROLLS;
        r->count=e->kind==TooMany ? 9 : e->kind==Empty ? 0 : 8;
        return YR_B_STOP;
    }
    CHECK(e->data.rolls.count==8 && e->data.rolls.samples[0]==.1 && e->data.rolls.samples[7]==.8);
    if (e->kind==Fail) throw 1;
    if (e->kind==Decline) return YR_B_PASS;
    if (e->kind==Short) r->struct_size=4;
    r->value=e->kind==Retry ? YR_B_REQUEST_ROLLS : e->stage==YR_B_PATH ? YR_B_SEGMENT : YR_B_VELOCITY;
    r->vx=e->kind==BadSpeed ? 32768 : 12;
    return YR_B_STOP;
}
void CheckLayerAndBlastDispatch() {
    auto* api=Service();
    int legacy=0,layered=0,triggers=0;
    auto count=[](void* user,const YR_BEventV1*,YR_BReplyV1*)->int32_t {
        ++*static_cast<int*>(user);
        return YR_B_PASS;
    };
    Connecting(true);
    CHECK(api->subscribe(YR_B_VISIBLE_ART,1,11,count,&legacy));
    CHECK(api->subscribe(YR_B_VISIBLE_ART_LAYERED,0,12,count,&layered));
    CHECK(api->subscribe(YR_B_TRIGGER_PLAN,0,12,count,&triggers));
    Connecting(false);
    EnableSimulation(true);
    auto art=Event(YR_B_VISIBLE_ART);
    art.kind=YR_B_MARKER_SELECTED|YR_B_SELECTION_BEFORE;
    Reduce(art);
    CHECK(layered==1 && !legacy);
    art.kind=YR_B_MARKER_SELECTED;
    Reduce(art);
    CHECK(layered==2 && legacy==1);

    CHECK(!ActiveCriticalModes());
    BlastDraws blast{};
    auto hit=Event(YR_B_TRIGGER_PLAN);
    hit.kind=YR_B_BEFORE_HIT;
    for (auto flag : {YR_B_CRIT_BEGIN,YR_B_CRIT_ONLY,YR_B_CRIT_RECEIVE}) {
        hit.data.trigger_plan.flags=flag;
        ChooseTrigger(hit,nullptr,&blast);
    }
    hit.kind=YR_B_HIT_ORDERS;
    hit.data.trigger_plan.flags=0;
    ChooseTrigger(hit,nullptr,&blast);
    CHECK(!triggers);
    hit.kind=YR_B_BEFORE_HIT;
    hit.data.trigger_plan.flags=YR_B_CRIT_BEGIN|YR_B_CRIT_PROTOCOL|YR_B_PHASED_HIT|YR_B_BLAST_EFFECTS;
    ChooseTrigger(hit,nullptr,&blast);
    CHECK(triggers==1 && !blast.critEnabled);
    EnableSimulation(false);
    Disconnect();
}
void CheckTrajectory() {
    auto p=Service();
    for (auto stage:{YR_B_INITIAL,YR_B_PATH}) {
        auto e=Event(stage);
        e.instance=123;
        Connecting(true);
        CHECK(p->subscribe(stage,1,12,Trajectory,&fallthroughs));
        CHECK(p->subscribe(stage,0,11,Trajectory,nullptr));
        Connecting(false);
        EnableSimulation(true);
        CHECK(!DecideTrajectory(e,nullptr).value && !draws && !fallthroughs);
        for (int trial=Valid;trial<=Pass;++trial) {
            e.kind=trial;
            draws=fallthroughs=0;
            auto result=DecideTrajectory(e,Sample);
            CHECK(draws==(trial<TooMany ? 8 : 0) && fallthroughs==(trial==Pass));
            CHECK(result.value==(trial==Pass ? YR_B_MANAGED : trial==Valid ?
                (stage==YR_B_PATH ? YR_B_SEGMENT : YR_B_VELOCITY) : YR_B_NATIVE));
        }
        EnableSimulation(false);
        Disconnect();
        draws=fallthroughs=0;
        CHECK(!DecideTrajectory(e,Sample).value && !draws && !fallthroughs);
    }
    std::puts("trajectory bounded draws and listener isolation OK");
}
}
#include "yrpp_crit_protocol_check.inc"
int wmain(int argc,wchar_t** argv) {
    CHECK(argc==3);
    CheckLayerAndBlastDispatch();
    CheckTrajectory();
    CheckCriticalProtocol();
    auto p=Service();
    {
        auto choose=[](void*,const YR_BEventV1* e,YR_BReplyV1* r)->int32_t {
            CHECK(ReadOnlyScope::Active() && !InSimulationCallback());
            r->value=e->data.unit_rule.b;
            return YR_B_SET;
        };
        Connecting(true);
        const auto one=p->subscribe(YR_B_RULE_LAYER,2,101,choose,nullptr);
        const auto empty=SimulationManifest();
        CHECK(one && SetLayer(one,YR_B_LAYER_SIGHT,0) && empty!=SimulationManifest());
        const auto single=SimulationManifest();
        Connecting(false);
        CHECK(!SetLayer(one,YR_B_LAYER_TRAFFIC,1));
        Connecting(true);
        CHECK(!SetLayer(one,YR_B_LAYER_TRAFFIC,1)); // previous connection
        const auto two=p->subscribe(YR_B_RULE_LAYER,1,102,choose,nullptr);
        CHECK(two && SetLayer(two,YR_B_LAYER_SIGHT,-4) && !SetLayer(two,YR_B_LAYER_SIGHT,3));
        const auto both=SimulationManifest();
        CHECK(both!=single);
        Connecting(false);
        CHECK(RuleLayer(YR_B_LAYER_SIGHT,1,7)==7);
        Modules::terrainAdmission=[]() noexcept { return true; };
        CHECK(!RuleLayer(YR_B_LAYER_SIGHT,1,7)); // lower priority first, declaration zero wins
        CHECK(p->unsubscribe(one) && RuleLayer(YR_B_LAYER_SIGHT,1,7)==-4);
        Disconnect();
        CHECK(!SimulationManifest() && RuleLayer(YR_B_LAYER_SIGHT,1,7)==7);
        Connecting(true);
        const auto again=p->subscribe(YR_B_RULE_LAYER,1,102,choose,nullptr);
        CHECK(again && !SetLayer(two,YR_B_LAYER_SIGHT,6) && SetLayer(again,YR_B_LAYER_SIGHT,-4));
        const auto next=p->subscribe(YR_B_RULE_LAYER,2,101,choose,nullptr);
        CHECK(next && SetLayer(next,YR_B_LAYER_SIGHT,0) && both==SimulationManifest());
        CHECK(p->unsubscribe(again) && single==SimulationManifest());
        Connecting(false);
        CHECK(!RuleLayer(YR_B_LAYER_SIGHT,1,7)); // sorted table compacted
        Disconnect();
        Modules::terrainAdmission=nullptr;
        std::puts("declared layer admission, priority, owner, manifest, unsubscribe and disconnect OK");
    }
    YR_BPointV1 cell{};
    CHECK(p->decode_cell(3,259,512,512,&cell) && cell.x==3 && cell.y==2);
    CHECK(p->decode_cell(4,2003,512,512,&cell) && cell.x==3 && cell.y==2);
    CHECK(!p->decode_cell(4,-1,512,512,&cell) && !p->decode_cell(4,512000,512,512,&cell) && cell.x==3);
    int32_t i=-1;
    CHECK(p->decode_seat(0x117b,&i) && !i && p->decode_seat(0x1182,&i) && i==7);
    CHECK(!p->decode_seat(0x1183,&i) && i==7);
    CHECK(p->waypoint_id("zz",2,&i) && i==701 && p->waypoint_id("AAA",3,&i) && i==702);
    CHECK(!p->waypoint_id("ZZZZZZZ",7,&i) && !p->waypoint_id("A!",2,&i) && i==702);
    Module m(Log,nullptr,Publish);
    for (mode=1;mode<=4;++mode) {
        Connecting(true);
        CHECK(!m.Load(argv[1]));
        Connecting(false);
        EnableSimulation(true);
        CHECK(!Enabled(YR_B_THREAT));
        EnableSimulation(false);
        m.Stop();
    }
    mode=0;
    for (int order=0;order<3;++order) {
        Connecting(true);
        if (order==2) CHECK(!m.Load(argv[1]));
        else {
            CHECK(!_wputenv_s(L"YR_X64_EXTENSION",argv[1+order]));
            CHECK(!_wputenv_s(L"YR_X64_EXTENSIONS",argv[2-order]));
            m.Load_Configured();
        }
        auto details=[](void*,const YR_BEventV1* e,YR_BReplyV1* r)->int32_t {
            CHECK(e->stage==YR_B_MARKER && e->data.marker.flags==(YR_B_MARKER_SELECTED|YR_B_MARKER_DETAILS));
            CHECK(e->data.marker.measure && e->data.marker.portrait && LocalProvider()==900);
            r->value=e->current|4;
            return YR_B_SET;
        };
        CHECK(p->subscribe(YR_B_MARKER_WITH_DETAILS,1,900,details,nullptr));
        CHECK(!p->subscribe(YR_B_MARKER,1,900,details,nullptr));
        auto h=p->subscribe(YR_B_SIGHT,-5,9,CheckGuard,nullptr);
        CHECK(h);
        CHECK(!ConnectedOwner(0) && !ConnectedOwner(9));
        CHECK(SimulationManifest()!=0 && !SimulationOwners(nullptr));
        CHECK(SimulationOwners([](uint64_t){return true;}));
        int retired=0,receipts=0;
        CHECK(p->subscribe(YR_B_PULSE_RESULT,0,9,CountRetire,&receipts));
        CHECK(p->subscribe(YR_B_PULSE_RESULT,0,10,CountRetire,&receipts));
        CHECK(p->subscribe(YR_B_RETIRE,0,9,CountRetire,&retired));
        CHECK(p->subscribe(YR_B_RETIRE,0,10,CountRetire,&retired));
        Connecting(false);
        CHECK(!Enabled(YR_B_THREAT));
        EnableSimulation(true);
        auto mark=Event(YR_B_MARKER);
        mark.kind=YR_B_MARKER_BEFORE;
        mark.data.marker={nullptr,YR_B_MARKER_SELECTED|YR_B_MARKER_DETAILS,8,10,-7,
            [](int32_t,int32_t,int32_t*,int32_t*)->int32_t{return 0;},
            [](const YR_TechnoRefV1*,int32_t,int32_t,int32_t)->int32_t{return 0;}};
        CHECK(Reduce(mark,0,7)==(order==2 ? 5 : 7) && !LocalProvider());
        CHECK(Reduce(Event(YR_B_RETIRE,7))==7 && retired==2);
        CHECK(!Reduce(Event(YR_B_PULSE_RESULT)) && receipts==2);
        CHECK(Reduce(Event(YR_B_PULSE_SLOT),-2,126)==YR_B_PULSE_DENY);
        auto lock=Event(YR_B_SW_BLOCK);
        lock.instance=1;
        CHECK(Reduce(lock,0,1)==1);
        lock.instance=2;
        CHECK(Reduce(lock,0,1)==(order!=2));
        lock.instance=3;
        CHECK(!Reduce(lock,0,1));
        CHECK(Reduce(Event(YR_B_THREAT,3))==(order==2 ? 31 : 312));
        CHECK(Reduce(Event(YR_B_SIGHT,1),0,512)==(order==2 ? 11 : 121));
        CHECK(!p->unsubscribe(h) && !p->subscribe(YR_B_SIGHT,0,8,CheckGuard,nullptr));
        auto f=Event(YR_B_FLIGHT);
        f.data.flight.vx=10;
        CHECK(Decide(f).vx==(order==2 ? 0 : 11));
        EnableSimulation(false);
        CHECK(p->unsubscribe(h) && !p->unsubscribe(h));
        m.Stop();
        EnableSimulation(true);
        CHECK(!Enabled(YR_B_SIGHT) && !Enabled(YR_B_THREAT) && !Enabled(YR_B_FLIGHT));
        CHECK(!Enabled(YR_B_SW_BLOCK) && !Enabled(YR_B_PULSE_SLOT));
        CHECK(Reduce(Event(YR_B_PULSE_SLOT),-2,126)==0);
        EnableSimulation(false);
        Disconnect();
        CHECK(!SimulationManifest() && SimulationOwners(nullptr));
    }
    Connecting(true);
    CHECK(ConnectedOwner(0));
    auto local=BindKey(81,0,0,901,CheckGuard,nullptr);
    CHECK(local && !SimulationManifest() && ConnectedOwner(0));
    CHECK(!BindKey(81,0,0,901,CheckGuard,nullptr));
    CHECK(BindKey(82,0,0,901,CheckGuard,nullptr));
    static_assert(YR_B_AREA_POINT>=256);
    CHECK(!p->subscribe(YR_B_LIMIT,0,902,CheckGuard,nullptr));
    const auto art=p->subscribe(YR_B_AIR_DRAW,0,901,CheckGuard,nullptr);
    const auto sound=p->subscribe(YR_B_OVERLOAD_SOUND,0,901,CheckGuard,nullptr);
    const auto pick=p->subscribe(YR_B_WIDGET_PICK,0,901,CheckGuard,nullptr);
    const auto under=p->subscribe(YR_B_UNDERLAY,0,901,CheckGuard,nullptr);
    CHECK(art && sound && pick && under && !SimulationManifest() && ConnectedOwner(0));
    const auto loss=p->subscribe(YR_B_LOCAL_LOSS,0,901,CheckGuard,nullptr);
    const auto cue=p->subscribe(YR_B_LOCAL_CUE,0,901,CheckGuard,nullptr);
    CHECK(loss && cue && !SimulationManifest() && ConnectedOwner(0));
    const auto policy=p->subscribe(YR_B_ORDER_POLICY,0,902,CheckGuard,nullptr);
    const auto route=p->subscribe(YR_B_FOLLOW_ROUTE,0,902,CheckGuard,nullptr);
    const auto receipt=p->subscribe(YR_B_FOLLOW_RESULT,0,902,CheckGuard,nullptr);
    const auto run=p->subscribe(YR_B_AIR_RUN,0,902,CheckGuard,nullptr);
    const auto done=p->subscribe(YR_B_AIR_RUN_RESULT,0,902,CheckGuard,nullptr);
    CHECK(policy && route && receipt && run && done && ConnectedOwner(902));
    const auto withRuns=SimulationManifest();
    CHECK(withRuns && p->unsubscribe(done) && SimulationManifest()!=withRuns);
    CHECK(p->unsubscribe(run) && p->unsubscribe(receipt) && p->unsubscribe(route) && p->unsubscribe(policy));
    CHECK(!SimulationManifest());
    const auto high=p->subscribe(YR_B_AREA_POINT,0,902,CheckGuard,nullptr);
    CHECK(high && SimulationManifest() && ConnectedOwner(902));
    CHECK(!p->unsubscribe(high ^ 256) && p->unsubscribe(high) && !p->unsubscribe(high));
    CHECK(!SimulationManifest());
    auto sim=p->subscribe(YR_B_PATH,0,902,CheckGuard,nullptr);
    CHECK(sim && ConnectedOwner(902) && !ConnectedOwner(901));
    const auto hash=SimulationManifest();
    CHECK(hash && p->unsubscribe(local) && SimulationManifest()==hash);
    CHECK(p->unsubscribe(loss) && SimulationManifest()==hash);
    Connecting(false);
    Disconnect();
    CHECK(!p->unsubscribe(art) && !p->unsubscribe(sim) && !Enabled(YR_B_AIR_DRAW));
    CHECK(!Enabled(YR_B_LOCAL_CUE) && !p->unsubscribe(cue) && !SimulationManifest());
    std::puts("yrpp B: registry, isolated DLLs, order, guard, velocity, unload, map codecs OK");
}
