// SPDX-License-Identifier: GPL-3.0-or-later
#include "yrpp_unit_override_access.h"
#include "yrpp_world_override_access.h"
#include <cassert>
#include <cstring>

namespace YR::Spawn {
static Config config;
const Config* Current() { return &config; }
}
namespace GameExtensions {
struct Module::Group {};
struct Module::Plan {};
Module::Module(Logger,void*,Publisher,SkinCheck,Watch,Lifecycle) {}
Module::~Module()=default;
void Module::Stop() { ++ServiceEpoch; }
Module& GameModule() { static Module m(nullptr); return m; }
static bool active=true;
bool LocalRulesSession() noexcept {
    return B2::LauncherAllowed(YR::Spawn::config.mode==YR::Spawn::Mode::Network,
        YR::Spawn::config.replayFile[0]!=0,false);
}
bool RulesActive() noexcept { return active && LocalRulesSession(); }
static YR_UnitOverrideV1 unit{sizeof(unit),1};
static YR_WorldOverrideV1 world{sizeof(world),1};
static uint32_t bytes;
const void* Module::FindService(const char* name,uint32_t version,uint32_t need) const {
    if (version!=1 || bytes<need) return nullptr;
    if (!std::strcmp(name,YR_UNIT_OVERRIDE_SERVICE)) return &unit;
    if (!std::strcmp(name,YR_WORLD_OVERRIDE_SERVICE)) return &world;
    return nullptr;
}
}
int main() {
    using namespace GameExtensions;
    YR_UnitFactsV1 facts{};
    facts.struct_size=sizeof(facts);
    facts.operation=YR_DECIDE_AIM;
    int result=17;
    auto decision=[&] {return B3::OverrideDecide(facts,0,1,result);};
    auto choice=[&] {return B2::OverrideChoice(YR_B2_COUNT_GATE,0,0,0,0,0,1,result);};
    assert(!choice() && !decision());
    bytes=sizeof(unit)-1;
    GameModule().Stop();
    assert(!choice() && !decision());
    bytes=sizeof(unit);
    GameModule().Stop();
    assert(!choice() && !decision());
    unit.decide=[](const YR_UnitFactsV1*,YR_UnitChoiceV1* out) {
        assert(!B2::WorldOverride());
        out->value=1;
        return 1;
    };
    world.choose=[](int32_t,int32_t,int32_t,int32_t,int32_t,int32_t* out) {
        assert(!B3::UnitOverride(false));
        *out=0;
        return 1;
    };
    assert(choice() && !result && decision() && result==1);
    auto retry=[&] {return B2::OverrideChoice(YR_B2_LINE_RETRY,0,1,0,0,0,4000,result);};
    assert(!retry() && result==1);
    world.choose=[](int32_t,int32_t,int32_t,int32_t,int32_t,int32_t* out) {*out=3600;return 1;};
    assert(retry() && result==3600);
    assert(!choice() && result==3600);
    auto effect=[&](int stage,int max=INT_MAX) {
        return B2::OverrideChoice(YR_B2_EFFECT_RETRY,25,100,stage,15,0,max,result);
    };
    assert(!effect(0) && !effect(1,100) && effect(1) && result==3600);
    world.choose=[](int32_t,int32_t,int32_t,int32_t,int32_t,int32_t* out) {*out=0;return 1;};
    assert(effect(1) && result==0);
    result=1;
    active=false;
    assert(!effect(1) && result==1);
    assert(!choice() && !decision() && B2::WorldOverride(true));
    active=true;
    YR::Spawn::config.recordReplay=true;
    assert(choice() && !result && decision() && result==1 && B2::WorldOverride(true));
    YR::Spawn::config.recordReplay=false;
    YR::Spawn::config.replayFile[0]='x';
    assert(!decision() && !choice() && !B2::WorldOverride(true));
    YR::Spawn::config.replayFile[0]=0;
    YR::Spawn::config.mode=YR::Spawn::Mode::Network;
    assert(!decision() && !choice());
    YR::Spawn::config.mode=YR::Spawn::Mode::Skirmish;
    facts.operation=YR_DECIDE_PATROL;
    assert(!decision() && !B2::OverrideChoice(YR_B2_SPEECH,0,0,0,0,0,1,result));
    facts.operation=YR_DECIDE_REVERSE;
    unit.decide=[](const YR_UnitFactsV1*,YR_UnitChoiceV1* out) {out->value=0; GameModule().Stop();return 1;};
    world.choose=[](int32_t,int32_t,int32_t,int32_t,int32_t,int32_t* out)->int32_t {*out=0;throw 1;};
    assert(!decision() && !choice() && result==1 && !ReadOnlyScope::Active());
    YR_SidebarConfigV2 cfg{};
    YR_DeployStyleV1 style{};
    world.preview=[](const YR_SidebarConfigV2*,const char*,YR_DeployStyleV1* out) {out->x=8193;return 1;};
    assert(!B2::OverridePreview(cfg,"X",style) && !style.x);
    YR_UnitBindV1 in{sizeof(in),YR_PLAN_IMAGE_SWAP,&cfg,"X",0};
    YR_UnitSwitchV1 output{};
    unit.bind=[](const YR_UnitBindV1*,void* p,uint32_t) {
        static_cast<YR_UnitSwitchV1*>(p)->enabled=1;
        return 0;
    };
    assert(!B3::OverrideBind(in,output,true) && !output.enabled);
    YR_PartPlanV1 part{};
    in.operation=YR_PLAN_PART;
    unit.bind=[](const YR_UnitBindV1* r,void*,uint32_t size) {
        assert(r->index==63 && size==sizeof(YR_PartPlanV1));return 1;
    };
    in.index=64;
    assert(!B3::OverrideBind(in,part,true));
    in.index=63;
    assert(B3::OverrideBind(in,part,true));
    bytes=0;
    GameModule().Stop();
    assert(!choice() && !decision());
}
