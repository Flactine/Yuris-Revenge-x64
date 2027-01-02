// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/upgrade_batch.h"
#include "persistence/module_snapshot.h"
#include "game/extensions/directional.h"
#include "ccrand.h"
#include "combat.h"
#include "scenario.h"
#include "tiberium.h"
#include "isotype.h"
#include "overtype.h"
#include "game/extensions/core_policy.h"
#include "game/extensions/site_policy.h"
#include "game/extensions/attach_effect.h"
#include "game/extensions/attach_runtime.h"
#include "game/extensions/visible_art.h"
#include "game/extensions/building_presentation.h"
#include "game/extensions/yrpp_ref_hooks.h"
#include "game/extensions/shields.h"
#include "game/extensions/shield_visuals.h"
#include "shapeset.h"
#include "tracker.h"
#include "tunnel.h"
#include "classfactory.h"
#include "capmgr.h"
EXTERN_C const CLSID CLSID_BulletClass;
#include "tactical.h"
#include "_tactica.h"
#include "anim.h"
#include "game/attached_visual.h"
#include "game/extensions/shield_break.h"
#include "shield_weapon_check.inc"
#include "shield_life13_check.inc"
#include "parasite.h"
#include <xmmintrin.h>
#include "game/building_index.h"
#include "game/extensions/observation_runtime.h"
#include "game/extensions/map_rules.h"
#include "game/extensions/map_events.h"
#include "game/extensions/yrpp_b2_marker.inc"
#include "game/extensions/yrpp_b2_settled.inc"
#include "game/extensions/yrpp_b2_economy.inc"
#include "tag.h"
#include "tagtype.h"
#include "trigger.h"
#include "trigtype.h"
#include "game/extensions/phobos_rule_views.h"
#include "game/extensions/yrpp_b_native.h"
namespace GameExtensions::Shield {
void Warhead(const YR_SidebarConfigV2&,const char*);
bool CopyFx(PH_ShieldFXV1&);
}
static void CheckShieldBinding()
{
    PH_ShieldFXV1 valid{},missing{};
    std::strcpy(valid.respawn_weapon,"P6_RETURN");
    std::strcpy(missing.respawn_weapon,"P6_BAD_REF");
    Verify(!GameExtensions::Battle::ReactionWeapon(valid.respawn_weapon) &&
        GameExtensions::Shield::CopyFx(valid) && !std::strcmp(valid.respawn_weapon,"P6_RETURN") &&
        GameExtensions::Shield::CopyFx(missing) && !*missing.respawn_weapon,
        "rule binding keeps registered respawn weapons while live asset queries are closed");
}
#include "game/extensions/type_match.h"
#include "game/extensions/patient_round.h"
#include "yrpp_b2_page.inc"
#include "infantry.h"
#include "infatype.h"
#include "production_plot.h"
#include "voc.h"
#include "keyboard.h"
#include "_keyboar.h"
#include "_xmouse.h"
#include "shapeset.h"
#include "event.h"
#include "queue.h"
#include "audbag.h"
#include "audcache.h"
#include "auddev.h"
int __fastcall AudioEventSetUp(AudioDevice*,AudioIDXData*);
void AudioEventCloseDown();
extern CCINIClass AIINI;
#include "game/extensions/placing_selection.h"
#include "game/extensions/placing_api.h"
#include <chrono>
namespace {
// Reproduce just the candidate lookup with the live registry. Keep the
// caller boundary identical; include both optional slot binds and reset
// in each timed group. No new host profiling hooks or scene traversal.
struct SiteLookupSample {
    using Selector=GameExtensions::Placing::Selection::Selector;
    uint64_t revision{};
    const PhobosPlacingAutoV1* automatic{};
    Selector selector{};
    __declspec(noinline) static Selector Previous() {
        using namespace GameExtensions;
        const auto* base=Lookup<PhobosPlacingV1>(PH_PLACING_SERVICE,1);
        if (!base || !base->assign || !base->schedule || base->struct_size<sizeof(PhobosSiteSelectionV1))
            return nullptr;
        auto* raw=GameModule().FindService(PH_PLACING_SERVICE,1,sizeof(PhobosSiteSelectionV1));
        return raw==base ? static_cast<const PhobosSiteSelectionV1*>(raw)->select : nullptr;
    }
    __declspec(noinline) Selector Current() const {
        return GameExtensions::GameModule().ServiceRevision()==revision ? selector : nullptr;
    }
    __declspec(noinline) void Bind() {
        using namespace GameExtensions;
        selector=Previous();
        auto& module=GameModule();
        automatic=static_cast<const PhobosPlacingAutoV1*>(
            module.FindService(PH_PLACING_SERVICE,1,sizeof(PhobosPlacingAutoV1)));
        revision=module.ServiceRevision();
    }
};
void MeasureLookup(bool provided) {
    using Clock=std::chrono::steady_clock;
    constexpr int groups=128,queries=2048;
    const auto expected=SiteLookupSample::Previous();
    Verify(bool(GameExtensions::Lookup<PhobosPlacingV1>(PH_PLACING_SERVICE,1))==provided,
        "site lookup benchmark base provider");
    std::printf("SITE_LOOKUP selection_tail=%d\n",int(bool(expected)));
    auto measure=[&](bool cached) {
        const auto start=Clock::now();
        int hits=0;
        for (int g=0;g<groups;++g) {
            SiteLookupSample s{};
            if (cached) s.Bind();
            for (int i=0;i<queries;++i)
                hits+=expected==(cached ? s.Current() : SiteLookupSample::Previous());
            s={};
        }
        const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
        Verify(hits==queries*groups,"all lookup answers match");
        return ns;
    };
    for (int i=0;i<5;++i) {
        const auto first=measure(i%2!=0),second=measure(i%2==0);
        std::printf("SITE_LOOKUP provider=%d trial=%d calls=%d binds=%d before_ns=%lld after_ns=%lld bytes=%zu\n",
            provided,i,groups*queries,groups,i%2?second:first,i%2?first:second,sizeof(SiteLookupSample));
    }
}
}
#include "yrpp_module_protocol.h"
#include "engine_scenario.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/weapon_runtime.h"
#include "game/extensions/weapon_visual.h"
#include "game/extensions/aurora_arc.h"
#include "laser.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/counter_policy.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/counter_threshold.h"
#include "game/extensions/observation_policy.h"
#include "game/extensions/observer_sidebar.h"
#include "game/extensions/b2_p5.h"
#include "game/extensions/yrpp_b2_followup_access.h"
#include "game/extensions/yrpp_b3_policy.inc"
#include "game/extensions/yrpp_b3_special.inc"
#include "bullettype.h"
#include "bullet.h"
#include "weapon.h"
namespace {
void CheckCoreBindings(CCINIClass& rules) {
    using namespace GameExtensions;
    const auto* site=Lookup<YR_SitePolicyV1>(YR_SITE_POLICY_SERVICE,1);
    const auto* dispatch=Policies::Tail<YR_CoreDispatchV1>(YR_CORE_POLICY_SERVICE);
    Verify(site && site->configure && dispatch && dispatch->launch_effects,"K5.4 core services");
    CCINIClass overlay;
    const ConfigView cfg(&overlay,nullptr);
    constexpr auto section="P6_CORE";
    rules.Put_String(section,"Construction.PlaceFirst","yes");
    rules.Put_String(section,"Construction.Core","Truck");
    rules.Put_String(section,"Construction.Core.MaxActive","3");
    rules.Put_String(section,"Construction.Core.BuildFrames","120");
    rules.Put_String(section,"Construction.Core.DeployFrames","0");
    rules.Put_String(section,"Construction.Core.LaunchBuildings","A B");
    auto bind=[&](int id){
        site->configure(&cfg,ConfigEntryExists,[](const char* n){
            return !std::strcmp(n,"A B") ? 6 : !std::strcmp(n,"A") ? 4 : !std::strcmp(n,"B") ? 5 : -1;
        },!id,id,section);
    };
    bind(0);
    bind(2);
    auto limit=[&](const char* value,int expected) {
        overlay.Put_String(section,"Construction.Core.MaxActive",value);
        bind(0);
        YR_CorePlanV1 plan{};
        YR_CoreRouteV1 route{};
        YR_CoreTimingV1 timing{};
        YR_CoreOptionsV1 options{};
        int source=-1,first=-1;
        const bool planned=dispatch->base.placement_plan &&
            dispatch->base.placement_plan(0,2,&plan,&route,&timing,&source,&options,&first) && first==0;
        char readback[32]{};
        cfg.read(cfg.context,YR_INI_MAP,section,"Construction.Core.MaxActive",readback,sizeof(readback));
        std::printf("K5.4 map=%s read=%s ok=%d cap=%d count=%u exit=%d\n",value,readback,
            int(planned),plan.max_active,route.count,route.count && route.buildings ? *route.buildings : -1);
        return planned && plan.max_active==expected && route.count==1 && route.buildings && *route.buildings==6;
    };
    Verify(limit("-1",3) && limit("2x",3) && limit("0",0),"K5.4 negative, invalid and cleared limits, single exit ID");
    rules.Put_String(section,"Construction.Core.KAE","First Glow,Next");
    rules.Put_String(section,"Construction.Core.PAE","Last One");
    auto emit=[&]{
        std::string names;
        dispatch->launch_effects(&cfg,ConfigEntryExists,section,&names,[](void* out,const char* name,int kind){
            auto& result=*static_cast<std::string*>(out);
            result+=char('0'+kind);
            result+=name;
        });
        return names;
    };
    Verify(emit()=="0First Glow0Next1Last One","K5.4 ordered launch effects");
    overlay.Put_String(section,"Construction.Core.KAE","<none>");
    overlay.Put_String(section,"Construction.Core.PAE","<none>");
    Verify(emit().empty(),"K5.4 cleared launch effects");
}
void CheckOfficialPlots() {
    using namespace ProductionAdmission;
    CCINIClass art;
    art.Put_String("TESTPLOT","Foundation","Custom");
    art.Put_String("TESTPLOT","Foundation.X","3");
    art.Put_String("TESTPLOT","Foundation.Y","2");
    art.Put_String("TESTPLOT","Foundation.0","0,0");
    art.Put_String("TESTPLOT","Foundation.1","2,0");
    art.Put_String("TESTPLOT","Foundation.2","0,1");
    BuildingTypeClass t("TESTPLOT"),single("TESTONE");
    t.Read_Foundation(art,"TESTPLOT","TESTPLOT");
    t.IsBibbed=false;
    single.IsBibbed=false;
    const Area a{10,10,3,2,&t},hole{11,10,1,1,&single};
    Verify(t.CustomFoundation && !Conflict(a,hole,0) && !Conflict(hole,a,0) &&
        Conflict(a,hole,1) && Conflict(a,{12,10,1,1,&single},0),"X160 real custom hole, gap and solid");
    t.IsBibbed=true;
    Verify(Conflict(a,{11,12,1,1,&single},0),"X160 bib counted once");
    const auto* api=GameExtensions::Policies::Tail<YR_AIPlacementV1>(YR_AI_PLANNING_SERVICE);
    Verify(api && api->overlap,"X160 official overlap provider");
    auto bad=*api;
    bad.overlap=[](const YR_PlotV1*,const YR_PlotV1*,int32_t)->int32_t {return -1;};
    Verify(Refine(bad,a,hole,0,true) && Refine(*api,{10,10,65,2,&t},hole,0,true),
        "X160 malformed decision and oversize retain rectangle");
}
}
namespace {
void CheckUpgradeQueue() {
    using namespace GameExtensions::UpgradeWork;
    const auto* queue=GameExtensions::Policies::Tail<YR_UpgradeQueueV1>(YR_UPGRADE_POLICY_SERVICE);
    Verify(queue && queue->select_v2 && queue->base.select,"K5.3 official queue");
    struct Context { QuoteState quote; int draws=0; } ctx{};
    auto facts=[](void* raw,int i)->int32_t {
        auto& c=*static_cast<Context*>(raw);
        c.quote.Reset();
        if (i==0) return YR_UPGRADE_INSTALLED;
        if (i!=1 && i!=64) return YR_UPGRADE_WAIT;
        c.quote.slot=i;
        c.quote.cost=70;
        return YR_UPGRADE_READY;
    };
    auto w=fresh;
    auto run=[&](const YR_UpgradeQueueV1* api,bool sequence,bool accept) {
        ctx.quote={};
        YR_UpgradeSelectionV1 input{sequence?2:65,sequence,0,w.delay,w.cursor,w.approved,&ctx,
            [](void*,int)->int32_t{return 5000;},
            [](void* raw)->int32_t{
                auto& c=*static_cast<Context*>(raw);
                c.quote.drew=true;
                ++c.draws;
                return 1;
            },facts};
        return Submit(w,input,api,queue->base,facts,ctx.quote,[&](int i,int price){
            return accept && (i==1 || i==64) && price==70;
        });
    };
    Verify(!run(queue,true,false) && w.cursor==1 && w.approved==2 && ctx.draws==2,
        "K5.3 failed start retains sampled order");
    w.delay=0;
    Verify(run(queue,true,true) && !w.approved && ctx.draws==2,"K5.3 retry consumes no extra draw");
    w=fresh;
    w.cursor=64;
    Verify(!run(queue,false,false) && w.cursor==64,"K5.3 failed catalog quote does not advance");
    w.delay=0;
    Verify(run(queue,false,true) && w.cursor==65 && w.Valid(),"K5.3 catalog beyond page 1");
    w.delay=0;
    Verify(run(queue,false,true) && w.cursor==2,"K5.3 catalog wraps");
    w=fresh;
    Verify(run(nullptr,false,true),"K5.3 old decision prefix");
    w=fresh;
    auto bad=*queue;
    bad.select_v2=[](YR_UpgradeSelectionV1* v,YR_UpgradeFactV1 f)->int32_t {
        f(v->context,1); f(v->context,2); v->cursor=2; return 1;
    };
    Verify(!run(&bad,false,true) && !w.cursor,"K5.3 last quote revoked");
    bad.select_v2=[](YR_UpgradeSelectionV1* v,YR_UpgradeFactV1)->int32_t {
        v->draw(v->context); return -2;
    };
    Verify(!run(&bad,true,true) && ctx.draws==3 && !w.cursor,"K5.3 no fallback after draw");
    auto* api=GameExtensions::Policies::Tail<YR_UpgradeBatchV1>(YR_UPGRADE_POLICY_SERVICE);
    if (!api) return;
    Verify(api->bind && api->select_v3,"K5.3 batch tail");
    int weights[130]{};
    weights[1]=weights[64]=weights[129]=5000;
    Batch state{1,0,{0,0,0}};
    w=fresh;
    ctx={};
    YR_UpgradeSelectionV1 input{130,1,0,0,0,0,&ctx,nullptr,[](void* raw)->int32_t{
        ++static_cast<Context*>(raw)->draws; return 1;
    },nullptr};
    bool accept=false;
    auto start=[&](int i,int price){return accept && price==70 && (i==1 || i==64);};
    auto step=[&](const YR_UpgradeBatchV1& f){
        return RunBatch(w,state,f,input,facts,ctx.quote,weights,start);
    };
    Verify(step(*api) && w.batch==130 && state.pending[0]==2 && state.pending[1]==1 &&
        state.pending[2]==2 && ctx.draws==3,"K5.3 three words sampled once even on failed Start");
    accept=true;
    Verify(step(*api) && !state.pending[0] && step(*api) && !state.pending[1] &&
        state.pending[2]==2 && ctx.draws==3,"K5.3 retries do not draw and consume explicit bits");
    auto corrupt=*api;
    corrupt.select_v3=[](const YR_UpgradeSelectionV1*,YR_UpgradeFactV1,uint64_t* set,uint32_t,int,int* d){
        *set|=1; *d=1; return -1;
    };
    Verify(step(corrupt) && w.batch==-2 && !state.pending[0],"K5.3 reject reintroduced bit");
    w=fresh;
    state.pending[2]=0;
    input.explicit_list=0;
    weights[0]=10000;
    Verify(step(*api) && w.cursor==2 && state.pending[0]==3 && step(*api) && w.cursor==65 &&
        state.pending[1]==1 && ctx.draws==6,"K5.3 catalog retains installed and started entries");
    w=fresh;
    state.pending={0,0,0};
    corrupt.select_v3=[](const YR_UpgradeSelectionV1*,YR_UpgradeFactV1,uint64_t*,uint32_t,int,int*){return -2;};
    Verify(!step(corrupt) && !w.batch,"K5.3 pristine decline allows v2");
    corrupt.select_v3=[](const YR_UpgradeSelectionV1* v,YR_UpgradeFactV1,uint64_t*,uint32_t,int,int*){
        v->draw(v->context); return -2;
    };
    Verify(step(corrupt) && w.batch==-2 && ctx.draws==7,"K5.3 decline after draw is terminal");
}
static void CheckHeadingInput(HouseClass& owner,bool provider)
{
    using namespace GameExtensions;
    if (!provider) {
        Verify(!Heading::Begin() && !Heading::WantsDrag() && !Heading::AwaitingDirection(),
            "heading unavailable without the directional service");
        return;
    }
    // Use the actual service, command queue and tactical release handler
    // without moving the system pointer, creating a window or capturing input.
    struct Pointer final : Mouse {
        void Set_Cursor(const Point2D&,const ShapeSet*,int) override {}
        bool Is_Hidden() const override { return false; }
        void Hide_Mouse() override {}
        void Show_Mouse() override {}
        void Release_Mouse() override {}
        void Capture_Mouse() override {}
        bool Is_Captured() const override { return false; }
        void Conditional_Hide_Mouse(Rect) override {}
        void Conditional_Show_Mouse() override {}
        int Get_Mouse_State() const override { return 0; }
        int Get_Mouse_X() const override { return 0; }
        int Get_Mouse_Y() const override { return 0; }
        Point2D Get_Mouse_Point() const override { return {}; }
        void Set_Mouse_Point(int,int) override {}
        void Draw_Mouse(Surface*,bool) override {}
        void Erase_Mouse(Surface*,bool) override {}
        void Convert_Coordinate(int&,int&) const override {}
    } pointer;
    struct Shapes final : ShapeSet {
        Shapes() { Flags=0; Width=40; Height=36; Count=512; }
    } shapes;
    struct Click : MouseClass {
        static void Release(Cell cell,ActionType action) {
            (Map.*&Click::Mouse_Left_Release)(COORD_NONE,cell,nullptr,action,false);
        }
    };
    auto* cursor=MouseCursor;
    auto* art=MouseClass::MouseShapes;
    MouseCursor=&pointer;
    MouseClass::MouseShapes=&shapes;
    const auto oldMode=Map.IsTargettingMode;
    const auto oldRect=Map.PlayRect;
    Map.PlayRect=Rect(0,0,12,12);
    const int count=owner.SuperWeapon.Count();
    SuperWeaponTypeClass type("P6_BEARING");
    type.Type=SUPER_SPY_PLANE;
    type.Action=ACTION_SPY_PLANE;
    SuperClass weapon(&type,&owner);
    Verify(PlayerPtr==&owner && !OutList.Count && count<=type.HeapID,"heading isolated queue and selected slot");
    while (owner.SuperWeapon.Count()<=type.HeapID) owner.SuperWeapon.Add(&weapon);
    CCINIClass data;
    data.Put_String(type.Name(),"SW.Directional","Line");
    data.Put_String(type.Name(),"SW.Directional.Input","Drag");
    data.Put_String(type.Name(),"SW.Directional.GuideScale","2");
    const ConfigView view(&data,nullptr);
    const Cell first(10,10),second(14,9);
    auto bind=[&](bool drag) {
        YR_AirRouteV1 route{};
        Verify(Heading::Begin() && Policies::AirRoute(view,ConfigEntryExists,type.Name(),route) &&
            bool(route.drag)==drag,"heading read directional input from the real provider");
        Heading::BindRoute(type,route);
        Heading::Type(view,type);
        Map.IsTargettingMode=type.HeapID;
    };
    auto consume=[&] {
        Verify(OutList.Count==1 && OutList.First().Type==EventClass::SPECIAL_PLACE &&
            OutList.First().Data.Special.ID==type.HeapID,"heading exactly one native order");
        const auto& data=OutList.First().Data.Special;
        Verify(data.Where.X==first.X && data.Where.Y==first.Y &&
            data.Direction.X==second.X && data.Direction.Y==second.Y &&
            Map.IsTargettingMode==SUPER_NONE && !Heading::Dragging() && !Heading::AwaitingDirection(),
            "heading retains the validated target and uses the second cell only for the bearing");
        OutList.Next();
    };
    bind(true);
    Heading::Press(first,ACTION_NO_FORCE_SHIELD,0,0);
    Verify(Heading::WantsDrag() && !Heading::Dragging(),"heading disallowed first point stays unarmed");
    for (const auto& invalid:{first,CELL_NONE}) {
        Heading::Press(first,type.Action,0,0);
        Verify(Heading::Dragging() && Map.IsTargettingMode==SUPER_NONE,"heading drag disarms the native cursor");
        Heading::Release(invalid);
        Verify(Heading::WantsDrag() && !Heading::Dragging() && !OutList.Count,
            "heading short or off-map release retries without launching");
    }
    auto message=[](UINT msg,WPARAM key=0,LPARAM arg=1) {
        Map.Message_Handler(nullptr,msg,key,arg);
        return msg;
    };
    for (UINT cancel:{WM_RBUTTONDOWN,WM_KEYDOWN,WM_CAPTURECHANGED,WM_KILLFOCUS}) {
        Map.IsTargettingMode=type.HeapID;
        Heading::Press(first,type.Action,0,0);
        const auto result=message(cancel,cancel==WM_KEYDOWN ? VK_ESCAPE : 0);
        if (cancel==WM_RBUTTONDOWN) Verify(result==WM_NULL && message(WM_RBUTTONUP)==WM_NULL,
            "heading consumes both right-button edges");
        if (cancel==WM_KEYDOWN) Verify(result==WM_NULL && message(WM_KEYUP,VK_ESCAPE)==WM_NULL,
            "heading Escape does not also open options");
        Heading::Release(second);
        Verify(Map.IsTargettingMode==SUPER_NONE && !Heading::Dragging() && !OutList.Count,
            "heading interrupted drag cannot enqueue a stray order");
    }
    Map.IsTargettingMode=type.HeapID;
    Heading::Press(first,type.Action,0,0);
    Heading::Release(second);
    consume();
    data.Put_String(type.Name(),"SW.Directional.Input","TwoClick");
    bind(false);
    Click::Release(first,type.Action);
    Verify(Heading::AwaitingDirection() && message(WM_KEYDOWN,VK_ESCAPE)==WM_NULL &&
        message(WM_KEYUP,VK_ESCAPE)==WM_NULL && Map.IsTargettingMode==SUPER_NONE && !OutList.Count,
        "heading Escape cancels a pending two-click direction");
    Map.IsTargettingMode=type.HeapID;
    Click::Release(first,type.Action);
    Map.IsTargettingMode=SUPER_NONE;
    Verify(!Heading::AwaitingDirection(),"heading changed tool drops the pending direction");
    Map.IsTargettingMode=type.HeapID;
    Verify(!Heading::AwaitingDirection(),"heading reselecting a tool does not restore a stale point");
    Click::Release(first,type.Action);
    Verify(Heading::AwaitingDirection() && Map.What_Action(second,nullptr,false)==ACTION_NONE,
        "heading two-click bearing bypasses the second launch test");
    Click::Release(first,ACTION_NO_FORCE_SHIELD);
    Verify(Heading::AwaitingDirection() && !OutList.Count,"heading duplicate second click keeps the first point");
    Click::Release(second,ACTION_NO_FORCE_SHIELD);
    consume();
    Heading::Begin();
    while (owner.SuperWeapon.Count()>count) owner.SuperWeapon.Delete_Index(owner.SuperWeapon.Count()-1);
    Map.IsTargettingMode=oldMode;
    Map.PlayRect=oldRect;
    MouseClass::MouseShapes=art;
    MouseCursor=cursor;
}
bool OfficialMatrix(HouseClass& owner,CCINIClass& rules,const wchar_t* ph,const wchar_t* ka) {
    using namespace GameExtensions;
    auto& module=GameModule();
    {
        int probes=0;
        auto global=[&](YR_DeployStyleV1& style) {
            ++probes;
            style.struct_size=sizeof(style);
            std::memcpy(style.animation,"BASE",5);
            return true;
        };
        auto animation=[](const char* name){ return !std::strcmp(name,"BASE") ? 2 : -1; };
        Verify(B2::PreviewAnimation("none",animation,global)==-1 &&
            B2::PreviewAnimation("",animation,global)==-1 &&
            B2::PreviewAnimation("BASE",animation,global)==2 && !probes,"K4.2 no unnecessary lookup");
        Verify(B2::PreviewAnimation("BAD",animation,global)==2 && probes==1,"K4.2 one global lookup");
        YR_TransferPlanV1 marker{sizeof(marker)};
        int id=8,lookups=0;
        auto resolve=[&](const char* name){ ++lookups; return !std::strcmp(name,"ART") ? 7 : -1; };
        Verify(B3::SquadMarker(marker,id,resolve) && id==-1 && !lookups,"K7.1 explicit disable");
        std::memcpy(marker.animation,"ART",4);
        Verify(B3::SquadMarker(marker,id,resolve) && id==7 && lookups==1,"K7.1 single resolution");
        marker.animation[0]='?';
        Verify(!B3::SquadMarker(marker,id,resolve) && id==7 && lookups==2,"K7.1 missing resource");
        marker.sound[0]='X';
        Verify(!B3::SquadMarker(marker,id,resolve) && id==7 && lookups==2,"K7.1 unexpected sound");
        marker.sound[0]=0;
        std::memset(marker.animation,'x',sizeof(marker.animation));
        Verify(!B3::SquadMarker(marker,id,resolve) && id==7 && lookups==2,"K7.1 invalid name");
        --marker.struct_size;
        marker.animation[0]=0;
        Verify(!B3::SquadMarker(marker,id,resolve) && id==7 && lookups==2,"K7.1 short answer");
        int reads=0;
        auto read=[&](int i,YR_PlanItemV1& item){ ++reads; item={}; return i<20; };
        YR_DispatchQueueV1 queue{};
        queue.base.base.struct_size=sizeof(queue);
        queue.priority=[](const YR_PlanItemV1*,uint32_t n,int* out){ *out=int(n)-1; return 1; };
        Verify(Pipeline::Priority(nullptr,read,&queue)==15 && reads==16,"K5.1 queue prefix sampled once");
        queue.priority=[](const YR_PlanItemV1*,uint32_t n,int* out){ *out=int(n); return 1; };
        YR_PipelineV1 old{};
        old.struct_size=sizeof(old); old.semantics=1;
        old.choose=[](int domain,const YR_PlanItemV1*,uint32_t,int* out){ *out=2; return int(domain==YR_PLAN_QUEUE); };
        Verify(Pipeline::Priority(&old,read,&queue)==2 && reads==32,"K5.1 malformed answer reuses candidates");
        --queue.base.base.struct_size;
        Verify(!Pipeline::Priority(nullptr,read,&queue) && reads==32,"K5.1 short prefix avoids enumeration");
    }
    rules.Put_String("AudioVisual","InvulnerableDisplay","yes");
    if (std::getenv("YR_P6_HIDE")) rules.Put_String("P6_MATRIX","HealthBar.Hide","yes");
    rules.Put_String("P6_MATRIX","Foundation","5x3");
    rules.Put_String("P6_MATRIX","Foundation.FireArc","90");
    rules.Put_String("P6_MATRIX","Locomotor","AdvancedDrive");
    rules.Put_String("P6_MATRIX","AdvancedDrive.Reverse.MinimumDistance","3.25");
    rules.Put_String("P6_MATRIX","DeployPreview.PlaceImage","test.shp");
    rules.Put_String("P6_MATRIX","AttachmentTypes","TURRET,ARM,TURRET");
    rules.Put_String("TURRET","TechnoType","GUN");
    rules.Put_String("TURRET","FLH","12,-6,34");
    rules.Put_String("ARM","TechnoType","HAND");
    rules.Put_String("P6_MATRIX","GiftBox.Types","NORMAL,OTHER");
    rules.Put_String("P6_MATRIX","GiftBox.EliteTypes","NORMAL,OTHER");
    rules.Put_String("P6_MATRIX","GiftBox.RandomType","yes");
    rules.Put_String("P6_MATRIX","GiftBox.RandomWeights","99,1");
    rules.Put_String("P6_MATRIX","GiftBox.EliteRandomWeights","1,99");
    rules.Put_String("P6_WARHEAD","SpinLift.Duration","3");
    rules.Put_String("P6_WARHEAD","SpinLift.Height","30");
    rules.Put_String("P6_WARHEAD","SpinLift.ROT","2");
    rules.Put_String("P6_WARHEAD","SpinLift.DamageInterval","1");
    rules.Put_String("P6_WARHEAD","SpinLift.Damage","10");
    const ConfigView view(&rules,nullptr);
    {
        CCINIClass aliasMap;
        const ConfigView input(&aliasMap,nullptr);
        constexpr auto section="P6_ALIAS",key="ObserverPanel.GroupAs";
        char alias[128]{};
        const auto readAlias=[&](const std::string& value) {
            aliasMap.Put_String(section,key,value.c_str());
            return ObserverCards::ReadGroupAlias(input,section,alias);
        };
        Verify(readAlias(std::string(127,'A')) && std::strlen(alias)==127 &&
            !readAlias(std::string(128,'A')) && !readAlias("MTNK"+std::string(130,' ')+"X") &&
            readAlias("MTNK") && !std::strcmp(alias,"MTNK"),
            "K3.4 native fallback rejects padded aliases without touching description limits");
    }
    AIINI.Put_String("P6_AITEAM","ParaDropAircraft","P6_AI");
    rules.Put_String("P6_AITEAM","ParaDropAircraft","P6_MAP");
    char layer[32]{};
    Verify(view.read(view.context,YR_INI_AI,"P6_AITEAM","ParaDropAircraft",layer,sizeof(layer)) &&
        !std::strcmp(layer,"P6_AI") &&
        view.read(view.context,YR_INI_MAP,"P6_AITEAM","ParaDropAircraft",layer,sizeof(layer)) &&
        !std::strcmp(layer,"P6_MAP"),"A051 distinct AI and map data");
    rules.Put_String("General","DeployPlanning.Anim","P6_GLOBAL");
    rules.Put_String("P6_MATRIX","DeployPlanning.Anim","P6_BAD");
    rules.Put_String("P6_MATRIX","Squad.LeaderAnim","P6_HEAD");
    rules.Put_String("P6_MATRIX","LaserTargetColor","13");
    rules.Put_String("P6_MATRIX","AirstrikeLineColor","7,11,15");
    rules.Put_String("P6_CREW","DropPod.AirImage","P6_DROP");
    if (std::getenv("YR_P6_TIMING")) {
        rules.Put_String("AttachEffectTypes","0","P6_STACK");
        rules.Put_String("P6_STACK","Duration","20");
        rules.Put_String("P6_STACK","Cumulative","yes");
        rules.Put_String("P6_STACK","Cumulative.MaxCount","2");
        rules.Put_String("P6_IMPACT","AttachEffect.AttachTypes","P6_STACK");
        rules.Put_String("P6_IMPACT","AttachEffect.CumulativeSourceMaxCount","1");
        rules.Put_String("P6_IMPACT","AttachEffect.ReplaceLongerDuration","no");
    }
    BulletTypeClass bomb("P6_BOMB");
    BulletTypeClass originShot("P6_ORIGIN"),childShot("P6_CHILD");
    WeaponTypeClass counterShot("P6_RETURN"),arcShot("P6_AURORA");
    rules.Put_String("P6_AURORA","AuroraArc","yes");
    rules.Put_String("P6_AURORA","AuroraArc.Duration","13");
    rules.Put_String("P6_AURORA","AuroraArc.ZAdjust","-9");
    if (std::getenv("YR_P6_RETURN")) {
        rules.Put_String("P6_MATRIX","AggressiveStance","yes");
        rules.Put_String("P6_RECYCLE","AggressiveStance.Exempt","yes");
        rules.Put_String("General","AutoTargetAI.NoThreatBuildings","no");
        rules.Put_String("P6_RETURN","AttackNoThreatBuildings","yes");
        if (std::getenv("YR_P6_STRAIGHT")) {
            rules.Put_String("P6_ORIGIN","Trajectory","Straight");
            rules.Put_String("P6_ORIGIN","Trajectory.Speed","100");
        }
        rules.Put_String("P6_ORIGIN","ReturnWeapon","P6_RETURN");
        rules.Put_String("P6_ORIGIN","ReturnWeapon.ApplyFirepowerMult","yes");
        rules.Put_String("P6_RETURN","Damage","13");
        rules.Put_String("P6_RETURN","Speed","100");
        rules.Put_String("P6_RETURN","Projectile","P6_CHILD");
    }
    rules.Put_String("P6_BOMB","Parachuted","yes");
    rules.Put_String("P6_BOMB","BombParachute","none");
    rules.Put_String("P6_BOMB","Parachuted.FallRate","3");
    rules.Put_String("P6_BOMB","Parachuted.MaxFallRate","-7");
    rules.Put_String("P6_MATRIX","ParadropMission","Area Guard");
    rules.Put_String("P6_MATRIX","AIParadropMission","Guard");
    if (std::getenv("YR_P6_ARMOR")) {
        rules.Put_String("ShieldTypes","1","P6_DEFENSE");
        rules.Put_String("P6_MATRIX","ShieldType","P6_DEFENSE");
        rules.Put_String("P6_DEFENSE","Strength","100");
#include "shield_visual_config.inc"
        ShieldLifeRules(rules);
        rules.Put_String("ShieldTypes","3","P6_A");
        rules.Put_String("ShieldTypes","4","P6_B");
        rules.Put_String("ShieldTypes","5","P6_ZERO");
        rules.Put_String("P6_ZERO","Strength","0");
        rules.Put_String("ShieldTypes","7","P6_SUPPLY");
        rules.Put_String("P6_TIMER_D","ShieldType","P6_SUPPLY");
        rules.Put_String("P6_SUPPLY","Strength","100");
        rules.Put_String("P6_SUPPLY","InitialStrength","50");
        rules.Put_String("P6_SUPPLY","SelfHealing","10%");
        rules.Put_String("P6_SUPPLY","SelfHealing.Rate",".1");
        rules.Put_String("P6_SUPPLY","SelfHealing.EnabledBy","P6_RECYCLE");
        rules.Put_String("P6_SUPPLY","SelfHealing.RestartInCombat","yes");
        rules.Put_String("P6_SUPPLY","SelfHealing.RestartInCombatDelay","25");
        rules.Put_String("ShieldTypes","6","P6_DELAY");
        rules.Put_String("P6_TIMER_C","ShieldType","P6_DELAY");
        rules.Put_String("P6_DELAY","AllowTransfer.Convert","no");
        rules.Put_String("P6_DELAY","Strength","100");
        rules.Put_String("P6_DELAY","SelfHealing","10%");
        rules.Put_String("P6_DELAY","SelfHealing.Rate",".1");
        rules.Put_String("P6_DELAY","SelfHealing.RestartInCombatDelay","60");
        rules.Put_String("P6_DELAY","Respawn","50%");
        rules.Put_String("P6_DELAY","Respawn.Rate",".05");
        rules.Put_String("P6_ADD_C","Shield.AttachTypes","P6_DELAY");
        rules.Put_String("P6_KEEP_TIMER","Shield.Respawn.Duration","150");
        rules.Put_String("P6_REPLACE","Shield.AttachTypes","P6_A");
        rules.Put_String("P6_REPLACE","Shield.ReplaceNonRespawning","yes");
        rules.Put_String("P6_ADD_B","Shield.AttachTypes","P6_B");
        rules.Put_String("P6_PAIRS","Shield.RemoveTypes","P6_A,P6_B");
        rules.Put_String("P6_PAIRS","Shield.AttachTypes","P6_UNKNOWN,P6_ZERO,P6_A");
        rules.Put_String("P6_PAIRS","Shield.ReplaceOnly","yes");
        rules.Put_String("P6_INHERIT","Shield.ReplaceOnly","yes");
        rules.Put_String("P6_INHERIT","Shield.InheritStateOnReplace","yes");
        rules.Put_String("P6_INHERIT","Shield.RemoveTypes","P6_B");
        rules.Put_String("P6_INHERIT","Shield.AttachTypes","P6_A");
        rules.Put_String("P6_TO_B","Shield.ReplaceOnly","yes");
        rules.Put_String("P6_TO_B","Shield.InheritStateOnReplace","yes");
        rules.Put_String("P6_TO_B","Shield.RemoveTypes","P6_A");
        rules.Put_String("P6_TO_B","Shield.AttachTypes","P6_B");
        rules.Put_String("P6_TIMER_A","ShieldType","P6_A");
        rules.Put_String("P6_TIMER_B","ShieldType","P6_B");
        rules.Put_String("P6_TIMER_A","DirectionalArmor","yes");
        rules.Put_String("P6_SHRINK","Directional","yes");
        rules.Put_String("P6_SHRINK","Directional.Multiplier","2");
        rules.Put_String("P6_A","Strength","100");
        rules.Put_String("P6_REPAIR","Shield.AbsorbPercent","0%");
        rules.Put_String("P6_REPAIR","Shield.PassPercent","50%");
        rules.Put_String("P6_HEALTH","DamageTargetHealthMultiplier","-2");
        rules.Put_String("P6_RANK","AffectsVeterancy","Elite");
        rules.Put_String("P6_A","InitialStrength","50");
        rules.Put_String("P6_A","SelfHealing","10%");
        rules.Put_String("P6_A","SelfHealing.Rate",".1");
        rules.Put_String("P6_B","Strength","200");
        rules.Put_String("P6_B","SelfHealing","25%");
        rules.Put_String("P6_B","SelfHealing.Rate",".05");
        rules.Put_String("P6_B","Powered","yes");
        rules.Put_String("P6_B","AllowTransfer.Convert","no");
        rules.Put_String("P6_CLOCK","Shield.SelfHealing.Duration","150");
        rules.Put_String("P6_CLEAR","Shield.RemoveAll","yes");
        rules.Put_String("P6_RECEIPT","Shield.Break","yes");
        rules.Put_String("P6_RECEIPT","ApplyPerTargetEffectsOnDetonate","no");
        rules.Put_String("P6_DEFENSE","Respawn","50%");
        rules.Put_String("P6_DEFENSE","Respawn.Rate",".1");
        rules.Put_String("P6_DEFENSE","BreakWeapon","P6_MISSING");
        rules.Put_String("P6_FRACTURE","Shield.Break","yes");
        rules.Put_String("P6_FRACTURE","Shield.Break.Types","P6_DEFENSE");
        rules.Put_String("P6_NORMAL","Shield.BreakWeapon","P6_OVERRIDE");
        rules.Put_String("P6_DEFENSE","Armor","heavy");
        rules.Put_String("P6_DEFENSE","InheritArmorFromTechno","yes");
        rules.Put_String("P6_DEFENSE","InheritArmor.Allowed","P6_OTHER");
    }
    // Registered names only. A misspelled sole whitelist entry is empty
    // in the original type registry and cannot stand in for a real type.
    UnitTypeClass otherCarrier("P6_OTHER");
    WarheadTypeClass repairReceipt("P6_REPAIR"),negativeHealth("P6_HEALTH");
    WarheadTypeClass shrink("P6_SHRINK"),rankGate("P6_RANK");
#include "shield_blast_config.inc"
#include "shield_cargo_config.inc"
#include "shield_order_config.inc"
#include "shield_bearing_config.inc"
#include "shield_ammo_config.inc"
#include "shield_convert_config.inc"
    std::unique_ptr<WarheadTypeClass> expense;
    if (std::getenv("YR_P6_CREDITS")) {
        expense=std::make_unique<WarheadTypeClass>("P6_EXPENSE");
        rules.Put_String("P6_EXPENSE","TransactMoney","-70");
        rules.Put_String("P6_SHRINK","TransactMoney","90");
    }
    if (std::getenv("YR_P6_TAUNT")) {
        rules.Put_String("AttachEffectTypes","1","P6_AURA");
        rules.Put_String("AttachEffectTypes","2","P6_SIGN");
        rules.Put_String("P6_AURA","Duration","100");
        rules.Put_String("P6_SIGN","Duration","100");
        rules.Put_String("P6_AURA","Taunt.Warhead","P6_SHRINK");
        rules.Put_String("P6_AURA","Taunt.RequiredAttachEffects","P6_SIGN");
        rules.Put_String("P6_AURA","Taunt.Delay","1");
        rules.Put_String("P6_SHRINK","Taunt","yes");
    }
    if (std::getenv("YR_P6_SCALE")) {
        rules.Put_String("P6_STACK","VoxelScale.Multiplier","50%");
        rules.Put_String("P6_STACK","VoxelScale.Transition","4");
        rules.Put_String("P6_SHRINK","VoxelScale.Factor","50%");
        rules.Put_String("P6_SHRINK","VoxelScale.Duration","10");
        rules.Put_String("P6_SHRINK","VoxelScale.Transition","4");
    }
    struct WeedCase {
        SuperWeaponTypeClass type{"P6_WEEDS"};
        SuperClass power;
        explicit WeedCase(HouseClass& owner):power(&type,&owner) {
            type.UseChargeDrain=false;
            type.RechargeTime=120;
        }
        void run(HouseClass& player,UnitClass& truck,const YR_SidebarConfigV2& config,bool provider) {
            const auto prior=player.Weed;
            const auto capacity=Rule->WeedCapacity;
            Rule->WeedCapacity=9;
            player.Weed=StorageClass{};
            Phase3Rules::Super(config,ConfigEntryExists,type);
            auto collect=[&](int facts) {
                auto e=Battle::Native(YR_B_ECONOMY,-1,&player,&truck);
                e.kind=YR_B_ECON_COLLECT;
                e.instance=facts;
                e.type_index=truck.Class->Fetch_Heap_ID();
                return Battle::Reduce(e,0,2);
            };
            if (provider) {
                Verify(collect(7)==1 && collect(11)==2 && collect(6)==0 && collect(9)==0,
                    "F027 dual vehicle selects ore or vein, single mismatches vetoed");
            }
            player.Harvested_Weed(1,0);player.Harvested_Weed(2,1);
            player.Harvested_Weed(2,2);player.Harvested_Weed(1,3);
            player.Harvested_Weed(3,4);player.Harvested_Weed(-1,0);
            Verify(player.Weed.Get_Total_Amount()==6 && player.Weed.Get_Amount(0)==1 &&
                player.Weed.Get_Amount(3)==1,"F027 native four-slot deposit refuses invalid offer");
            power.IsPresent=true;power.IsReady=false;power.IsSuspended=false;
            power.Control=120;power.OldStage=-1;
            Verify(Battle::AllowCharge(power)==!provider,"F028 only bound weed charge blocks manual grant");
            if (provider) {
                power.SetCharge(100);
                Verify(!power.IsReady && power.Control.Value()==120 && power.Anim_Stage()==40,
                    "F028 storage timer at six of eight ignores direct charge");
                power.AI(false);
                Verify(!power.IsReady && player.Weed.Get_Total_Amount()==6,
                    "F028 insufficient weeds retained");
                player.Harvested_Weed(8,3);
                power.IsSuspended=true;
                power.AI(false);
                Verify(!power.IsReady && player.Weed.Get_Amount(3)==4 && player.Weed.Get_Total_Amount()==9,
                    "F027 F028 capacity clamps to nine and suspension prevents debit");
                power.IsSuspended=false;
                power.AI(false);
                Verify(power.IsReady && power.Anim_Stage()==SuperClass::ANIMATION_STAGES &&
                    !player.Weed.Get_Amount(0) && !player.Weed.Get_Amount(1) &&
                    !player.Weed.Get_Amount(2) && player.Weed.Get_Amount(3)==1,
                    "F028 actual AI consumes eight across four slots and enters ready");
                power.AI(false);
                Verify(power.IsReady && player.Weed.Get_Total_Amount()==1,
                    "F028 ready cannot charge twice");
            }
            type.UseChargeDrain=true;
            Verify(Battle::AllowCharge(power),"F028 charge drain bypasses weeds");
            type.UseChargeDrain=false;
            power.IsPresent=false;power.IsReady=false;
            player.Weed=prior;Rule->WeedCapacity=capacity;
        }
    };
    std::unique_ptr<WeedCase> weedCase;
    if (std::getenv("YR_P6_WEED_REAL")) {
        weedCase=std::make_unique<WeedCase>(owner);
        rules.Put_String("P6_WEEDS","UseWeeds","yes");
        rules.Put_String("P6_WEEDS","UseWeeds.Amount","8");
        rules.Put_String("P6_WEEDS","UseWeeds.StorageTimer","yes");
        rules.Put_String("P6_WEEDS","UseWeeds.ReadinessAnimationPercentage","0.75");
    }
    UnitTypeClass model("P6_MATRIX");
    struct Subject final : UnitClass {
        ~Subject() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
    } actor;
    actor.Class=&model;
    actor.House=&owner;
    actor.Strength=100;
    actor.IsActive=true;
    actor.IsInLimbo=false;
    actor.IronCurtain(100,&owner,true);
    const int tick=Frame;
    Frame+=50;

    uint64_t combined=0,configured=0;
    std::vector<uint8_t> savedK,savedBoth;
    rules.Put_String("P6_MATRIX","SubterraneanSpeed","50");
    rules.Put_String("P6_MATRIX","VoiceEnterGrinder","P6_GRIND");
    auto* priorBank=AudioIDXData::Instance;
    auto* bank=new AudioIDXData{};
    AudioDevice device{};
    ListInit(&device.channelList);
    Verify(AudioEventSetUp(&device,bank)!=0,"initialize native sound registry");
    VocEntry entry("P6_GRIND");
    Verify(entry.Voc && !std::strcmp(entry.Name(),"P6_GRIND"),"real VOC name available");
    BuildingTypeClass grinder("P6_RECYCLE");
    const bool grindCheck=std::getenv("YR_P6_GRIND_REAL")!=nullptr;
    if (grindCheck) {
        rules.Put_String("P6_RECYCLE","Grinding.PlayDieSound","no");
        rules.Put_String("P6_RECYCLE","Grinding.Sound","P6_GRIND");
    }
    if (std::getenv("YR_P6_TURRET")) {
        rules.Put_String("P6_RECYCLE","TurretAnim.IdleFrames","2");
        rules.Put_String("P6_RECYCLE","TurretAnim.FiringFrames","0");
        rules.Put_String("P6_RECYCLE","TurretAnim.LowPowerFiringFrames","5");
        rules.Put_String("P6_RECYCLE","NoAlphaImageOnBuildup","yes");
    }
    if (std::getenv("YR_P6_ART")) {
        rules.Put_String("AudioVisual","ExtendedHealthBarDrawing","yes");
        rules.Put_String("P6_RECYCLE","HealthBar.Permanent","yes");
    }
    struct Site final : BuildingClass {
        ~Site() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
    } site;
    BuildingTypeClass part("P6_PART"),part2("P6_BACK");
    part.PowersUpBuilding="P6_RECYCLE";
    part2.PowersUpBuilding="P6_RECYCLE";
    rules.Put_String("General","Plugins.Enabled","yes");
    rules.Put_String("P6_RECYCLE","Plugins.Enabled","yes");
    rules.Put_String("P6_RECYCLE","AI.AutoUpgrade.Chances","0,1");
    site.Class=&grinder;
    site.House=&owner;
    Subject modeB,third;
    struct BreakVictim final : UnitClass {
        int forcedHits=0;
        ResultType Take_Damage(int&,int,const WarheadTypeClass*,TechnoClass*,bool forced,bool,HouseClass*) override {
            if (forced) { ++forcedHits; Strength=0; return RESULT_DESTROYED; }
            return RESULT_LIGHT;
        }
        ~BreakVictim() override { Tag=nullptr; IsDown=false; Class=nullptr; House=nullptr; IsInLimbo=true; }
    } shieldVictim,shieldVisualVictim,shieldRuntime,consumer;
    struct Leech final : UnitClass {
        int exits{};
        void Delete_Me() override { ++exits; }
        ~Leech() override { ParasiteImUsing=nullptr; Class=nullptr; House=nullptr; IsInLimbo=true; }
    } leech;
    modeB.Class=third.Class=&model;
    modeB.House=third.House=&owner;
    model.Gunner=true;
    model.WeaponCount=4;
    actor.CurrentWeaponNumber=0;
    modeB.CurrentWeaponNumber=1;
    third.CurrentWeaponNumber=2;
    rules.Put_String("P6_MATRIX","Gunner","yes");
    rules.Put_String("P6_MATRIX","WeaponCount","4");
    rules.Put_String("P6_MATRIX","WeaponGroupAs1","A");
    rules.Put_String("P6_MATRIX","WeaponGroupAs2","B");
    rules.Put_String("P6_MATRIX","WeaponGroupAs3","b");
    rules.Put_String("P6_MATRIX","WeaponGroupAs4","C");
    model.MaxStrength=100;
    model.Speed=SPEED_WINGED;
    rules.Put_String("P6_MATRIX","FallingDownDamage","25");
    rules.Put_String("P6_MATRIX","FallingDownDamage.Water","45");
    CellClass landing;
    InfantryTypeClass alt("P6_CREW");
    rules.Put_String("TESTHOUSE","Crew","P6_CREW");
    rules.Put_String("GlobalControls","DebugPlanningPaths","yes");
    rules.Put_String("P6_MATRIX","PassengerDeletion.Rate","2");
    rules.Put_String("P6_MATRIX","PassengerDeletion.Rate.SizeMultiply","no");
    rules.Put_String("P6_MATRIX","PassengerDeletion.DontScore","yes");
    rules.Put_String("P6_MATRIX","PassengerDeletion.Soylent","yes");
    rules.Put_String("P6_MATRIX","PassengerDeletion.SoylentAllowedHouses","all");
    struct Rider final : InfantryClass {
        int* losses{};
        void RegisterDestruction(TechnoClass*) override { ++*losses; }
        bool Limbo() override { IsInLimbo=true;return true; }
        void Delete_Me() override { delete this; }
        ~Rider() override { Class=nullptr;House=nullptr;IsInLimbo=true; }
    };
    int losses=0;
    auto* passenger=new Rider;
    struct Beacon final : BuildingClass {
        CellClass* tile{};
        CellClass* Get_Cell_Ptr() const override { return tile; }
        bool In_Air() const override { return false; }
        ~Beacon() override { IsDown=false; IsInLimbo=true; House=nullptr; Class=nullptr; }
    } emitter,marked,other;
    // Native construction draws from the scenario RNG. Keep it outside the measured cycles.
    struct Lamp final : BuildingClass {
        bool online=true;
        bool IsPowerOnline() const override {return online;}
        ~Lamp() override {IsInLimbo=true; Class=nullptr; House=nullptr;}
    } lamp,supply;
    struct QuickCase {
        bool statsMatch=true;
        struct Truck : UnitClass {
            bool In_Air() const override {return false;}
            void Assign_Destination(AbstractClass* target,bool) override {NavCom=target;}
            ~Truck() override {NavCom=nullptr;Class=nullptr;House=nullptr;IsInLimbo=true;}
        };
        UnitTypeClass type{"P6_QUICK"};
        BuildingTypeClass plant{"P6_BANK"};
        Truck truck;
        Site dock;
        CellClass neighbor;
        TiberiumClass second{"P6_SECOND"},third{"P6_THIRD"},fourth{"P6_FOURTH"};
        QuickCase() {
            type.Harvester=true;type.Weeder=false;
            plant.UseStorage=false;plant.IsRefinery=true;
            Verify(type.Dock.Add(&plant),"X017 dock list");
            truck.Class=&type;dock.Class=&plant;
            truck.IsActive=dock.IsActive=true;
            truck.IsInLimbo=dock.IsInLimbo=false;
            truck.Strength=dock.Strength=50;
            neighbor.CellID=Cell(11,10);
            truck.ObjectClass::Set_Coord(Coord(Cell(10,10)));
            dock.ObjectClass::Set_Coord(Coord(neighbor.CellID));
            neighbor.OccupierPtr=&dock;
        }
        void layers(TiberiumClass& ore) {
            // Exercise the native named registry without ever adding a slot.
            CCINIClass mode,map;
            const int count=Tiberiums.Count(),a=ore.CreditValue,b=second.CreditValue;
            const int oldPower=ore.Power;
            mode.Put_String("P6_ORE","Value","37");
            mode.Put_String("P6_ORE","Power","11");
            mode.Put_String("P6_SECOND","Value","19");
            Verify(TiberiumClass::Process(mode) && ore.CreditValue==37 &&
                ore.Power==11 && second.CreditValue==19 && Tiberiums.Count()==count,
                "A088 game mode overrides named slots without registry");
            map.Put_String("Tiberiums","1","P6_SECOND");
            map.Put_String("P6_ORE","Value","61");
            Verify(TiberiumClass::Process(map) && ore.CreditValue==61 && ore.Power==11 &&
                second.CreditValue==19 && Tiberiums.Count()==count && Tiberiums[0]==&ore &&
                Tiberiums[1]==&second,"A088 partial map registry preserves identity and omitted fields");
            ore.CreditValue=a;second.CreditValue=b;ore.Power=oldPower;
        }
        void mining(HouseClass& player,bool changed) {
            auto* prior=truck.House;
            truck.House=&player;
            const auto* view=RuleViews::Type(&type);
            auto* priorDock=dock.House;
            dock.House=&player;
            const int family=type.Fetch_RTTI(),index=type.Fetch_Heap_ID();
            using namespace Battle::Economy;
            Verify(Query(YR_B_ECON_REPAIR,index,family,50)==!changed &&
                RepairQuote(index,family,500,125,50,.2,50)==40 &&
                RepairQuote(index,family,0,125,50,.2,50)==1 &&
                RepairQuote(index,family,500,125,0,.2,50)==50,
                "F024 precision gate, 2.5 steps, minimum and invalid fallback");
            Verify(Query(YR_B_ECON_RESCAN,index,family,0,&player,&truck)==!changed &&
                Nearer(255,256) && !Nearer(256,256) && !Nearer(-1,256),
                "F160 return scan rule and strict distance");
            Verify(Battle::OrderRule(YR_B_POLICY_HARVEST,truck,0)==(changed ? 1 : 2),
                "F150 area guard target requirement toggles");
            const int bid=plant.Fetch_Heap_ID(),kind=plant.Fetch_RTTI();
            const int slot=Query(YR_B_ECON_STORAGE,bid,kind,2,&player,&dock);
            float amount=1.5f;
            int actual=2;
            Verify(slot==(changed ? 2 : 0) &&
                Convert(actual,amount,slot,50,25)==!changed &&
                actual==slot && amount==(changed ? 1.5f : 3.f) &&
                !Convert(actual,amount,slot,50,25),
                "F011 storage conversion, disabled and same-slot fallback");
            Verify(Query(YR_B_ECON_REFINERY,bid,kind,0,&player,&dock)==!changed,
                "F052 refinery active animation image binding");
            dock.House=priorDock;
            if (std::getenv("YR_P6_LAND"))
                Verify(view && (view->plans&PH_PLAN_LAND) && view->customLand &&
                    view->blockedLand==(changed ? 0u : 0x44u) && view->checkPath &&
                    view->blockBuildings==!changed,"F167 named water and beach or explicit clear");
            Verify(view && (view->plans&PH_PLAN_DUMP) &&
                RuleViews::DumpAmount(&type,4.f)==(changed ? 4.f : 1.25f) &&
                RuleViews::DumpAmount(&type,.5f)==.5f &&
                RuleViews::DumpAmount(&type,0.f)==0.f,
                "F152 official cap, partial final slot and zero override");
            Verify(view && (view->plans&PH_PLAN_ORE) &&
                RuleViews::CanDeployHarvester(&type,false,false) &&
                !RuleViews::CanDeployHarvester(&type,true,false) &&
                RuleViews::CanDeployHarvester(&type,false,true)==changed,
                "F158 official empty, dumping and loaded deployment");
            double lo=123.,hi=123.;
            Modules::Rates(truck,YR_RATE_DUMP,lo,hi);
            Verify(lo==hi && lo==(changed ? 0. : 11.25),
                "F154 official fractional and zero dump threshold");
            bool applied=false;
            const int rate=Modules::Parameter(truck,YR_PARAM_HARVEST_RATE,17,0,INT_MAX/3,&applied);
            Verify(applied && rate==(changed ? 0 : 4) && rate*3==(changed ? 0 : 12),
                "F155 official load rate and triple limit");
            Verify(!Modules::ReserveDockEnabled(type) && Modules::QuickRule(type).quote,
                "X149 quick cash excludes ordinary berth binding");
            truck.House=prior;
        }
        void run(HouseClass& player,TiberiumClass& ore,bool provider) {
            const int index=ore.HeapID;
            Verify(index==0 && second.HeapID==1 && third.HeapID==2 && fourth.HeapID==3,
                "X017 four native resource slots");
            const auto binding=Modules::QuickRule(type);
            Verify(bool(binding.quote)==provider && bool(binding.receipt)==provider,
                "X017 formal quote and receipt match provider");
            constexpr int slot=10*MAP_CELL_W+11;
            const int size=Map.Array.Length();
            if (size<=slot) {
                Verify(Map.Array.Resize(slot+1),"X017 allocate dock cell");
                for (int i=size;i<=slot;++i) Map.Array[i]=nullptr;
            }
            auto* old=Map.Array[slot];
            const auto rect=Map.PlayRect;
            Map.PlayRect=Rect(0,0,12,12);
            Map.Array[slot]=&neighbor;
            truck.House=dock.House=&player;
            auto saved=Rule->PurifierBonus;
            const auto mode=Session.Type;
            const auto priorHarvest=player.HarvestedCredits;
            const bool stats=std::getenv("YR_P6_QUICK_STATS")!=nullptr;
            const bool nearMax=std::getenv("YR_P6_SATURATE")!=nullptr;
            const unsigned seed=nearMax ? UINT_MAX-18u : 0u;
            if (stats) {
                Session.Type=GAME_SKIRMISH;
                player.HarvestedCredits=seed;
            }
            const int balance=player.Credits,points=player.PointTotal,n=player.NumOrePurifiers;
            const bool human=player.IsHuman,active=GameActive;
            const int price=ore.CreditValue;
            player.IsHuman=true;GameActive=true;player.NumOrePurifiers=1;
            ore.CreditValue=10;Rule->PurifierBonus=.7f;
            truck.CurrentMission=MISSION_HARVEST;
            truck.Status=2;truck.NavCom=&dock;
            truck.Storage.Increase_Amount(1,index);
            truck.MissionQueue=MISSION_NONE;
            auto report=[&](const char* stage) {
                if (stats) std::printf("X017 stage=%s provider=%d cash_delta=%d HRV=%u seed=%u slot=%d status=%d nav=%d\n",
                    stage,int(provider),player.Credits-balance,unsigned(player.HarvestedCredits),seed,
                    truck.Storage.First_Used_Slot(),int(truck.Status),int(truck.NavCom!=nullptr));
            };
            dock.IsInLimbo=true;
            Verify(!Modules::TryQuickUnload(truck) && truck.Storage.Get_Amount(index)==1 &&
                player.Credits==balance && truck.NavCom==&dock && truck.Status==2,
                "X017 unavailable dock keeps cargo and order");
            dock.IsInLimbo=false;
            truck.MissionQueue=MISSION_MOVE;
            Verify(!Modules::TryQuickUnload(truck) && truck.Storage.Get_Amount(index)==1 &&
                player.Credits==balance && truck.MissionQueue==MISSION_MOVE && truck.NavCom==&dock,
                "X017 queued order refuses without debit");
            truck.MissionQueue=MISSION_NONE;
            report("refused");
            if (stats) Verify(player.HarvestedCredits==seed,"X017 refused orders preserve HRV");
            if (!provider) {
                Verify(!Modules::TryQuickUnload(truck) && truck.Storage.Get_Amount(index)==1 &&
                    player.Credits==balance && truck.NavCom==&dock && truck.Status==2,
                    "X017 absent provider leaves native unload pending");
                report("absent");
                truck.Storage.Decrease_Amount(1,index);
                truck.NavCom=nullptr;
            } else {
                if (stats && !nearMax && std::getenv("YR_P6_QUICK_PRICE")) {
                    const auto exact=[&](int unitPrice) {
                        player.NumOrePurifiers=0;
                        ore.CreditValue=unitPrice;
                        const bool paid=Modules::TryQuickUnload(truck);
                        report(unitPrice==25 ? "base25" : "base37");
                        statsMatch &= player.HarvestedCredits==unsigned(unitPrice);
                        Verify(paid && !truck.Status && !truck.NavCom &&
                            truck.Storage.First_Used_Slot()==-1 && player.Credits==balance+unitPrice,
                            "X017 base payment clears cargo and posts actual cash");
                        truck.Status=2;truck.NavCom=&dock;
                        const auto received=player.HarvestedCredits;
                        Verify(!Modules::TryQuickUnload(truck) && player.Credits==balance+unitPrice &&
                            player.HarvestedCredits==received,
                            "X017 base retry leaves cash and HRV unchanged");
                        player.Credits=balance;player.HarvestedCredits=seed;
                        player.PointTotal=points;
                        truck.Storage.Increase_Amount(1,index);
                    };
                    exact(25);exact(37);
                    player.NumOrePurifiers=1;ore.CreditValue=10;
                }
                Verify(Modules::TryQuickUnload(truck) && !truck.Status && !truck.NavCom &&
                    truck.Storage.First_Used_Slot()==-1 && player.Credits==balance+17,
                    "X017 official payment 10 plus 7 and cleared cargo");
                truck.Status=2;truck.NavCom=&dock;
                Verify(!Modules::TryQuickUnload(truck) && player.Credits==balance+17,
                    "X017 empty cargo cannot pay twice");
                report("retry17");
                if (stats) statsMatch &= player.HarvestedCredits==seed+17u;
                // Distinguish truncating each base and bonus from truncating a combined sum.
                second.CreditValue=3;third.CreditValue=5;fourth.CreditValue=9;
                truck.Storage.Increase_Amount(1,0);
                truck.Storage.Increase_Amount(1.5f,1);
                truck.Storage.Increase_Amount(2,2);
                truck.Storage.Increase_Amount(.5f,3);
                Verify(Modules::TryQuickUnload(truck) && !truck.Status && !truck.NavCom &&
                    truck.Storage.First_Used_Slot()==-1 && player.Credits==balance+17+17+7+17+7,
                    "X017 four slots settle 17+7+17+7 once");
            }
            report("four");
            if (stats) statsMatch &= player.HarvestedCredits==(provider ? (nearMax ? UINT_MAX : 65u) : seed);
            Session.Type=mode;player.HarvestedCredits=priorHarvest;
            player.Credits=balance;player.PointTotal=points;player.NumOrePurifiers=n;
            player.IsHuman=human;GameActive=active;
            Rule->PurifierBonus=saved;ore.CreditValue=price;
            Map.Array[slot]=old;Map.PlayRect=rect;
        }
    };
    struct ReserveCase {
        UnitTypeClass type{"P6_BOOK"};
        BuildingTypeClass plant{"P6_BERTH"};
        Site dock;
        QuickCase::Truck a,b;
        ReserveCase() {
            type.Harvester=true;type.Weeder=false;
            plant.MaxStrength=100;plant.IsRefinery=true;
            Verify(type.Dock.Add(&plant),"X149 dock list");
            a.Class=b.Class=&type;dock.Class=&plant;
            a.IsActive=b.IsActive=dock.IsActive=true;
            a.IsInLimbo=b.IsInLimbo=dock.IsInLimbo=false;
            a.Strength=b.Strength=dock.Strength=50;
            a.SetLinkCount(1);b.SetLinkCount(1);dock.SetLinkCount(1);
            a.CurrentMission=b.CurrentMission=MISSION_HARVEST;
            a.MissionQueue=b.MissionQueue=MISSION_NONE;
            a.Status=b.Status=2;
        }
        void run(HouseClass& player,bool provider) {
            a.House=b.House=dock.House=&player;
            auto free=[&] {return !a.HasAnyLink() && !b.HasAnyLink() && !dock.HasAnyLink();};
            Verify(free() && Modules::ReserveDockEnabled(type)==provider && !Modules::QuickRule(type).receipt,
                "X149 ordinary berth policy matches provider");
            if (!provider) {
                Verify(!Modules::ReserveDock(a,dock) && free(),"X149 native fallback without provider");
                return;
            }
            a.MissionQueue=MISSION_MOVE;
            Verify(!Modules::ReserveDock(a,dock) && free(),"X149 queued order excludes HELLO");
            a.MissionQueue=MISSION_NONE;
            a.NavCom=&dock;
            Verify(!Modules::ReserveDock(a,dock) && free(),"X149 existing route excludes HELLO");
            a.NavCom=nullptr;
            Verify(Modules::ReserveDock(a,dock)==1 && a.ContainsLink(&dock) && dock.ContainsLink(&a),
                "X149 native two-sided reservation");
            Verify(Modules::ReserveDock(a,dock)==1 && !Modules::ReserveDock(b,dock) &&
                a.ContainsLink(&dock) && dock.ContainsLink(&a) && !b.HasAnyLink(),
                "X149 repeat does not displace first truck");
            a.Transmit_Message(RADIO_OVER_OUT,&dock);
            Verify(free() && Modules::ReserveDock(b,dock)==1 && b.ContainsLink(&dock) && dock.ContainsLink(&b),
                "X149 next truck acquires released berth");
            b.Transmit_Message(RADIO_OVER_OUT,&dock);
            Verify(free(),"X149 no stale radio endpoints");
        }
    };
    std::unique_ptr<ReserveCase> reserveCase;
    if (std::getenv("YR_P6_RESERVE")) {
        rules.Put_String("P6_BOOK","Harvester","yes");
        reserveCase=std::make_unique<ReserveCase>();
    }
    const bool orphan=std::getenv("YR_TEST_ORPHAN")!=nullptr;
    struct OreFixture {
        IsometricTileTypeClass tile{ISOTILE_CLEAR,0,0,"P6_TILE"};
        // Null names would put per-process object addresses in the test catalog.
        OverlayTypeClass images[20]{
            {"P6_OV00"},{"P6_OV01"},{"P6_OV02"},{"P6_OV03"},{"P6_OV04"},
            {"P6_OV05"},{"P6_OV06"},{"P6_OV07"},{"P6_OV08"},{"P6_OV09"},
            {"P6_OV10"},{"P6_OV11"},{"P6_OV12"},{"P6_OV13"},{"P6_OV14"},
            {"P6_OV15"},{"P6_OV16"},{"P6_OV17"},{"P6_OV18"},{"P6_OV19"}
        };
        TiberiumClass ore{"P6_ORE"};
        CellClass cell;
        OreFixture() {
            for (auto& image:images) image.IsTiberium=true;
            ore.Overlay=images;ore.Variety=ore.FrameCount=12;
            cell.ITType=ISOTILE_NONE;
            cell.CellID=Cell(10,10);
            cell.Overlay=images[0].HeapID;
            cell.OverlayData=3;
        }
        bool colors(int rgb) {
            RGBClass lower,upper;
            cell.Cell_Color(lower,upper);
            auto packed=[](const RGBClass& c) {return (c.Get_Red()<<16)|(c.Get_Green()<<8)|c.Get_Blue();};
            return packed(lower)==rgb && packed(upper)==rgb;
        }
    };
    std::unique_ptr<OreFixture> resources;
    std::unique_ptr<QuickCase> quick;
    const bool testQuick=std::getenv("YR_P6_QUICK_REAL")!=nullptr;
    if (testQuick || std::getenv("YR_P6_ORE")) {
        resources=std::make_unique<OreFixture>();
        rules.Put_String("P6_ORE","AllowRamps","yes");
        rules.Put_String("P6_ORE","MinimapColor","1,254,0");
    }
    if (testQuick) {
        rules.Put_String("P6_QUICK","Harvester","yes");
        rules.Put_String("P6_QUICK","HarvesterQuickUnloader","yes");
        quick=std::make_unique<QuickCase>();
    }
    const bool checkMining=quick && std::getenv("YR_P6_MINING");
    if (quick && std::getenv("YR_P6_ORE_LAYERS")) quick->layers(resources->ore);
    bool voiceCommandsOk=true;
    const bool muteGrinder=std::getenv("YR_P6_GRIND_MUTE")!=nullptr;
    const auto rng=Scen->RandomNumber.Diagnostic_State_Hash();
    auto cycle=[&](const wchar_t* first,const wchar_t* second,bool changed=false) {
        const bool p=first==ph || second==ph,k=first==ka || second==ka;
        if (muteGrinder)
            rules.Put_String("P6_MATRIX","VoiceEnterGrinder",changed ? "<none>" : "P6_GRIND");
        if (checkMining) {
            rules.Put_String("General","FixRepairStepCost",changed ? "no" : "yes");
            rules.Put_String("General","Storage.TiberiumIndex","0");
            rules.Put_String("P6_BANK","Refinery.UseStorage",changed ? "no" : "yes");
            rules.Put_String("P6_BANK","Image","P6_BANKART");
            ArtINI.Put_String("P6_BANKART","Refinery.UseNormalActiveAnim",changed ? "no" : "yes");
            rules.Put_String("P6_QUICK","Harvester.CanGuardArea","yes");
            rules.Put_String("P6_QUICK","Harvester.CanGuardArea.RequireTarget",changed ? "no" : "yes");
            rules.Put_String("P6_QUICK","HarvesterScanAfterUnload",changed ? "no" : "yes");
            if (std::getenv("YR_P6_LAND")) {
                quick->type.IsSimpleDeployer=true;
                rules.Put_String("P6_QUICK","IsSimpleDeployer.ConsiderPathfinding","yes");
                rules.Put_String("P6_QUICK","IsSimpleDeployer.DisallowOnBuildings",changed ? "no" : "yes");
                rules.Put_String("P6_QUICK","IsSimpleDeployer.DisallowedLandTypes",changed ? "none" : "Water,Beach");
            }
            rules.Put_String("P6_QUICK","HarvesterDumpAmount",changed ? "0" : "1.25");
            rules.Put_String("P6_QUICK","HarvesterDumpRate",changed ? "0" : "0.0125");
            rules.Put_String("P6_QUICK","HarvesterLoadRate",changed ? "0" : "4");
            rules.Put_String("P6_QUICK","Deploy.NoTiberium",changed ? "no" : "yes");
        }
        if (resources) {
            Verify(resources->colors(0xaaaa82),"F148 unbound native ore on both channels");
            rules.Put_String("P6_ORE","AllowRamps",changed ? "no":"yes");
            rules.Put_String("P6_ORE","MinimapColor",changed ? "0,0,0":"1,254,0");
        }
        Verify(!_wputenv_s(L"YR_X64_EXTENSION",first) && !_wputenv_s(L"YR_X64_EXTENSIONS",second),
            "configure real modules");
        module.Load_Configured();
        Verify(bool(module.FindService("Phobos.SelectedDisplay",1,1))==p &&
            bool(module.FindService("Kaleidoscope.HUD",1,1))==k,"no silent primary-only recovery");
        Verify(!module.FindService("Phobos.SelectedDisplay",1,UINT32_MAX) &&
            !module.FindService("Kaleidoscope.HUD",99,1),"reject short or incompatible service");
        if (std::getenv("YR_P6_ARMOR")) CheckShieldWeapons(p);
        const auto digest=ModuleProtocol::Loaded();
        std::printf("Module manifest=%llu B=%llu\n",static_cast<unsigned long long>(digest),
            static_cast<unsigned long long>(Battle::SimulationManifest()));
        if (k) {
            Verify(Battle::SimulationManifest()!=0 && (orphan ? !digest : digest!=0),
                "UNIT_RULE ownership and manifest gate");
            if (p) {
                Verify(!combined || combined==digest,"stable manifest in both orders");
                combined=digest;
            }
        }
        if (std::getenv("YR_SITE_BENCH") && !k && (p || !combined)) MeasureLookup(p);
        FactoryOverlay::Configure(&view);
        FactoryOverlay::ExtraBars bars{};
        Verify(FactoryOverlay::HasExtras()==p && FactoryOverlay::Extra(actor,bars)==int(p),
            "X128 actual provider and native timer");
        if (p) Verify(bars.rows[0].filled[0]==9,"X128 shield half duration");
        if (p || k) {
            namespace N=YR::Common;
            N::Engine::Transition start(N::Phase::Initializing);
            Verify(start.Begin(GAME_NORMAL),"official offline scenario begins");
            if (p && std::getenv("YR_P6_ARMOR")) CheckShieldBinding();
            start.Commit();
            Verify(BeginRules(view) && RulesActive(),"official scenario binding");
            CheckHeadingInput(owner,k);
            if (grindCheck && !orphan) {
                const bool active=site.IsActive,limbo=site.IsInLimbo,enabled=grinder.Grinding;
                const int strength=site.Strength;
                const int balance=owner.Credits;
                site.IsActive=true;
                site.IsInLimbo=false;
                site.Strength=100;
                grinder.Grinding=true;
                ConfigureRuleType(view,grinder);
                const auto audio=[&] {
                    return Battle::Settled::Audio(2,-1,VocArray.Count(),&owner,&site,&actor);
                };
                Verify(Battle::Settled::Death(site,actor)==!p && audio()==(p ? 0 : -1),
                    "F061 real grinder death gate and sound zero, absent keeps native");
                site.IsInLimbo=true;
                Verify(Battle::Settled::Death(site,actor) && audio()==-1,
                    "F061 removed grinder cannot override sound");
                site.IsInLimbo=false;
                if (p) {
                    auto e=Battle::Native(YR_B_GRIND_RESULT,-1,&owner,&site,&actor);
                    e.type_index=grinder.Fetch_Heap_ID();
                    e.data.grind_result.credits=0;
                    Verify(e.actor.registration && e.target.registration && Battle::FinishGrind(e),
                        "F061 valid zero receipt without weapon leaves deletion to caller");
                    auto stale=e;
                    stale.target.registration=e.target.registration==1 ? 2 : 1;
                    Verify(!Battle::FinishGrind(stale),
                        "F061 stale entrant must not be deleted again");
                    stale=e;
                    stale.actor.registration=e.actor.registration==1 ? 2 : 1;
                    Verify(Battle::FinishGrind(stale) && owner.Credits==balance,
                        "F061 stale site preserves live entrant cleanup and balance");
                }
                site.Strength=strength;
                site.IsActive=active;
                site.IsInLimbo=limbo;
                grinder.Grinding=enabled;
            }
            ConfigureRuleType(view,model);
            if (reserveCase && !orphan) {
                ConfigureRuleType(view,reserveCase->type);
                reserveCase->run(owner,p);
            }
            if (resources && !orphan) {
                auto& fixture=*resources;
                Verify(fixture.colors(p ? (changed ? 0 : 0x01fe00) : 0xaaaa82),
                    "F148 official Cell_Color both channels and black override");
                Verify(Battle::OreRamp(&fixture.ore,1)==(p && !changed) &&
                    Battle::OreRamp(&fixture.ore,4)==(p && !changed) &&
                    !Battle::OreRamp(&fixture.ore,0) && !Battle::OreRamp(&fixture.ore,5),
                    "F147 official cardinal slope and explicit disable");
                fixture.images[13].IsTiberium=false;
                Verify(!Battle::OreRamp(&fixture.ore,1),"F147 missing second ramp overlay");
                fixture.images[13].IsTiberium=true;
                if (quick) {
                    ConfigureRuleType(view,quick->type);
                    if (checkMining && p) {
                        ConfigureRuleType(view,quick->plant);
                        quick->mining(owner,changed);
                    }
                    quick->run(owner,fixture.ore,p);
                }
                if (k) {
                    const auto* table=Policies::Tail<YR_FormationV1>(YR_DIRECTIONAL_SERVICE);
                    YR_FormationSlotV1 slots[2]{};
                    Verify(table && table->layout && table->budget &&
                        table->layout({10,10},{20,10},80,2,nullptr,
                            [](void*,int32_t,int32_t,int32_t)->int32_t{return 1;},slots)==1 &&
                        slots[0].valid && slots[1].valid && slots[0].cell.Y!=slots[1].cell.Y &&
                        table->budget(0,128)==16 && !table->budget(64,128),
                        "K4.3 formation layout and queue budget");
                }
            }
            const auto bound=ModuleProtocol::Loaded();
            std::printf("Bound manifest=%llu\n",static_cast<unsigned long long>(bound));
            if (p && !orphan) {
                Verify(bound && bound!=digest,"Phobos config participates in admission");
                if (k) {
                    if (changed) {
                        Verify(configured && configured!=bound,"different simulation configuration changes digest");
                        ModuleProtocol::network=ModuleProtocol::playback=configured;
                        Verify(!ModuleProtocol::Network() && !ModuleProtocol::Playback(),
                            "different rules rejected by network and replay gates");
                        ModuleProtocol::network=ModuleProtocol::playback=0;
                    } else {
                        Verify(!configured || configured==bound,"bound digest independent of order");
                        configured=bound;
                    }
                }
            }
            Verify(bool(B3::UnitOverride(false))==p && bool(B2::WorldOverride())==k,
                "independent official overrides");
            if (p && std::getenv("YR_P6_TIMING")) {
                const auto* policy=Policies::Tail<YR_AttachDecisionsV1>(YR_ATTACH_EFFECT_SERVICE);
                Verify(policy && policy->decide && policy->base.base.enabled(),"N001 real decision table");
                const auto& book=policy->base.base;
                book.bind(&view,ConfigEntryExists,"P6_IMPACT",YR_AE_WARHEAD);
                const auto* binding=book.binding("P6_IMPACT",YR_AE_WARHEAD);
                Verify(binding && binding->add.count==1 && binding->add.items,"N001 provider-owned binding");
                YR_AttachTimingV1 lease{{sizeof(lease),"P6_STACK",binding,binding->add.items,1,2,5,1,1,1,10},5};
                Verify(policy->decide(&lease.base)==2,"N001 equal active duration refreshes");
                lease.base.struct_size=sizeof(lease.base);
                Verify(policy->decide(&lease.base)==0,"N001 short facts retain original comparison");
                lease.base.struct_size=sizeof(lease);
                lease.pending=10;
                Verify(policy->decide(&lease.base)<0,"N001 invalid pending declines");
                lease.base.remaining=-1;
                Verify(policy->decide(&lease.base)==2,"N001 unlimited candidate");
            }
            if (expense && !orphan) {
                const int before=owner.Credits;
                const unsigned spent=owner.CreditsSpent;
                const bool defeated=owner.IsDefeated;
                owner.IsDefeated=false;
                owner.Credits=69;
                Verify(owner.Available_Money()==69 && !owner.StorageSupply,
                    "N146 liquid balance fixture without ore");
                auto charge=[&](bool commit) {
                    return Battle::HitCredits(*expense,&actor,&owner,{},commit);
                };
                auto bonus=[&] {return Battle::HitCredits(shrink,nullptr,&owner,{},true);};
                Verify(charge(false)==!p && charge(true)==!p && owner.Credits==69 &&
                    owner.CreditsSpent==spent,"N146 short by one cannot debit at preflight or impact");
                owner.Credits=70;
                Verify(charge(false) && charge(false) && owner.Credits==70 && owner.CreditsSpent==spent,
                    "N146 repeated launch probes never spend");
                Verify(charge(true) && owner.Credits==(p ? 0 : 70) && owner.CreditsSpent==spent+(p ? 70u : 0u) &&
                    charge(true)==!p && owner.Credits==(p ? 0 : 70) && owner.CreditsSpent==spent+(p ? 70u : 0u),
                    "N146 exact balance settles once and same-frame retry cannot overdraw");
                Verify(bonus() && bonus() && owner.Credits==(p ? 180 : 70),
                    "N146 two impacts retain explicit owner without shooter");
                owner.Credits=0x7fffff80-10;
                Verify(bonus()==!p && owner.Credits==(p ? 0x7fffff80 : 0x7fffff80-10) &&
                    bonus()==!p && owner.Credits==(p ? 0x7fffff80 : 0x7fffff80-10),
                    "N146 credit headroom clamps to ten then zero");
                owner.Credits=100;
                owner.IsDefeated=true;
                Verify(charge(true) && bonus() && owner.Credits==100 &&
                    owner.CreditsSpent==spent+(p ? 70u : 0u),"N146 defeated owner cannot settle");
                owner.IsDefeated=defeated;owner.Credits=before;owner.CreditsSpent=spent;
            }
            if (weedCase && !orphan) weedCase->run(owner,actor,view,p);
            if (!orphan && std::getenv("YR_P6_ARMOR")) {
                const auto* tail=Policies::Tail<PH_ShieldCarrierV1>(YR_SHIELD_POLICY_SERVICE);
                int armor=1;
                if (p) {
                    Verify(tail && tail->inherit && tail->inherit("P6_DEFENSE","P6_OTHER",1)==1 &&
                        tail->inherit("P6_DEFENSE","P6_MATRIX",1)==0,"X100 formal carrier whitelist");
                    Verify(Shield::TargetArmor(actor,shrink,armor) && armor==int(Armor_From_Name("heavy")) &&
                        armor!=1,"X100 official provider bound armor");
                } else Verify(!tail && !Shield::TargetArmor(actor,shrink,armor) && armor==1,
                    "X100 absence retains carrier armor");
                WarheadTypeClass active("P6_FRACTURE"),normal("P6_NORMAL");
                Shield::Warhead(view,active.Name());
                Shield::Warhead(view,normal.Name());
                const auto* plans=Policies::Tail<PH_ShieldBreakPlansV1>(YR_SHIELD_POLICY_SERVICE);
                if (p && std::getenv("YR_P6_BREAK")) {
                    Verify(plans && plans->fracture && Shield::ProbesBreak(active) &&
                        !Shield::ProbesBreak(normal),"N005 registered detonation only");
                    auto& victim=shieldVictim;
                    victim.ShieldProfile=-1;
                    victim.ShieldData.Initialize();
                    const auto priorRng=Scen->RandomNumber.Diagnostic_State_Hash();
                    victim.Class=&model;
                    victim.House=&owner;
                    victim.IsActive=true;
                    victim.IsInLimbo=false;
                    victim.Strength=100;
                    TechnoClass* source=&actor;
                    Shield::Tick(victim);
#include "shield_benchmark.inc"
                    const int before=Frame;
                    Verify(victim.ShieldData.HP==100 && Shield::DetonationBreak(victim,source,active,0,0) &&
                        !victim.ShieldData.HP && victim.Strength==100 && victim.ShieldDeadline()>Frame,
                        "N005 zero damage commits HP and recovery despite missing weapon");
#include "shield_visual_check.inc"
                    const int due=victim.ShieldDeadline();
                    Verify(!Shield::DetonationBreak(victim,source,active,0,0) && victim.ShieldDeadline()==due,
                        "N005 no duplicate or reschedule");
                    Frame=due;
                    Shield::Tick(victim);
                    Verify(victim.ShieldData.HP==50,"N005 native recovery");
                    verifyShieldPips();
                    char weapon[128]{};
                    int amount=500;
                    Verify(Shield::PrepareReceipt(victim) && Shield::Receive(victim,source,normal,amount,0,&owner) && !victim.ShieldData.HP,
                        "N005 ordinary depletion");
                    Shield::BrokenWeapon(victim,&normal,weapon);
                    Verify(!std::strcmp(weapon,"P6_OVERRIDE") && victim.ShieldData.LastBreakFrame==Frame,
                        "N005 ordinary override and missing weapon fallback");
                    Verify(priorRng==Scen->RandomNumber.Diagnostic_State_Hash(),"N005 no random draw");
                    verifyIdle();
#include "shield_runtime_check.inc"
#include "shield_blast_check.inc"
                    {
                        Verify(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)),
                            "cargo detonation COM apartment");
                        DWORD cookie{};
                        Verify(SUCCEEDED(CoRegisterClassObject(CLSID_BulletClass,new TClassFactory<BulletClass>,
                            CLSCTX_INPROC_SERVER,REGCLS_MULTIPLEUSE,&cookie)),"cargo native bullet factory");
#include "shield_bearing_check.inc"
#include "shield_ammo_check.inc"
#include "shield_order_check.inc"
#include "shield_cargo_check.inc"
                        Verify(SUCCEEDED(CoRevokeClassObject(cookie)),"revoke cargo native bullet factory");
                        CoUninitialize();
                        Verify(cargoBearingOK,"receipt transfers original bearing and recomputes passenger distance");
#include "shield_convert_check.inc"
#include "shield_ammo_results.inc"
                    }
        Verify(shieldLifeOK,"N005 legacy lifecycle and idle transitions");
                    // Keep both breaks on a monotone simulation clock. The
                    // second respawn must not replay the first recovery tick.
                    Shield::Tick(victim);
                    Verify(!victim.ShieldData.HP && victim.ShieldDeadline()>Frame,"N005 same-frame tick cannot repeat recovery");
                    ++Frame;
                    if (std::getenv("YR_P6_TAG")) {
                        CCINIClass ini;
                        FinalizeRules(view);
                        MapRules::Configure(&ini);
                        Verify(MapRules::Active() && MapEvents::Available(),"N005 actual map event services");
                        char row[128]{};
                        sprintf_s(row,"%d,Fracture,B6BRK",int(PERSISTENT));
                        ini.Put_String("Tags","B6TAG",row);
                        ini.Put_String("Triggers","B6BRK","TESTHOUSE,<none>,Fracture,0,1,1,1,0");
                        ini.Put_String("Events","B6BRK","1,600,2,0,0");
                        ini.Put_String("Actions","B6BRK","1,32,0,0,0,0,0,0,A");
                        TagTypeClass type("B6TAG");
                        Verify(type.Read_INI(ini) && type.FirstTrigger && type.FirstTrigger->Read_INI(ini)
                            && type.FirstTrigger->FirstAction,"N005 event 600 to destroy attached");
                        TagClass tag(&type);
                        victim.IsDown=true;
                        victim.Tag=&tag;
                        Frame=victim.ShieldDeadline();
                        Shield::Tick(victim);
                        Verify(victim.ShieldData.HP==50,"N005 live respawn before tag check");
                        const int prior=victim.forcedHits;
                        const bool committed=Shield::DetonationBreak(victim,source,active,0,0);
                        Verify(committed && victim.forcedHits==prior && victim.Strength==100 &&
                            !victim.ShieldData.HP,"N005 active break does not emit receive-only event 600");
                        Frame=victim.ShieldDeadline();
                        Shield::Tick(victim);
                        int lethal=500;
                        Verify(victim.ShieldData.HP==50 && Shield::PrepareReceipt(victim) &&
                            !Shield::Receive(victim,source,normal,lethal,0,&owner) && !victim.ShieldData.HP,
                            "N005 after respawn ordinary damage actually depletes shield");
                        victim.Tag=nullptr;
                        victim.IsDown=false;
                        MapRules::Clear();
                        Verify(committed && victim.forcedHits==prior+1 && !victim.Strength,
                            "N005 Tag invalidates holder after single commit");
                    }
                    Frame=before;
                } else Verify(!plans && !Shield::ProbesBreak(active),"N005 short or absent provider");
                const auto* choices=B2::Choices();
                Verify(!choices && B2::Decision(choices,YR_B2_LIFT_MEMBER,1,2,3,-1,1)==1 &&
                    B2::Choose(YR_B2_LIFT_MEMBER,1,2,3,0,1)==1,"X089 short world table preserves candidate");
            }
            if (p && !orphan && !changed && std::getenv("YR_P6_TAUNT")) {
                const auto savedFrame=Frame;
                const auto tauntRng=Scen->RandomNumber.Diagnostic_State_Hash();
                const int hp=grinder.MaxStrength;
                grinder.MaxStrength=100;
                for (auto* u:{&emitter,&marked,&other}) {
                    u->Class=&grinder;
                    u->House=&owner;
                    u->tile=&landing;
                    u->Strength=100;
                    u->IsActive=u->IsDown=true;
                    u->IsInLimbo=false;
                    u->CurrentMission=MISSION_GUARD;
                }
                auto advance=[&] {
                    ++Frame;
                    N::Engine::SimulationBatch batch;
                    Modules::Tick();
                    Modules::AfterLogic();
                };
                if (std::getenv("YR_P6_ART") || std::getenv("YR_P6_RETURN"))
                    ConfigureRuleType(view,grinder);
                if (std::getenv("YR_P6_ART")) {
                    using namespace Battle::Marker;
                    if (std::getenv("YR_P6_TURRET")) {
                        lamp.online=true;
                        lamp.Class=&grinder;
                        lamp.House=&owner;
                        lamp.IsPoweredOn=true;
                        const auto* policy=RuleViews::BuildingPolicy(&grinder);
                        uint64_t shot=0;
                        auto fire=[&](int tick) {
                            if (policy) RuleViews::TurretStage(*policy,-1,BuildingPresentation::LowPower(lamp),tick,shot,448);
                        };
                        fire(96);
                        Verify(policy && policy->turret && !shot,"F055 powered low-only sequence skipped");
                        lamp.IsPoweredOn=false;
                        fire(100);
                        fire(101);
                        Verify((shot>>32)==101,"F055 disabled low shot does not restart");
                        const auto saved=lamp.PresentationState;
                        BuildingPresentation::Turret(lamp,-1);
                        Verify(lamp.PresentationState==saved,"F055 missing SHP preserves state");
                        lamp.IsPoweredOn=true;
                        lamp.online=false;
                        Verify(BuildingPresentation::LowPower(lamp),"F055 grid outage");
                        lamp.online=true;
                        lamp.CurrentMission=MISSION_CONSTRUCTION;
                        Verify(BuildingPresentation::HideAlpha(lamp),"F067 buildup hides alpha");
                        lamp.CurrentMission=MISSION_DECONSTRUCTION;
                        Verify(!BuildingPresentation::HideAlpha(lamp),"F067 sale ignores buildup flag");
                        lamp.online=false;
                        Verify(BuildingPresentation::HideAlpha(lamp),"F067 sale respects outage");
                    }
                    Verify(Modules::retirementActive && Battle::Enabled(YR_B_BAR_LOCAL) &&
                        Battle::Enabled(YR_B_VISIBLE_ART),"official retirement and local listeners");
                    Verify(DecideBar(emitter,&owner,100,100,YR_B_MARKER_OWN,0,0)==1 &&
                        DecideBar(actor,&owner,100,100,YR_B_MARKER_OWN,0,0)==0,"U003 permanent and hidden");
                    const int packed=DecideBar(emitter,&owner,55,100,YR_B_MARKER_NATIVE,10,YR_BarFill(5,0));
                    Verify(packed==YR_BarFill(6,50) && LastPip(packed,4,6)==SHAPE_NORMAL &&
                        LastPip(packed,5,6)==SHAPE_TRANSLUCENT50 && emitter.Strength==100,
                        "X112 partial last cell, no simulation write");
                    Verify(!Bar(emitter,0,0),"invisible actor bypass");
                }
                if (std::getenv("YR_P6_RETURN")) {
                    const bool human=owner.IsHuman,control=owner.IsPlayerControl;
                    owner.IsHuman=owner.IsPlayerControl=true;
                    Verify(Battle::AutoStructure(actor,emitter,nullptr)==-1,"W36 human no setting, exempt skips stance");
                    owner.IsHuman=owner.IsPlayerControl=false;
                    Verify(Battle::AutoStructure(actor,emitter,nullptr)==0,"W36 exempt AI denies");
                    Verify(Battle::AutoStructure(actor,emitter,&counterShot)==1,"W36 weapon overrides AI");
                    ConfigureRuleType(view,part);
                    other.Class=&part;
                    Verify(Battle::AutoStructure(actor,other,nullptr)==1,"W36 aggressive nonexempt");
                    other.Class=&grinder;
                    owner.IsHuman=human;
                    owner.IsPlayerControl=control;
                    if (!k) {
                        constexpr int slot=10+10*MAP_CELL_W;
                        const int size=Map.Array.Length();
                        if (size<=slot) {
                            Map.Array.Resize(slot+1);
                            for (int i=size;i<=slot;++i) Map.Array[i]=nullptr;
                        }
                        auto* old=Map.Array[slot];
                        const auto rect=Map.PlayRect;
                        const auto oldCell=landing.CellID;
                        landing.CellID=Cell(10,10);
                        Map.PlayRect=Rect(0,0,12,12);
                        Map.Array[slot]=&landing;
                        const auto bias=actor.FirepowerBias;
                        actor.FirepowerBias=2.;
                        std::vector<uint8_t> airborne,clean;
                        {
                            struct Parent final : BulletClass {
                                bool Mark(MarkType) override { return true; }
                            } parent;
                            parent.Construct(&originShot,&landing,&actor,0,&shrink,20,false);
                            parent.IsActive=true;
                            const bool playing=GameActive;
                            GameActive=true;
                            ++ScenarioInit;
                            const bool spawned=parent.Unlimbo(Coord(landing.CellID,128),TVelocity3D<double>(20.,0.,0.));
                            --ScenarioInit;
                            GameActive=playing;
                            Verify(spawned,"N051 native launch");
                            auto straight=[&](bool resumed) {
                                if (!std::getenv("YR_P6_STRAIGHT")) return;
                                auto e=Battle::Native(YR_B_INITIAL,0,&owner,&actor);
                                e.kind=YR_B_PROJECTILE;
                                e.instance=parent.Fetch_ID();
                                e.type_index=originShot.Fetch_ID();
                                e.position={256,512,128};
                                e.data.flight.destination={756,512,128};
                                if (!resumed) {
                                    auto launch=Battle::DecideTrajectory(e,nullptr);
                                    Verify(launch.value==YR_B_MANAGED && launch.vx==100. &&
                                        !launch.vy && !launch.vz,"N043 exact initial velocity");
                                }
                                e.stage=YR_B_PATH;
                                e.data.path={{256,512,128},{756,512,128},100.,0.,0.,500,13,100};
                                e.position.x=456;
                                const auto step=Battle::DecideTrajectory(e,nullptr);
                                Verify(step.value==YR_B_MANAGED && step.dx==556 && step.dy==512 &&
                                    step.count==128 && step.vx==100.,resumed ? "N043 rebound step" : "N043 middle step");
                                e.position.x=556;
                                Verify(Battle::DecideTrajectory(e,nullptr).value==YR_B_END_SEGMENT,
                                    "N043 within detonation radius");
                                e.data.path.vx=99.;
                                Verify(!Battle::DecideTrajectory(e,nullptr).value,"N043 deflection yields");
                            };
                            straight(false);
                            actor.FirepowerBias=1.;
                            parent.DamageMultiplier=384;
                            auto impact=Battle::Native(YR_B_ORDNANCE,0,&owner,&actor);
                            impact.kind=YR_B_IMPACT;
                            impact.instance=parent.Fetch_ID();
                            impact.type_index=originShot.Fetch_ID();
                            auto correct=[&] {
                                const auto reply=Battle::Decide(impact);
                                return reply.count==1 && reply.actions && reply.actions->action==YR_B_SPAWN_SHOT &&
                                    reply.actions->damage==26 && reply.actions->target.id==actor.Fetch_ID();
                            };
                            Verify(correct(),"N051 official birth factor independent of 384 and later bias");
                            Verify(Modules::Capture(airborne) && Modules::Preflight(airborne,true),"N051 airborne snapshot");
                            EndRules();
                            N::Engine::Retire();
                            N::Engine::Transition resume(N::Phase::Loading);
                            Verify(resume.Begin(GAME_NORMAL) && References::created,"N051 load phase with tracking");
                            // The fixture retains the native vector slot. Mirror AbstractClass::Load
                            // after stream identity is in place, before restoring module references.
                            References::created(parent,RTTI_BULLET,true);
                            // As in the scenario loader, complete rule binding before
                            // restoring the module's persistent state.
                            Verify(BeginRules(view),"N051 bind during load");
                            ConfigureRuleType(view,model);
                            ConfigureRuleType(view,grinder);
                            FinalizeRules(view);
                            Verify(Modules::Restore(airborne,true),"N051 airborne module restore");
                            if (std::getenv("YR_P6_RECONFIGURE")) {
                                Verify(BeginRules(view),"N051 reconfigure after restore");
                                ConfigureRuleType(view,model);
                                ConfigureRuleType(view,grinder);
                                FinalizeRules(view);
                            }
                            resume.Commit();
                            impact=Battle::Native(YR_B_ORDNANCE,0,&owner,&actor);
                            impact.kind=YR_B_IMPACT;
                            impact.instance=parent.Fetch_ID();
                            impact.type_index=originShot.Fetch_ID();
                            Verify(correct(),"N051 rebound launch factor");
                            straight(true);
                            Verify(Modules::Capture(airborne),"N051 new generation before retirement");
                            Map.Remove(&parent);
                            parent.IsInLimbo=true;
                        }
                        Verify(Modules::Capture(clean) && clean!=airborne,"N051 native retirement changes module state");
                        actor.FirepowerBias=bias;
                        Map.Array[slot]=old;
                        Map.PlayRect=rect;
                        landing.CellID=oldCell;
                    }
                }
                Verify(Battle::Enabled(YR_B_LAYER_INDEX) && Battle::Enabled(YR_B_TARGET_WRITE),
                    "N160 formal subscriptions");
                Verify(ApplyPhobosEffect(emitter,"P6_AURA",100,&emitter),"N160 registered source");
                advance();
                Verify(!marked.TarCom && ApplyPhobosEffect(marked,"P6_SIGN",100,&marked),
                    "X060 unmarked ignored, mark committed");
                advance();
                advance();
                Verify(marked.TarCom==&emitter && marked.CurrentMission==MISSION_ATTACK,
                    "X060 formal after_logic writes native attack");
                std::vector<uint8_t> snapshot;
                Verify(Modules::Capture(snapshot) && Modules::Preflight(snapshot,true),"N160 active snapshot");
                if (!k) {
                    EndRules();
                    N::Engine::Retire();
                    N::Engine::Transition restore(N::Phase::Loading);
                    Verify(restore.Begin(GAME_NORMAL) && BeginRules(view),"N160 load with current rules");
                    ConfigureRuleType(view,model);
                    ConfigureRuleType(view,grinder);
                    FinalizeRules(view);
                    Verify(Modules::Restore(snapshot,true),"N160 module state restored");
                    if (std::getenv("YR_P6_RECONFIGURE")) {
                        Verify(BeginRules(view),"N160 reconfigure after restore");
                        ConfigureRuleType(view,model);
                        ConfigureRuleType(view,grinder);
                        FinalizeRules(view);
                    }
                    restore.Commit();
                    // Removing before the first tick cannot re-acquire control.
                    // Only the restored reverse link can release this target.
                    Verify(marked.TarCom==&emitter && RemovePhobosEffect(emitter,"P6_AURA"),
                        "N160 remove before first restored tick");
                    advance();
                    Verify(!marked.TarCom,"N160 restored ownership releases native target");
                    Verify(ApplyPhobosEffect(emitter,"P6_AURA",100,&emitter),"N160 fresh source after restore");
                    advance();
                    advance();
                    Verify(marked.TarCom==&emitter,"N160 reacquire before transfer");
                }
                Verify(CommandTransfer(emitter,other)==1,"N160 move committed");
                advance();
                advance();
                Verify(marked.TarCom==&other,"N160 release old and attack successor");
                Verify(RemovePhobosEffect(other,"P6_AURA"),"N160 withdraw source");
                advance();
                Verify(!marked.TarCom && RemovePhobosEffect(marked,"P6_SIGN"),"N160 release native target");
                Verify(tauntRng==Scen->RandomNumber.Diagnostic_State_Hash(),"N160 no random draws");
                grinder.MaxStrength=hp;
                Frame=savedFrame;
            }
            if (p && !orphan && std::getenv("YR_P6_HIDE")) {
                auto ev=Battle::Native(YR_B_MARKER,0,&owner,&actor);
                const YR_BRenderV1 canvas{sizeof(canvas)};
                Verify(!Battle::Marker::Dispatch(ev,canvas,YR_B_MARKER_BEFORE),"U003 hidden marker keeps native mask");
                ev.data.marker.flags=YR_B_MARKER_NATIVE;
                Verify(Battle::Marker::Dispatch(ev,canvas,YR_B_MARKER_BEFORE)==7 &&
                    !Battle::Marker::Dispatch(ev,canvas,YR_B_MARKER_AFTER),"U003 actual native bar, board and pips");
            }
            if (p && !orphan && std::getenv("YR_P6_SCALE")) {
                const int startFrame=Frame;
                const bool voxel=model.IsVoxel;
                model.IsVoxel=true;
                auto scale=[&] { return Battle::Picture(YR_B_VOXEL,&actor,3,1000).scale; };
                Verify(scale()==1000 && ApplyPhobosEffect(actor,"P6_STACK",20,&actor),"X062 real layer attached");
                Frame+=4;
                Verify(scale()==500 && Battle::Picture(YR_B_SHADOW,&actor,3,1000).scale==500,
                    "X062 committed layer applies to body and shadow");
                Verify(RemovePhobosEffect(actor,"P6_STACK"),"X062 remove committed layer");
                Frame+=4;
                Verify(scale()==1000,"X062 remove returns to base");
                Battle::TargetTiming(YR_B_AT_DETONATION,actor,nullptr,nullptr,shrink,0,0,{});
                Frame+=4;
                Verify(scale()==500,"X064 real zero damage detonation");
                Frame+=20;
                Verify(scale()==1000,"X064 hold and transition expired");
                Modules::CargoRetired(actor.Fetch_ID());
                Frame=startFrame;
                model.IsVoxel=voxel;
            }
            if (p && std::getenv("YR_P6_AIR")) {
                Verify(Battle::Special::Color(actor,5,-1,nullptr)==0x070b0f &&
                    Battle::Special::Color(actor,YR_B_AIR_TARGET_TINT,2,nullptr)==13,"F093 marker source RGB and tint");
                ConfigureRuleType(view,alt);
                auto air=Battle::Native(YR_B_AIR_DRAW,0,&owner);
                air.kind=YR_B_AIR_POD_IMAGE;
                air.actor.kind=YR_TECHNO_INFANTRY;
                air.type_index=alt.Fetch_Heap_ID();
                air.data.scene.type_name=alt.Name();
                const auto picture=Battle::Decide(air);
                Verify(picture.value==1 && picture.shape_file && !_stricmp(picture.shape_file,"P6_DROP.shp"),
                    "F118 file reply before fallback");
                const bool c4=grinder.CanC4;
                site.IsActive=true;
                site.IsInLimbo=false;
                grinder.CanC4=true;
                const int facts=Battle::AirTargetFlags(&site);
                Verify((facts&YR_B_TARGET_BUILDING_FACTS) && (facts&YR_B_TARGET_CAN_C4) &&
                    bool(facts&YR_B_TARGET_STRANGE)==site.IsStrange(),"F094 building facts");
                site.IsInLimbo=true;
                grinder.CanC4=c4;
                Verify(!Battle::AirTargetFlags(&site),"F094 unavailable building");
            }
            if (p && std::getenv("YR_P6_DROP")) {
                auto chute=Battle::Native(YR_B_CHUTE,-1);
                Verify(chute.owner.generation && chute.owner.id==-1,"N036 ownerless generation");
                std::printf("N036 type ID=%d ordinal=%d\n",bomb.Fetch_ID(),BulletTypes.ID(&bomb));
                chute.kind=YR_B_PROJECTILE;
                chute.type_index=bomb.Fetch_ID();
                Verify(Battle::Reduce(chute,YR_B_CHUTE_NO_ART,-1)==YR_B_CHUTE_NO_ART,"N036 explicit no art");
                Verify(Battle::Special::ProjectileFall(61,chute.type_index,-2,-3,-4,-8,false)==-5 &&
                    Battle::Special::ProjectileFall(61,chute.type_index,-6,-4,-4,-8,true)==-7,
                    "N036 configured speed and cap");
                Verify(Battle::Special::Landing(actor,MISSION_NONE)==(owner.IsHuman ? MissionType(11) : MISSION_GUARD),
                    "F101 vehicle mission");
            }
            if (p) {
                Verify(B3::Manifest([&](auto src) {
                    YR_PartsPlanV1 h{};
                    YR_PartPlanV1 part{};
                    return src.overrideOnly && src.Read(YR_PLAN_PARTS,view,"P6_MATRIX",h) && h.count==3 &&
                        src.Read(YR_PLAN_PART,view,"P6_MATRIX",part,2) && !std::strcmp(part.type,"GUN") &&
                        part.forward==12 && part.left==-6 && part.height==34;
                }),"N002 attachment batch uses a single provider");
                const bool control=owner.IsPlayerControl,voice=AllowVoice;
                owner.IsPlayerControl=AllowVoice=true;
                actor.QueuedVoiceIndex=UINT_MAX;
                Verify(Battle::LocalUI::ShowRoutes(true,false) && !Battle::LocalUI::ShowRoutes(false,false) &&
                    !Battle::LocalUI::ShowRoutes(true,true),"D151 offline-only before primary sidebar");
                Battle::ModeSelection modes;
                modes.Add(&actor);
                Verify(!modes.Accept(&modeB),"F153 distinct modes excluded");
                modes.Add(&modeB);
                Verify(modes.Accept(&third),"F153 union of selected modes");
                third.CurrentWeaponNumber=3;
                Verify(!modes.Accept(&third),"F153 reject outside union");
                third.CurrentWeaponNumber=2;
                landing.Land=LAND_BEACH;
                landing.IsUnderBridge=false;
                Verify(Battle::LandingDamage(actor,90,&landing,false)==45 &&
                    Battle::LandingDamage(actor,90,&landing,true)==90 &&
                    Battle::LandingDamage(actor,90,nullptr,false)==90,"F106 beach and native exclusions");
                landing.IsUnderBridge=true;
                Verify(Battle::LandingDamage(actor,90,&landing,false)==25,"F106 bridge is land");
                grinder.Grinding=false;
                Verify(!Battle::Voice(YR_B_GRINDER_VOICE,&actor,&site),"F119 ordinary building preserves voice");
                grinder.Grinding=true;
                Verify(!Battle::Voice(YR_B_GRINDER_VOICE,&actor,nullptr) && actor.QueuedVoiceIndex==UINT_MAX,
                    "F119 missing destination leaves queue untouched");
                Verify(Battle::Voice(YR_B_GRINDER_VOICE,&actor,&site) &&
                    actor.QueuedVoiceIndex==(muteGrinder && changed ? UINT_MAX : 0u) &&
                    !Battle::InVoice() && !Battle::LocalProvider(),
                    muteGrinder && changed ? "F119 muted grinder clears queued voice" :
                    "F119 real voice names resolve only in voice callback");
                if (std::getenv("YR_P6_GRIND_COMMAND")) {
                    // No hardware events. Only this fixture owns the initially empty queue.
                    Verify(!OutList.Count && PlayerPtr==&owner,"F119 isolated command queue");
                    KeyboardClass idle;
                    auto* previous=Keyboard;
                    Keyboard=&idle;
                    const auto playing=actor.PlayingVoiceIndex;
                    auto enqueue=[&](AbstractClass* target,AbstractClass* destination) {
                        if (!actor.Player_Assign_Mission(MISSION_EATEN,target,destination,nullptr) ||
                            OutList.Count!=1) return false;
                        const auto& event=OutList.First();
                        const auto& data=event.Data.MegaMission;
                        const bool ok=event.Type==EventClass::MEGAMISSION && event.ID==owner.HeapID &&
                            data.Mission==MISSION_EATEN && data.Whom.As_Techno()==&actor &&
                            data.Target.As_Abstract()==target && data.Destination.As_Abstract()==destination;
                        return !OutList.Next() && ok;
                    };
                    actor.QueuedVoiceIndex=UINT_MAX;
                    grinder.Grinding=false;
                    Verify(enqueue(nullptr,&site) && actor.QueuedVoiceIndex==UINT_MAX,
                        "F119 ordinary site command uses native response");
                    grinder.Grinding=true;
                    actor.QueueVoice(0);
                    Verify(enqueue(nullptr,nullptr) && !actor.QueuedVoiceIndex,
                        "F119 null command leaves prior queued voice");
                    AllowVoice=false;
                    Verify(enqueue(nullptr,&site) && !actor.QueuedVoiceIndex,
                        "F119 global voice gate keeps prior queue and mission");
                    AllowVoice=true;
                    const auto expected=muteGrinder && changed ? UINT_MAX : 0u;
                    auto submit=[&](AbstractClass* target,AbstractClass* dest,const char* path) {
                        actor.QueuedVoiceIndex=UINT_MAX;
                        if (expected==UINT_MAX) actor.QueueVoice(0);
                        const auto before=actor.QueuedVoiceIndex;
                        const bool queued=enqueue(target,dest);
                        const bool ok=queued && actor.QueuedVoiceIndex==expected &&
                            actor.PlayingVoiceIndex==playing && !Battle::InVoice() && !Battle::LocalProvider();
                        std::printf("%s F119 path=%s mission=%d prior=%u next=%u expected=%u\n",
                            ok ? "PASS" : "FAIL",path,int(queued),before,actor.QueuedVoiceIndex,expected);
                        if (!ok) voiceCommandsOk=false;
                    };
                    submit(nullptr,&site,"destination");
                    submit(&site,nullptr,"target");
                    Keyboard=previous;
                    Verify(!OutList.Count,"F119 only test commands consumed");
                }
                actor.QueuedVoiceIndex=UINT_MAX;
                owner.IsPlayerControl=control;
                AllowVoice=voice;
                YR_HullPlanV1 hull{};
                YR_DrivePlanV1 drive{};
                Verify(B3::Bind(YR_PLAN_HULL,view,"P6_MATRIX",hull) && hull.enabled &&
                    hull.length*hull.width==15 && hull.arc==90 &&
                    B3::Bind(YR_PLAN_DRIVE,view,"P6_MATRIX",drive) && drive.minimum==832,
                    "Phobos hull and drive binding without dependency on primary table");
                Verify(B3::Choice(YR_DECIDE_AIM,"P6_MATRIX",1,Frame,0,0,1,8192,90)==1 &&
                    B3::Choice(YR_DECIDE_AIM,"P6_MATRIX",1,Frame,1,0,1,8193,90)==0,
                    "Phobos fire arc inclusive boundary");
            }
            if (k) {
                const auto* dispatch=Policies::Tail<YR_DispatchQueueV1>(YR_DISPATCH_SERVICE);
                YR_PlanItemV1 items[2]={{0,1,2,3,4,5.,"A"},{1,1,2,3,5,5.,"B"}};
                int32_t index=-1;
                auto unnamed=items[0];
                unnamed.name=nullptr;
                YR_PlanItemV1 invalid[2]={unnamed,items[1]};
                Verify(dispatch && dispatch->priority && !dispatch->priority(invalid,2,&index),
                    "K5.1 missing product name refused");
                Verify(dispatch && dispatch->priority && dispatch->priority(items,2,&index)==1 && index==0 &&
                    B2::Choose(YR_B2_LINE_RETRY,0,1,1,0,99,1,3600)==15,"K5.1 real queue and retry");
                const auto* weapon=WeaponPolicy::Service();
                const auto* step=Policies::Tail<YR_ObservationStepV1>(YR_OBSERVATION_POLICY_SERVICE);
                Verify(weapon && weapon->warhead && step && step->lift_step,"K8.14 official lift step");
                weapon->warhead(&view,"P6_WARHEAD");
                int height=0,pulse=0;
                uint32_t phase=0;
                Verify(step->lift_step("P6_WARHEAD",1,0,0,1,333,0,&height,&phase,&pulse)==1 &&
                    phase==845 && step->lift_step("P6_WARHEAD",3,0,0,1,phase,1,&height,&phase,&pulse)==1 &&
                    pulse==1,"K8.14 previous phase and final pulse");
                auto draw=[&](int rank){return B3::Choice(YR_DECIDE_DRAW,"P6_MATRIX",1,Frame,-1,-1,1,0,2,0,rank,0.5);};
                Verify(draw(0)==-1 && draw(1)==0 && draw(2)==1,"K7.5 same ticket, unknown/normal/elite weights");
                if (std::getenv("YR_P6_MARKER")) {
                    YR_TransferPlanV1 marker{};
                    Verify(B3::Bind(YR_PLAN_SQUAD_MARKER,view,"P6_MATRIX",marker) &&
                        !_stricmp(marker.animation,"P6_HEAD") && !*marker.sound,"K7.1 provider marker");
                    YR_DeployStyleV1 local{},global{};
                    Verify(B2::OverridePreview(view,"P6_MATRIX",local) && !_stricmp(local.animation,"P6_BAD") &&
                        B2::OverridePreview(view,"",global) && !_stricmp(global.animation,"P6_GLOBAL"),
                        "K4.2 provider global preview");
                }
                YR_DeployStyleV1 style{};
                Verify(B2::OverridePreview(view,"P6_MATRIX",style) && !_stricmp(style.shape,"test.shp") &&
                    B2::Choose(YR_B2_MANUAL_SAVE,1,0,0,0,0,0,3)==3 &&
                    B2::Choose(YR_B2_MANUAL_SAVE,1,0,1,0,0,0,3)==1 &&
                    B2::Choose(YR_B2_COUNT_GATE,1,0,0,1,1)==0 &&
                    B2::Choose(YR_B2_PREFER_NODE,1,0,0,0,0)==1,
                    "K4.2 K5.2 K5.4 K12.2 official preview, count, node and save");
            }
            if (!orphan && k && !changed) {
                int ticks=-1;
                const auto* world=B2::WorldOverride();
                if (std::getenv("YR_P6_R7")) {
                    const auto* policy=Counters::Policy();
                    const auto* slots=policy && policy->struct_size>=sizeof(*policy) && policy->slots ?
                        policy->slots() : nullptr;
                    Verify(slots && slots->struct_size>=sizeof(YR_ThresholdPolicyV1) &&
                        !Counters::Reached(*slots,.94999,1.,false) && Counters::Reached(*slots,.95,1.,false) &&
                        Counters::Reached(*slots,.99989,1.00009,true) &&
                        !Counters::Reached(*slots,.99995,1.00011,true),"K10.14 official rounded thresholds");
                    auto candidate=[&](int wp,int wanted) {
                        int value=-2;
                        return world && world->choose && world->choose(YR_B2_LIFT_MEMBER,1,2,3,wp,&value)==1 &&
                            value==wanted;
                    };
                    Verify(candidate(-1,1) && candidate(0,1) && candidate(128,1) && candidate(129,0),
                        "X089 official provider waypoint boundary");
                    Verify(B2::Choose(YR_B2_LIFT_MEMBER,1,2,3,-1,0)==1 &&
                        B2::Choose(YR_B2_LIFT_MEMBER,1,2,3,128,0)==1 &&
                        B2::Choose(YR_B2_LIFT_MEMBER,1,2,3,129,1)==0 &&
                        B2::Choose(YR_B2_LIFT_MEMBER,1,2,3,-2,0)==0,
                        "X089 host override and decline");
                }
                const int answered=world->choose(YR_B2_EFFECT_RETRY,1,50,1,15,&ticks);
                std::printf("K13.3 raw=%d ticks=%d\n",answered,ticks);
                ticks=-1;
                const bool accepted=B2::OverrideChoice(YR_B2_EFFECT_RETRY,1,50,1,15,0,INT_MAX,ticks);
                std::printf("K13.3 host=%d ticks=%d\n",int(accepted),ticks);
                Verify(answered==1 && accepted && ticks==15,"K13.3 queued effect retry cadence");
                if (!p) Verify(Modules::Capture(savedK) && Modules::Preflight(savedK,true),"capture K module state");
                else {
                    Verify(!Modules::Preflight(savedK,true),"reject foreign module set");
                    if (savedBoth.empty()) Verify(Modules::Capture(savedBoth),"capture combined module state");
                    Verify(Modules::Preflight(savedBoth,true),"accept identical module set");
                    // Optional real saves from the same host version. A stale
                    // module set must not clear or mutate the current session.
                    if (auto* current=_wgetenv(L"YR_P6_MODULE_CURRENT")) {
                        auto read=[](const wchar_t* path,NativeSave::ModuleSnapshot& out) {
                            IStoragePtr storage;
                            return path && *path && SUCCEEDED(StgOpenStorage(path,nullptr,
                                STGM_READ|STGM_SHARE_DENY_WRITE,nullptr,0,&storage)) && out.Read(storage);
                        };
                        NativeSave::ModuleSnapshot compatible,obsolete;
                        std::vector<uint8_t> before,after;
                        Verify(read(current,compatible) && read(_wgetenv(L"YR_P6_MODULE_PREVIOUS"),obsolete) &&
                            Modules::Capture(before) && Modules::Preflight(compatible.bytes,true),
                            "module preflight reads current and prior save streams");
                        std::printf("module stream current=%zu previous=%zu\n",
                            compatible.bytes.size(),obsolete.bytes.size());
                        Verify(!Modules::Preflight(obsolete.bytes,true),
                            "module preflight rejects prior configuration and schema");
                        compatible.bytes.push_back(0);
                        Verify(!Modules::Preflight(compatible.bytes,true),"module preflight rejects trailing byte");
                        compatible.bytes.pop_back();
                        const auto last=compatible.bytes.back();
                        compatible.bytes.pop_back();
                        Verify(!Modules::Preflight(compatible.bytes,true),"module preflight rejects short payload");
                        compatible.bytes.push_back(last);
                        Verify(Modules::Preflight(compatible.bytes,true) && Modules::Capture(after) && before==after,
                            "module preflight rejects without changing live state");
                    }
                }
            }
            Verify(Battle::UnitRule(YR_B_RULE_EXTRA_ARC,actor,nullptr,9,0,32768,1)==(k?2048:9) &&
                Battle::UnitRule(YR_B_RULE_AWARD_RETRY,actor,nullptr,9,0,3600,1,YR_AWARD_EXISTING)==(k?30:9),
                "K8.11 K13.3 production UNIT_RULE listeners");
            if (k) {
                auto* patients=Policies::Tail<YR_PatientPlansV1>(YR_UNIT_POLICY_SERVICE);
                Verify(patients && patients->prefer,"K7.4 prefer available");
                Units::PatientRound slots;
                uint64_t live=(1ull<<63)|(1ull<<4)|1;
                uint32_t chosen[64]{};
                while (live) {
                    const auto slot=Units::PatientRound::PopSlot(live);
                    auto left=slots.Fact(11,1,2,1,0),right=slots.Fact(12,1,2,2,0);
                    chosen[slot]=patients->prefer("P6_MATRIX",0,&right,&left)==1 ? right.id : left.id;
                    slots.Assign(chosen[slot]);
                }
                Units::PatientRound round;
                Verify(chosen[0]==11 && chosen[4]==12 && chosen[63]==11 && !round.Find(11).count,
                    "K7.4 sparse slot order and next-round reset");
                round.Assign(1); round.Assign(1); round.Assign(2);
                auto x=round.Fact(1,1,10,1,0),y=round.Fact(2,9,10,3,4);
                auto prefer=[&]{return patients->prefer("P6_MATRIX",YR_PATROL_LOWEST,&y,&x);};
                Verify(x.workers==2 && y.workers==1 && y.distance_squared==25 && prefer()==1,
                    "K7.4 2:1 distribution before distance");
                x={0,1,0.50000001,1}; y={0,2,0.5,25};
                Verify(prefer()==1,"K7.4 fine health difference");
                x.health=y.health;
                Verify(prefer()==0,"K7.4 squared distance");
                x.distance_squared=y.distance_squared; x.id=UINT_MAX;
                Verify(prefer()==1,"K7.4 unsigned ID");
                y.health=-1;
                Verify(prefer()==-1,"K7.4 invalid fraction declines");
                Verify(B3::Choice(YR_DECIDE_PATROL_DUE,"P6_MATRIX",2,14,0,0,1,0,1)==1 &&
                    B3::Choice(YR_DECIDE_PATROL_DUE,"P6_MATRIX",7,14,0,0,1,1,1)==1 &&
                    B3::Choice(YR_DECIDE_PATROL_DUE,"P6_MATRIX",7,15,1,0,1,1,1)==0,
                    "K7.4 members agree on hive tick");
            }
            if (p && !k) {
                Verify(Modules::CountryCrew("TESTHOUSE",owner.Fetch_ID(),-1)==alt.Fetch_Heap_ID() &&
                    Modules::CountryCrew("UNKNOWN",owner.Fetch_ID(),-1)==-1,"F076 catalog and missing country");
                Verify(Modules::cargoWatchActive,"N072 opted-in carrier");
                alt.Soylent=37;
                alt.Cost=100;
                alt.Size=1;
                passenger->Class=&alt;passenger->House=&owner;
                passenger->Strength=30;
                passenger->IsActive=passenger->IsInLimbo=passenger->IsInTransport=true;
                passenger->Transporter=&actor;passenger->losses=&losses;
                model.Gunner=false;
                actor.Cargo.Attach(passenger);
                const int credits=owner.Credits;
                auto step=[&]{
                    ++Frame;
                    N::Engine::SimulationBatch batch;
                    Modules::Tick();
                    Modules::CargoTick(actor);
                    Verify(!losses && actor.Cargo.How_Many()==1,"N072 read-only before after_logic");
                    Modules::AfterLogic();
                };
                step();
                std::vector<uint8_t> timers,paused,retired;
                // Other listeners advance their own clocks even in limbo. Check
                // the actual cargo deadline across a pause longer than Rate.
                Verify(Modules::Capture(timers) && !timers.empty(),"N072 module snapshot");
                actor.IsInLimbo=true;
                step();step();step();
                actor.IsInLimbo=false;
                Verify(!losses && actor.Cargo.How_Many()==1 && owner.Credits==credits &&
                    Modules::Capture(paused) && Modules::Preflight(paused,true) &&
                    timers.size()==paused.size(),"N072 pause in limbo");
                Modules::CargoRetired(actor.Fetch_ID());
                Verify(Modules::Capture(retired) && retired!=paused,"N072 conversion retires timer");
                EndRules();
                N::Engine::Retire();
                N::Engine::Transition restore(N::Phase::Loading);
                Verify(restore.Begin(GAME_NORMAL) && Modules::Restore(paused,true),"N072 restore active timer by ID");
                restore.Commit();
                Verify(BeginRules(view),"N072 rebind after restore");
                ConfigureRuleType(view,model);
                step();
                Verify(!losses && actor.Cargo.How_Many()==1 && owner.Credits==credits,
                    "N072 one active tick left after restore");
                step();
                std::printf("N072 credits_delta=%d losses=%d\n",owner.Credits-credits,losses);
                Verify(losses==1 && !actor.Cargo.How_Many() && owner.Credits>credits,
                    "N072 delayed native settlement once");
                model.Gunner=true;
                Modules::CargoTick(actor);
                Frame=tick+50;
            }
            if (k && !p) {
                if (std::getenv("YR_P6_CORE")) CheckCoreBindings(rules);
                using namespace UpgradeWork;
                auto configure=[&](bool reverse) {
                    UpgradeWork::Clear();
                    ConfigureRuleType(view,grinder);
                    ConfigureRuleType(view,reverse ? part2 : part);
                    ConfigureRuleType(view,reverse ? part : part2);
                    UpgradeWork::Finalize();
                };
                configure(false);
                const bool human=owner.IsHuman,control=owner.IsPlayerControl;
                owner.IsHuman=owner.IsPlayerControl=false;
                site.IsOn=site.IsPoweredOn=site.IsActive=true;
                site.IsInLimbo=false;
                site.Strength=100;
                site.Upgrades[0]=&part2;
                site.PluginOrder=fresh;
                UpgradeWork::Tick(site);
                Verify(site.PluginOrder.batch==2 && site.PluginOrder.delay==90,
                    "K5.3 native catalog finalization and tick");
                IStream* stream=nullptr;
                Verify(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) &&
                    SaveBatch(site,stream)==S_OK,"K5.3 save sampled batch");
                uint64_t bits{};
                LARGE_INTEGER offset{};
                offset.QuadPart=12;
                Verify(SUCCEEDED(stream->Seek(offset,STREAM_SEEK_SET,nullptr)) &&
                    stream->Read(&bits,sizeof(bits),nullptr)==S_OK && bits==2,"K5.3 bound weights use catalog order");
                auto reload=[&] {
                    Forget(site);
                    return stream->Seek({},STREAM_SEEK_SET,nullptr)==S_OK && LoadBatch(site,stream)==S_OK;
                };
                Verify(reload(),"K5.3 restore pending before configuration");
                configure(false);
                Verify(RestoreBatches(),"K5.3 restored owner and catalog");
                Verify(reload(),"K5.3 re-read same stream");
                configure(true);
                Verify(!RestoreBatches() && FAILED(SaveBatch(site,stream)),"K5.3 reject changed order, clear state");
                Cancel(site,false);
                Verify(!site.PluginOrder.batch,"K5.3 cancellation resets sample");
                site.Upgrades[0]=nullptr;
                site.IsInLimbo=true;
                owner.IsHuman=human;owner.IsPlayerControl=control;
                stream->Release();
            }
            FinalizeRules(view);
            // The primary launch must suppress only its own projectile. A
            // nested fragment can still start one complete ribbon set.
            auto& lasers=LaserDrawClass::LaserDraws;
            const int baseline=lasers.Count();
            {
                BulletClass primary,child;
                primary.WeaponType=child.WeaponType=&arcShot;
                const Coord muzzle(2048,3072,420),destination(3840,2560,0);
                primary.SourceCoords=child.SourceCoords=muzzle;
                {
                    const Beams::DirectShot direct(&primary);
                    Beams::SecondaryArc(primary,destination);
                    {
                        const Beams::DirectShot nested(&child);
                        Beams::SecondaryArc(child,destination);
                    }
                    Beams::SecondaryArc(primary,destination);
                    Verify(lasers.Count()==baseline,"K8.7 no duplicate primary or nested arc");
                    Beams::SecondaryArc(child,destination);
                }
                Verify(lasers.Count()==baseline+int(k),"K8.7 one child timer only with provider");
                if (lasers.Count()>baseline) {
                    auto* beam=lasers[baseline];
                    auto* arc=Beams::Arc(beam);
                    Verify(arc && arc->segments==96 && arc->settings.ribbons==3 &&
                        beam->Start==muzzle && beam->End==destination && beam->ZAdjust==-9 &&
                        beam->Duration==13 && arc->Prepare(),"K8.7 bound weapon and child endpoints");
                    beam->Set_Stage(beam->Duration);
                    beam->AI();
                    Verify(lasers.Count()==baseline,"K8.7 native timer retires the entire shot");
                }
                Beams::SecondaryArc(primary,muzzle);
                Verify(lasers.Count()==baseline,"K8.7 skip zero length");
                Beams::SecondaryArc(primary,destination);
                Verify(lasers.Count()==baseline+int(k),"K8.7 independent shot after primary scope");
            }
            EndRules();
            if (lasers.Count()>baseline) {
                auto* beam=lasers[baseline];
                Verify(!Beams::Arc(beam) && beam->Duration==0,"K8.7 reset drops cached geometry");
                beam->AI();
            }
            Verify(lasers.Count()==baseline,"K8.7 reset leaves no stale timer");
            N::Engine::Retire();
            if (!orphan && k && p && !changed) {
                N::Engine::Transition load(N::Phase::Loading);
                Verify(load.Begin(GAME_NORMAL) && Modules::Restore(savedBoth,true),"restore same module set");
                if (p && std::getenv("YR_P6_ARMOR")) CheckShieldBinding();
                load.Commit();
                N::Engine::Retire();
            }
            Verify(!B3::UnitOverride(false) && !B2::WorldOverride(),"official rules end revokes both overrides");
        }
        if (p) CheckOfficialPlots();
        if (k) CheckUpgradeQueue();
        module.Stop();
        if (reserveCase) Verify(!Modules::reserveDockActive && !Modules::ReserveDockEnabled(reserveCase->type),
            "X149 disconnect clears reservations policy");
        if (quick) Verify(!Modules::quickUnloadActive && !Modules::QuickRule(quick->type).receipt,
            "X017 disconnect clears quote and receipt");
        if (weedCase) Verify(Battle::AllowCharge(weedCase->power),
            "F028 disconnect removes weed charge constraint");
        if (resources) Verify(resources->colors(0xaaaa82) && !Battle::OreRamp(&resources->ore,1),
            "F147 F148 native fallback after disconnect");
        Verify(!Modules::cargoWatchActive && !Battle::LocalUI::ShowRoutes(true,false) &&
            !Battle::SimulationManifest() && Battle::TypeMatch(&actor,&modeB),
            "UNIT_RULE and F153 unsubscribed after disconnect");
        Verify(!FactoryOverlay::HasExtras() && !FactoryOverlay::Extra(actor,bars) &&
            !module.FindService("Kaleidoscope.HUD",1,1) && !module.FindService("Phobos.SelectedDisplay",1,1) &&
            !GetModuleHandleW(ph) && !GetModuleHandleW(ka),"unload invalidates both service sets");
        if (checkMining) {
            bool applied=true;
            double lo=123.,hi=123.;
            Modules::Rates(quick->truck,YR_RATE_DUMP,lo,hi);
            Verify(!RuleViews::Type(&quick->type) && RuleViews::DumpAmount(&quick->type,4.f)==4.f &&
                Modules::Parameter(quick->truck,YR_PARAM_HARVEST_RATE,17,0,INT_MAX/3,&applied)==17 &&
                !applied && lo==123. && hi==123. && !Modules::QuickRule(quick->type).receipt,
                "F152 F154 F155 X017 native defaults after disconnect");
        }
        FactoryOverlay::Configure(nullptr);
        std::printf("PASS official primary=%s secondary=%s\n",
            first==ka?"K":first==ph?"P":"-",second==ka?"K":second==ph?"P":"-");
    };
    cycle(L"",L"");
    cycle(ka,L"");
    cycle(ph,L"");
    cycle(ka,ph);
    cycle(ph,ka);
    if (!orphan) {
        rules.Put_String("P6_MATRIX","SubterraneanSpeed","51");
        cycle(ka,ph,true);
    }
    cycle(L"",L"");
    Verify(rng==Scen->RandomNumber.Diagnostic_State_Hash(),"official matrix simulation RNG unchanged");
    AudioEventCloseDown();
    AudioIDXData::Instance=priorBank;
    bank->Destroy();
    Frame=tick;
    if (!voiceCommandsOk) return false;
    // Finish unloading DLLs before reporting accumulated settlement mismatches.
    if (!quick || !std::getenv("YR_P6_QUICK_STATS")) return true;
    std::printf("%s X017 HRV equals posted amounts once, with saturation and absent fallback\n",
        quick->statsMatch ? "PASS" : "FAIL");
    return quick->statsMatch;
}
}
