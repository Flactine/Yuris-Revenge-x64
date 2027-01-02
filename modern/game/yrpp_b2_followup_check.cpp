// SPDX-License-Identifier: GPL-3.0-or-later
// Isolated registry fixture, not linked with the engine. The provider inputs
// are built from public headers only. Use the production checks at consumption.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "extensions/yrpp_b2_gate.h"
#include "extensions/yrpp_b2_team.h"
#include "extensions/yrpp_b2_routes.h"
#include "extensions/yrpp_b2_followup.h"
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
using namespace GameExtensions;
namespace {
struct Record {const void* table;uint32_t bytes;};
std::map<std::string,Record> entries;
int32_t __cdecl Publish(void*,const char* name,uint32_t version,const void* data,uint32_t bytes) {
    return version==1 && entries.emplace(name,Record{data,bytes}).second ? 0 : 1;
}
const void* __cdecl Find(void*,const char* name,uint32_t version,uint32_t bytes) {
    auto it=entries.find(name);
    return version==1 && it!=entries.end() && it->second.bytes>=bytes ? it->second.table : nullptr;
}
template<class T>
const T* Get(const char* id) {
    return B2::Checked(static_cast<const T*>(Find(nullptr,id,1,sizeof(T))));
}
template<class T>
T Export(HMODULE m,const char* name) {
    FARPROC fn=GetProcAddress(m,name);
    assert(fn);
    T result;
    static_assert(sizeof(fn)==sizeof(result));
    std::memcpy(&result,&fn,sizeof(result));
    return result;
}
struct Module {
    HMODULE handle{};
    void* state{};
    const YR_ExtensionApiV1* api{};
    const YR_ServiceHooksV1* hooks{};
    void Load(const char* file) {
        handle=LoadLibraryA(file);
        assert(handle);
        api=Export<YR_ExtensionQuery>(handle,YR_EXTENSION_QUERY_EXPORT)(1);
        const auto services=Export<YR_ExtensionServicesQuery>(handle,YR_SERVICES_QUERY_EXPORT);
        hooks=services(1);
        assert(!services(2) && hooks && hooks->struct_size>=sizeof(*hooks) && hooks->abi_version==1 && hooks->publish);
        assert(api && api->struct_size>=sizeof(*api) && api->abi_version==1 && api->start && api->stop);
        YR_ExtensionHostV1 host{sizeof(host),1,nullptr,nullptr};
        assert(api->start(&host,&state)==0);
    }
    void Unload() {
        api->stop(state);
        assert(FreeLibrary(handle));
        *this={};
    }
};
void Exercise(bool ai,bool world) {
    using namespace B2;
    assert(bool(Get<YR_TeamPlansV1>(YR_AI_ROUTES_SERVICE))==ai);
    const auto* t=static_cast<const YR_WorldChoicesV1*>(Find(nullptr,YR_WORLD_RULES_SERVICE,1,sizeof(YR_WorldChoicesV1)));
    assert(bool(t)==world);
    assert(!Find(nullptr,YR_WORLD_RULES_SERVICE,2,1));
    auto pay=[&](int from,int balance,int debitLimit,int room,int expected,int returned) {
        int spent=0,received=0,refund=0;
        Transfer(t,from,9,balance,[&](int n){assert(n>0 && n<=balance);return spent=n<debitLimit?n:debitLimit;},
            [&](int n){assert(n==spent && n>0);return received=n<room?n:room;},[&](int n){refund=n;});
        assert(received==expected && refund==returned && spent==received+refund);
    };
    pay(0,100,100,100,world?0:100,0);
    pay(1,101,101,101,world?50:101,0);
    pay(2,INT_MAX,INT_MAX,1,1,INT_MAX-1);
    pay(1,80,11,3,3,8);
    pay(2,1,0,1,0,0);
    pay(1,0,1,1,0,0);
    assert(SaveFlags(t,0,false,false,7)==(world?0:3));
    assert(SaveFlags(t,2,true,false,7)==(world?2:3));
    assert(SaveFlags(t,3,false,true,7)==1 && SaveFlags(t,4,false,false,7)==3);
    assert(Decision(t,YR_B2_SHIELD_EVENT,600,11,30,0,0)==int(world));
    assert(Decision(t,YR_B2_SHIELD_EVENT,600,11,0,0,1)==1);
    assert(Decision(t,YR_B2_SPEECH,3,2,0,0,3,-1,5)==(world?-1:3));
    assert(Decision(t,YR_B2_SPEECH,2,2,0,0,2,-1,3)==2);
    assert(Decision(t,YR_B2_SPEECH,2,2,0,0,2,-1,4)==(world?4:2));
    auto select=[&](int x,int y){return Decision(t,YR_B2_LIFT_MEMBER,3,x,7,4,1) ? x : y;};
    assert(select(11,42)==(world?42:11) && select(42,11)==42);
    for (int enabled:{0,1}) for (int roof:{0,1})
        assert(Decision(t,YR_B2_EXIT_ANIM,4,2,roof,0,enabled)==(world?roof:enabled));
    assert(SitePermutation(Decision(t,YR_B2_SITE_ORDER,1,2,3,0,0xe4,0,511))==(world?0x11b:0xe4));
    assert(SitePermutation(0x100)==0xe4 && SitePermutation(0x21b)==0xe4);
    assert(Decision(t,YR_B2_LINE_RETRY,1,2,1,0,15,1,3600)==(world?1:15));
    assert(Decision(t,YR_B2_LINE_RETRY,1,2,0,0,15,1,3600)==15);
    for (int bits:{1,2,3}) assert(Decision(t,YR_B2_COUNT_GATE,3,4,5,bits,0)==int(world));
    assert(Decision(t,YR_B2_PREFER_NODE,0,2,3,4,1)==int(!world));
    assert(Decision(t,YR_B2_REPAIR_LEVEL,3,10,9,5,5,3,10)==(world?9:5));
    assert(Decision(t,YR_B2_REPAIR_LEVEL,3,10,11,5,5,3,10)==5);
    assert(Decision(t,YR_B2_PASSIVE_TARGET,4,1,2,0,1)==int(!world));
    assert(Decision(t,YR_B2_RADAR_TIME,1,3,40,10,40,0,INT_MAX)==(world?20:40));
    assert(Decision(t,YR_B2_SPY_FIRST,1,2,3,4,0)==int(world));
    assert(Decision(t,YR_B2_FOLLOW_RADIUS,1,2,256,0,256,0,INT_MAX)==(world?512:256));
    assert(Decision(t,YR_B2_REPAIR_MEMBER,1,2,3,1,1)==(world?0:1));
    assert(Decision(t,YR_B2_WEIGHT_TRIGGER,1,3,4,-1,-1,0,3)==(world?2:-1));
    assert(Decision(t,YR_B2_ATTACH_LEADER,2,4,3,0,1)==(world?0:1));
    assert(Decision(t,YR_B2_NEXT_BRANCH,611,0,0,0,3,1,3)==(world?2:3));
    assert(Decision(t,YR_B2_DELAY_CURRENT,1,30,120,0,30,0,INT_MAX)==(world?120:30));
    assert(Decision(t,YR_B2_MOVE_DISTANCE,2,0,256,1,256,0,INT_MAX)==(world?0:256));
    assert(Decision(t,YR_B2_PATROL_PERIOD,1,-1,1,30,30,1,INT_MAX)==(world?7:30));
    assert(Decision(t,YR_B2_ALLY_ANGER,1,2,-3,0,1)==(world?0:1));
    assert(Decision(t,YR_B2_STRAY_RANGE,1,3328,256,0,0)==(world?1:0));
    assert(Decision(t,YR_B2_DEFENSE_FUNDS,1,2,10,0,0)==(world?1:0));
    assert(Decision(t,YR_B2_HEAL_SHARE,1,2,1,0,0)==(world?1:0));
    assert(Decision(t,YR_B2_DEFENSE_BAR,1,2,3,4,0)==(world?1:0));
    assert(Decision(t,YR_B2_BUNKER_ORIGIN,1,2,0,0,5,0,7)==(world?3:5));
    assert(Decision(t,YR_B2_FORM_RANGE,2,4,50,50,1)==int(!world));
    assert(Decision(t,YR_B2_SATELLITE,4,9,0,0,0)==int(world));
    assert(Decision(t,YR_B2_VIRTUAL_GRID,1,9,0,1,0)==int(world));
    if (!world) return;
    assert(Decision(t,999,0,0,0,0,-1)==-1);
    auto& bytes=entries.at(YR_WORLD_RULES_SERVICE).bytes;
    --bytes;
    assert(!Find(nullptr,YR_WORLD_RULES_SERVICE,1,sizeof(*t)));
    ++bytes;
    auto bad=*t;
    bad.base.base.base.struct_size--;
    assert(SaveFlags(&bad,0,true,false,1)==3);
    bad=*t; bad.base.base.base.semantics=2;
    assert(SaveFlags(&bad,0,true,false,1)==3);
    bad=*t; bad.choose=nullptr;
    assert(SaveFlags(&bad,0,true,false,1)==3);
    bad.choose=[](int,int,int,int,int,int* out){*out=0;return -1;};
    assert(SaveFlags(&bad,0,true,false,1)==3);
    bad.choose=[](int,int,int,int,int,int*){return 1;};
    assert(SaveFlags(&bad,0,true,false,1)==3);
}
void Run(const char* first,const char* second,bool ai,bool world) {
    Module a,b;
    a.Load(first);
    if (second) b.Load(second);
    const YR_ServicesV1 registry{sizeof(registry),1,nullptr,Publish,Find};
    assert(!a.hooks->publish(a.state,&registry));
    if (second) assert(!b.hooks->publish(b.state,&registry));
    Exercise(ai,world);
    entries.clear();
    if (second) b.Unload();
    a.Unload();
    Exercise(false,false);
}
}
int main(int argc,char** argv) {
    assert(argc==3);
    static_assert(!B2::LauncherAllowed(true,false,false));
    static_assert(!B2::LauncherAllowed(true,true,true));
    static_assert(!B2::LauncherAllowed(false,true,false));
    static_assert(B2::LauncherAllowed(false,true,true));
    static_assert(B2::LauncherAllowed(false,false,false));
    Exercise(false,false);
    Run(argv[1],nullptr,true,false);
    Run(argv[2],nullptr,false,true);
    Run(argv[1],argv[2],true,true);
    Run(argv[2],argv[1],true,true);
    std::puts("B2 isolated SDK peers: absent, single, both orders, truncated, invalid semantics, unload/reload OK");
}
