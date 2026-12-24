// SPDX-License-Identifier: GPL-3.0-or-later
#include "client_binding.h"
#include <cassert>
#include <limits>

YR_ClientHudV1 Hud(int);
YR_ClientFactoryV1 FactoryHud();
static void CheckOptions();
int main() {
    CheckOptions();
    namespace C=GameExtensions::Client;
    YR_SidebarConfigV2 cfg{};
    C::Binding binding;
    auto api=Hud(0);
    auto faulty=api;
    faulty.client=[](const YR_SidebarConfigV2*,YR_ClientPlanV1* p,uint32_t)->int32_t {
        p->present=YR_CLIENT_SIDEBAR;
        throw 1;
    };
    binding.Bind(8,&faulty,cfg);
    assert(!binding.Get(8,YR_CLIENT_SIDEBAR) && !binding.plan.present);
    binding.Bind(1,nullptr,cfg);
    assert(!binding.Get(1,YR_CLIENT_SIDEBAR));
    --api.base.struct_size;
    binding.Bind(1,&api,cfg);
    assert(!binding.Get(1,YR_CLIENT_SIDEBAR));
    ++api.base.struct_size;
    binding.Bind(1,&api,cfg);
    assert(!binding.Get(2,YR_CLIENT_OBSERVER));
    const auto* p=binding.Get(1,YR_CLIENT_SIDEBAR);
    assert(p && binding.Get(1,YR_CLIENT_OBSERVER)->observer==5);
    YR::Display::SidebarFlash flash;
    YR::Display::ModularSidebar layout;
    C::Apply(p->panel,flash,layout);
    assert(layout.six && layout.autoHide && layout.RowLimit(10)==5 && layout.progress);
    assert(layout.progressX==6 && layout.progressY==-4 && flash.period==400 && flash.supers && !flash.cameos);
    int x,y;
    assert(flash.Anchor(1,640,480,x,y) && x==52 && y==437);
    assert(!flash.Anchor(32,640,480,x,y));
    YR::Display::SidebarPulse pulse;
    assert(pulse.Sample(flash,UINT32_MAX-1,1,12,true,false,false)>1);
    assert(pulse.Sample(flash,2,2,12,true,false,false)>1);
    assert(pulse.Sample(flash,3,3,13,false,false,false)==1);
    YR_ObserverGroupV1 g{};
    assert(C::Group(&api,cfg,"ALT",g) && !std::strcmp(g.alias,"TANK"));
    auto factory=FactoryHud();
    int32_t page=-1;
    assert(C::Factory(&factory,cfg,nullptr,page) && page==1);
    assert(C::Factory(&factory,cfg,"FACT",page) && page==5);
    api=Hud(2);
    binding.Bind(2,&api,cfg);
    assert(!binding.Get(2,YR_CLIENT_SIDEBAR) && binding.Get(2,YR_CLIENT_OBSERVER));
    assert(!C::Group(&api,cfg,"ALT",g) && !C::Factory(&factory,cfg,"FACT",page));
    api=Hud(3);
    binding.Bind(3,&api,cfg);
    C::Apply(binding.Get(3,YR_CLIENT_SIDEBAR)->panel,flash,layout);
    assert(!layout.six && !layout.autoHide);
    api=Hud(4);
    binding.Bind(4,&api,cfg);
    assert(!binding.Get(4,YR_CLIENT_OBSERVER));
    api=Hud(1);
    binding.Bind(4,&api,cfg);
    assert(!binding.Get(4,YR_CLIENT_SIDEBAR));
    binding={};
    assert(!binding.Get(4,YR_CLIENT_OBSERVER));
}

#include "environment_binding.h"
#include "../performance_options.h"
YR_EnvironmentV1 EnvironmentPolicy();
YR_ControlOptionsV1 ControlPolicy();
YR_EngineerAlertV1 AlertPolicy();
static void CheckOptions() {
    namespace C=GameExtensions::Client;
    namespace Env=GameExtensions::Environment;
    YR_SidebarConfigV2 cfg{};
    cfg.read=[](void*,uint32_t,const char*,const char* key,char* dst,uint32_t bytes) {
        assert(!std::strstr(key,"Debug.Recording"));
        if (!std::strcmp(key,"Performance.Diagnostics") && bytes>=2) {
            dst[0]='1'; dst[1]=0;
            return 1;
        }
        return 0;
    };
    C::Binding binding;
    auto api=Hud(0);
    binding.Bind(1,&api,cfg);
    assert(binding.Get(1,YR_CLIENT_TIPS)->radius==7);
    uint32_t log=binding.Get(1,YR_CLIENT_LOG)->logging;
    auto diag=FrameCost::Local::Read(&cfg,&log);
    assert(diag.enabled && diag.plainNames);
    log=0;
    assert(!FrameCost::Local::Read(&cfg,&log).enabled);
    auto control=ControlPolicy();
    uint32_t flags=YR_CONTROL_OFFLINE;
    assert(C::ControlOptions(&control,cfg,flags) && flags==(YR_CONTROL_OFFLINE|YR_TEST_ENABLED));
    auto alert=AlertPolicy();
    auto missing=[](void*,uint32_t,const char*,const char*) { return 0; };
    YR_AlertPlanV1 voice{};
    assert(C::Alert(&alert,cfg,missing,voice) && !std::strcmp(voice.voice,"EVA") && voice.interval==75);
    auto factory=FactoryHud();
    YR_SaveShotPlanV1 shot{};
    assert(C::SaveShot(&factory,cfg,shot) && !shot.enabled && shot.width==480 && shot.preview==208);
    auto env=EnvironmentPolicy();
    YR_EnvBindingV1 light{},terrain{};
    assert(Env::ReadBinding(&env,cfg,missing,"UNIT",true,light) && light.cone==32);
    assert(Env::ReadBinding(&env,cfg,missing,"SITE",false,terrain) && terrain.duration==900);
    Hud(2);
    assert(!Env::ReadBinding(&env,cfg,missing,"UNIT",true,light));
    assert(!C::ControlOptions(&control,cfg,flags) && !(flags&YR_CONTROL_CAMPAIGN));
    assert(!C::SaveShot(&factory,cfg,shot) && !C::Alert(&alert,cfg,missing,voice));
    Hud(3);
    voice={};
    assert(C::Alert(&alert,cfg,missing,voice) && !voice.voice[0]);
    api=Hud(5);
    binding.Bind(2,&api,cfg);
    assert(!binding.Get(2,YR_CLIENT_TIPS) && binding.Get(2,YR_CLIENT_LOG));
    Hud(1);
    assert(!Env::ReadBinding(&env,cfg,missing,"SITE",false,terrain));
    Hud(0);
    --env.struct_size; --control.base.struct_size; --alert.base.struct_size; --factory.base.base.base.struct_size;
    assert(!Env::ReadBinding(&env,cfg,missing,"SITE",false,terrain));
    assert(!C::ControlOptions(&control,cfg,flags) && !C::Alert(&alert,cfg,missing,voice));
    assert(!C::SaveShot(&factory,cfg,shot));
}
