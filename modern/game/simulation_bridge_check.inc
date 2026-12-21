// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/simulation_bridge.h"
#include "game/ares_sw.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/attach_runtime.h"
#include "game/extensions/shields.h"
#include "game/ecs/shield_deadlines.h"
#include "warhead.h"
#include "game/extensions/observation_runtime.h"
#include "game/extensions/map_events.h"
#include "game/extensions/techno_ref.h"
#include "game/engine_commands.h"
#include <thread>

namespace SimulationBridgeCheck {
namespace Native = YR::Common;
namespace Bridge = GameExtensions::SimulationBridge;
struct Vehicle final : UnitClass {
    int calls{};
    bool Captured(HouseClass* owner, bool announce) override {
        ++calls;
        return owner == House && !announce;
    }
};
struct Probe {
    YR_TechnoRefV1 ref;
    int slot, id;
    YR_TechnoRefV1 other{};
    uint64_t previous{};
    int local{}, authorized{};
    bool collecting{};
};
static Probe* probe;

static void CheckCommands(Probe& p,uint64_t token)
{
    const auto* effects=Bridge::Effects();
    const auto* variables=Bridge::Variables();
    const auto* reader=GameExtensions::TechnoRefs::Reader();
    int32_t n=99;
    const YR_EffectItemV1 items[]={{"FX",12,0,-1,-1,0},{"FX",21,0,-1,-1,0}};
    const char* groups[]={"Alpha","Beta","alpha"};
    Verify(effects->attach(0,&p.ref,nullptr,items,2,&n)==YR_SIM_DENIED &&
        effects->detach(p.previous,&p.ref,1,groups,3,&n)==YR_SIM_DENIED &&
        effects->transfer(p.previous,&p.ref,&p.other,&n)==YR_SIM_DENIED &&
        variables->write(p.previous,0,901,1)==YR_SIM_DENIED &&
        variables->read(0,0,901,&n)==YR_SIM_DENIED && n==99,"no stale command token");
    if (p.authorized) return;
    auto stale=p.ref;
    ++stale.registration;
    Verify(effects->transfer(token,&p.ref,&p.ref,&n)==YR_SIM_BAD_ARGUMENT &&
        effects->attach(token,&p.ref,&stale,items,1,&n)==YR_SIM_EXPIRED &&
        effects->detach(token,&p.ref,0,nullptr,0,&n)==YR_SIM_BAD_ARGUMENT &&
        variables->read(token,2,901,&n)==YR_SIM_BAD_ARGUMENT &&
        variables->read(token,0,902,&n)==YR_SIM_REJECTED && n==99,"commands validate before mutation");
    Verify(variables->read(token,0,901,&n)==1 && n==0 &&
        variables->read(token,1,901,&n)==1 && n==-30 &&
        variables->write(token,0,901,100001)==1 &&
        variables->read(token,0,901,&n)==1 && n==100001 &&
        variables->read(token,1,901,&n)==1 && n==-30,"sparse variables preserve scope and signed width");
    Scen->IsGlobalChanged=false;
    Verify(variables->write(token,0,901,100001)==1 && !Scen->IsGlobalChanged,
        "equal variable writes do not signal a second change");
    Verify(effects->attach(token,&p.ref,nullptr,items,2,&n)==1 && n==2 &&
        reader->read_effect_summary(&p.ref,&n)==YR_TECHNO_OK && n==1 &&
        effects->attach(token,&p.other,&p.ref,items,1,&n)==1 && n==1 &&
        effects->transfer(token,&p.ref,&p.other,&n)==YR_SIM_REJECTED &&
        effects->detach(token,&p.other,YR_EFFECT_GROUP,groups,3,&n)==1 && n==1 &&
        effects->transfer(token,&p.ref,&p.other,&n)==1 && n==2,
        "stack conflict rolls back, overlapping groups match once, retry preserves two layers");
    const char* names[]={"fx"};
    Verify(reader->read_effect_summary(&p.ref,&n)==YR_TECHNO_OK && !n &&
        reader->read_effect_summary(&p.other,&n)==YR_TECHNO_OK && n==1 &&
        effects->detach(token,&p.other,YR_EFFECT_TYPE,names,1,&n)==1 && n==2 &&
        reader->read_effect_summary(&p.other,&n)==YR_TECHNO_OK && !n &&
        reader->read_effect_summary(&stale,&n)==YR_TECHNO_EXPIRED,"distinct active types and expiry");
    const YR_EffectItemV1 delayed{"FX",20,5,-1,-1,1};
    Verify(effects->attach(token,&p.ref,nullptr,&delayed,1,&n)==1 && n==1 &&
        reader->read_effect_summary(&p.ref,&n)==YR_TECHNO_OK && !n &&
        effects->transfer(token,&p.ref,&p.other,&n)==1 && !n &&
        effects->detach(token,&p.ref,YR_EFFECT_TYPE,names,1,&n)==1 && n==1,
        "delayed self-owned effects are neither counted nor transferred");
}

void __cdecl Unexpected(void*, uint64_t) { Verify(false,"unexpected simulation entry"); }

void __cdecl Authorized(void* context, uint64_t token)
{
    auto& p = *static_cast<Probe*>(context);
    CheckCommands(p,token);
    const auto* api = Bridge::Service();
    int32_t out = 999;
    const auto before = Scen->RandomNumber.Diagnostic_State_Hash();
    Verify(token && token != p.previous && !Bridge::Invoke(Unexpected,nullptr) &&
        api->random_range(p.previous,0,9,&out) == YR_SIM_DENIED &&
        api->defer_capture(p.previous,&p.ref,p.slot,p.id,0) == YR_SIM_DENIED,
        "simulation callback denies stale tokens and re-entry");
    {
        Native::Engine::InputScope input;
        Verify(api->random_range(token,0,9,&out) == YR_SIM_DENIED, "input cannot sample");
    }
    {
        Native::Engine::PresentationScope ui;
        Verify(api->defer_capture(token,&p.ref,p.slot,p.id,0) == YR_SIM_DENIED, "UI cannot enqueue");
    }
    std::thread worker([&] {
        Verify(api->random_range(token,0,9,&out) == YR_SIM_DENIED, "worker cannot sample");
    });
    worker.join();
    Scen->RandomNumber.unknown_00 = true;
    Verify(api->random_range(token,1,8,&out) == YR_SIM_REJECTED, "disabled random stream rejects requests");
    Scen->RandomNumber.unknown_00 = false;
    Verify(api->random_range(token,0,9,nullptr) == YR_SIM_BAD_ARGUMENT &&
        api->random_range(token,5,4,&out) == YR_SIM_BAD_ARGUMENT &&
        api->random_range(token,INT32_MIN,INT32_MAX,&out) == YR_SIM_BAD_ARGUMENT &&
        api->random_range(token,0,INT32_MAX,&out) == YR_SIM_BAD_ARGUMENT && out == 999 &&
        api->random_range(token,-4,-4,&out) == YR_SIM_SAMPLED && out == -4 &&
        Scen->RandomNumber.Diagnostic_State_Hash() == before,
        "denied, invalid and constant random ranges consume nothing");
    auto expected = Scen->RandomNumber;
    const auto sample = expected(-10,40);
    Verify(api->random_range(token,-10,40,&out) == YR_SIM_SAMPLED && out == sample &&
        Scen->RandomNumber.Diagnostic_State_Hash() == expected.Diagnostic_State_Hash(),
        "simulation draws exactly once from the saved scenario stream");
    auto stale = p.ref;
    ++stale.registration;
    Verify(api->defer_capture(token,&p.ref,p.slot,p.id,2) == YR_SIM_BAD_ARGUMENT &&
        api->defer_capture(token,&p.ref,p.slot,p.id+1,0) == YR_SIM_EXPIRED &&
        api->defer_capture(token,&stale,p.slot,p.id,0) == YR_SIM_EXPIRED &&
        api->defer_capture(token,&p.ref,p.slot,p.id,0) == YR_SIM_QUEUED,
        "simulation validates identities and queues only the live request");
    p.previous = token;
    ++p.authorized;
}

void OnSimulation(const Native::MapNotice&) noexcept
{
    Verify(Bridge::Invoke(Authorized,probe) == probe->collecting, "only a collecting batch issues tokens");
    Verify(Bridge::Service()->defer_capture(probe->previous,&probe->ref,probe->slot,probe->id,0) == YR_SIM_DENIED,
        "authorization expires before returning to the observer");
}

void OnLocal(const Native::MapNotice&) noexcept
{
    Verify(!Bridge::Invoke(Unexpected,nullptr), "local observer cannot issue simulation tokens");
    ++probe->local;
}
}

