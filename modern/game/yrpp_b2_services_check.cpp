// SPDX-License-Identifier: GPL-3.0-or-later
// Isolated registry fixture, not linked with the engine. The provider inputs
// are built from public headers only. Use the production checks at consumption.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "extensions/yrpp_b2_gate.h"
#include "extensions/yrpp_b2_team.h"
#include "extensions/yrpp_b2_routes.h"
#include "extensions/yrpp_b2_limits.h"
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
    auto* team=Get<YR_TeamPlansV1>(YR_AI_ROUTES_SERVICE);
    auto* routes=Get<YR_AIPlansV1>(YR_AI_ROUTES_SERVICE);
    auto* map=Get<YR_MapPlansV1>(YR_WORLD_RULES_SERVICE);
    auto* build=Get<YR_BuildPlansV1>(YR_WORLD_RULES_SERVICE);
    auto* sw=Get<YR_SuperPlansV1>(YR_SUPER_RULES_SERVICE);
    assert(bool(team)==ai && bool(routes)==ai && bool(map)==world && bool(build)==world && bool(sw)==world);
    assert(!Find(nullptr,YR_AI_PLANNING_SERVICE,1,1));
    assert(!Find(nullptr,YR_AI_ROUTES_SERVICE,2,1));
    assert(B2::Retry(team,10000,2)==(ai ? 11u : 30u));
    assert(TechRoutes::Rank(routes,0,1,3)==(ai ? 17 : 3));
    assert(B2::Deploy(build,1,2)==(world ? YR_B2_DEPLOY_WAIT : YR_B2_DEPLOY_SEARCH));
    assert(B2::Radar(map,false,1)==world);
    assert(B2::Save(map,0,nullptr,nullptr,nullptr,[]{return true;})!=world);
    assert(Phase3Rules::ResolveTab(sw,{},[]{return 1;})==(world ? 2 : 1));
    if (team) {
        int result=-1,lo=-1,hi=-1;
        TechRoutes::Choices pool(2);
        assert(routes->weight("C","A","50%",&result)==1 && pool.Add(1,result));
        assert(routes->weight("C","B","50%",&result)==1 && pool.Add(2,result));
        int rolls=0;
        auto draw=[&](int,int){++rolls;return 0;};
        assert(pool.Pick(draw,[&](auto... args){return TechRoutes::PickSlot(routes,"C",args...);})==2 && rolls==1);
        assert(routes->allow("A","SITE",1,&result)==1 && !result);
        YR_ExpansionPlanV1 expansion{};
        expansion.struct_size=sizeof(expansion);
        assert(routes->expansion(nullptr,&expansion)==1 && TechRoutes::ValidPlan(expansion));
        assert(routes->demand(1,2,3,&result)==1 && !result);
        assert(TechRoutes::Site(routes,1,2,3,4,true)==YR_B2_KEEP);
        assert(B2::Target(team,80).predicate==YR_B2_WATER && B2::Sampling(team,10000,80,1)==YR_B2_SAMPLE_OBJECT);
        int award=9;
        assert(B2::Award(team,award)==9 && award==1);
        assert(B2::Enemy(team,2,[&]{++rolls;return 0;})==1 && rolls==1);
        bool repeat=true,guard=true;
        B2::Timeout(team,10,repeat,guard);
        assert(!repeat && !guard);
        uint32_t kind=0,subject=0,op=0;
        assert(team->condition("OWN","","",&kind,&subject,&op)==1 && kind==6 && subject==1 && op==3);
        assert(team->arrived(0,0,2,3,&result)==1 && result);
        assert(team->levels(0,0,nullptr,nullptr,nullptr,&lo,&hi)==1 && lo==2 && hi==6);
        uint32_t flags=0;
        assert(team->raid(nullptr,&flags)==1 && flags==3);
        auto lookup=[](int i,const char** name,int* next) { *name="Sphere"; *next=1; return i==0 ? 1 : 2; };
        assert(team->chrono(nullptr,2,lookup,&lo,&hi)==1 && lo==0 && hi==1);
        auto& entry=entries.at(YR_AI_ROUTES_SERVICE);
        entry.bytes=sizeof(*team)-1;
        assert(!Get<YR_TeamPlansV1>(YR_AI_ROUTES_SERVICE) && Get<YR_AIPlansV1>(YR_AI_ROUTES_SERVICE));
        entry.bytes=sizeof(*team);
        auto invalid=*team;
        invalid.base.base.struct_size=sizeof(*team)-1;
        assert(!B2::Checked(&invalid));
        invalid.base.base.struct_size=sizeof(*team);
        invalid.base.base.semantics=2;
        assert(!B2::Checked(&invalid));
    }
    if (build) {
        YR_ExportPlanV1 plan{};
        plan.struct_size=sizeof(plan);
        assert(map->variables(1,nullptr,nullptr,&plan)==1 && B2::ValidExport(plan) && !plan.enabled);
        assert(map->variables(0,nullptr,nullptr,&plan)==1 && B2::ValidExport(plan) && plan.enabled);
        bool allies=true,restart=false;
        assert(B2::Anger(map,606,allies)==YR_B2_ANGER_CLEAR && !allies);
        assert(B2::Banner(map,800,restart)==YR_B2_BANNER_GLOBAL && restart);
        YR_BannerStyleV1 banner{};
        banner.struct_size=sizeof(banner);
        assert(map->style(nullptr,"TEST",&banner)==1 && B2::ValidStyle(banner) && banner.duration==45);
        YR_DeployStyleV1 style{};
        style.struct_size=sizeof(style);
        assert(build->preview(nullptr,"TEST",&style)==1 && B2::Preview(style) && style.z==-17);
        YR_WeedPlanV1 weed{};
        weed.struct_size=sizeof(weed);
        Phase3Rules::BoundDelivery bound{};
        assert(sw->weeds(nullptr,&bound.rule,40,&weed)==1 && Phase3Rules::ApplyWeeds(bound,weed));
        assert(bound.rule.amount==20 && bound.farFrames==100);
        int present=0;
        assert(build->has_limit(nullptr,"TEST",&present)==1 && present==1);
        int drop=-1;
        assert(B2::Crate(build,{},"TEST",drop) && drop==18);
        B2::LimitInput input([](const char* name){return std::strcmp(name,"TEST")==0 ? 0 : -1;});
        YR_LimitPlanV1 group{sizeof(group),0,0,0};
        assert(build->limit(nullptr,"TEST",&input,decltype(input)::Emit,&group)==1);
        assert(input.Finish(group,[](int){return -1;}) && input.members.front().limit==4);
    }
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
