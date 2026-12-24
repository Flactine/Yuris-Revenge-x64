// SPDX-License-Identifier: GPL-3.0-or-later
// Offline engine fixture, never shipped as a game executable.
#if defined(AE_SHORT_PEER)
// Build this branch with extension_sample.cpp to exercise a real, truncated
// catalog registration without exposing a callable pointer past its end.
#include "attach_effect.h"
#include <cstdlib>
extern "C" __declspec(dllexport) const YR_ServiceHooksV1* __cdecl YR_Extension_Services(uint32_t version) {
    static const YR_ServiceHooksV1 hooks{sizeof(hooks),1,
        [](void*,const YR_ServicesV1* s)->int32_t {
            if (!s || s->struct_size<sizeof(*s) || s->abi_version!=1 || !s->publish) return 1;
            static const uint32_t full=sizeof(YR_AttachEffectV1);
            static const uint32_t tag=1;
            const char* id=std::getenv("AE_SHORT_K") ? YR_OBSERVATION_LAYERS_SERVICE : YR_ATTACH_EFFECT_SERVICE;
            if (s->publish(s->context,"test.ae.short",1,&tag,sizeof(tag))) return 1;
            return s->publish(s->context,id,1,&full,sizeof(full));
        }};
    return version==1 ? &hooks : nullptr;
}
#else
#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "rules.h"
#include "_rules.h"
#include "scenario.h"
#include "ccini.h"
#include "session.h"
#include "warhead.h"
#include "unit.h"
#include "unittype.h"
#include "game/extensions/attach_effect.h"
#include "game/extensions/attach_runtime.h"
#include "game/extensions/observation_runtime.h"
#include "game/extensions/yrpp_b_api.h"
#include "game/extensions/service_lookup.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/ordered_layers.h"
#include "game/engine_scenario.h"
#include <cstdio>
#include <cstdlib>
#include <memory>
namespace GameExtensions {
int CommandDetachFrom(TechnoClass&,bool,const char* const*,uint32_t,const YR_BLayerFilterV1*) noexcept;
int ReadBattleLayer(const TechnoClass&,int,YR_BLayerV1*) noexcept;
}
namespace G=GameExtensions;
namespace N=YR::Common;
#define CHECK(x) do { if (!(x)) {std::printf("FAIL %d %s\n",__LINE__,#x);std::_Exit(1);} } while(0)
struct Actor final: UnitClass {
    Actor(UnitTypeClass& type,HouseClass& owner) {
        Class=&type; House=&owner; IsActive=true; Strength=100; IsInLimbo=false;
    }
    ~Actor() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
};
int wmain(int argc,wchar_t** argv) {
    CHECK(argc==2);
    std::setvbuf(stdout,nullptr,_IONBF,0);
    const bool k=wcschr(argv[1],L'k')!=nullptr,p=wcschr(argv[1],L'p')!=nullptr;
    struct World { RulesClass rules; ScenarioClass scenario; };
    auto world=std::make_unique<World>();
    Rule=&world->rules; Scen=&world->scenario;
    Rule->VeteranCap=2;
    Rule->VeteranRatio=1;
    Session.Type=GAME_NORMAL;
    HouseTypeClass country("TESTSIDE");
    struct Owner { HouseClass value; explicit Owner(HouseTypeClass& t):value(&t) {} };
    auto house=std::make_unique<Owner>(country);
    auto& player=house->value;
    PlayerPtr=&player;
    auto& module=G::GameModule();
    module.Load_Configured();
    if (wcschr(argv[1],L's')) {
        CHECK(module.FindService("test.ae.short",1,4));
        CHECK(module.FindService(k ? YR_ATTACH_EFFECT_SERVICE : YR_OBSERVATION_LAYERS_SERVICE,1,4));
    }
    CHECK(bool(module.FindService(YR_OBSERVATION_LAYERS_SERVICE,1,sizeof(YR_ObservationLayersV1)))==k);
    CHECK(bool(module.FindService(YR_ATTACH_EFFECT_SERVICE,1,sizeof(YR_AttachEffectV1)))==p);
    CHECK(!module.FindService(YR_OBSERVATION_LAYERS_SERVICE,1,sizeof(YR_ObservationLayersV1)+1));
    CHECK(!module.FindService(YR_OBSERVATION_LAYERS_SERVICE,2,1));
    N::Engine::Transition start(N::Phase::Initializing);
    CHECK(start.Begin(GAME_NORMAL)); start.Commit();
    CCINIClass ini;
    RuleINI=&ini;
    const auto put=[&](const char* s,const char* key,const char* v){CHECK(ini.Put_String(s,key,v));};
    put("AETypes","1","Mixed");
    put("AETypes","2","Cold");
    put("AETypes","3","Fast");
    put("AETypes","4","Stack");
    put("AETypes","5","Slow");
    put("AETypes","6","Dodge");
    put("AETypes","7","Power");
    put("Dodge","Evasion","yes");
    put("Dodge","Evasion.TriggeredTimes","1");
    put("Dodge","SpeedMultiplier","2");
    put("Power","Freeze.Enable","yes");
    put("Power","SpeedMultiplier","2");
    put("Power","Powered","yes");
    put("RIDER","Passenger.AE.AttachTypes","Stack");
    put("RIDER","Passenger.GrantKEffects","Stack");
    put("AE_HIT","AE.AttachTypes","Stack");
    put("AE_HIT","Observation.Attach","Stack");
    put("Mixed","Freeze.Enable","yes");
    put("Mixed","SpeedMultiplier","150%");
    put("Mixed","Experience.Grant","25%");
    put("Mixed","Duration","10");
    put("Mixed","AllowTransfer","yes");
    put("Cold","Freeze.Enable","yes");
    put("Fast","SpeedMultiplier","2");
    put("Stack","Cumulative","yes");
    put("Stack","Cumulative.MaxCount","2");
    put("Stack","SpeedMultiplier","2");
    put("Stack","Freeze.Enable","yes");
    put("Stack","Groups","Team");
    put("Slow","Delay.Init","3");
    put("Slow","Duration","4");
    put("Slow","SpeedMultiplier","0.5");
    put("Slow","Freeze.Enable","yes");
    put("ObservationTypes","1","Legacy");
    put("AttachEffectTypes","1","Legacy");
    put("Legacy","Duration","15");
    put("Legacy","Freeze.Enable","yes");
    put("Legacy","SpeedMultiplier","2");
    put("MIXUNIT","AE.AttachTypes","Cold,Fast,Mixed");
    put("MIXUNIT","AttachEffect.AttachTypes","Fast");
    put("MIXUNIT","AE.DurationOverrides","3,5,8");
    G::ConfigView config(nullptr,nullptr);
    UnitTypeClass type("BASEUNIT"),seed("MIXUNIT"),rider("RIDER");
    WarheadTypeClass wh("AE_HIT"),blank("AE_PLAIN");
    wh.AffectsOwner=blank.AffectsOwner=1;
    wh.AffectsAllies=blank.AffectsAllies=true;
    wh.AllowZeroDamage=blank.AllowZeroDamage=false;
    type.IsTrainable=seed.IsTrainable=true;
    type.Cost=seed.Cost=100;
    type.MaxStrength=seed.MaxStrength=100;
    CHECK(G::BeginRules(config));
    G::ConfigureRuleType(config,type);
    G::ConfigureRuleType(config,seed);
    G::ConfigureRuleType(config,rider);
    G::FinalizeRules(config);
    CHECK(G::UnifiedEffect("mixed") && !G::UnifiedEffect("Legacy"));
    CHECK(G::CanGrantEffect("Mixed",0) && !G::CanGrantEffect("Unknown",0));
    Frame=10;
    {
        Actor seeded(seed,player);
        G::SeedScenarioObservations();
        CHECK(G::ActivePhobosTypes(seeded)==3);
        CHECK(G::ObservationFrozen(seeded)==k && G::PhobosSpeed(seeded)==(p ? 3. : 1.));
        Frame+=5;
        G::PauseForObservation(seeded);
        CHECK(G::ActivePhobosTypes(seeded)==1 && G::ObservationFrozen(seeded)==k);
        Frame+=3;
        G::PauseForObservation(seeded);
        CHECK(!G::ActivePhobosTypes(seeded) && !G::ObservationFrozen(seeded));
    }
    std::puts("mixed list, override precedence, independent expiry OK");
    {
        Actor a(type,player),b(type,player),c(type,player);
        CHECK(G::ApplyObservation(a,"Legacy")==k);
        CHECK(G::ObservationFrozen(a)==k && G::PhobosSpeed(a)==1.);
        CHECK(G::RemoveObservation(a,"Legacy")==k);
        CHECK(G::ApplyPhobosEffect(a,"Legacy")==p && !G::ObservationFrozen(a));
        CHECK(G::RemovePhobosEffect(a,"Legacy")==p);
        CHECK(!G::ApplyObservation(a,"unknown"));
        CHECK(G::ApplyPhobosEffect(a,"Power"));
        a.Deactivated=true;
        CHECK(!G::ObservationFrozen(a));
        G::PauseForObservation(a);
        CHECK(!G::ObservationFrozen(a) && G::PhobosSpeed(a)==1. && !G::ActivePhobosTypes(a));
        a.Deactivated=false;
        G::PauseForObservation(a);
        CHECK(G::ObservationFrozen(a)==k && G::PhobosSpeed(a)==(p ? 2. : 1.));
        CHECK(G::RemoveObservation(a,"Power"));
        {
            Actor passenger(rider,player);
            passenger.IsInLimbo=true;
            a.Cargo.Attach(&passenger);
            G::ObservationPassengers(a);
            G::ObservationPassengers(a);
            YR_BLayerV1 l{sizeof(l)};
            CHECK(G::ReadBattleLayer(a,0,&l) && l.count==1 && l.invoker_id==passenger.Fetch_ID());
            CHECK(G::ObservationFrozen(a)==k && G::PhobosSpeed(a)==(p ? 2. : 1.));
            CHECK(a.Cargo.Detach_Object()==&passenger);
            G::ObservationPassengers(a);
            CHECK(!G::ActivePhobosTypes(a) && !G::ObservationFrozen(a));
        }
        std::puts("power and passenger lifecycle OK");
        {
            int damage=0;
            a.TechnoClass::Take_Damage(damage,0,&wh,&b);
            YR_BLayerV1 l{sizeof(l)};
            CHECK(G::ReadBattleLayer(a,0,&l) && l.count==1 && l.invoker_id==b.Fetch_ID() &&
                l.origin_id==wh.Fetch_ID() && l.source_kind==YR_B_ORIGIN_WARHEAD);
            CHECK(G::RemovePhobosEffect(a,"Stack"));
            if (k) {
                CHECK(G::ApplyPhobosEffect(a,"Dodge"));
                damage=1;
                a.TechnoClass::Take_Damage(damage,0,&blank,&b);
                CHECK(!damage && !G::ActivePhobosTypes(a) && G::PhobosSpeed(a)==1.);
            }
        }
        std::puts("warhead overlap and spent evasion OK");
        CHECK(G::ApplyObservation(a,"Mixed"));
        CHECK(G::ObservationFrozen(a)==k && G::PhobosSpeed(a)==(p ? 1.5 : 1.));
        const auto xp=a.Veterancy.Experience;
        CHECK(xp==(k ? .25f : 0.f));
        const auto high=G::LayerOrder::Watermark();
        ++Frame;
        CHECK(G::ApplyPhobosEffect(a,"mixed",15,&b));
        CHECK(G::LayerOrder::Watermark()==high && a.Veterancy.Experience==xp);
        YR_BLayerV1 lease{sizeof(lease)};
        CHECK(G::ReadBattleLayer(a,0,&lease) && lease.count==1 && lease.end==Frame+15 && lease.applied);
        CHECK(G::CommandTransfer(a,c)==1);
        G::TransferGiftObservations(a,c);
        CHECK(!G::ObservationFrozen(a) && G::PhobosSpeed(a)==1. && !G::ActivePhobosTypes(a));
        CHECK(G::ObservationFrozen(c)==k && G::PhobosSpeed(c)==(p ? 1.5 : 1.) && c.Veterancy.Experience==0);
        CHECK(G::ActivePhobosTypes(c)==1 && G::HasPhobosEffect(c,"mixed"));
        CHECK(G::LayerOrder::Watermark()==high);
        {
            IStream* stream=nullptr;
            CHECK(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)));
            CHECK(SUCCEEDED(G::Obs::Save(c,stream)));
            CHECK(SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)));
            Actor loaded(type,player),bad(type,player);
            CHECK(SUCCEEDED(G::Obs::Load(loaded,stream)));
            G::PauseForObservation(loaded);
            CHECK(G::ObservationFrozen(loaded)==k && G::ActivePhobosTypes(loaded)==1);
            CHECK(G::PhobosSpeed(loaded)==(p ? 1.5 : 1.) && loaded.Veterancy.Experience==0);
            CHECK(SUCCEEDED(stream->SetSize({9})) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)));
            CHECK(FAILED(G::Obs::Load(bad,stream)) && !bad.Observations);
            stream->Release();
        }
        Frame+=15;
        G::PauseForObservation(c);
        CHECK(!G::ActivePhobosTypes(c) && !G::ObservationFrozen(c) && G::PhobosSpeed(c)==1.);
        CHECK(G::ApplyPhobosEffect(c,"Slow") && !G::ObservationFrozen(c) && !G::ActivePhobosTypes(c));
        Frame+=3;
        CHECK(G::ObservationFrozen(c)==k && G::HasPhobosEffect(c,"Slow"));
        G::PauseForObservation(c);
        CHECK(G::ObservationFrozen(c)==k && G::PhobosSpeed(c)==(p ? .5 : 1.));
        Frame+=4;
        CHECK(!G::ObservationFrozen(c) && !G::HasPhobosEffect(c,"Slow"));
        G::PauseForObservation(c);
        CHECK(!G::ActivePhobosTypes(c) && !G::ObservationFrozen(c) && G::PhobosSpeed(c)==1.);
        std::puts("legacy isolation, single grant, refresh, transfer, stream round trip and delay OK");
        YR_EffectItemV1 stack{"Stack",12,0,-1,-1,0};
        CHECK(G::CommandAttach(a,&b,&stack,1)==1 && G::CommandAttach(a,&c,&stack,1)==1);
        CHECK(G::ActivePhobosTypes(a)==1 && G::PhobosSpeed(a)==(p ? 4. : 1.) && G::ObservationFrozen(a)==k);
        CHECK(G::ReadBattleLayer(a,1,&lease) && lease.count==2);
        const char* ids[]={"stack"};
        YR_BLayerFilterV1 filter{sizeof(filter),-1,-1,b.Fetch_ID(),-1};
        CHECK(G::CommandDetachFrom(a,false,ids,1,&filter)==1);
        CHECK(G::ReadBattleLayer(a,0,&lease) && lease.count==1 && lease.invoker_id==c.Fetch_ID());
        CHECK(G::ObservationFrozen(a)==k && G::PhobosSpeed(a)==(p ? 2. : 1.));
        CHECK(!G::CommandDetachFrom(a,false,ids,1,&filter));
        const char* group[]={"Team"};
        CHECK(G::CommandDetach(a,p,p ? group : ids,1)==1 && !G::ActivePhobosTypes(a));
        CHECK(!G::ObservationFrozen(a) && G::PhobosSpeed(a)==1.);
        CHECK(G::ApplyPhobosEffect(a,"Mixed",-1,&b,0x40010000));
        CHECK(!G::RemovePhobosEffect(a,"Mixed",0x40020000) && G::HasPhobosEffect(a,"Mixed"));
        CHECK(G::RemovePhobosEffect(a,"Mixed",0x40010000) && !G::ObservationFrozen(a));
        std::puts("stacks, distinct count, per-source, group and tier removal OK");
    }
    G::EndRules();
    Session.Type=GAME_INTERNET;
    G::BeginRules(config);
    CHECK(!G::RulesActive() && !G::UnifiedEffect("Mixed"));
    G::EndRules();
    Session.Type=GAME_NORMAL;
    N::Engine::Retire();
    module.Stop();
    CHECK(!G::UnifiedEffect("Mixed") && !module.FindService(YR_OBSERVATION_LAYERS_SERVICE,1,1));
    RuleINI=nullptr;
    std::puts("network gate and unload OK");
    std::fflush(stdout);
    std::_Exit(0);
}
#endif