static void CheckSimulationBridge(HouseClass& player)
{
    using namespace SimulationBridgeCheck;
    const auto* api = Bridge::Service();
    Verify(api->struct_size == sizeof(*api) && !Bridge::Invoke(Unexpected,nullptr),
        "simulation ABI grants no ambient permissions");
    Native::Engine::Transition start(Native::Phase::Initializing);
    Verify(start.Begin(GAME_NORMAL), "start simulation bridge fixture");
    start.Commit();
    const auto original = Scen->RandomNumber;
    const auto mode=Session.Type;
    const bool changed=Scen->IsGlobalChanged;
    auto* prior=RuleINI;
    Session.Type=GAME_NORMAL;
    CCINIClass rules,map;
    RuleINI=&rules;
    rules.Put_String("VariableNames","901","Global,-30");
    map.Put_String("VariableNames","901","Local,0");
    rules.Put_String("AttachEffectTypes","0","FX");
    rules.Put_String("AttachEffectTypes","1","LATEFX");
    rules.Put_String("AttachEffectTypes","2","E3WATCH");
    rules.Put_String("E3WATCH","Duration","12");
    rules.Put_String("E3WATCH","Powered","yes");
    rules.Put_String("E3WATCH","SpeedMultiplier","1.5");
    rules.Put_String("E3WATCH","DiscardOn","Health,Ammo");
    rules.Put_String("E3WATCH","DiscardOn.Health.BelowPercent","0.40");
    rules.Put_String("E3WATCH","DiscardOn.Ammo.MinimumAmount","3");
    rules.Put_String("SIM_TEST","Passenger.AttachEffect.AttachTypes","FX");
    rules.Put_String("LATEFX","Duration","12");
    rules.Put_String("LATEFX","ROFMultiplier","0.5");
    rules.Put_String("FX","Duration","30");
    rules.Put_String("FX","Groups","Alpha,Beta");
    rules.Put_String("FX","Cumulative","yes");
    rules.Put_String("FX","Cumulative.MaxCount","2");
    rules.Put_String("SIM_TEST","UIDescription","RulesName");
    rules.Put_String("SIM_TEST","DamagedSpeed","90%");
    map.Put_String("SIM_TEST","DamagedSpeed","75%");
    rules.Put_String("SIM_TEST","CanManualReload","yes");
    map.Put_String("SIM_TEST","CanManualReload","no");
    rules.Put_String("General","KeepAlive.Buildings","yes");
    rules.Put_String("ShieldTypes","0","SIM_SHIELD");
    rules.Put_String("SIM_SHIELD","Powered","yes");
    map.Put_String("ShieldTypes","1","S0Shield");
    map.Put_String("S0Shield","Strength","100");
    map.Put_String("S0Shield","InitialStrength","10");
    map.Put_String("S0Shield","SelfHealing","5");
    map.Put_String("S0Shield","SelfHealing.Rate","0.05");
    map.Put_String("S0Shield","Powered","yes");
    map.Put_String("S0Shield","Respawn","20");
    map.Put_String("S0Shield","Respawn.Rate","0.1");
    map.Put_String("SIM_TEST","ShieldType","S0Shield");
    rules.Put_String("AttachmentTypes","0","SIM_ATTACH");
    rules.Put_String("SIM_ATTACH","RespawnDelay","120");
    rules.Put_String("SIM_GRANT","Protocol.Effect","BuildBlock");
    rules.Put_String("SIM_GRANT","Protocol.Target","TANK");
    rules.Put_String("SIM_GRANT","Protocol.Duration","30");
    rules.Put_String("SIM_POWER","Protocol.Effect","SuperWeapon");
    rules.Put_String("SIM_POWER","Protocol.Target","TestPower");
    rules.Put_String("SIM_POWER","Protocol.Permanent","yes");
    rules.Put_String("SIM_KILL","Type","SonarPulse");
    rules.Put_String("SIM_KILL","SW.Range","-1");
    rules.Put_String("SIM_KILL","LimboKill.IDs","3,3,4");
    rules.Put_String("SIM_KILL","LimboKill.Counts","1,9");
    map.Put_String("SIM_TEST","UIDescription","MapName");
    Scen->RandomNumber = Random2Class(123);
    UnitTypeClass type("SIM_TEST");
    SuperWeaponTypeClass kill("SIM_KILL");
    Verify(kill.Read_INI(rules),"load native superweapon type for the protocol revocation fixture");
    AircraftTypeClass wing("SIM_WING"), rotor("SIM_ROTOR"), missile("SIM_MISS"), hover("SIM_HOVER");
    wing.IsRotorEquipped=hover.IsRotorEquipped=missile.IsRotorEquipped=false;
    rotor.IsRotorEquipped=true;
    wing.MissileSpawn=hover.MissileSpawn=rotor.MissileSpawn=false;
    missile.MissileSpawn=true;
    map.Put_String("SIM_HOVER","ThisIsAJumpjet","yes");
    GameExtensions::ConfigureScenarioDisplay(&map);
    const auto* profile=GameExtensions::RuleViews::Type(&type);
    Verify(profile && profile->movement_rules.damaged_speed==0.75 &&
        profile->mount_rules.present && !profile->mount_rules.can_manual_reload,
        "typed rule views use map overrides and preserve explicit false");
    const auto* defense=GameExtensions::RuleViews::Defense("SIM_SHIELD");
    const auto* child=GameExtensions::RuleViews::Attachment("SIM_ATTACH");
    Verify(defense && defense->bind_defense.powered && child && child->attachment_rules.respawn_delay==120,
        "registered shield and attachment sections resolve during binding");
    const auto* world=GameExtensions::Phase3Rules::Scenario();
    Verify(world && (world->present & YR_SCENARIO_KEEP_BUILDINGS) && world->keep_buildings,
        "world service copied its optional configuration");
    {
        using namespace GameExtensions::Counters;
        HouseTypeClass home("SIM_SUPPORT");
        HouseClass restored(&home);
        restored.IsDefeated=false;
        auto& product=type;
        IStream* stream{};
        LARGE_INTEGER start{};
        Verify(SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) && stream,"create hidden support stream");
        if (stream) {
            BuildingTypeClass purifier("HIDDENPURIFIER");
            purifier.OrePurifier=true;
            purifier.FactoryPlant=true;
            purifier.UnitsCostBonus=0.5f;
            purifier.InfantryGainSelfHeal=2;
            purifier.UnitsGainSelfHeal=1;
            purifier.IsRadar=purifier.SpySat=true;
            HouseClass gifted(&home);
            gifted.IsDefeated=false;
            purifier.BuildLimit=0;
            Verify(GrantVirtual(gifted,purifier.HeapID,6)==1 && GrantVirtual(gifted,purifier.HeapID,6)==1 &&
                VirtualPurifierCount(gifted,3)==5 && !gifted.NumOrePurifiers &&
                !VirtualFactoryCount(gifted,RTTI_UNITTYPE,false) && gifted.Buildings.Count()==0,
                "hidden non-factory purifier grants stack without publishing a physical building or changing native counts");
            gifted.Power=100;
            gifted.Drain=20;
            Verify(HealingSources(gifted,true,1)==5 && HealingSources(gifted,false,0)==2 &&
                HiddenCost(gifted,product,1.f)==0.25f && HiddenRadar(gifted,true) && HiddenRadar(gifted,false),
                "hidden self healing, stacked discounts, radar and satellite share delivery counts");
            gifted.PowerBlackoutTimer=15;
            Verify(!HiddenRadar(gifted,true) && !HiddenRadar(gifted,false),"blackout suspends both hidden sensors");
            gifted.PowerBlackoutTimer=0;
            gifted.IsDefeated=true;
            Verify(VirtualPurifierCount(gifted,3)==3, "defeated hidden purifiers cannot add income bonuses");
            gifted.IsDefeated=false;
            ULARGE_INTEGER empty{};
            Verify(stream->SetSize(empty)==S_OK && stream->Seek(start,STREAM_SEEK_SET,nullptr)==S_OK &&
                SUCCEEDED(Save(stream,gifted.CounterData)) && stream->Seek(start,STREAM_SEEK_SET,nullptr)==S_OK &&
                SUCCEEDED(Load(stream,restored.CounterData)), "hidden purifier counts use the existing ledger round-trip");
            RebuildVirtualProduction(restored);
            RebuildVirtualProduction(restored);
            Verify(VirtualPurifierCount(restored,3)==5 && !restored.NumOrePurifiers &&
                HealingSources(restored,true,1)==5 && HiddenCost(restored,product,1.f)==0.25f,
                "repeated reference restoration derives hidden purifier support exactly once");
            Verify(RevokeVirtualGroup(restored,6,1)==1 && VirtualPurifierCount(restored,3)==4 &&
                HiddenCost(restored,product,1.f)==0.5f && HealingSources(restored,false,0)==1 &&
                RevokeVirtualGroup(restored,6,INT_MAX)==1 && VirtualPurifierCount(restored,3)==3 &&
                !RevokeVirtualGroup(restored,6,1) && HiddenCost(restored,product,1.f)==1.f &&
                HealingSources(restored,true,0)==0 && !HiddenRadar(restored,true), "LimboKill removes only the remaining hidden purifier bonuses");
            stream->Seek(start,STREAM_SEEK_END,nullptr);
            Verify(FAILED(Load(stream,gifted.CounterData)) && !gifted.CounterData && VirtualPurifierCount(gifted,3)==3,
                "failed purifier load releases derived support instead of retaining a stale income bonus");
            stream->Release();
        }
    }
    {
        auto* rule=GameExtensions::Phase3Rules::LimboKill(&kill);
        Verify(rule && rule->count==2 && rule->affects_house==1 && rule->groups[0]==3 &&
            rule->amounts[0]==1 && rule->groups[1]==4 && rule->amounts[1]==INT32_MAX,
            "host binds unique kill groups through optional super ABI");
        {
            using namespace GameExtensions::Counters;
            BuildingTypeClass factory("SIM_HIDDEN"),other("SIM_SECOND");
            HouseTypeClass home("SIM_OWNER");
            HouseClass owner(&home);
            owner.IsDefeated=false;
            const int a=factory.HeapID,b=other.HeapID;
            factory.BuildLimit=2;
            factory.Power=100; factory.Drain=30;
            other.BuildLimit=0;
            other.Power=7; other.Drain=1;
            Verify(GrantVirtual(owner,a,3) && GrantVirtual(owner,b,3) && GrantVirtual(owner,a,3) &&
                GrantVirtual(owner,a,4) && GrantVirtual(owner,b,4) && VirtualCount(owner,a)==2 &&
                VirtualCount(owner,b)==2,"a saturated protocol grant consumes the request without exceeding BuildLimit");
            auto& pulse=*owner.SuperWeapon[kill.HeapID];
            Verify(!AresSW::Fire(pulse,CELL_NONE,false) && VirtualCount(owner,a)==2 && VirtualCount(owner,b)==2,
                "rejected superweapon order leaves both protocol groups intact");
            pulse.Grant(true,false,false);
            Verify(AresSW::Fire(pulse,CELL_NONE,false) && !AresSW::Fire(pulse,CELL_NONE,false) &&
                pulse.ShotsFired==1,"one-time native firing settles the configured revocation exactly once");
            long long power=0,load=0;
            GridAdjustment(owner,power,load);
            Verify(VirtualCount(owner,a)==1 && VirtualCount(owner,b)==1 && power==107 && load==31,
                "bound Phobos rule removes oldest in group 3 and all of group 4 with exact power accounting");
            Verify(GrantVirtual(owner,a,4) && VirtualCount(owner,a)==2,"revocation releases a live build slot");
            GameExtensions::Phase3Rules::ApplyLimboKill(owner,kill);
            Verify(VirtualCount(owner,a)==1 && !VirtualCount(owner,b),"second launch resumes the mixed FIFO");
            GameExtensions::Phase3Rules::ApplyLimboKill(owner,kill);
            Verify(!VirtualCount(owner,a),"last launch clears remaining protocol prerequisite");
        }
        const auto record=Session.Record;
        Session.Record=true;
        Verify(!GameExtensions::Phase3Rules::LimboKill(&kill) && !GameExtensions::Phase3Rules::HasLimboKill(),
            "recording disables cached kill rules");
        Session.Record=record;
        const auto play=Session.Play;
        Session.Play=true;
        Verify(!GameExtensions::Phase3Rules::LimboKill(&kill),"replay disables cached kill rules");
        Session.Play=play;
        Session.Type=GAME_INTERNET;
        Verify(!GameExtensions::Phase3Rules::LimboKill(&kill),"network sessions disable cached kill rules");
        Session.Type=GAME_NORMAL;
        // Put_String with "" deletes the key. Exercise actual map parsing.
        char blankText[]="[SIM_KILL]\nLimboKill.IDs=\n";
        BufferStraw blankInput(blankText,int(sizeof(blankText)-1));
        CCINIClass blankMap;
        Verify(blankMap.Load(blankInput,false) && blankMap.Is_Present("SIM_KILL","LimboKill.IDs"),
            "explicit empty map override survives INI parsing");
        GameExtensions::ConfigureScenarioDisplay(&blankMap);
        Verify(!GameExtensions::Phase3Rules::LimboKill(&kill),"reload empty IDs removes a previously bound kill rule");
        map.Put_String("SIM_KILL","LimboKill.IDs","bad");
        GameExtensions::ConfigureScenarioDisplay(&map);
        Verify(!GameExtensions::Phase3Rules::LimboKill(&kill),"read failure cannot retain a previously bound kill rule");
        map.Put_String("SIM_KILL","LimboKill.IDs","4");
        GameExtensions::ConfigureScenarioDisplay(&map);
        Verify(GameExtensions::Phase3Rules::LimboKill(&kill) &&
            GameExtensions::Phase3Rules::LimboKill(&kill)->groups[0]==4,"restore rebuilds kill rules without persistent pointers");
    }
    {
        namespace Policy=GameExtensions::Policies;
        const auto cfg=GameExtensions::ConfigView(&map,"GDI");
        const auto has=+[](void* context,uint32_t layer,const char* section,const char* key)->int32_t {
            auto* ini=layer==YR_INI_MAP ? GameExtensions::ConfigView::Map(context) : RuleINI;
            return ini && ini->Is_Present(section,key);
        };
        const bool paired=GameExtensions::GameModule().FindService("Kaleidoscope.HUD",1,1)!=nullptr;
        YR_BuildPermissionV1 grant{};
        YR_DeliveryRuleV1 reward{};
        Verify(Policy::BuildPermission(cfg,has,"SIM_GRANT",false,grant)==paired &&
            (paired ? grant.kind==YR_PERMISSION_BLOCK && grant.duration==30 : !grant.struct_size),
            "build permission reads host settings only when the provider is present");
        Verify(Policy::DeliveryRule(cfg,has,"SIM_POWER",reward)==paired &&
            (paired ? reward.permanent && reward.kind==YR_DELIVER_POWER : !reward.struct_size),
            "delivery policy returns typed data without granting a power");
        YR_UpgradeBindingV1 live{sizeof(live),1,2,0,99,3}, bound{};
        Verify(Policy::BindUpgrade(live,nullptr,1,bound)==paired && bound.host==(paired?99u:0u),
            "order binding and missing-provider fallback");
        ++live.host;
        Verify(!Policy::BindUpgrade(live,&bound,1,bound) && bound.host==(paired?99u:0u),
            "a different host cannot replace the paid upgrade binding");
    }
    char name[5]{};
    uint32_t flags{};
    const auto* reader=GameExtensions::TechnoRefs::Reader();
    Verify(reader->read_type_info(YR_TECHNO_UNIT,type.Fetch_Heap_ID(),name,sizeof(name),&flags)==YR_TECHNO_OK &&
           !std::strcmp(name,"MapN") && flags==(YR_TYPE_LABEL_VALID|YR_TYPE_FIXED_WING_VALID) &&
           reader->read_type_info(YR_TECHNO_UNIT,-1,name,sizeof(name),&flags)==YR_TECHNO_INVALID &&
           !flags && !*name,"typed metadata uses map priority and a caller-owned truncated buffer");
    const auto fixed=[&](const AircraftTypeClass& plane,bool value) {
        return reader->read_type_info(YR_TECHNO_AIRCRAFT,plane.Fetch_Heap_ID(),name,sizeof(name),&flags)==YR_TECHNO_OK &&
            (flags&YR_TYPE_FIXED_WING_VALID) && bool(flags&YR_TYPE_FIXED_WING)==value;
    };
    Verify(fixed(wing,true) && fixed(rotor,false) && fixed(missile,false) && fixed(hover,false),
        "fixed wing excludes rotorcraft, missiles and jumpjet aircraft");
    Vehicle actor;
    actor.Class = &type;
    actor.House = &player;
    actor.IsActive = true;
    actor.IsInLimbo = false;
    actor.Strength = 55;
    {
        // The F2/E world digest does not include these fields.
        const auto startFrame = Frame;
        using namespace GameExtensions;
        Shield::Tick(actor);
        Verify(actor.ShieldPoints == 10 && actor.ShieldDue == startFrame + 45,
            "S0 map shield binds initial points and deadline");
        YR::ECS::ShieldDeadlines timers;
        const auto entity = Native::Reference(actor);
        timers.Sync(entity, actor);
        const auto due = [&] {
            int count = 0;
            timers.VisitDue(Frame, [&](YR::ECS::Entity e) {
                Verify(YR::ECS::Same(e, entity), "E1 native shield identity");
                ++count;
            });
            return count;
        };
        Frame += 44;
        Verify(timers.Size() == 1 && !due(), "E1 no premature candidate");
        Shield::Tick(actor);
        Verify(actor.ShieldPoints == 10 && actor.ShieldDue == startFrame + 45,
            "S0 shield remains unchanged before deadline");
        ++Frame;
        Verify(due() == 1, "E1 native shield reaches deadline");
        Shield::Tick(actor);
        timers.Sync(entity, actor);
        Verify(!due(), "E1 repeated native tick cannot consume old deadline");
        Shield::Tick(actor);
        Verify(actor.ShieldPoints == 15 && actor.ShieldDue == startFrame + 90,
            "S0 shield heals once on deadline even on repeated tick");
        Frame = actor.ShieldDue;
        actor.Deactivated = true;
        Shield::Tick(actor);
        Verify(due() == 1 && actor.ShieldPoints == 15 && actor.ShieldDue == Frame,
            "E1 offline shield retains its overdue timer");
        ++Frame;
        actor.Deactivated = false;
        Shield::Tick(actor);
        timers.Sync(entity, actor);
        Verify(!due() && actor.ShieldPoints == 20 && actor.ShieldDue == Frame + 45,
            "E1 online recovery uses the current frame");
        WarheadTypeClass hitType("E1HIT");
        Frame = actor.ShieldDue;
        Verify(due() == 1, "E1 due before damage");
        for (int i = 0; i < 2; ++i) {
            int hit = 2;
            Shield::Damage(actor, hit, hit, 0, &hitType);
            timers.Sync(entity, actor);
            Shield::Tick(actor);
            Verify(!due() && timers.Size() == 1 && actor.ShieldPoints == 18 - i * 2 &&
                   actor.ShieldDue == Frame + 45, "E1 damage precedes tick and restarts healing");
            ++Frame;
        }
        int fatal = 100;
        Verify(Shield::Damage(actor, fatal, fatal, 0, &hitType), "E1 shield breaks");
        timers.Sync(entity, actor);
        Frame += 89;
        Verify(!due() && actor.ShieldDue == Frame + 1, "E1 respawn replaces healing");
        ++Frame;
        Verify(due() == 1, "E1 respawn candidate");
        Shield::Tick(actor);
        timers.Sync(entity, actor);
        Verify(!due() && actor.ShieldPoints == 20, "E1 native respawn");
        UnitTypeClass plain("E1PLAIN");
        actor.Class = &plain;
        Shield::Tick(actor);
        timers.Sync(entity, actor);
        Verify(!timers.Size() && !actor.ShieldDue && !actor.ShieldPoints,
            "E1 unshielded conversion cancels timer");
        actor.Class = &type;
        Frame = startFrame;
        Shield::Tick(actor);
        timers.Sync(entity, actor);
        Verify(timers.Size() == 1 && actor.ShieldPoints == 10 && actor.ShieldDue == Frame + 45,
            "E1 conversion back binds the original profile");
        // Leave the rest of the bridge fixture at its original S0 checkpoint.
        Frame += 45;
        Shield::Tick(actor);
        Frame = startFrame;
        Verify(ApplyPhobosEffect(actor,"FX",30,nullptr,1) &&
            ApplyPhobosEffect(actor,"FX",30,nullptr,2) &&
            RemovePhobosEffect(actor,"FX",1) && HasPhobosEffect(actor,"FX") &&
            RemovePhobosEffect(actor,"FX",2) && !HasPhobosEffect(actor,"FX"),
            "S0 removing one cumulative AE channel preserves the other");
    }
    {
        TEventClass attached;
        attached.Event=TEventType(GameExtensions::MapEvents::EffectAttached);
        attached.String="FX";
        CDTimerClass<FrameTimerClass> timer(0);
        bool tripped=false;
        Verify(GameExtensions::ApplyPhobosEffect(actor,"FX") &&
            !attached(TEVENT_TIME,&player,&actor,timer,tripped,nullptr) &&
            attached(attached.Event,&player,&actor,timer,tripped,nullptr) &&
            GameExtensions::RemovePhobosEffect(actor,"FX") &&
            !attached(attached.Event,&player,&actor,timer,tripped,nullptr),
            "606 checks active Phobos effect only on an attachment signal");
        const auto savedFrame=Frame;
        const auto savedArm=actor.Arm;
        const YR_EffectItemV1 delayed{"LATEFX",12,3,-1,-1,0};
        Verify(GameExtensions::CommandAttach(actor,nullptr,&delayed,1)==1 &&
            !GameExtensions::HasPhobosEffect(actor,"LATEFX"),"606 delay does not activate immediately");
        Frame+=3;
        actor.Arm=40;
        Verify(GameExtensions::HasPhobosEffect(actor,"LATEFX") &&
            GameExtensions::HasPhobosEffect(actor,"LATEFX") && int(actor.Arm)==40,
            "606 early reads see the projected effect without consuming activation");
        GameExtensions::PauseForObservation(actor);
        GameExtensions::PauseForObservation(actor);
        Verify(int(actor.Arm)==20 && GameExtensions::RemovePhobosEffect(actor,"LATEFX"),
            "606 simulation commits the delayed activation exactly once after preview");
        Frame=savedFrame;
        actor.Arm=savedArm;
    }
    Probe state{GameExtensions::TechnoRefs::Make(actor),player.Fetch_Heap_ID(),player.Fetch_ID()};
    Vehicle other;
    other.Class=&type;
    other.House=&player;
    other.IsActive=true;
    other.IsInLimbo=false;
    other.Strength=55;
    {
        using namespace GameExtensions;
        const auto savedFrame=Frame;
        const auto maximum=type.MaxStrength;
        const int ammo=actor.Ammo;
        const auto power=player.Power;
        player.Power=player.Drain;
        type.MaxStrength=100;
        actor.Ammo=1;
        const auto tick=[&] {
            ++Frame;
            PauseForObservation(actor);
            return HasPhobosEffect(actor,"E3WATCH");
        };
        Verify(ApplyPhobosEffect(actor,"E3WATCH") && tick() && tick() && PhobosSpeed(actor)==1.5,
            "E3 unchanged powered effect retains its factor");
        --player.Power;
        Verify(!tick() && PhobosSpeed(actor)==1.,"E3 a power deficit suspends the factor");
        ++player.Power;
        Verify(tick(),"E3 power recovery wakes the same lease");
        actor.Deactivated=true;
        Verify(!tick(),"E3 deactivation suspends a powered effect");
        actor.Deactivated=false;
        Verify(tick(),"E3 reactivation restores the factor");
        type.MaxStrength=150;
        Verify(!tick(),"E3 a maximum change alone can cross a health threshold");
        type.MaxStrength=100;
        Verify(ApplyPhobosEffect(actor,"E3WATCH") && tick(),"E3 reattach after discard");
        actor.Strength=40;
        Verify(!tick(),"E3 exact health threshold discards");
        actor.Strength=55;
        Verify(ApplyPhobosEffect(actor,"E3WATCH") && tick(),"E3 healthy recipient accepts another effect");
        actor.Ammo=3;
        Verify(!tick(),"E3 ammo threshold discards");
        actor.Ammo=1;
        Verify(ApplyPhobosEffect(actor,"E3WATCH",2) && tick() &&
            ApplyPhobosEffect(actor,"E3WATCH",3) && tick() && tick() && !tick(),
            "E3 refresh replaces the previous deadline and expires on time");
        Verify(ApplyPhobosEffect(actor,"FX",3,nullptr,1) && CommandTransfer(actor,other)==1 &&
            !HasPhobosEffect(actor,"FX") && HasPhobosEffect(other,"FX") && !CommandTransfer(actor,other),
            "E3 transfer invalidates both recipients without duplicating a source");
        Frame+=3;
        PauseForObservation(other);
        Verify(!HasPhobosEffect(other,"FX"),"E3 transferred effect keeps its deadline");
        other.IsInLimbo=true;
        actor.Cargo.Attach(&other);
        ObservationPassengers(actor);
        ObservationPassengers(actor);
        Verify(HasPhobosEffect(actor,"FX") && !CommandTransfer(actor,other),
            "E3 repeated roster updates keep passenger effects on the transport");
        other.Strength=0;
        ObservationPassengers(actor);
        Verify(!HasPhobosEffect(actor,"FX"),"E3 passenger death removes its layer");
        other.Strength=55;
        ObservationPassengers(actor);
        Verify(HasPhobosEffect(actor,"FX") && actor.Cargo.Detach_Object()==&other,
            "E3 passenger can leave the transport");
        ObservationPassengers(actor);
        Verify(!HasPhobosEffect(actor,"FX"),"E3 exit clears the passenger lease");
        other.IsInLimbo=false;
        {
            Vehicle restored;
            restored.Class=&type;
            restored.House=&player;
            restored.IsActive=true;
            restored.IsInLimbo=false;
            restored.Strength=55;
            restored.Ammo=1;
            restored.Deactivated=true;
            IStream* stream=nullptr;
            Verify(ApplyPhobosEffect(actor,"E3WATCH",4) && tick() &&
                SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) &&
                SUCCEEDED(Obs::Save(actor,stream)) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) &&
                SUCCEEDED(Obs::Load(restored,stream)), "E3 restore actor effect section into a fresh recipient");
            if (stream) stream->Release();
            PauseForObservation(restored);
            Verify(!HasPhobosEffect(restored,"E3WATCH"),"E3 restore uses live power state");
            restored.Deactivated=false;
            PauseForObservation(restored);
            Verify(HasPhobosEffect(restored,"E3WATCH"),"E3 restore rebuilds the power watch");
            Frame+=3;
            PauseForObservation(restored);
            PauseForObservation(actor); // Commit expiry before rewinding the shared fixture clock.
            Verify(!HasPhobosEffect(restored,"E3WATCH") && !HasPhobosEffect(actor,"E3WATCH"),
                "E3 original and restored leases expire together");
            restored.IsInLimbo=true;
            restored.Class=nullptr;
            restored.House=nullptr;
        }
        actor.Ammo=ammo;
        player.Power=power;
        type.MaxStrength=maximum;
        Frame=savedFrame;
    }
    state.other=GameExtensions::TechnoRefs::Make(other);
    probe = &state;
    Verify(Native::ObserveSimulationMap(31,OnSimulation) && Native::ObserveMap(31,OnLocal),
        "install test-only map observers");
    const auto publish = [&] { Native::Detail::mapEvents.Publish({75,state.id,-1,Native::Scenario()}); };
    publish();
    {
        Native::Engine::SimulationBatch batch;
        state.collecting = true;
        publish();
        Verify(!actor.calls && !Native::Engine::CanSave() && Native::Engine::DrainCaptures() == 1 &&
            actor.calls == 1 && !Native::Engine::DrainCaptures() && Native::Engine::CanSave(),
            "native batch executes the queued request once");
        publish();
        actor.DestructionSettled = true;
        Verify(!Native::Engine::DrainCaptures() && actor.calls == 1 && Native::Engine::CanSave() &&
            state.local == 3 && state.authorized == 2, "drain rechecks targets after settlement");
    }
    Native::Engine::Retire();
    probe = nullptr;
    actor.DestructionSettled = false;
    actor.IsInLimbo=true;
    other.IsInLimbo=true;
    actor.Class = nullptr;
    actor.House = nullptr;
    other.Class=nullptr;
    other.House=nullptr;
    GameExtensions::ClearScenarioDisplay();
    Verify(!GameExtensions::RuleViews::Type(&type) && !GameExtensions::RuleViews::Defense("SIM_SHIELD") &&
        !GameExtensions::Phase3Rules::Scenario() && !GameExtensions::Phase3Rules::LimboKill(&kill),
        "clearing a session invalidates borrowed rule views");
    Scen->IsGlobalChanged=changed;
    Session.Type=mode;
    RuleINI=prior;
    Scen->RandomNumber = original;
}
