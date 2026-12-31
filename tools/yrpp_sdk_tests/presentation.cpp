// SPDX-License-Identifier: GPL-3.0-or-later
#include "client_presentation.h"
#include "achievement.h"
#include "client_site.h"
#include "yrpp_a_choices.h"
#include <map>
#include "yrpp_b2_followup.h"
#include <cassert>
#include <cstring>

// Exercise the real epoch cache and client adapter without linking the host.
namespace GameExtensions {
struct Module::Group {};
struct Module::Plan {};
Module::Module(Logger,void*,Publisher,SkinCheck,Watch,Lifecycle) {}
Module::~Module()=default;
void Module::Stop() { ++ServiceEpoch; }
Module& GameModule() { static Module m(nullptr); return m; }
static const void* published;
static uint32_t extent;
const void* Module::FindService(const char* name,uint32_t version,uint32_t need) const {
    assert(!std::strcmp(name,YR_CLIENT_PRESENTATION_SERVICE) && version==1);
    return need<=extent ? published : nullptr;
}
}
#include "presentation_paths.inc"
int main() {
    CheckPresentationPaths();
    using namespace GameExtensions;
    using namespace GameExtensions::Client;
    YR_ClientPresentationV1 api{sizeof(api)};
    assert(Intel(true,"FAC")==YR_INTEL_DEFAULT);
    published=&api;
    extent=sizeof(api)-1;
    api.intel=[](int32_t observer,const char*) -> int32_t {
        assert(ReadOnlyScope::Active());
        assert(Intel(true,"FAC")==YR_INTEL_DEFAULT);
        return observer ? YR_INTEL_TEXT : YR_INTEL_HIDE;
    };
    GameModule().Stop();
    assert(Intel(true,"FAC")==YR_INTEL_DEFAULT);
    extent=sizeof(api);
    --api.struct_size;
    GameModule().Stop();
    assert(Intel(false,"FAC")==YR_INTEL_DEFAULT);
    ++api.struct_size;
    GameModule().Stop();
    assert(Intel(true,"FAC")==YR_INTEL_TEXT);
    assert(Intel(false,"FAC")==YR_INTEL_HIDE);
    YR_ClientPresentationV1 other{sizeof(other)};
    other.intel=[](int32_t,const char*) { return 99; };
    published=&other;
    GameModule().Stop();
    assert(Intel(true,"FAC")==YR_INTEL_DEFAULT);
    YR_ClientLayoutV1 layout{};
    layout.base.struct_size=sizeof(layout);
    layout.working=[](const char*,int32_t m,uint32_t flags,int32_t) {
        return m<0 ? 2 : int((flags&YR_WORK_LOADED)!=0);
    };
    layout.wipe=[](int32_t,int32_t,int32_t p,int32_t) { return p; };
    layout.pause_origin=[](int32_t w,int32_t,int32_t,int32_t,int32_t* x,int32_t* y) {
        *x=5; *y=w; return 1;
    };
    published=&layout;
    GameModule().Stop();
    assert(!LayoutPolicy());
    extent=sizeof(layout);
    GameModule().Stop();
    assert(LayoutPolicy()==&layout);
    const auto working=layout.working;
    layout.working=[](const char*,int32_t,uint32_t,int32_t)->int32_t { throw 1; };
    assert(WorkingChoice(layout,"TRUCK",0,YR_WORK_EMP,true) && !ReadOnlyScope::Active());
    layout.working=working;
    assert(WorkingChoice(layout,"TRUCK",0,YR_WORK_LOADED,false));
    assert(!WorkingChoice(layout,"TRUCK",0,YR_WORK_EMP,true));
    assert(WorkingChoice(layout,"TRUCK",-1,0,true));
    assert(Wipe(0,1,18,40,30)==18 && Wipe(0,1,50,40,30)==30);
    int x=2,y=3;
    PauseOrigin(50,40,10,10,x,y);
    assert(x==2 && y==3);
    PauseOrigin(20,40,10,10,x,y);
    assert(x==5 && y==20);
    layout.pause_origin=[](int32_t,int32_t,int32_t,int32_t,int32_t* a,int32_t*)->int32_t {
        *a=1;
        throw 2;
    };
    PauseOrigin(20,40,10,10,x,y);
    assert(x==5 && y==20 && !ReadOnlyScope::Active());
    YR_AchievementMetricV1 metric{};
    metric.spawn_metric=[](YR_SpawnMetricV1* v,uint32_t n) {
        assert(n==sizeof(*v)); *v={"Custom",5}; return 1;
    };
    auto get=[&] { return YRpp::Client::SpawnMetric(&metric,{"old",1}); };
    assert(get().parameter==1);
    metric.base.base.base.base.struct_size=sizeof(metric);
    assert(get().parameter==5 && !std::strcmp(get().id,"Custom"));
    metric.spawn_metric=[](YR_SpawnMetricV1* v,uint32_t) { v->id[31]='!'; return 1; };
    assert(get().parameter==1);
    metric.spawn_metric=[](YR_SpawnMetricV1*,uint32_t) { return 1; };
    assert(!get().id[0]);
    assert(Anchor(0xe4,0,3)==2 && Anchor(0x11b,0,3)==0);
    assert(B2::SitePermutation(0)==0xe4);
    int permutations=0;
    for (int order=0;order<512;++order) {
        if (B2::SitePermutation(order)!=order) continue;
        ++permutations;
        unsigned mask=0;
        bool hit=Perimeter(order,0,2,0,2,[&](int a,int b) {
            unsigned bit=1u<<(3*b+a);
            assert(!(mask&bit)); mask|=bit; return false;
        });
        assert(!hit && mask==495);
    }
    assert(permutations==48);
    int probes=0;
    assert(Perimeter(0xe4,0,2,0,2,[&](int a,int b) { ++probes; return a==0 && b==0; }));
    assert(probes==2);
    probes=0;
    assert(Perimeter(0x11b,0,2,0,2,[&](int a,int b) { ++probes; return a==0 && b==1; }));
    assert(probes==1);
    using namespace ActionChoices;
    static_assert(!WakeDue(10,0) && !WakeDue(10,-1) && WakeDue(10,10));
    static_assert(!WakeDue(9,10) && WakeDue(9,3) && WakeDue(11,1));
    static_assert(LossFlags(9,2)==11 && LossFlags(9,YR_LOSS_REPLACE_FLAGS|2)==2);
    static_assert(LossFlags(15,YR_LOSS_REPLACE_FLAGS)==0);
    static_assert(LocalCommand(YR_LOCAL_TOOL_SELECTED,false)==YR_LOCAL_TOOL);
    static_assert(!LocalCommand(YR_LOCAL_INSPECT_SELECTED,false));
    static_assert(LocalCommand(YR_LOCAL_INSPECT_SELECTED,true)==YR_LOCAL_INSPECT);
    int ids[]={1,1,2,-1,3};
    std::map<int,int> live{{1,1},{2,0}};
    assert(Missing(ids,live,0)==1);
    live[1]=1;
    assert(Missing(ids,live,YR_SPAWN_LAST_MISSING)==2);
    live[1]=2; live[2]=1;
    assert(Missing(ids,live,YR_SPAWN_LAST_MISSING)==-1);
    YR_ClientVisualsV1 visuals{};
    visuals.base.base.struct_size=sizeof(visuals);
    visuals.choose=[](int32_t kind,int32_t a,int32_t,int32_t,int32_t legacy) {
        assert(ReadOnlyScope::Active() && Visual(kind,legacy,1)==legacy);
        if (kind==YR_UI_FIRE_COLUMN) return a-1;
        if (kind==YR_UI_BAR_RGB || kind==YR_UI_NOTE_RGB) return 0x1200ab;
        if (kind==YR_UI_NOTE_INSET) return 10;
        if (kind==YR_UI_WIDGET) return 2;
        return 1-legacy;
    };
    published=&visuals;
    GameModule().Stop();
    assert(!Visuals() && LayoutPolicy()==&visuals.base);
    extent=sizeof(visuals);
    --visuals.base.base.struct_size;
    GameModule().Stop();
    assert(!Visuals());
    ++visuals.base.base.struct_size;
    GameModule().Stop();
    assert(Visual(YR_UI_FIRE_COLUMN,0,2,3)==2 && Visual(YR_UI_FIRE_COLUMN,0,2,4)==0);
    assert(Visual(YR_UI_FRAME,0,1)==1 && Visual(YR_UI_FRAME,1,1)==0);
    assert(Visual(YR_UI_WIDGET,0,2)==2 && Visual(YR_UI_NOTE_INSET,5,7)==5);
    assert(Visual(YR_UI_NOTE_INSET,5,12)==10 && Visual(YR_UI_NOTE_RGB,0,0xffffff)==0x1200ab);
    assert(Visual(YR_UI_BAR_RGB,0,0xffffff)==0x1200ab && Visual(YR_UI_SHIELD_TOP,0,1)==1);
    assert(Visual(YR_UI_PROTOCOL_SOURCE,0,1)==1 && Visual(YR_UI_CLEAR,1,1)==0);
    assert(!Visual(YR_UI_GROUP_ENTER,1,1) && !Visual(YR_UI_EMPTY_ENTER,1,1));
    assert(!Visual(YR_UI_CHAT_OPEN,1,1) && !Visual(YR_UI_LOCK_HINT,1,1));
    published=nullptr;
    extent=0;
    GameModule().Stop();
    assert(!Visuals() && !LayoutPolicy() && Wipe(0,1,1,1,0)==0);
    GameModule().Stop();
    assert(Intel(false,"FAC")==YR_INTEL_DEFAULT);
}
