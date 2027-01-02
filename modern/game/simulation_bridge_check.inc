// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/simulation_bridge.h"
#include "game/extensions/attach_shp.h"
#include "game/extensions/yrpp_b3_delay.inc"
#include "infantry.h"
#include "game/extensions/yrpp_a_guard.h"
#include "event.h"
#include "planning.h"
#include "fly.h"
bool __fastcall Planning_Terminal_Mission(int);
int __fastcall Planning_Event_Result(PlanningTokenClass*,EventClass const&);
#include "game/extensions/yrpp_simulation.hpp"
#include "game/extensions/yrpp_read.hpp"
#include "persistence/stream_fixture.h"
#include "persistence/load_scenario.h"
#include "game/extensions/placement_forms.h"
#include "game/ares_sw.h"
#include "game/enhancer_preview.h"
#include "bullettype.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/attach_runtime.h"
#include "game/extensions/shields.h"
#include "game/ecs/shield_deadlines.h"
#include "warhead.h"
#include "game/extensions/observation_runtime.h"
#include "game/extensions/map_events.h"
#include "game/extensions/map_rules.h"
#include "game/extensions/techno_ref.h"
#include "game/engine_commands.h"
#include "game/engine_conversion.h"
#include "game/building_index.h"
#include "infatype.h"
#include "aircraft.h"
#include "warhead.h"
#include "game/ares_requirements.h"
#include "game/extensions/production_art.h"
#include "game/production_admission.h"
#include "game/extensions/airport_exit.h"
#include "game/engine_production.h"
#include "factory.h"
#include "ilocos.h"
#include "hover.h"
#include "jumpjet.h"
#include <thread>
#include <memory>
#include "walk.h"
#include "terrain.h"
#include "terrtype.h"
#include "game/extensions/construction_cover.h"
#include "tactical.h"
extern CCINIClass RA2MDINI;
extern CCINIClass ArtINI;
bool __fastcall Is_Named_Selectable(TechnoClass*,DynamicVectorClass<char const*>*);

class NativeAresHoverCheck {
public:
    static void Tick(HoverLocomotionClass& motion) { motion.Gravity_AI(); }
};
namespace YR::Tests {
struct JumpjetChecks {
    static void FiringState(JumpjetLocomotionClass& jet,bool crash) {
        jet.CurrentState=crash ? JumpjetLocomotionClass::CRASHING : JumpjetLocomotionClass::ASCENDING;
    }
    static bool BlockedLanding(UnitClass& actor, Coord target) {
        JumpjetLocomotionClass jet;
        jet.Link_To_Object(&actor);
        jet.HeadToCoord=target;
        jet.CurrentState=JumpjetLocomotionClass::DESCENDING;
        jet.IsLanding=true;
        jet.FlightLevel=0;
        jet.Process_Descent();
        jet.Cancel_Deploy_Landing();
        return jet.CurrentState==JumpjetLocomotionClass::ASCENDING && !jet.IsLanding &&
            jet.FlightLevel==jet.Height;
    }
};
}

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
    YRpp::Simulation simulation;
};
static Probe* probe;

static const YR_ServicesV1 sdkServices{sizeof(YR_ServicesV1), YR_SERVICES_ABI_V1, nullptr, nullptr,
    [](void*,const char* key,uint32_t version,uint32_t bytes) -> const void* {
        return GameExtensions::GameModule().FindService(key,version,bytes);
    }};

// Integration test only. The caller owns the isolated scenario and token.
// Bind at connect, discard before disconnect. No extension-private state.
namespace ScenarioCheck {
using V1=YR_ScenarioVariablesV1;
using Tail=YR_ScenarioUpsertV1;
constexpr uint32_t getBytes=offsetof(Tail,get_or_zero)+sizeof(Tail::get_or_zero);
constexpr uint32_t putBytes=offsetof(Tail,put)+sizeof(Tail::put);
static_assert(sizeof(V1)==24 && getBytes==32 && putBytes==40);

struct Access {
    const V1* base{};
    decltype(Tail::get_or_zero) get{};
    decltype(Tail::put) put{};

    template<class Find> void bind(Find find) noexcept {
        *this={};
        const auto query=[&](uint32_t bytes) {
            return find(YR_SCENARIO_VARIABLES_SERVICE,1u,bytes);
        };
        const auto* prefix=static_cast<const V1*>(query(sizeof(V1)));
        if (!prefix || prefix->struct_size<sizeof(V1) || !prefix->read || !prefix->write) return;
        base=prefix;
        if (base->struct_size>=getBytes && query(getBytes)==base)
            get=reinterpret_cast<const Tail*>(base)->get_or_zero;
        if (base->struct_size>=putBytes && query(putBytes)==base)
            put=reinterpret_cast<const Tail*>(base)->put;
    }
    void connect(const YR_ServicesV1* registry) noexcept {
        *this={};
        if (registry && registry->struct_size>=offsetof(YR_ServicesV1,find)+sizeof(registry->find) &&
            registry->abi_version==YR_SERVICES_ABI_V1 && registry->find)
            bind([&](const char* id,uint32_t version,uint32_t bytes) {
                return registry->find(registry->context,id,version,bytes);
            });
    }
    bool denied(uint64_t expired) const noexcept {
        int32_t out=73;
        return get && put && get(expired,0,INT32_MAX,&out)==YR_SIM_DENIED && out==73 &&
            put(expired,1,INT32_MAX,9)==YR_SIM_DENIED;
    }
    bool inactive(uint64_t token) const noexcept {
        int32_t out=73;
        return get && put && get(token,0,INT32_MAX,&out)==YR_SIM_REJECTED && out==73 &&
            put(token,1,INT32_MAX,9)==YR_SIM_REJECTED;
    }
    // Run once on a blank synthetic map. Results identify the first failed
    // invariant. Capture after success, then call restored on a fresh token.
    int fresh(uint64_t token) const noexcept {
        constexpr int32_t local=YR_VARIABLE_LOCAL,global=YR_VARIABLE_GLOBAL,id=INT32_MAX;
        int32_t out=73;
        if (!token || !base || !get || !put) return 1;
        if (get(token,local,id,nullptr)!=YR_SIM_BAD_ARGUMENT ||
            get(token,local,-1,&out)!=YR_SIM_BAD_ARGUMENT || out!=73 ||
            get(token,2,id,&out)!=YR_SIM_BAD_ARGUMENT || out!=73 ||
            put(token,-1,id,1)!=YR_SIM_BAD_ARGUMENT || put(token,global,-1,1)!=YR_SIM_BAD_ARGUMENT) return 2;
        if (get(token,local,id,&out)!=YR_VARIABLE_MISSING || out!=0) return 3;
        out=73;
        if (base->read(token,local,id,&out)!=YR_SIM_REJECTED || out!=73 ||
            base->write(token,local,id,42)!=YR_SIM_REJECTED) return 4;
        if (put(token,local,id,0)!=1 || base->read(token,local,id,&out)!=1 || out!=0) return 5;
        out=73;
        if (get(token,global,id,&out)!=YR_VARIABLE_MISSING || out!=0 ||
            put(token,global,id,INT32_MIN)!=1 || put(token,global,id,INT32_MIN)!=1) return 6;
        if (get(token,local,id,&out)!=1 || out!=0 || base->write(token,local,id,INT32_MAX)!=1) return 7;
        if (put(token,local,0,1)!=1 || put(token,global,0,-1)!=1 ||
            put(token,local,0,0)!=1) return 8;
        return restored(token) ? 0:9;
    }
    bool restored(uint64_t token) const noexcept {
        int32_t out=73;
        return base && get && get(token,0,INT32_MAX,&out)==1 && out==INT32_MAX &&
            get(token,1,INT32_MAX,&out)==1 && out==INT32_MIN &&
            base->read(token,0,0,&out)==1 && out==0 &&
            base->read(token,1,0,&out)==1 && out==-1 &&
            get(token,1,INT32_MAX-1,&out)==YR_VARIABLE_MISSING && out==0;
    }
};
}

struct VariableProbe {
    ScenarioCheck::Access service;
    uint64_t previous{};
    enum Stage { Inactive, Fresh, Restored } stage{};
    unsigned visits{};
};
static VariableProbe* variableProbe;

static void __cdecl CheckVariableCallback(void* context,uint64_t token)
{
    auto& test=*static_cast<VariableProbe*>(context);
    const auto& api=test.service;
    namespace M=GameExtensions::MapRules;
    Verify(token && token!=test.previous && api.denied(test.previous),"I008 distinct token and expired access");
    ++test.visits;
    test.previous=token;
    if (test.stage==VariableProbe::Inactive) {
        Verify(api.inactive(token),"I008 inactive scenario rejects a valid token");
        int32_t missing=73;
        Verify(api.put(token,0,INT_MAX,-1)==YR_SIM_REJECTED && !M::Insertions(false),
            "I009 inactive local write rejected without insertion");
        Verify(api.get(token,1,INT_MAX,&missing)==YR_SIM_REJECTED && missing==73,
            "I010 inactive global read leaves output untouched");
        return;
    }
    if (test.stage==VariableProbe::Restored) {
        Verify(api.restored(token) && M::Event(502,INT_MAX-1,"7") &&
            !Scen->LocalFlags[0].Value && Scen->GlobalFlags[0].Value,
            "I011 restored full-width values and mirrors on a new token");
        return;
    }
    Verify(!api.fresh(token) && !Scen->LocalFlags[0].Value && Scen->GlobalFlags[0].Value,
        "I009 fresh sparse variables through the SDK consumer");
    const auto* timer=M::TimerVariable(false,INT_MAX);
    const auto before=M::SyncWord();
    Scen->IsGlobalChanged=false;
    Verify(api.put(token,1,INT_MAX-1,3)==YR_SIM_QUEUE_FULL && !M::TimerVariable(true,INT_MAX-1) &&
        !Scen->IsGlobalChanged && M::SyncWord()==before && !M::CanAddBanner(),
        "I010 reserve the global checkpoint before consuming the final slot");
    Verify(api.put(token,0,INT_MAX-1,7)==1 && M::TimerVariable(false,INT_MAX)==timer &&
        timer && *timer==INT_MAX && before!=M::SyncWord(),"I010 exact final local slot preserves timer");
    const auto full=M::SyncWord();
    int32_t value=73;
    Verify(api.get(0,1,0,&value)==YR_SIM_DENIED && value==73,
        "I010 unauthorized global read leaves output untouched");
    {
        GameExtensions::ReadOnlyScope guard;
        Verify(api.get(token,1,0,&value)==YR_SIM_DENIED && value==73 &&
            api.put(token,1,0,0)==YR_SIM_DENIED && Scen->GlobalFlags[0].Value,
            "I010 I011 read-only scope blocks global read and change");
    }
    Scen->IsGlobalChanged=false;
    Verify(api.put(token,0,1,3)==YR_SIM_QUEUE_FULL && !M::TimerVariable(false,1) &&
        api.put(token,0,INT_MAX-1,7)==1 && !Scen->IsGlobalChanged && full==M::SyncWord(),
        "I010 exhausted budget rejects new keys without preventing updates");
    Verify(api.put(token,0,INT_MAX-1,-9)==1 && Scen->IsGlobalChanged && M::SyncWord()!=full &&
        api.get(token,0,INT_MAX-1,&value)==1 && value==-9 &&
        api.put(token,0,INT_MAX-1,7)==1 && M::SyncWord()==full,
        "I009 full local replacement changes and restores live value and checksum");
    Scen->IsGlobalChanged=false;
    Verify(api.put(token,1,0,0)==1 && Scen->IsGlobalChanged && !Scen->GlobalFlags[0].Value &&
        api.get(token,1,0,&value)==1 && !value && M::SyncWord()!=full,
        "I010 I011 global zero is a hit with a changed mirror at capacity");
    const auto zero=M::SyncWord();
    Scen->IsGlobalChanged=false;
    Verify(api.put(token,1,0,0)==1 && !Scen->IsGlobalChanged && M::SyncWord()==zero &&
        api.get(token,1,0,&value)==1 && !value,
        "I011 equal zero write raises no second change signal");
    Verify(api.put(token,1,0,-1)==1 && Scen->IsGlobalChanged && Scen->GlobalFlags[0].Value &&
        M::SyncWord()==full && api.restored(token),
        "I011 restore original global value and checksum before save");
}

static void OnVariableNotice(const Native::MapNotice&) noexcept
{
    Verify(Bridge::Invoke(CheckVariableCallback,variableProbe),"I008 authorized variable callback");
}

static void CheckVariableRoundTrip()
{
    using namespace GameExtensions;
    namespace M=GameExtensions::MapRules;
    auto* prior=RuleINI;
    const auto mode=Session.Type;
    const bool changed=Scen->IsGlobalChanged;
    const bool local=Scen->LocalFlags[0].Value, global=Scen->GlobalFlags[0].Value;
    CCINIClass rules,map;
    RuleINI=&rules;
    Session.Type=GAME_NORMAL;
    M::ResetCampaign();
    VariableProbe test;
    variableProbe=&test;
    auto publish=[&](VariableProbe::Stage stage) {
        test.stage=stage;
        Native::Engine::SimulationBatch batch;
        Native::Detail::mapEvents.Publish({75,-1,-1,Native::Scenario()});
    };
    Native::Engine::Transition start(Native::Phase::Initializing);
    Verify(start.Begin(GAME_NORMAL),"I008 start empty scenario");
    start.Commit();
    test.service.connect(&sdkServices);
    Verify(Native::ObserveSimulationMap(31,OnVariableNotice),"I008 subscribe to variable test");
    publish(VariableProbe::Inactive);
    ConfigureScenarioDisplay(&map);
    // Simulate a nearly full static payload by adjusting the declared word
    // count. No large allocation, fabricated entries or saved fixture header.
    NativeSave::PolicyBlock budget;
    M::SetBudget(budget.header);
    const uint64_t room=7*sizeof(NativeSave::VariableEntry);
    const auto remainder=budget.PayloadLimit-budget.Bytes()-room;
    Verify(remainder<=budget.PayloadLimit && remainder%sizeof(uint32_t)==0,"I010 aligned policy budget");
    budget.header.unitCrateRerolls=uint32_t(remainder/sizeof(uint32_t));
    M::SetBudget(budget.header);
    publish(VariableProbe::Fresh);
    M::StoreGlobals();
    const auto word=M::SyncWord();
    NativeSave::PolicyBlock saved,readback;
    ILockBytesPtr bytes;
    IStoragePtr file;
    Verify(SUCCEEDED(CreateILockBytesOnHGlobal(nullptr,TRUE,&bytes)) &&
        SUCCEEDED(StgCreateDocfileOnILockBytes(bytes,STGM_CREATE|STGM_READWRITE|STGM_SHARE_EXCLUSIVE,0,&file)) &&
        NativeSave::CapturePolicy(saved) && saved.Write(file) &&
        readback.Read(file,NativeSave::PolicyVersion(),saved.header.mapVersion) &&
        NativeSave::MatchesPolicyTypes(readback),"I010 persist variable payload via policy stream");
    {
        // Damage the first local value in the in-memory stream only. Never
        // publish the failed staging object or replace the good readback.
        using namespace NativeSave;
        IStreamPtr damaged;
        LARGE_INTEGER pos{};
        pos.QuadPart=sizeof(PolicyHeader)+
            (saved.data.size()+saved.warheads.size()+saved.weapons.size())*sizeof(PolicyEntry)+
            (saved.unitCrateRerollValues.size()+saved.powerPlantDamageFactors.size())*sizeof(uint32_t)+
            offsetof(VariableEntry,value);
        const int32_t poison=37;
        Verify(!saved.variables.scope[0].empty() && saved.variables.scope[0][0].index==0 &&
            saved.variables.scope[0][0].value==0 &&
            SUCCEEDED(file->OpenStream(PolicyStream,nullptr,STGM_WRITE|STGM_SHARE_EXCLUSIVE,0,&damaged)) &&
            SUCCEEDED(damaged->Seek(pos,STREAM_SEEK_SET,nullptr)) &&
            SUCCEEDED(Write_Exact(damaged,&poison,sizeof(poison))),"I009 corrupt only the saved local zero");
        damaged.Release();
        PolicyBlock rejected;
        int live=73;
        Verify(!rejected.Read(file,PolicyVersion(),saved.header.mapVersion) &&
            !rejected.variables.scope[0].empty() && rejected.variables.scope[0][0].value==poison &&
            !restoringPolicy && M::Get(false,0,live) && !live && !Scen->LocalFlags[0].Value &&
            M::SyncWord()==word && readback.variables.scope[0][0].value==0,
            "I009 corrupt variable stream rejected before altering the live scenario");
    }
    test.service={};
    ClearScenarioDisplay();
    M::ResetCampaign();
    Native::Engine::Transition load(Native::Phase::Loading);
    Verify(load.Begin(GAME_NORMAL),"I011 reload variable scenario");
    {
        NativeSave::PolicyRestore restore(readback);
        ConfigureScenarioDisplay(&map);
    }
    load.Commit();
    test.service.connect(&sdkServices);
    Verify(Native::ObserveSimulationMap(31,OnVariableNotice),"I011 bind the restored scenario");
    publish(VariableProbe::Restored);
    Verify(test.visits==3 && word==M::SyncWord() && test.service.denied(test.previous) &&
        !M::Insertions(true) && !M::Insertions(false),"I011 stable checksum and no stale callbacks");
    test.service={};
    Native::Engine::Retire();
    variableProbe=nullptr;
    ClearScenarioDisplay();
    M::ResetCampaign();
    Scen->LocalFlags[0].Value=local;
    Scen->GlobalFlags[0].Value=global;
    Scen->IsGlobalChanged=changed;
    Session.Type=mode;
    RuleINI=prior;
}

// Exercise the existing per-object book, including the source ID. No SDK
// handles, derived counts or plugin-private data are added to the stream.
static void CheckEffectRestore(HouseClass& owner, UnitTypeClass& type, Vehicle& source)
{
    namespace Ref = GameExtensions::TechnoRefs;
    using namespace GameExtensions;
    Vehicle original, restored, broken;
    original.Class = restored.Class = broken.Class = &type;
    original.House = restored.House = broken.House = &owner;
    original.IsActive = restored.IsActive = true;
    original.IsInLimbo = restored.IsInLimbo = false;
    original.Strength = restored.Strength = 60;
    YRpp::Reader sdk;
    sdk.Connect(&sdkServices);
    int32_t count = 99;
    const auto old = Ref::Make(original);
    StreamFixture data, shortWrite;
    shortWrite.shortWriteOn = 3;
    Verify(ApplyPhobosEffect(original,"S8FX",30,&source,11) &&
        ApplyPhobosEffect(original,"S8FX",40,&source,12) &&
        sdk.ReadEffects(old,count) == YR_TECHNO_OK && count == 1 &&
        FAILED(Obs::Save(original,&shortWrite)) && SUCCEEDED(Obs::Save(original,&data)),
        "S8 two sources of one type, short write, current stream");
    { Native::Engine::Transition rejected(Native::Phase::Loading); }
    Verify(sdk.ReadEffects(old,count) == YR_TECHNO_OK && count == 1,
        "S8 preflight rejection leaves current book readable");
    // This fixture contains only the Phobos book. Corrupt one field of the
    // header or first layer, then restore its bytes and retry on the same recipient.
    const auto corrupt = [&]<class T>(int offset, T expected, T replacement) {
        LARGE_INTEGER pos{};
        pos.QuadPart = offset;
        ULONG n{};
        T before{};
        const auto put = [&](T value) {
            return SUCCEEDED(data.Seek(pos,STREAM_SEEK_SET,nullptr)) &&
                SUCCEEDED(data.Write(&value,sizeof(value),&n)) && n == sizeof(value);
        };
        return SUCCEEDED(data.Seek(pos,STREAM_SEEK_SET,nullptr)) &&
            SUCCEEDED(data.Read(&before,sizeof(before),&n)) && n == sizeof(before) && before == expected &&
            put(replacement) && SUCCEEDED(data.Seek({},STREAM_SEEK_SET,nullptr)) &&
            Obs::Load(restored,&data) == STG_E_INVALIDHEADER && !restored.Observations && put(before);
    };
    // AE v4 writes five words (version, tag, layer count, level count, seed),
    // one converted flag, the SHP tween and the first layer (ID, start, end, invoker).
    constexpr int convertedOffset = 5*sizeof(uint32_t);
    constexpr int invokerOffset = convertedOffset + sizeof(uint8_t) + sizeof(GameExtensions::AttachSHPTween)
        + 64 + 2*sizeof(int64_t);
    Verify(corrupt(0,4,3) && corrupt(0,4,5) &&
        corrupt(convertedOffset,uint8_t{0},uint8_t{2}) &&
        sdk.ReadEffects(old,count) == YR_TECHNO_OK && count == 1,
        "S8 wrong version and invalid conversion marker publish nothing and keep the original readable");
    Verify(corrupt(invokerOffset,source.Fetch_ID(),-1) &&
        corrupt(invokerOffset+4,0,-1) && corrupt(invokerOffset+8,30,31) &&
        corrupt(invokerOffset+8,30,-1) && sdk.ReadEffects(old,count) == YR_TECHNO_OK && count == 1,
        "S8 malformed source, origin and lifetime rejected atomically before valid retry");
    Native::Engine::Transition restore(Native::Phase::Loading);
    Verify(restore.Begin(GAME_NORMAL) && sdk.ReadEffects(old,count) == YR_TECHNO_WRONG_PHASE && !count &&
        SUCCEEDED(data.Seek({},STREAM_SEEK_SET,nullptr)) && SUCCEEDED(Obs::Load(restored,&data)),
        "S8 block live reads until restore commits");
    restore.Commit();
    const auto current = Ref::Make(restored);
    Verify(sdk.ReadEffects(old,count) == YR_TECHNO_EXPIRED && !count &&
        sdk.ReadEffects(current,count) == YR_TECHNO_OK && count == 1 &&
        RemovePhobosEffect(restored,"S8FX",11) &&
        sdk.ReadEffects(current,count) == YR_TECHNO_OK && count == 1,
        "S8 old handle retired, fresh summary, independent channel removal");
    const int strength = source.Strength;
    source.Strength = 0;
    Verify(sdk.ReadEffects(current,count) == YR_TECHNO_OK && !count,
        "S8 restored invoker ID participates in discard");
    source.Strength = strength;
    STATSTG stat{};
    Verify(SUCCEEDED(data.Stat(&stat,STATFLAG_NONAME)) && stat.cbSize.QuadPart > 1,
        "S8 nonempty recipient stream");
    --stat.cbSize.QuadPart;
    Verify(SUCCEEDED(data.SetSize(stat.cbSize)) && SUCCEEDED(data.Seek({},STREAM_SEEK_SET,nullptr)) &&
        FAILED(Obs::Load(broken,&data)) && !broken.Observations &&
        sdk.ReadEffects(current,count) == YR_TECHNO_OK && count == 1,
        "S8 truncated final record publishes nothing and preserves other recipients");
    sdk.Disconnect();
    Verify(sdk.ReadEffects(current,count) == YRpp::Unavailable && !count,
        "S8 disconnected summary is unavailable");
    original.IsInLimbo = restored.IsInLimbo = true;
    original.Class = restored.Class = broken.Class = nullptr;
    original.House = restored.House = broken.House = nullptr;
}

static void CheckCommands(Probe& p,uint64_t token)
{
    const auto* effects=Bridge::Effects();
    const auto* variables=Bridge::Variables();
    Verify(variables->struct_size>=sizeof(YR_ScenarioUpsertV1),"I008 scenario variable suffix published");
    const auto* sparse=reinterpret_cast<const YR_ScenarioUpsertV1*>(variables);
    const auto* reader=GameExtensions::TechnoRefs::Reader();
    int32_t n=99;
    Verify(sparse->put && sparse->get_or_zero &&
        sparse->put(p.previous,0,902,5)==YR_SIM_DENIED &&
        sparse->get_or_zero(p.previous,0,902,&n)==YR_SIM_DENIED && n==99,
        "I008 expired token cannot read or create");
    const YR_EffectItemV1 items[]={{"FX",12,0,-1,-1,0},{"FX",21,0,-1,-1,0}};
    const char* groups[]={"Alpha","Beta","alpha"};
    Verify(effects->attach(0,&p.ref,nullptr,items,2,&n)==YR_SIM_DENIED &&
        effects->detach(p.previous,&p.ref,1,groups,3,&n)==YR_SIM_DENIED &&
        effects->transfer(p.previous,&p.ref,&p.other,&n)==YR_SIM_DENIED &&
        variables->write(p.previous,0,901,1)==YR_SIM_DENIED &&
        variables->read(0,0,901,&n)==YR_SIM_DENIED && n==99,"no stale command token");
    if (p.authorized) return;
    const YRpp::Simulation::Commands commands(p.simulation,token);
    auto stale=p.ref;
    ++stale.registration;
    Verify(commands.Transfer(p.ref,p.ref,n)==YR_SIM_BAD_ARGUMENT &&
        commands.Attach(p.ref,&stale,items,1,n)==YR_SIM_EXPIRED &&
        commands.Detach(p.ref,0,nullptr,0,n)==YR_SIM_BAD_ARGUMENT &&
        commands.ReadVariable(2,901,n)==YR_SIM_BAD_ARGUMENT &&
        commands.ReadVariable(0,902,n)==YR_SIM_REJECTED && n==99,"commands validate before mutation");
    Verify(commands.ReadVariable(0,901,n)==1 && n==0 &&
        commands.ReadVariable(1,901,n)==1 && n==-30 &&
        commands.WriteVariable(0,901,100001)==1 &&
        commands.ReadVariable(0,901,n)==1 && n==100001 &&
        commands.ReadVariable(1,901,n)==1 && n==-30,"sparse variables preserve scope and signed width");
    Scen->IsGlobalChanged=false;
    Verify(commands.WriteVariable(0,901,100001)==1 && !Scen->IsGlobalChanged,
        "equal variable writes do not signal a second change");
    namespace M=GameExtensions::MapRules;
    const auto word=M::SyncWord();
    const auto* previous=M::TimerVariable(false,901);
    n=99;
    Verify(sparse->get_or_zero(token,2,902,&n)==YR_SIM_BAD_ARGUMENT &&
        sparse->get_or_zero(token,0,-1,&n)==YR_SIM_BAD_ARGUMENT && n==99 &&
        sparse->get_or_zero(token,0,902,nullptr)==YR_SIM_BAD_ARGUMENT &&
        sparse->put(token,0,-1,5)==YR_SIM_BAD_ARGUMENT && sparse->put(token,2,1,5)==YR_SIM_BAD_ARGUMENT,
        "I008 reject invalid input without writes");
    {
        GameExtensions::ReadOnlyScope scope;
        Verify(sparse->put(token,0,902,5)==YR_SIM_DENIED &&
            sparse->get_or_zero(token,0,902,&n)==YR_SIM_DENIED && n==99,"I009 read-only callback denied");
    }
    Verify(sparse->get_or_zero(token,0,902,&n)==YR_VARIABLE_MISSING && !n &&
        variables->write(token,0,902,1)==YR_SIM_REJECTED && !M::TimerVariable(false,902) &&
        M::SyncWord()==word && !Scen->IsGlobalChanged,"I008 missing is zero without insertion");
    Verify(sparse->put(token,0,902,0)==1 && Scen->IsGlobalChanged && M::SyncWord()!=word &&
        sparse->get_or_zero(token,0,902,&n)==1 && n==0,"I009 create zero exactly once");
    const auto* created=M::TimerVariable(false,902);
    Scen->IsGlobalChanged=false;
    Verify(sparse->put(token,0,902,0)==1 && !Scen->IsGlobalChanged &&
        sparse->put(token,1,INT_MAX,INT_MIN)==1 &&
        sparse->get_or_zero(token,1,INT_MAX,&n)==1 && n==INT_MIN &&
        sparse->get_or_zero(token,0,INT_MAX,&n)==YR_VARIABLE_MISSING && !n &&
        sparse->put(token,0,2,1)==1 && Scen->LocalFlags[2].Value &&
        sparse->put(token,0,2,0)==1 && !Scen->LocalFlags[2].Value &&
        sparse->put(token,0,902,35)==1 && created && *created==35 && previous && *previous==100001 &&
        M::TimerVariable(false,901)==previous && M::TimerVariable(false,902)==created,
        "I010 I011 sparse scope, stable timers, mirror and equal update");
    Verify(commands.Attach(p.ref,nullptr,items,2,n)==1 && n==2 &&
        reader->read_effect_summary(&p.ref,&n)==YR_TECHNO_OK && n==1 &&
        commands.Attach(p.other,&p.ref,items,1,n)==1 && n==1 &&
        commands.Transfer(p.ref,p.other,n)==YR_SIM_REJECTED &&
        commands.Detach(p.other,YR_EFFECT_GROUP,groups,3,n)==1 && n==1 &&
        commands.Transfer(p.ref,p.other,n)==1 && n==2,
        "stack conflict rolls back, overlapping groups match once, retry preserves two layers");
    const char* names[]={"fx"};
    Verify(reader->read_effect_summary(&p.ref,&n)==YR_TECHNO_OK && !n &&
        reader->read_effect_summary(&p.other,&n)==YR_TECHNO_OK && n==1 &&
        commands.Detach(p.other,YR_EFFECT_TYPE,names,1,n)==1 && n==2 &&
        reader->read_effect_summary(&p.other,&n)==YR_TECHNO_OK && !n &&
        reader->read_effect_summary(&stale,&n)==YR_TECHNO_EXPIRED,"distinct active types and expiry");
    const YR_EffectItemV1 delayed{"FX",20,5,-1,-1,1};
    Verify(commands.Attach(p.ref,nullptr,&delayed,1,n)==1 && n==1 &&
        reader->read_effect_summary(&p.ref,&n)==YR_TECHNO_OK && !n &&
        commands.Transfer(p.ref,p.other,n)==1 && !n &&
        commands.Detach(p.ref,YR_EFFECT_TYPE,names,1,n)==1 && n==1,
        "delayed self-owned effects are neither counted nor transferred");
}

void __cdecl Unexpected(void*, uint64_t) { Verify(false,"unexpected simulation entry"); }

void __cdecl Authorized(void* context, uint64_t token)
{
    auto& p = *static_cast<Probe*>(context);
    CheckCommands(p,token);
    const YRpp::Simulation::Commands commands(p.simulation,token);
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
        commands.RandomRange(-4,-4,out) == YR_SIM_SAMPLED && out == -4 &&
        Scen->RandomNumber.Diagnostic_State_Hash() == before,
        "denied, invalid and constant random ranges consume nothing");
    auto expected = Scen->RandomNumber;
    const auto sample = expected(-10,40);
    Verify(commands.RandomRange(-10,40,out) == YR_SIM_SAMPLED && out == sample &&
        Scen->RandomNumber.Diagnostic_State_Hash() == expected.Diagnostic_State_Hash(),
        "simulation draws exactly once from the saved scenario stream");
    auto stale = p.ref;
    ++stale.registration;
    YRpp::Simulation::CaptureEvent event(p.simulation, token);
    Verify(api->defer_capture(token,&p.ref,p.slot,p.id,2) == YR_SIM_BAD_ARGUMENT &&
        event.DeferCapture(p.ref,p.slot,p.id+1,false) == YR_SIM_EXPIRED &&
        event.DeferCapture(stale,p.slot,p.id,false) == YR_SIM_EXPIRED &&
        event.DeferCapture(p.ref,p.slot,p.id,false) == YR_SIM_QUEUED &&
        event.DeferCapture(p.ref,p.slot,p.id,false) == YR_SIM_DENIED,
        "S7 validate identities and queue the live request once");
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

#include "p01_riders_check.inc"
static void CheckSimulationBridge(HouseClass& player)
{
    using namespace SimulationBridgeCheck;
    CheckVariableRoundTrip();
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
    rules.Put_String("AttachEffectTypes","2","S8FX");
    rules.Put_String("S8FX","Duration","30");
    rules.Put_String("S8FX","Cumulative","yes");
    rules.Put_String("S8FX","Cumulative.MaxCount","2");
    rules.Put_String("S8FX","DiscardOn","InvokerDie");
    rules.Put_String("AttachEffectTypes","3","E3WATCH");
    rules.Put_String("E3WATCH","Duration","12");
    rules.Put_String("E3WATCH","Powered","yes");
    rules.Put_String("E3WATCH","SpeedMultiplier","1.5");
    rules.Put_String("E3WATCH","DiscardOn","Health,Ammo");
    rules.Put_String("E3WATCH","DiscardOn.Health.BelowPercent","0.40");
    rules.Put_String("E3WATCH","DiscardOn.Ammo.MinimumAmount","3");
    rules.Put_String("AttachEffectTypes","4","E6PASSIVE");
    rules.Put_String("E6PASSIVE","Duration","12");
    rules.Put_String("E6PASSIVE","DiscardOn","Drain,Selling,InRange");
    rules.Put_String("E6PASSIVE","DiscardOn.RangeOverride","256");
    rules.Put_String("SIM_TEST","Passenger.AttachEffect.AttachTypes","FX");
    rules.Put_String("LATEFX","Duration","12");
    rules.Put_String("LATEFX","ROFMultiplier","0.5");
    rules.Put_String("FX","Duration","30");
    rules.Put_String("FX","Groups","Alpha,Beta");
    rules.Put_String("FX","Cumulative","yes");
    rules.Put_String("FX","Cumulative.MaxCount","2");
    // Separate shared definitions keep the absolute-frame controls independent
    // of the AttachEffectTypes entries and their per-object clocks.
    rules.Put_String("AETypes","1","LATEAE");
    rules.Put_String("LATEAE","Duration","12");
    rules.Put_String("LATEAE","ROFMultiplier","0.5");
    rules.Put_String("AETypes","2","FXAE");
    rules.Put_String("FXAE","Duration","30");
    rules.Put_String("FXAE","Cumulative","yes");
    rules.Put_String("FXAE","Cumulative.MaxCount","2");
    rules.Put_String("AETypes","3","E3AE");
    rules.Put_String("E3AE","Duration","12");
    rules.Put_String("E3AE","Powered","yes");
    rules.Put_String("E3AE","SpeedMultiplier","1.5");
    rules.Put_String("E3AE","DiscardOn","Health,Ammo");
    rules.Put_String("E3AE","DiscardOn.Health.BelowPercent","0.40");
    rules.Put_String("E3AE","DiscardOn.Ammo.MinimumAmount","3");
    rules.Put_String("SIM_TEST","UIDescription","RulesName");
    rules.Put_String("SIM_TEST","LowSelectionPriority","yes");
    rules.Put_String("SIM_TEST","DeployForbidTypes","SIM_BLOCK");
    map.Put_String("SIM_TEST","DeployForbidTypes","sim_soldier,INVALID_TYPE");
    rules.Put_String("SIM_GUN","LowDeployPriority","yes");
    rules.Put_String("General","BuildingGuardRetryDelay","8,10");
    rules.Put_String("General","UnitPowerDrain","yes");
    rules.Put_String("General","HoverDrownable","no");
    rules.Put_String("General","InfantryGainSelfHealCap","6");
    rules.Put_String("SIM_PAD","GuardRetryDelay","3,4");
    rules.Put_String("General","CleanUpAirBarrier","17");
    rules.Put_String("General","RallyPointIgnoreReachability","yes");
    rules.Put_String("General","BuildingStartFacing","111");
    rules.Put_String("General","BuildingStartFacing.Random","yes");
    rules.Put_String("AudioVisual","NoAlphaImageOnBuildup","yes");
    rules.Put_String("SIM_A","ConsideredVehicle","yes");
    rules.Put_String("SIM_A","StartFacing","255");
    map.Put_String("SIM_A","StartFacing.Random","no");
    map.Put_String("SIM_A","NoAlphaImageOnBuildup","no");
    rules.Put_String("SIM_A","SellBuildupLength","11");
    rules.Put_String("SIM_A","DeployFireDelay","9");
    rules.Put_String("SIM_A","IsDestroyableObstacle","yes");
    rules.Put_String("SIM_A","RallySpeedType","Track");
    rules.Put_String("SIM_A","RallyMovementZone","Destroyer");
    rules.Put_String("SIM_A","TurretAnim.IdleFrames","2");
    rules.Put_String("SIM_A","TurretAnim.LowPowerIdleFrames","3");
    rules.Put_String("SIM_A","TurretAnim.FiringFrames","4");
    rules.Put_String("SIM_A","TurretAnim.LowPowerFiringFrames","5");
    rules.Put_String("SIM_A","TurretAnim.IdleRate","3");
    rules.Put_String("SIM_A","TurretAnim.FiringRate","2");
    rules.Put_String("SIM_FILTER","DrainMoneyFrameDelay","1");
    rules.Put_String("SIM_FILTER","DrainMoneyAmount","40");
    map.Put_String("SIM_FILTER","DrainMoneyAmount","15");
    rules.Put_String("SIM_PAD","BunkerStateUpdateDelay","7");
    rules.Put_String("SIM_PAD","BunkerDamageMultiplier","1.5");
    rules.Put_String("SIM_PAD","BunkerROFMultMultiplier","2");
    rules.Put_String("SIM_PAD","OccupyDamageMultiplier","0.75");
    rules.Put_String("SIM_PAD","SpySat.Powered","yes");
    rules.Put_String("SIM_PAD","SpyEffect.RadarJamDuration","91");
    rules.Put_String("SIM_MAIN","SpyEffect.VictimSuperWeapon","SIM_READY");
    rules.Put_String("SIM_SOLDIER","Engineer.CaptureDelay","75");
    rules.Put_String("SIM_SOLDIER","Engineer.CaptureDelay.IgnoreNeutral","yes");
    rules.Put_String("SIM_SOLDIER","Engineer.CaptureProgress.Offset","3,-4");
    rules.Put_String("SIM_RE","ElectricAssaultLevel","3");
    rules.Put_String("SIM_PAD","Overpower.KeepOnline","4");
    rules.Put_String("SIM_PAD","Overpower.ChargeWeapon","-1");
    rules.Put_String("SIM_PAD","SpyEffect.VictimSuperWeapon","SIM_KILL");
    rules.Put_String("SIM_PAD","SpyEffect.InfiltratorSuperWeapon","SIM_READY");
    rules.Put_String("SIM_PAD","Units.RepairStep","8");
    rules.Put_String("SIM_PAD","Units.UseRepairCost","no");
    rules.Put_String("SIM_PAD","Units.RepairRate","0.5");
    rules.Put_String("SIM_PAD","DisableDamageSound","yes");
    rules.Put_String("SIM_PAD","EVA.Sold","EVA_SiteSold");
    rules.Put_String("SIM_GUN","BunkerableAnyway","yes");
    rules.Put_String("SIM_GUN","ExtraBunkerDamageMultiplier","2");
    rules.Put_String("SIM_GUN","ExtraBunkerROFMultiplier","0.5");
    rules.Put_String("SIM_GUN","HoverDrownable","yes");
    rules.Put_String("SIM_GUN","SelfHealGainType","infantry");
    rules.Put_String("SIM_MOD","GuardRetryDelay","4junk");
    rules.Put_String("SIM_MOD","AI.Power","35");
    rules.Put_String("SIM_MOD","SpySat.Powered","no");
    rules.Put_String("AudioVisual","EVA.WeCaptureABuilding","EVA_GainSite");
    rules.Put_String("AudioVisual","EVA.OurBuildingIsCaptured","EVA_LoseSite");
    rules.Put_String("AudioVisual","Pips.SelfHeal.Units","10,12");
    rules.Put_String("AudioVisual","Pips.SelfHeal.Units.Offset","42,-43");
    rules.Put_String("AI","EnablePowerSurplus","yes");
    rules.Put_String("AI","PowerSurplus.ScaleToDrainAmount","100");
    rules.Put_String("SIM_BLOCK","HighDeployPriority","yes");
    rules.Put_String("AudioVisual","SelectionFlashDuration","9");
    rules.Put_String("General","BuildingTypeSelectable","no");
    map.Put_String("General","BuildingTypeSelectable","yes");
    RA2MDINI.Put_String("Phobos","ShowFlashOnSelecting","yes");
    RA2MDINI.Put_String("Phobos","ShowPlacementPreview","yes");
    RA2MDINI.Put_String("Phobos","DrawAdjacentBoundary","yes");
    rules.Put_String("AudioVisual","PlacementPreview","yes");
    rules.Put_String("AudioVisual","PlacementPreview.Translucency","50");
    rules.Put_String("AudioVisual","PlacementGrid.Translucency","25");
    rules.Put_String("AudioVisual","PlacementGrid.TranslucencyWithPreview","75");
    rules.Put_String("AudioVisual","PlacementGrid.Expand","yes");
    rules.Put_String("AudioVisual","BuildRange.Fill","yes");
    rules.Put_String("AudioVisual","BuildRange.DisableYellow","yes");
    rules.Put_String("AudioVisual","BuildRange.Color.Legal","37,44,5");
    map.Put_String("AudioVisual","BuildRange.FillOpacity","104");
    map.Put_String("AudioVisual","BuildRange.RefreshFrames","0");
    rules.Put_String("AudioVisual","PlacementGrid.LandFrames","7, 3, 2");
    map.Put_String("AudioVisual","PlacementGrid.WaterFrames","8, 4, 6");
    rules.Put_String("SIM_A","PlacementPreview.Shape","tower.shp");
    rules.Put_String("SIM_A","PlacementPreview.Palette","tower.pal");
    map.Put_String("SIM_A","PlacementPreview.Remap","no");
    map.Put_String("SIM_A","PlacementPreview.ShapeFrame","3");
    map.Put_String("SIM_A","PlacementPreview.Offset","6, -7, 8");
    map.Put_String("SIM_A","PlacementPreview.Translucency","0");
    map.Put_String("SIM_B","PlacementPreview","no");
    map.Put_String("SIM_C","PlacementPreview.Offset","55, 8, bad");
    rules.Put_String("SIM_TEST","DamagedSpeed","90%");
    map.Put_String("SIM_TEST","DamagedSpeed","75%");
    rules.Put_String("General","DamagedSpeed","60%");
    rules.Put_String("General","Parasite.AllowWaterExit","yes");
    rules.Put_String("General","AmphibiousEnter","yes");
    rules.Put_String("General","OpenTopped.IgnoreRangefinding","yes");
    rules.Put_String("General","BuildingRadioLink.SyncOwner","no");
    rules.Put_String("General","ChronoSparkleDisplayDelay","12");
    rules.Put_String("SIM_FILTER","BuildingRadioLink.SyncOwner","yes");
    rules.Put_String("SIM_FILTER","ExcludeFromMultipleFactoryBonus","yes");
    rules.Put_String("SIM_FILTER","BarracksExitCell"," -1, 2");
    rules.Put_String("General","InfantryAutoDeploy","yes");
    rules.Put_String("SIM_SOLDIER","InfantryAutoDeploy","yes");
    map.Put_String("SIM_SOLDIER","InfantryAutoDeploy","no");
    rules.Put_String("General","StopPlanningOnEnter","yes");
    map.Put_String("General","StopPlanningOnEnter","no");
    rules.Put_String("General","ProneSpeed.Crawls","0.875");
    rules.Put_String("General","HarvesterDumpAmount","3.5");
    map.Put_String("SIM_TEST","HarvesterDumpAmount","1.25");
    map.Put_String("SIM_GUN","HarvesterDumpAmount","0");
    rules.Put_String("General","ParadropDelay","7");
    map.Put_String("SIM_WING","ParadropEndDelay","-1");
    rules.Put_String("SIM_WING","CrashSpin.Multiplier","2");
    map.Put_String("SIM_WING","CrashSpin.Multiplier","0");
    map.Put_String("SIM_ROTOR","CrashSpin.Multiplier","1.7");
    map.Put_String("SIM_HOVER","ParadropEndDelay","2147483647");
    map.Put_String("SIM_HOVER","ParadropDelay","-2");
    map.Put_String("SIM_ROTOR","ParadropDelay","3");
    map.Put_String("SIM_ROTOR","LandingDir","-1");
    map.Put_String("SIM_SOLDIER","ProneSpeed","50%");
    rules.Put_String("General","SaveVariablesOnScenarioEnd","yes");
    rules.Put_String("SIM_FILTER","Grinding.AllowAllies","yes");
    rules.Put_String("SIM_FILTER","Grinding.AllowOwner","no");
    rules.Put_String("SIM_TEST","Parasite.AllowWaterExit","no");
    rules.Put_String("SIM_TEST","OpenTopped.IgnoreRangefinding","no");
    rules.Put_String("SIM_TEST","AmphibiousEnter","no");
    rules.Put_String("SIM_TEST","IronCurtain.KeptOnDeploy","yes");
    rules.Put_String("SIM_TEST","ForceShield.KeptOnDeploy","yes");
    rules.Put_String("SIM_TEST","Deploy.NoTiberium","yes");
    rules.Put_String("SIM_TEST","Ammo.Shared","yes");
    rules.Put_String("SIM_TEST","Ammo.Shared.Group","3");
    rules.Put_String("SIM_TEST","FiringByPassMovingCheck","yes");
    rules.Put_String("SIM_TEST","KeepTargetOnMove","yes");
    rules.Put_String("SIM_TEST","KeepTargetOnMove.Weapon","1");
    rules.Put_String("SIM_TEST","KeepTargetOnMove.ExtraDistance","0.25");
    map.Put_String("SIM_TEST","KeepTargetOnMove.ExtraDistance","0.75");
    map.Put_String("SIM_TEST","KeepTargetOnMove.NoMorePursuit","no");
    rules.Put_String("SIM_CRAWL","FiringByPassMovingCheck","yes");
    rules.Put_String("SIM_SOLDIER","FiringByPassMovingCheck","yes");
    map.Put_String("SIM_SOLDIER","FiringByPassMovingCheck","no");
    rules.Put_String("SIM_CRAWL","ApproachTarget.PursuitTarget","no");
    map.Put_String("SIM_CRAWL","ApproachTarget.PursuitTarget","yes");
    map.Put_String("SIM_CRAWL","ApproachTarget.StopWhenInRange","yes");
    rules.Put_String("SIM_GUN","RateDown.Delay","3");
    rules.Put_String("SIM_GUN","RateDown.Cover.AmmoBelow","1");
    rules.Put_String("SIM_GUN","RateDown.Cover.Value","5");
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
    rules.Put_String("SIM_KILL","TabIndex","2");
    map.Put_String("SIM_KILL","TabIndex","3");
    rules.Put_String("SIM_ABSENT","UseWeeds","yes");
    rules.Put_String("SIM_ABSENT","UseWeeds.Amount","10");
    rules.Put_String("SIM_ABSENT","UseWeeds.StorageTimer","yes");
    rules.Put_String("SIM_ABSENT","UseWeeds.ReadinessAnimationPercentage","60%");
    rules.Put_String("SIM_KILL","SW.Range","-1");
    rules.Put_String("SIM_KILL","Super.ResetRecharge","SIM_RESTART,SIM_READY,SIM_MISSING");
    rules.Put_String("SIM_KILL","Super.SetReady","sim_ready,SIM_ABSENT");
    rules.Put_String("General","ExtendedWeaponsFactory","yes");
    rules.Put_String("SIM_FILTER","WeaponsFactory.Dir","0");
    rules.Put_String("SIM_FILTER","ExitCoord","1280,256,0");
    rules.Put_String("SIM_FILTER","JumpjetExitCoord","512,256,480");
    rules.Put_String("SIM_GUN","ExitCoord","256,256,0");
    rules.Put_String("SIM_FILTER","Bib.Dir","6");
    rules.Put_String("SIM_FILTER","NumberImpassableRows.Dir","4");
    rules.Put_String("SIM_TEST","ExitThroughRoof","yes");
    rules.Put_String("SIM_GUN","ExitThroughRoof","no");
    rules.Put_String("SIM_MOD","PowersUp.Buildings","SIM_FILTER,SIM_PAD");
    rules.Put_String("SIM_MOD","PowersUp.Owner","self");
    rules.Put_String("SIM_MOD","AutoUpgrade","yes");
    rules.Put_String("SIM_MAIN","PlaceBuilding.Extra","yes");
    rules.Put_String("SIM_MAIN","PlaceBuilding.DirectionShape","turn.shp");
    rules.Put_String("SIM_MAIN","PlaceBuilding.DirectionPalette","turn.pal");
    rules.Put_String("SIM_D","PlaceBuilding.Extra","yes");
    rules.Put_String("SIM_D","PlaceBuilding.OnLand","SIM_A");
    rules.Put_String("SIM_D","PlaceBuilding.CountAsMain","no");
    rules.Put_String("SIM_MAIN","PlaceBuilding.OnLand","SIM_A,SIM_B,SIM_C,SIM_D");
    rules.Put_String("SIM_MAIN","PlaceBuilding.OnWater","SIM_W");
    rules.Put_String("SIM_PAD","AutoBuilding","yes");
    rules.Put_String("SIM_PAD","AutoBuilding.Gap","3");
    map.Put_String("SIM_PAD","AutoBuilding.Gap","2");
    rules.Put_String("SIM_ALL","PowersUp.Buildings","SIM_FILTER");
    rules.Put_String("SIM_ALL","PowersUp.Owner","enemies,allies,neutral");
    rules.Put_String("SIM_PAD","AircraftDockingDir","73");
    rules.Put_String("AudioVisual","PoseDir.Production","64");
    map.Put_String("AudioVisual","PoseDir.Field","91");
    rules.Put_String("SIM_RE","ReverseEngineer","yes");
    rules.Put_String("SIM_FILTER","FactoryPlant.AllowTypes","sim_test,SIM_BLOCK");
    rules.Put_String("SIM_FILTER","FactoryPlant.DisallowTypes","SIM_BLOCK");
    rules.Put_String("SIM_FILTER","FactoryPlant.MaxCount","1");
    rules.Put_String("SIM_FILTER","FactoryPlant.Powered","yes");
    rules.Put_String("AI","AI.BuildingPlanner","yes");
    rules.Put_String("SIM_KILL","LimboKill.IDs","3,3,4");
    rules.Put_String("SIM_KILL","LimboKill.Counts","1,9");
    map.Put_String("SIM_TEST","UIDescription","MapName");
    Scen->RandomNumber = Random2Class(123);
    UnitTypeClass type("SIM_TEST"), gun("SIM_GUN");
    std::unique_ptr<P01Riders::Types> p01;
    const bool p01All=std::getenv("YR_P01_RIDERS")!=nullptr;
    const bool p01Capture=std::getenv("YR_P01_CAPTURE")!=nullptr;
    if (p01All || p01Capture || std::getenv("YR_P01_D412")) p01=std::make_unique<P01Riders::Types>(rules);
    if (p01Capture) {
        rules.Put_String("P01_BOAT","NoQueueUpToEnter","yes");
        rules.Put_String("P01_BOAT","NoQueueUpToEnter.BoardDistance","384");
    }
    std::unique_ptr<WeaponTypeClass> p06Clock;
    if (std::getenv("YR_P6_WEAPON_CLOCK")) {
        p06Clock=std::make_unique<WeaponTypeClass>("SIM_P06CLOCK");
        rules.Put_String("SIM_P06CLOCK","Burst.Delays","0,7");
        rules.Put_String("SIM_P06CLOCK","ROF.RandomDelay","4,8");
        rules.Put_String("SIM_P06CLOCK","FireOnce.ResetSequence","no");
        rules.Put_String("SIM_P06CLOCK","TurretRecoil.Suppress","yes");
        rules.Put_String("SIM_P06CLOCK","DelayedFire.Duration","2");
        rules.Put_String("SIM_P06CLOCK","AddtionalDamage.GattlingValue","yes");
        rules.Put_String("SIM_P06CLOCK","AddtionalDamage.GattlingValue.Mult","1.5");
    }
    UnitTypeClass magazine("SIM_MAG");
    magazine.IsSimpleDeployer=true;
    magazine.MaxAmmo=5;
    magazine.Speed=SPEED_WINGED;
    magazine.MZone=MZONE_NORMAL;
    rules.Put_String("SIM_MAG","IsSimpleDeployer.ConsiderPathfinding","yes");
    magazine.DeploySound=magazine.UndeploySound=-1;
    rules.Put_String("SIM_MAG","Ammo.AutoDeployMinimumAmount","1");
    rules.Put_String("SIM_MAG","Ammo.AutoDeployMaximumAmount","4");
    rules.Put_String("SIM_MAG","Ammo.DeployUnlockMinimumAmount","2");
    map.Put_String("SIM_MAG","Ammo.AutoDeployMaximumAmount","3");
    rules.Put_String("SIM_MAG","Ammo.DeployUnlockMaximumAmount","5");
    rules.Put_String("SIM_MAG","Ammo.AddOnDeploy","2");
    rules.Put_String("SIM_MAG","IsSimpleDeployer.DisallowedLandTypes","Clear,Water");
    map.Put_String("SIM_MAG","IsSimpleDeployer.DisallowedLandTypes","Water,Beach");
    rules.Put_String("SIM_MAG","IsSimpleDeployer.DisallowOnBuildings","yes");
    gun.IsGattling=true;
    gun.RateDown=2;
    SuperWeaponTypeClass kill("SIM_KILL"),restart("SIM_RESTART"),ready("SIM_READY"),absent("SIM_ABSENT");
    UnitTypeClass denied("SIM_BLOCK"),unlisted("SIM_OUTSIDE");
    InfantryTypeClass soldier("SIM_SOLDIER"),crawler("SIM_CRAWL");
    soldier.IsCrawling=crawler.IsCrawling=true;
    // This fixture also exercises recursive production callbacks. Keep the
    // large type records off the game's normal thread stack.
    struct BuildingFixtures {
        HouseTypeClass country{"SIM_SCHOOL"};
        TerrainTypeClass ordinary{"SIM_LEAF"},tree{"SIM_TREE"},exception{"SIM_SOLID"};
        BuildingTypeClass academy{"SIM_ACADEMY"};
        BuildingTypeClass main{"SIM_MAIN"},a{"SIM_A"},b{"SIM_B"},c{"SIM_C"},d{"SIM_D"},water{"SIM_W"};
    };
    const auto sites=std::make_unique<BuildingFixtures>();
    sites->tree.IsTiberiumSpawn=true;
    rules.Put_String("General","Terrain.IsPassable","yes");
    rules.Put_String("General","Tibtree.CanBeBuiltOn","yes");
    rules.Put_String("SIM_SOLID","CanBeBuiltOn","yes");
    map.Put_String("SIM_SOLID","IsPassable","no");
    map.Put_String("SIM_SOLID","CanBeBuiltOn","no");
    rules.Put_String("SIM_TEST","CanBeBuiltOn","yes");
    auto& collegeCountry=sites->country;
    auto& college=sites->academy;
    college.FactoryRules.Vehicle=.75f;
    rules.Put_String(collegeCountry.Name(),"Academy.AllowCountryFilter","yes");
    std::unique_ptr<HouseTypeClass> extraCountries[32];
    for (int id = HouseTypes.Count(); id < 32; ++id) {
        char key[24];
        sprintf_s(key, "SIM_COUNTRY_%d", id);
        extraCountries[id] = std::make_unique<HouseTypeClass>(key);
    }
    rules.Put_String("SIM_COUNTRY_31","Academy.AllowCountryFilter","yes");
    rules.Put_String(college.Name(),"Academy.Country.Types.31","SIM_TEST,SIM_GUN");
    map.Put_String(college.Name(),"Academy.Country.Ignore.31","SIM_TEST");
    const auto slotName=std::to_string(int(collegeCountry.HeapID));
    rules.Put_String(college.Name(),("Academy.Country.Types."+slotName).c_str(),"SIM_TEST,SIM_GUN");
    map.Put_String(college.Name(),("Academy.Country.Ignore."+slotName).c_str(),"SIM_GUN");
    struct FilterFixtures {
        BuildingTypeClass restricted{"SIM_FILTER"}, pad{"SIM_PAD"}, part{"SIM_MOD"}, otherPart{"SIM_ALL"};
    };
    const auto filters=std::make_unique<FilterFixtures>();
    auto& restricted=filters->restricted;
    auto &shape=sites->main,&shapeA=sites->a,&shapeB=sites->b,&shapeC=sites->c,&shapeD=sites->d,&sea=sites->water;
    auto &pad=filters->pad,&part=filters->part,&otherPart=filters->otherPart;
    WarheadTypeClass reverse("SIM_RE");
    restricted.IsWeaponsFactory=true;
    restricted.ToBuild=RTTI_UNITTYPE;
    restricted.Naval=false;
    restricted.Upgrades=pad.Upgrades=2;
    part.BuildLimit=otherPart.BuildLimit=-1;
    pad.IsHelipad=true;
    pad.NumberOfDocks=1;
    RA2MDINI.Put_String("Phobos","ShowPowerPlantEnhancerRange","yes");
    rules.Put_String("AudioVisual","ShowPowerPlantEnhancerRange","no");
    map.Put_String("AudioVisual","ShowPowerPlantEnhancerRange","yes");
    rules.Put_String("SIM_FILTER","PowerPlantEnhancer.AffectTypes","SIM_PAD");
    rules.Put_String("SIM_FILTER","PowerPlantEnhancer.Amount","12");
    rules.Put_String("SIM_FILTER","PowerPlantEnhancer.Range","2.5");
    restricted.FactoryPlant=true;
    restricted.UnitsCostBonus=.5f;
    restricted.BuildLimit=0;
    Verify(kill.Read_INI(rules),"load native superweapon type for the protocol revocation fixture");
    AircraftTypeClass wing("SIM_WING"), rotor("SIM_ROTOR"), missile("SIM_MISS"), hover("SIM_HOVER");
    wing.IsRotorEquipped=hover.IsRotorEquipped=missile.IsRotorEquipped=false;
    rotor.IsRotorEquipped=true;
    wing.MissileSpawn=hover.MissileSpawn=rotor.MissileSpawn=false;
    missile.MissileSpawn=true;
    map.Put_String("SIM_HOVER","ThisIsAJumpjet","yes");
    AircraftTypeClass proxy("SIM_PROXY"),badProxy("SIM_BADJET");
    // Test order ownership and cleanup without initializing a map or COM
    // locomotors. Successful flight and landing require the game fixture.
    struct JetType final : UnitTypeClass {
        using UnitTypeClass::UnitTypeClass;
        mutable int attempts{};
        ObjectClass* Create_One_Of(HouseClass* owner) const override {
            struct PendingJet final : UnitClass {
                void QueueMission(MissionType mission,bool) override { MissionQueue=mission; }
                bool Unlimbo(const Coord& at,Dir256) override {
                    if (at.As_Cell()!=Cell(10,10) || !IsInLimbo) return false;
                    IsInLimbo=false;
                    return true;
                }
                ~PendingJet() override { Class=nullptr; House=nullptr; }
            };
            auto* made=new PendingJet;
            made->Class=const_cast<JetType*>(this);
            made->House=owner;
            made->IsInLimbo=true;
            ++attempts;
            return made;
        }
    } jet("SIM_JET");
    jet.Locomotor=CLSID_JumpjetLocomotion;
    jet.Naval=false;
    rules.Put_String("SIM_PROXY","ThisIsAJumpjet","SIM_JET");
    rules.Put_String("SIM_BADJET","ThisIsAJumpjet","SIM_JET");
    map.Put_String("SIM_BADJET","ThisIsAJumpjet","SIM_GUN");
    const bool originalLight=pad.AnimData[0].PoweredLight;
    ArtINI.Put_String(pad.Graphic_Name(),"PowerUp1PoweredLight",originalLight ? "no" : "yes");
    Rule->EWGates.Add(&shapeA);
    Rule->NSGates.Add(&shapeB);
    GameExtensions::ConfigureScenarioDisplay(&map);
    Rule->EWGates.Delete(&shapeA);
    Rule->NSGates.Delete(&shapeB);
    const auto* profile=GameExtensions::RuleViews::Type(&type);
    Verify(profile && profile->movement_rules.damaged_speed==0.75 &&
        profile->mount_rules.present && !profile->mount_rules.can_manual_reload,
        "typed rule views use map overrides and preserve explicit false");
    {
        using namespace GameExtensions::RuleViews;
        {
            const auto* table=static_cast<const PhobosTypeRulesV1*>(GameExtensions::GameModule().FindService(
                PH_TECHNO_POLICY_SERVICE,1,sizeof(PhobosTypeRulesV1)));
            Verify(table && BuildingService() && CheckedBuildingPolicy(table,sizeof(*table))==BuildingService() &&
                !CheckedBuildingPolicy(table,sizeof(*table)-1),"registered building service prefix");
            auto copy=*table;
            copy.base.struct_size=sizeof(copy)-1;
            Verify(!CheckedBuildingPolicy(&copy,sizeof(copy)) && copy.facility_rules,"short advertised prefix keeps earlier slots");
            copy=*table;
            auto nested=*copy.buildings;
            copy.buildings=&nested;
            nested.struct_size=sizeof(nested)-1;
            Verify(!CheckedBuildingPolicy(&copy,sizeof(copy)),"truncated building policy ignored");
            ++nested.struct_size;
            nested.face=nullptr;
            Verify(!CheckedBuildingPolicy(&copy,sizeof(copy)),"missing building callback ignored");
            const auto* light=UpgradeArt(&pad,0);
            Verify(light && light->PoweredLight!=originalLight && pad.AnimData[0].PoweredLight==originalLight &&
                !UpgradeArt(&pad,-1) && !UpgradeArt(&pad,3),"upgrade power override does not mutate shared art");
        }
        Verify(FilterBox() && LowSelection(&type) && !LowSelection(&gun) && SelectionFlash()==9,
            "U007 and U008 selection flash and box filters use distinct sources");
        {
            Verify(AcademyFilter(&college,collegeCountry.HeapID,type)==1 &&
                !AcademyFilter(&college,collegeCountry.HeapID,gun) &&
                !AcademyFilter(&college,collegeCountry.HeapID,soldier) &&
                AcademyFilter(&college,16,gun)==-1 && AcademyFilter(&college,-1,soldier)==-1,
                "N013 opted-in country uses the academy type list with map deny priority");
            Verify(AcademyFilter(&college,31,gun)==1 && !AcademyFilter(&college,31,type) &&
                !AcademyFilter(&college,31,soldier) && AcademyFilter(&college,32,gun)==-1,
                "country 31 supports independent academy lists and map deny priority");
            const auto* view=PreviewArt(&shapeA);
            const auto* def=PreviewArt(&shapeC);
            const auto* grid=GridStyle();
            Verify(view && !view->remap && !std::strcmp(view->shape,"tower.shp") &&
                !std::strcmp(view->palette,"tower.pal") && view->frame==3 && view->x==6 && view->y==-7 &&
                view->z==8 && !view->alpha && !PreviewArt(&shapeB) && def && def->alpha==50 &&
                def->x==0 && def->y==-15 && def->z==1,"U009 map overrides preview art, explicit off and invalid offset fallback");
            Verify(grid && grid->fill && grid->opacity==100 && grid->refresh==1 && grid->colors[0][0]==37 &&
                grid->colors[0][2]==5 && grid->Color(2)==2 && grid->Color(3)==2 && grid->Color(1)==0,
                "X042 map clamps opacity and refresh and folds disabled yellow into occupied");
            Verify(grid && grid->expand && grid->corners && grid->alpha==75 &&
                grid->Frame(false,true,false,9)==7 && grid->Frame(true,true,true,8)==0 &&
                grid->Frame(false,false,false,9)==3 && grid->Frame(true,false,true,9)==6,
                "U021 X041 grid uses water and land frames, eviction priority and safe short art fallback");
            {
                struct Foliage final : TerrainClass {
                    int retired{};
                    void Delete_Me() override { IsActive=false; ++retired; }
                    ~Foliage() override { Next=nullptr; Class=nullptr; }
                } plant;
                plant.Class=&sites->ordinary;
                Verify(PassableTerrain(&plant) && !CanCover(&plant),"F146 pass-through terrain need not allow replacement");
                plant.Class=&sites->exception;
                Verify(!PassableTerrain(&plant) && !CanCover(&plant),"F146 explicit map false overrides both type and general");
                plant.Class=&sites->tree;
                Verify(!PassableTerrain(&plant) && CanCover(&plant),"F146 resource trees use separate defaults");
                struct CoverUnit final : UnitClass {
                    int retired{};
                    void Delete_Me() override { IsActive=false; ++retired; }
                    ~CoverUnit() override { Next=nullptr; Class=nullptr; House=nullptr; IsInLimbo=true; }
                } cover;
                BuildingClass incoming;
                CellClass target;
                target.OccupierPtr=&plant;
                plant.Next=&cover;
                plant.IsActive=cover.IsActive=true;
                cover.Class=&gun;
                unsigned flags=33;
                Verify(!CoveredTile(target,nullptr,flags) && flags==33,"F140 unmarked unit prevents covering mixed occupants");
                cover.Class=&type;
                Verify(CoveredTile(target,nullptr,flags) && flags==1 && !cover.retired && !plant.retired,
                    "F140 preview ignores only marked contents, retaining other reservations");
                RemoveCovered(target,&incoming);
                Verify(!cover.retired && !plant.retired,"F140 ordinary remarking cannot consume occupants");
                {
                    BuildingEntry entry(&incoming);
                    RemoveCovered(target,&incoming);
                    RemoveCovered(target,&incoming);
                }
                Verify(cover.retired==1 && plant.retired==1,"F140 F146 insertion retires each marked occupant once");
                target.OccupierPtr=nullptr;
            }
            Verify(GateAxes(&shapeA)==1 && GateAxes(&shapeB)==2 && !GateAxes(&shapeC),
                "F071 east-west and north-south wall connections bind independently");
            const auto* art=BuildingPolicy(&shapeA);
            const auto* defaults=BuildingPolicy(&shapeB);
            Verify(art && defaults && shapeA.IsVehicle() && art->face==255 && !art->random &&
                defaults->face==111 && defaults->random && !art->hideAlpha && defaults->hideAlpha &&
                art->sell==11 && defaults->sell==23 && art->obstacle && !defaults->obstacle,
                "F056 F060 F065 F067 N017 building settings preserve explicit map overrides");
            if (art && defaults) {
                const auto random=StartFacing(*defaults,-1);
                Verify(StartFacing(*art,-1)==255 && unsigned(random)<256 && StartFacing(*defaults,random)==random,
                    "F065 explicit facing and synchronized random selection are stable through resale");
            }
            Verify(DirectRally() && art && art->speed==SPEED_TRACK && art->zone==MZONE_DESTROYER &&
                AirBarrierDelay()==17,"X033 X038 X136 rally movement and occupation interval");
            const auto original=shapeA.ToBuild;
            shapeA.DeployFire=true;
            shapeA.ToBuild=RTTI_NONE;
            Verify(art && art->delay==9 && CanDeployFire(&shapeA),"F066 deploy fires for a plain armed building");
            shapeA.ToBuild=RTTI_UNITTYPE;
            Verify(!CanDeployFire(&shapeA),"F066 factory action has priority");
            shapeA.DeployFire=false;
            shapeA.ToBuild=original;
            uint64_t presentation=0;
            Verify(art && TurretStage(*art,2,false,100,presentation,448)==4 &&
                TurretStage(*art,2,false,103,presentation,448)==5 &&
                TurretStage(*art,2,true,103,presentation,448)==71,
                "F055 facing blocks use the configured idle and low power rates");
            if (art) TurretStage(*art,-1,false,104,presentation,0);
            Verify(ValidPresentation(presentation) && !ValidPresentation(UINT64_MAX),"F055 accepts a shot slot and rejects corrupt stamps");
            StreamFixture slotStream;
            uint64_t restoredSlot=0;
            ULONG written=0,read=0;
            Verify(art && slotStream.Write(&presentation,sizeof(presentation),&written)==S_OK &&
                written==sizeof(presentation) && slotStream.Seek({},STREAM_SEEK_SET,nullptr)==S_OK &&
                slotStream.Read(&restoredSlot,sizeof(restoredSlot),&read)==S_OK && read==sizeof(restoredSlot) &&
                ValidPresentation(restoredSlot) && TurretStage(*art,2,false,106,restoredSlot,448)==169,
                "F055 opaque slot round-trip resumes the shot in progress");
            Verify(art && TurretStage(*art,2,false,106,presentation,448)==169 &&
                TurretStage(*art,2,true,106,presentation,448)==299 &&
                TurretStage(*art,2,true,106,presentation,32)==2 &&
                TurretStage(*art,2,true,114,presentation,448)==70 && TurretStage(*art,2,true,115,presentation,448)==70,
                "F055 firing blocks use distinct offsets, do not overrun short art and restart idle once");
        }
        Verify(Retry(&pad).low==3 && Retry(&pad).high==4 && Retry(&part).low==8 && Retry(&part).high==10,
            "F054 typed retry range rejects trailing garbage and falls back to General");
        Verify(BunkerDelay(&pad,1)==7 && SiteFor(&gun) && SiteFor(&gun)->bunkerAny &&
            BunkerFactor(&gun,&pad,false,1.)==3. && BunkerFactor(&gun,&pad,true,1.)==1. &&
            OccupyFactor(&pad,false,1.)==.75 && OccupyFactor(&pad,true,4.)==4.,
            "F074 F149 F059 X031 bunker bonuses compose once and do not leak to occupants");
        Verify(!SatelliteEnabled(&pad,false) && SatelliteEnabled(&pad,true) && SatelliteEnabled(&part,false) &&
            HoverDrowns(&gun) && !HoverDrowns(&type) && UnitGrid() && Surplus(11,40,250)==100,
            "N021 N123 F130 D150 facility-specific and global power switches");
        Verify(!DamageSound(&pad) && DamageSound(&part) && !std::strcmp(SoldVoice(&pad,""),"EVA_SiteSold") &&
            !std::strcmp(CaptureVoice(true),"EVA_GainSite") && !std::strcmp(CaptureVoice(false),"EVA_LoseSite"),
            "F068 N085 X137 damage sale and capture announcements are independent");
        Verify(SiteFor(&pad) && SiteFor(&pad)->jam==91 && SiteFor(&pad)->victimWeapon==kill.HeapID &&
            SiteFor(&pad)->infiltratorWeapon==ready.HeapID,"N023 X013 resolve both weapons and the radar duration");
        Verify(SiteFor(&shape) && SiteFor(&shape)->victimWeapon==ready.HeapID &&
            SiteFor(&shape)->infiltratorWeapon<0 && !SiteFor(&shape)->jam,
            "N023 one-sided strike without other facility options");
        const auto* engineer=GameExtensions::RuleViews::Type(&soldier);
        Verify(engineer && engineer->facility_rules.engineer_capture_delay==75 &&
            engineer->facility_rules.engineer_ignore_neutral && engineer->capture_x==3 && engineer->capture_y==-4,
            "X144 timer, neutral exemption and capture offset survive rule binding");
        const auto* chargeRule=Impact(reverse.Name());
        Verify(chargeRule && chargeRule->electric==3 && SiteFor(&pad)->online==4 && SiteFor(&pad)->charge==-1,
            "F063 charge level and disabled weapon switch remain distinct");
        int step=1,cost=9;
        RepairTerms(&pad,gun,step,cost);
        Verify(step==8 && !cost && ServiceDelay(&pad,1)==450,"F075 custom service step, free price and rate");
        int mark=0,mx=0,my=0;
        HealingPip(&gun,HealingKind(&gun),mark,mx,my);
        Verify(HealingKind(&gun)==1 && HealingKind(&pad)==0 && HealingLimit(player,true,7)==6 &&
            HealingLimit(player,false,7)==7 && mark==10 && mx==42 && my==-43,
            "F098 healing type, cap, pip frames and offset share one rule");
        DeployGroup single(1), low(2), normal(2), high(2), forbid(2);
        single.Include(&gun);
        low.Include(&gun); low.Include(&gun);
        normal.Include(&gun); normal.Include(&type);
        high.Include(&type); high.Include(&denied);
        forbid.Include(&type); forbid.Include(&soldier);
        Verify(single.Allows(&gun) && low.Allows(&gun) && !normal.Allows(&gun) && normal.Allows(&type),
            "N098 single and all-low groups keep deploy, a normal actor suppresses low");
        Verify(high.Allows(&denied) && !high.Allows(&type) && !forbid.Allows(&type) && forbid.Allows(&soldier),
            "N098 high rank and map forbid list include non-deployable selected types");
        {
            auto* previous=TacticalMap;
            const auto control=player.IsPlayerControl;
            player.IsPlayerControl=true;
            {
                Tactical view;
                Vehicle weak,strong;
                weak.Class=&type;
                strong.Class=&gun;
                type.IsSelectable=gun.IsSelectable=true;
                weak.Strength=strong.Strength=100;
                weak.House=strong.House=&player;
                weak.IsInLimbo=strong.IsInLimbo=false;
                weak.IsActive=strong.IsActive=true;
                static ObjectClass* picked{};
                static int hits{};
                const auto drag=[&](int width,ObjectClass* expected) {
                    hits=0; picked=nullptr;
                    view.Select_These(Rect(0,0,width,14),+[](ObjectClass* value){ ++hits; picked=value; });
                    return hits==1 && picked==expected;
                };
                Verify(view.Add_To_Selectables(&weak,Point2D(2,3)) && view.Add_To_Selectables(&strong,Point2D(9,3)) &&
                    drag(8,&weak) && drag(12,&strong),"U008 later normal unit suppresses the first low actor within this box only");
                strong.IsInLimbo=true;
                strong.IsActive=false;
                Verify(drag(12,&weak),"U008 inactive candidate cannot suppress a low-priority actor");
                weak.IsInLimbo=true;
                weak.Class=strong.Class=nullptr;
                weak.House=strong.House=nullptr;
                picked=nullptr;
                BuildingClass ordinary(&restricted,&player);
                restricted.IsSelectable=true;
                DynamicVectorClass<char const*> groups;
                groups.Add(ordinary.Selection_Group());
                Verify(BuildingTypeSelectable() && !ordinary.CanBeSelectedNow() &&
                    Is_Named_Selectable(&ordinary,&groups),"U017 type command alone bypasses the building vehicle gate");
                ordinary.Deactivated=true;
                Verify(!Is_Named_Selectable(&ordinary,&groups),"U017 disabled buildings retain the native techno rejection");
            }
            player.IsPlayerControl=control;
            TacticalMap=previous;
        }
        bool allow=false;
        Verify(DamagedSpeed(&type)==0.75 && DamagedSpeed(&unlisted)==0.6 &&
            AllowWaterExit(&unlisted,allow) && allow && AllowWaterExit(&type,allow) && !allow &&
            AmphibiousEnter(&unlisted) && !AmphibiousEnter(&type) &&
            IgnorePassengerRange(&unlisted) && !IgnorePassengerRange(&type),
            "movement and passenger settings inherit General and respect explicit false");
        Verify(SyncDockedOwner(&restricted) && !SyncDockedOwner(&unlisted) &&
            !AllowGrinding(&restricted,true) && AllowGrinding(&restricted,false) &&
            AllowGrinding(&unlisted,true) && !AllowGrinding(&unlisted,false),
            "dock capture and grinder permissions use independent owner and ally flags");
        Verify(profile && profile->ammo_group==3 && profile->movement_rules.firing_by_pass_moving_check &&
            !CanDeployHarvester(&type,false,true) && CanDeployHarvester(&type,false,false) &&
            !CanDeployHarvester(&type,true,false) && CanDeployHarvester(&unlisted,false,true),
            "shared ammo group and harvester deploy restrictions bind during setup");
        const auto convertedPoints=[](int hp) {
            GameExtensions::Shield::ShieldTypeClass before{100},after{50};
            GameExtensions::Shield::ShieldClass shield;
            shield.Initialize(hp);
            shield.ConvertCheck(&before,&after,nullptr,false);
            return shield.HP;
        };
        Verify(GameExtensions::Phase3Rules::SparkleDelay()==12 && KeepProtection(&type,false) &&
            KeepProtection(&type,true) && !KeepProtection(&unlisted,true) &&
            convertedPoints(25)==13 && !convertedPoints(0) && convertedPoints(150)==75,
            "chrono delay, deployment protection and proportional shield rounding");
        PH_InputOptionsV1 wheel{};
        Verify(AllowWheel(wheel,true,true,true,true),"unconfigured wheel retains native behavior");
        wheel.present=15;
        Verify(!AllowWheel(wheel,true,false,false,false) && !AllowWheel(wheel,false,true,false,false) &&
            !AllowWheel(wheel,false,false,true,false) && !AllowWheel(wheel,false,false,false,true) &&
            AllowWheel(wheel,false,false,false,false),"wheel honors tactical and three independent force keys");
        const auto* factory=Type(&restricted);
        Verify(factory && (factory->factory_rules.present&2u) && factory->factory_rules.exclude_from_multiple_factory_bonus,
            "factory speed exclusion is present before building registration");
        Verify(factory && factory->has_exit && factory->exit_x==-1 && factory->exit_y==2,
            "barracks offset permits negative cells");
        Verify(Type(&soldier) && !Type(&soldier)->infantry_auto_deploy &&
            Type(&crawler) && Type(&crawler)->infantry_auto_deploy,
            "infantry approach deployment permits explicit map opt-out of General");
        Verify(Type(&soldier) && Type(&soldier)->prone_speed==.5 &&
            Type(&crawler) && Type(&crawler)->prone_speed==.875,
            "prone speed accepts map percentages and per-stance defaults");
        Verify(profile && profile->dump_amount==1.25f && Type(&gun) && Type(&gun)->dump_amount==0.f &&
            Type(&unlisted) && Type(&unlisted)->dump_amount==3.5f,
            "unload amount uses the general limit with explicit zero and map overrides");
        EventClass enter;
        enter.Type=EventClass::MEGAMISSION;
        enter.Data.MegaMission.Mission=MISSION_ENTER;
        Verify(!Planning_Terminal_Mission(MISSION_ENTER) && !Planning_Terminal_Mission(MISSION_CAPTURE) &&
            !Planning_Terminal_Mission(MISSION_EATEN) && Planning_Event_Result(nullptr,enter)==-1,
            "map retains entry waypoints without terminating selection");
        enter.Data.MegaMission.Mission=MISSION_GUARD_AREA;
        enter.Data.MegaMission.Target=TargetClass();
        Verify(Planning_Event_Result(nullptr,enter)==0,"entry override preserves continual order warning");
        Verify(ParadropDelay(&wing,true)==7 && ParadropDelay(&wing,false)==INT_MAX &&
            ParadropDelay(&rotor,true)==3 && ParadropDelay(&rotor,false)==5 &&
            Type(&wing) && Type(&wing)->crash_spin==0.f,
            "paradrop timers distinguish empty flights and permit explicit zero crash spin");
        {
            struct Flight final : AircraftClass {
                int removals{};
                int Get_Height_AGL() const override { return 100; }
                void Stun() override {}
                void Delete_Me() override { ++removals; }
                ~Flight() override { IsInLimbo=true; Class=nullptr; House=nullptr; }
            } plane;
            plane.House=&player;
            plane.IsActive=true;
            plane.IsInLimbo=false;
            plane.Strength=0;
            plane.Class=&hover;
            plane.CurrentMission=MISSION_PARADROP_OVERFLY;
            plane.PositionCoord=Coord(-8192,-8192,0);
            FlyLocomotionClass flight;
            Verify(SUCCEEDED(flight.Link_To_Object(&plane)) &&
                ParadropDelay(&hover,true)==-2 && ParadropDelay(&hover,false)==INT_MAX &&
                !flight.Edge_Of_World_AI() && !plane.removals,"literal maximum end delay does not mean retire at edge");
            plane.Class=&wing;
            Verify(flight.Edge_Of_World_AI() && plane.removals==1,"empty infinite paradrop retires at map edge");
            const int savedInit=ScenarioInit;
            ScenarioInit=0;
            auto rng=Scen->RandomNumber;
            Verify(plane.Crash(nullptr) && Scen->RandomNumber.Diagnostic_State_Hash()==rng.Diagnostic_State_Hash(),
                "zero crash spin consumes no simulation draws");
            plane.Class=&rotor;
            plane.IsCrashing=false;
            const float rate=1.7f;
            float side=float((rng(0,0x7ffffffe)*4.656612877414201e-10*0.15+0.1)*rate);
            if (!rng(0,1)) side=-side;
            const auto front=float(rng(0,0x7ffffffe)*4.656612877414201e-10*0.1*rate);
            Verify(plane.Crash(nullptr) && plane.RockingSidewaysPerFrame==side &&
                plane.RockingForwardsPerFrame==front &&
                Scen->RandomNumber.Diagnostic_State_Hash()==rng.Diagnostic_State_Hash(),
                "positive crash spin scales before rounding and preserves draw order");
            ScenarioInit=savedInit;
        }
        Vehicle one, two, broken;
        one.Class=two.Class=broken.Class=&gun;
        one.GattlingValue=two.GattlingValue=20;
        one.Ammo=two.Ammo=2;
        one.FUN_0070DE40(2);
        one.FUN_0070DE40(2);
        IStream* stream{};
        Verify(one.GattlingValue==20 && SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) &&
            SUCCEEDED(GameExtensions::Obs::Save(one,stream)) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) &&
            SUCCEEDED(GameExtensions::Obs::Load(two,stream)), "save and restore partial gattling delay");
        if (stream) {
            two.FUN_0070DE40(2);
            Verify(two.GattlingValue==20,"final waiting tick does not reduce charge");
            two.FUN_0070DE40(2);
            two.Ammo=1;
            two.FUN_0070DE40(2);
            Verify(two.GattlingValue==13,"gattling delay only once and cover switches at ammo threshold");
            // Leave the AE version and tag intact, then truncate the optional timer.
            constexpr auto headerBytes=2*sizeof(uint32_t);
            Verify(SUCCEEDED(stream->SetSize({headerBytes+2})) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) &&
                FAILED(GameExtensions::Obs::Load(broken,stream)) && !broken.Observations,
                "truncated gattling delay does not publish an incomplete book");
            GameExtensions::Obs::ResetRateDown(two);
            STATSTG info{};
            uint32_t header[2]{};
            ULONG bytesRead = 0;
            Verify(SUCCEEDED(stream->SetSize({0})) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) &&
                SUCCEEDED(GameExtensions::Obs::Save(two,stream)) && SUCCEEDED(stream->Stat(&info,STATFLAG_NONAME)) &&
                info.cbSize.QuadPart==headerBytes && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) &&
                SUCCEEDED(stream->Read(header,sizeof(header),&bytesRead)) && bytesRead==sizeof(header) &&
                header[0]==4 && !header[1] && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) &&
                SUCCEEDED(GameExtensions::Obs::Load(broken,stream)) && !broken.Observations,
                "reset drops the optional rate-down state from the stream");
            // A v3 empty book has the same length and tag. Reject it solely by
            // its version, then retry the original v4 record on this recipient.
            const uint32_t previousVersion=3;
            const auto writeVersion=[&](uint32_t version) {
                ULONG written{};
                return SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) &&
                    SUCCEEDED(stream->Write(&version,sizeof(version),&written)) && written==sizeof(version) &&
                    SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr));
            };
            Verify(writeVersion(previousVersion) &&
                GameExtensions::Obs::Load(broken,stream)==STG_E_INVALIDHEADER && !broken.Observations &&
                writeVersion(header[0]) && GameExtensions::Obs::Load(broken,stream)==S_OK && !broken.Observations,
                "empty rate-down record rejects v3 before a valid v4 retry");
            two.FUN_0070DE40(2);
            Verify(two.GattlingValue==13,"a retarget starts a fresh delay even at stage zero");
            stream->Release();
        }
        one.Class=two.Class=broken.Class=nullptr;
    }
    {
        CCINIClass vars;
        Verify(GameExtensions::MapRules::CopyVariables(vars,false,"MapA") &&
            GameExtensions::MapRules::CopyVariables(vars,true,"MapA") &&
            vars.Get_Int("MapA","Global",1)==-30 && vars.Get_Int("MapA","Local",1)==0 &&
            !GameExtensions::MapRules::CopyVariables(vars,true,"bad]name"),
            "variable export retains signed, zero and scoped values and rejects invalid sections");
        namespace fs=std::filesystem;
        const auto old=fs::current_path();
        const auto dir=fs::temp_directory_path()/("yr-var-"+std::to_string(GetCurrentProcessId())+
            "-"+std::to_string(GetTickCount64()));
        const bool created=fs::create_directory(dir);
        Verify(created,"private variable export directory");
        if (created) {
            fs::current_path(dir);
            char previous[sizeof(Scen->ScenarioName)];
            std::memcpy(previous,Scen->ScenarioName,sizeof(previous));
            strcpy_s(Scen->ScenarioName,"fixture/MapA");
            std::ofstream("globals.ini")<<"[Other]\nKeep=42\n";
            const bool saved=GameExtensions::MapRules::ExportVariables(true);
            std::memcpy(Scen->ScenarioName,previous,sizeof(previous));
            {
                RawFileClass a("globals.ini"),b("locals.ini");
                CCINIClass globals,locals;
                Verify(saved && globals.Load(a,false,true) && locals.Load(b,false,true) &&
                    globals.Get_Int("MapA","Global",1)==-30 && globals.Get_Int("Other","Keep",0)==42 &&
                    locals.Get_Int("MapA","Local",1)==0,"scenario end exports scoped INIs and preserves other scenarios");
            }
            fs::current_path(old);
            fs::remove(dir/"globals.ini");
            fs::remove(dir/"locals.ini");
            fs::remove(dir);
        }
        Verify(GameExtensions::Phase3Rules::SuperTab(&kill)==3 && GameExtensions::Phase3Rules::SuperTab(&ready)==1,
            "superweapon tab uses the map override and native fallback");
    }
    {
        using namespace GameExtensions::RuleViews;
        HouseTypeClass country("SIM_REAL");
        HouseClass buyer(&country),receiver(&country);
        buyer.IsDefeated=receiver.IsDefeated=false;
        BuildingClass shop(&restricted,&buyer),second(&restricted,&buyer),dock(&pad,&receiver);
        {
            const bool sat=part.SpySat;
            part.SpySat=true;
            dock.Upgrades[0]=&part;
            dock.UpgradeLevel=1;
            receiver.PowerBlackoutTimer=5;
            Verify(HasSatellite(dock),"N021 explicit unpowered extension on a non-satellite host");
            dock.Upgrades[0]=nullptr;
            dock.UpgradeLevel=0;
            Verify(!HasSatellite(dock),"N021 removing the only satellite upgrade removes its signal");
            using namespace GameExtensions::Counters;
            Verify(GrantVirtual(receiver,part.HeapID,11) && HiddenRadar(receiver,true),
                "N021 explicit hidden satellite survives blackout");
            long long supply=0,load=0;
            VirtualBudget(receiver,supply,load);
            RebuildVirtualProduction(receiver);
            long long again=0,used=0;
            VirtualBudget(receiver,again,used);
            Verify(again==35-part.Power && supply==again && used==load && load==-part.Drain,
                "N068 hidden AI delta survives rebuilding once");
            RevokeVirtual(receiver,part.HeapID,11,1);
            long long released=0,charge=0;
            VirtualBudget(receiver,released,charge);
            Verify(!released && !charge && !HiddenRadar(receiver,true),"N068 N021 virtual revocation clears budget and signal");
            part.SpySat=sat;
            receiver.PowerBlackoutTimer=0;
            const int a=buyer.Credits,b=receiver.Credits;
            buyer.Credits=0; receiver.Credits=20;
            DrainTick(shop,dock);
            Verify(buyer.Credits==15 && receiver.Credits==5,"N080 drain uses the source map override exactly once");
            Verify(DrainCash(buyer,receiver,40)==5 && buyer.Credits==20 && !receiver.Credits &&
                DrainCash(buyer,receiver,INT_MIN)==-20 && receiver.Credits==20 && !buyer.Credits &&
                !DrainCash(buyer,buyer,10),"N080 reverse drain and low-balance settlement conserve money");
            buyer.Credits=a; receiver.Credits=b;
        }
        Verify(ExtendedUpgrade(part.Name()) && AutoUpgrade(part) &&
            shop.Can_Upgrade(&part,&buyer) && dock.Can_Upgrade(&part,&receiver) &&
            !dock.Can_Upgrade(&part,&buyer) && !shop.Can_Upgrade(&otherPart,&buyer) &&
            shop.Can_Upgrade(&otherPart,&receiver) && !dock.Can_Upgrade(&otherPart,&buyer),
            "multiple hosts and independent owner masks apply to ordinary upgrade placement");
        shop.UpgradeLevel=2;
        Verify(!shop.Can_Upgrade(&part,&buyer),"alternate hosts still enforce occupied upgrade slots");
        shop.UpgradeLevel=0;
        Verify(AutoBuildingGap(pad)==2 && AutoBuildingGap(restricted)<0 && AutoUpgrade(part),
            "automatic placement inherits per-building gaps, manual fallback and separate upgrade opt-in");
        {
            const bool combat=AutomaticEnabled(true);
            Verify(!ToggleAutoBuilding(false) && AutoBuildingGap(pad)<0 && AutomaticEnabled(true)==combat &&
                ToggleAutoBuilding(false) && AutoBuildingGap(pad)==2,"civil toggle is independent and reversible");
            Verify(ToggleAutoBuilding(true)!=combat && AutomaticEnabled(false) && ToggleAutoBuilding(true)==combat,
                "combat toggle preserves automatic civil placement");
            Verify(HasForms(&shape) && Form(&shape,false,0)==&shapeA && Form(&shape,false,8)==&shapeB &&
                Form(&shape,false,16)==&shapeC && Form(&shape,false,24)==&shapeD && Form(&shape,true,24)==&sea,
                "land and water directional forms bind independently");
            const auto arrow=DirectionArt(&shape,false,16);
            Verify(arrow.shape && !std::strcmp(arrow.shape,"turn.shp") && !std::strcmp(arrow.palette,"turn.pal") &&
                arrow.frame==2 && DirectionArt(&shape,true,16).frame==0,"N024 directional art follows actual slots");
            const auto before=buyer.ABQuantity.Peek(shape.HeapID);
            buyer.ABQuantity.Increment(shapeA.HeapID);
            Verify(CountsAs(&shape,&shapeA) && ActiveForm(buyer,&shape) && !CountsAs(&shapeD,&shapeA) &&
                buyer.ABQuantity.Peek(shape.HeapID)==before,"X044 logical form identity leaves physical count unchanged");
            buyer.ABQuantity.Decrement(shapeA.HeapID);
            Verify(!ActiveForm(buyer,&shape),"X044 removal immediately drops identity");
            namespace Place=GameExtensions::Placing;
            BuildingClass job(&shape,&buyer);
            job.IsInLimbo=true;
            Verify(Place::Prepare(job,&shapeB) && Place::Selected(job)==&shapeB &&
                !Place::Prepare(job,&pad) && Place::Selected(job)==&shapeB && Place::Prepare(job,&shape) &&
                Place::Selected(job)==&shape,"only advertised alternatives can replace a pending product");
            Verify(Place::Facing(Cell(10,10),Cell(10,10),13)==13 &&
                ((Place::Facing(Cell(10,10),Cell(10,20),0)+16)&31)==Place::Facing(Cell(10,10),Cell(10,1),0),
                "drag preserves initial facing and distinguishes opposite directions");
        }
        Verify(FactoryDirection(&restricted)==0 && BibDirection(&restricted)==6 && RowDirection(&restricted)==4 &&
            ThroughRoof(&type,false) && !ThroughRoof(&gun,true) && FactoryDirection(&pad)==-1,
            "factory door, passable edge, impassable rows and roof flags are independently bound");
        AircraftClass plane;
        plane.Class=&wing;
        Verify(AircraftPose(plane,nullptr,true,0)==64 && AircraftPose(plane,nullptr,false,0)==91 &&
            AircraftPose(plane,&dock,true,0)==73 && AircraftPose(plane,&dock,false,0)==73,
            "aircraft production and field settings yield to the dock-specific heading");
        plane.RadioLinks[0]=&dock;
        Verify(AircraftPose(plane,nullptr,true,0)==73,"linked airport resolves its docking slot without explicit dock");
        AircraftClass host;
        host.PrimaryFacing.Set(DirType(Dir256(117)));
        plane.RadioLinks[0]=&host;
        const bool oldAirport=wing.IsAirportBound;
        wing.IsAirportBound=false;
        Verify(AircraftPose(plane,nullptr,false,0)==117,"mobile carrier preserves full heading");
        wing.IsAirportBound=true;
        Verify(AircraftPose(plane,nullptr,false,0)==(int(Rule->PoseDir)&255),"linked airport aircraft avoids field override");
        plane.SpawnOwner=&host;
        Verify(AircraftPose(plane,&dock,false,0)==117,"spawner heading precedes dock overrides");
        plane.SpawnOwner=nullptr;
        plane.RadioLinks[0]=nullptr;
        wing.IsAirportBound=oldAirport;
        plane.Class=&rotor;
        plane.PrimaryFacing.Set(DirType(Dir256(119)));
        const bool savedBound=rotor.IsAirportBound;
        rotor.IsAirportBound=false;
        Verify(AircraftPose(plane,nullptr,false,0)==119,"negative landing direction retains field heading");
        rotor.IsAirportBound=true;
        Verify(AircraftPose(plane,nullptr,false,0)==255,"airport landing direction wraps to eight bits");
        rotor.IsAirportBound=savedBound;
        plane.Class=nullptr;
        Verify(GameExtensions::AirportExit::Proxy(&proxy)==&jet && !GameExtensions::AirportExit::Proxy(&badProxy) &&
            !GameExtensions::AirportExit::Proxy(&hover),"legacy airport orders resolve jumpjet types only and honor map overrides");
        {
            FactoryClass paid;
            // This fixture has no flight COM registration. Bind a limbo
            // aircraft directly, just as for the heading checks above.
            struct PendingPlane final : AircraftClass {
                ~PendingPlane() override { Class=nullptr; House=nullptr; }
            };
            auto* dummy=new PendingPlane;
            dummy->Class=&proxy;
            dummy->House=&buyer;
            dummy->IsInLimbo=true;
            paid.Set(*dummy);
            TechnoClass* product=dummy;
            const int init=ScenarioInit, credits=buyer.Available_Money(), units=Units.Count();
            using Orders=YR::Common::Production::Engine::Orders;
            Verify(Orders::Exit(paid,shop,product)==1 && Orders::Exit(paid,shop,product)==1 &&
                product==dummy && paid.Get_Object()==dummy && paid.Has_Completed() &&
                jet.attempts==2 && buyer.Available_Money()==credits && Units.Count()==units && ScenarioInit==init,
                "incompatible jumpjet exit retains one paid order without charging, leaking units or changing initialization");
            Tactical view;
            const int length=Map.Array.Length(), slot=10+10*MAP_CELL_H;
            if (length<=slot) {
                Map.Array.Resize(slot+1);
                for (int i=length;i<=slot;++i) Map.Array[i]=nullptr;
            }
            auto* old=Map.Array[slot];
            const auto play=Map.PlayRect, local=Map.LocalRect;
            Map.PlayRect=Map.LocalRect=Rect(0,0,12,12);
            CellClass cell;
            cell.CellID=Cell(10,10);
            Map.Array[slot]=&cell;
            {
                namespace Exit=GameExtensions::AirportExit;
                struct Product final : UnitClass {
                    bool blocked=false;
                    MoveType Can_Enter_Cell(const CellClass*,FacingType,int,const CellClass*,bool) const override {
                        return blocked ? MOVE_NO : MOVE_OK;
                    }
                    void Assign_Destination(AbstractClass* target,bool) override { NavCom=target; }
                    void QueueMission(MissionType mission,bool) override { MissionQueue=mission; }
                    ~Product() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
                } made;
                BuildingClass plant(&restricted,&buyer);
                const auto oldExit=restricted.ExitCoordinate;
                restricted.ExitCoordinate=Coord(1280,256,0);
                const Coord at(cell.CellID,128);
                Coord spawn;
                made.House=&buyer;
                made.Class=&jet;
                plant.ObjectClass::Set_Coord(at-Coord(512,256,0));
                Verify(Exit::FactoryPosition(plant,made,spawn) && spawn==at+Coord(0,0,480),
                    "weapons factory selects JumpjetExitCoord with relative height");
                made.ObjectClass::Set_Coord(spawn);
                CellClass rally;
                rally.CellID=Cell(8,9);
                plant.Assign_Archive_Target(&rally);
                made.Assign_Archive_Target(&cell);
                plant.RadioLinks[0]=&made;
                made.RadioLinks[0]=&plant;
                plant.IsTethered=made.IsTethered=true;
                Verify(Exit::DirectExit(plant,made),"jumpjet bypasses the fixed ground track");
                const auto savedExits=restricted.ExitList;
                static const Cell exits[11]{};
                restricted.ExitList=exits;
                plant.CurrentMission=MISSION_UNLOAD;
                plant.Status=2; // OPEN
                plant.Door.End_Count_Up();
                const auto random=Scen->RandomNumber;
                plant.Do_MISSION_UNLOAD();
                Scen->RandomNumber=random;
                restricted.ExitList=savedExits;
                Verify(made.NavCom==&rally && made.MissionQueue==MISSION_MOVE && !made.ArchiveTarget &&
                    !plant.IsTethered && !made.IsTethered && !plant.HasAnyLink() && !made.HasAnyLink(),
                    "high jumpjet receives current rally and releases the door without an ascent event");
                plant.Assign_Archive_Target(nullptr);
                made.NavCom=nullptr;
                made.Class=&type;
                plant.ObjectClass::Set_Coord(at-Coord(1280,256,0));
                Verify(Exit::FactoryPosition(plant,made,spawn) && spawn==at && Exit::DirectExit(plant,made),
                    "exterior vehicle exit uses ordinary factory coordinates");
                made.blocked=true;
                Verify(!Exit::FactoryPosition(plant,made,spawn),"occupied exterior exit waits for a retry");
                made.blocked=false;
                made.Class=&gun;
                plant.ObjectClass::Set_Coord(at-Coord(256,256,0));
                Verify(Exit::FactoryPosition(plant,made,spawn) && spawn==at,
                    "product coordinates override the weapons factory");
                restricted.ExitCoordinate=oldExit;
            }
            {
                const int now=Frame;
                Frame=34;
                cell.Flag.Composite=0xff;
                cell.BridgeFlag.Composite=0xff;
                CheckOccupation();
                Verify(!cell.Flag.Composite && !cell.BridgeFlag.Composite,"X136 initial cleanup covers both decks");
                cell.Flag.Composite=0x20;
                WatchOccupation(cell);
                WatchOccupation(cell);
                Frame=35;
                CheckOccupation();
                Verify(cell.Flag.Composite==0x20,"X136 duplicated dirty event does not run before deadline");
                cell.OccupierPtr=&shop;
                cell.BridgeFlag.Composite=0x20;
                Frame=51;
                CheckOccupation();
                Verify(cell.Flag.Composite==0x20 && !cell.BridgeFlag.Composite,
                    "X136 a real ground occupier protects only its own deck");
                cell.OccupierPtr=nullptr;
                WatchOccupation(cell);
                Frame=68;
                CheckOccupation();
                Verify(!cell.Flag.Composite,"X136 departure allows stale reservation removal");
                CellClass nearCell;
                nearCell.CellID=Cell(9,10);
                auto* previous=Map.Array[slot-1];
                Map.Array[slot-1]=&nearCell;
                if (p01) {
                    P01Riders::Load(*p01,buyer);
                    if (p01Capture) P01Riders::Capture(*p01,cell,buyer,receiver);
                    if (p01All) P01Riders::Run(*p01,cell,nearCell,buyer,receiver,player);
                }
                {
                    struct Rider final : UnitClass {
                        bool nearby=true;
                        bool IsCloseEnoughToAttack(AbstractClass*) const override { return nearby; }
                        void Assign_Target(AbstractClass* t) override { TarCom=t; }
                        void QueueMission(MissionType m,bool) override { MissionQueue=m; }
                        ~Rider() override { TarCom=nullptr; Class=nullptr; House=nullptr; IsInLimbo=true; }
                    } rider;
                    BulletTypeClass shot("SIM_RANGE");
                    WeaponTypeClass gunner("SIM_KEEP");
                    gunner.Bullet=&shot;
                    gunner.Range=128;
                    shot.IsArcing=shot.SubjectToElevation=false;
                    auto* saved=type.Weapons[1].Weapon;
                    type.Weapons[1].Weapon=&gunner;
                    rider.Class=&type;
                    rider.House=&buyer;
                    rider.IsActive=true;
                    rider.IsInLimbo=false;
                    rider.ObjectClass::Set_Coord(Coord(nearCell.CellID));
                    rider.TarCom=&cell;
                    rider.CurrentMission=MISSION_MOVE;
                    rider.nearby=false;
                    Verify(!rider.Keep_Move_Target() && !rider.RetainMoveTarget,"F162 ordinary attack range required before retention");
                    rider.nearby=true;
                    Verify(rider.Keep_Move_Target(),"F162 move accepts a current target");
                    rider.Update_Move_Target();
                    Verify(rider.RetainMoveTarget && rider.TarCom==&cell && gunner.Range==128,
                        "F162 map extra distance on secondary slot never mutates shared weapon");
                    gunner.Range=1;
                    rider.Update_Move_Target();
                    Verify(!rider.RetainMoveTarget && !rider.TarCom && gunner.Range==1,"F162 drops a target beyond extra distance");
                    rider.TarCom=&cell;
                    rider.CurrentMission=MISSION_GUARD;
                    rider.MissionQueue=MISSION_NONE;
                    rider.Keep_Move_Target();
                    rider.Update_Move_Target();
                    Verify(!rider.RetainMoveTarget && rider.MissionQueue==MISSION_ATTACK,"F162 optional pursuit resumes after guard");
                    rider.Class=&gun;
                    Verify(!rider.Keep_Move_Target(),"F162 unconfigured replacement type leaves retention disabled");
                    type.Weapons[1].Weapon=saved;
                    gunner.Bullet=nullptr;
                }
                {
                    struct Magazine final : UnitClass {
                        int queued{},marked{},released{};
                        void Clear_Occupy_Bit(const Coord&) override { ++released; }
                        void QueueMission(MissionType m,bool) override { ++queued; MissionQueue=m; }
                        bool Mark(MarkType) override { ++marked; return true; }
                        ~Magazine() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
                    } actor;
                    actor.Class=&magazine;
                    actor.House=&buyer;
                    actor.IsInLimbo=false;
                    actor.IsActive=true;
                    actor.ObjectClass::Set_Coord(Coord(nearCell.CellID));
                    actor.CurrentMission=MISSION_GUARD;
                    actor.MissionQueue=MISSION_NONE;
                    actor.Ammo=1;
                    CheckDeployAmmo(actor);
                    Verify(!actor.queued && !DeploymentAllowed(actor,false),"N122 unlock floor blocks automatic and manual deployment");
                    actor.Ammo=2;
                    CheckDeployAmmo(actor);
                    CheckDeployAmmo(actor);
                    Verify(actor.queued==1 && actor.MissionQueue==MISSION_UNLOAD && DeploymentAllowed(actor,false),
                        "N122 automatic floor enqueues once");
                    actor.Ammo=4;
                    CheckDeployAmmo(actor);
                    Verify(actor.queued==2 && actor.MissionQueue==MISSION_GUARD && DeploymentAllowed(actor,false),
                        "N122 map maximum cancels automatic but permits manual deployment");
                    const auto* bound=Type(&magazine);
                    UnitTypeClass destination("SIM_LAND");
                    destination.Speed=SPEED_TRACK;
                    destination.MZone=MZONE_NORMAL;
                    const auto oldCost=Ground[LAND_CLEAR].Cost[SPEED_TRACK];
                    const auto oldLand=nearCell.Land;
                    nearCell.Land=LAND_CLEAR;
                    Ground[LAND_CLEAR].Cost[SPEED_TRACK]=0;
                    Verify(bound && bound->checkPath && DeploymentAllowed(actor,false),
                        "F167 source flying speed allows the cursor");
                    magazine.Conversion.Deploy=&destination;
                    Verify(!DeploymentAllowed(actor,false) && !DeploymentAllowed(actor,true),
                        "F167 conversion checks target speed before accepting a command");
                    destination.MZone=MZONE_NONE;
                    Verify(DeploymentAllowed(actor,true),"F167 target without a movement zone bypasses pathfinding");
                    destination.MZone=MZONE_NORMAL;
                    actor.IsOnBridge=true;
                    nearCell.IsUnderBridge=nearCell.IsBridgeTraversable=true;
                    Verify(DeploymentAllowed(actor,true),"F167 live deck bypasses impassable ground");
                    nearCell.BridgeFlag.Occupy.Monolith=true;
                    Verify(!DeploymentAllowed(actor,true),"F167 changing deck obstruction blocks deployment");
                    nearCell.BridgeFlag.Occupy.Monolith=false;
                    nearCell.IsBridgeTraversable=false;
                    Verify(!DeploymentAllowed(actor,false) && !DeploymentAllowed(actor,true),
                        "F167 broken deck rejects the cursor and landing before geometry cleanup");
                    nearCell.IsBridgeTraversable=true;
                    nearCell.Land=LAND_WATER;
                    Verify(!DeploymentAllowed(actor,true),"F167 explicit water mask applies to bridge terrain");
                    nearCell.IsUnderBridge=nearCell.IsBridgeTraversable=false;
                    actor.IsOnBridge=false;
                    nearCell.Land=oldLand;
                    Ground[LAND_CLEAR].Cost[SPEED_TRACK]=oldCost;
                    magazine.Conversion.Deploy=nullptr;
                    Verify(bound && bound->customLand && (bound->blockedLand&(1u<<LAND_WATER)) &&
                        !(bound->blockedLand&(1u<<LAND_CLEAR)) && DeploymentAllowed(actor,true),
                        "F167 map land restrictions replace rules list");
                    const bool active=GameActive;
                    GameActive=true;
                    nearCell.OccupierPtr=&shop;
                    const bool blocked=!DeploymentAllowed(actor,false);
                    magazine.DeployToLand=true;
                    actor.CurrentMission=MISSION_UNLOAD;
                    actor.MissionQueue=MISSION_NONE;
                    actor.InAir=true;
                    actor.HeightAGL=96;
                    HoverLocomotionClass hover;
                    hover.Link_To_Object(&actor);
                    NativeAresHoverCheck::Tick(hover);
                    Verify(!actor.InAir && actor.HeightAGL==96 && actor.MissionQueue==MISSION_GUARD &&
                        actor.queued==3 && !actor.Deployed,"F167 occupied hover landing aborts before descent");
                    actor.InAir=true;
                    actor.MissionQueue=MISSION_MOVE;
                    Verify(YR::Tests::JumpjetChecks::BlockedLanding(actor,Coord(nearCell.CellID)) &&
                        !actor.InAir && actor.released==1 && actor.queued==3 && actor.MissionQueue==MISSION_MOVE,
                        "F167 blocked jumpjet releases once and preserves a newer move order");
                    nearCell.OccupierPtr=nullptr;
                    actor.InAir=true;
                    actor.MissionQueue=MISSION_NONE;
                    CheckDeployAmmo(actor);
                    Verify(!actor.InAir && actor.MissionQueue==MISSION_GUARD && actor.queued==4,
                        "N122 invalid automatic ammo cancels pending hover descent");
                    actor.CurrentMission=MISSION_GUARD;
                    actor.MissionQueue=MISSION_NONE;
                    actor.HeightAGL=0;
                    magazine.DeployToLand=false;
                    GameActive=active;
                    Verify(blocked,"F167 a building blocks simple deployment");
                    actor.Ammo=2;
                    actor.Deploy();
                    actor.Deploy();
                    Verify(actor.Deployed && actor.Ammo==4 && actor.marked==1,"N122 first deploy adjusts ammo exactly once");
                    actor.Undeploy();
                    Verify(!actor.Deployed && actor.Ammo==5 && actor.marked==2,"N122 undeploy clamps to magazine capacity");
                }
                struct Walker final : InfantryClass {
                    int action=-1,assignments{};
                    void Assign_Destination(AbstractClass* target,bool) override { NavCom=target; ++assignments; }
                    int What_Weapon_Should_I_Use(AbstractClass*) const override { return 0; }
                    int Weapon_Range(int) const override { return 512; }
                    bool nearby=true;
                    bool In_Range(AbstractClass*,int) const override { return nearby; }
                    bool Do_Action(DoType what,bool,bool) override { action=int(what); return true; }
                    ~Walker() override { Class=nullptr; House=nullptr; IsInLimbo=true; }
                } mover;
                mover.Class=&soldier;
                mover.House=&buyer;
                mover.IsActive=true;
                mover.ObjectClass::Set_Coord(Coord(nearCell.CellID));
                auto* motion=new WalkLocomotionClass;
                mover.Locomotion=static_cast<ILocomotion*>(motion);
                motion->Link_To_Object(&mover);
                {
                    auto gun=std::make_unique<WeaponTypeClass>("SIM_MOBILE");
                    auto round=std::make_unique<BulletTypeClass>("SIM_MOB_SHOT");
                    auto wh=std::make_unique<WarheadTypeClass>("SIM_MOB_WH");
                    gun->Bullet=round.get();
                    gun->WarheadPtr=wh.get();
                    gun->Attack=1;
                    round->IsAntiGround=true;
                    auto* oldSoldier=soldier.Weapons[0].Weapon;
                    auto* oldCrawler=crawler.Weapons[0].Weapon;
                    soldier.Weapons[0].Weapon=crawler.Weapons[0].Weapon=gun.get();
                    const auto priorAmmo=mover.Ammo;
                    const bool jump=soldier.JumpJet,turn=soldier.JumpJetTurn;
                    const bool jump2=crawler.JumpJet,turn2=crawler.JumpJetTurn;
                    mover.Doing=DO_NOTHING;
                    mover.Ammo=2;
                    mover.Speed=0.5;
                    const auto canFire=[&](InfantryTypeClass& kind) {
                        mover.Class=&kind;
                        return mover.Can_Fire(&cell,0,false);
                    };
                    Verify(canFire(soldier)==FIRE_MOVING && canFire(crawler)==FIRE_OK,
                        "X011 walk speed bypass honors explicit map disable");
                    mover.Speed=0;
                    auto savedMotion=mover.Locomotion;
                    auto* testJet=new JumpjetLocomotionClass;
                    mover.Locomotion=static_cast<ILocomotion*>(testJet);
                    testJet->Link_To_Object(&mover);
                    soldier.JumpJet=soldier.JumpJetTurn=crawler.JumpJet=crawler.JumpJetTurn=true;
                    YR::Tests::JumpjetChecks::FiringState(*testJet,false);
                    Verify(canFire(soldier)==FIRE_MOVING && canFire(crawler)==FIRE_OK,
                        "X011 airborne motion uses the same opt-in with no ground speed");
                    YR::Tests::JumpjetChecks::FiringState(*testJet,true);
                    Verify(canFire(crawler)==FIRE_CANT,"X011 does not bypass crashing locomotor veto");
                    mover.Locomotion=savedMotion;
                    mover.Ammo=priorAmmo;
                    soldier.JumpJet=jump;
                    soldier.JumpJetTurn=turn;
                    crawler.JumpJet=jump2;
                    crawler.JumpJetTurn=turn2;
                    soldier.Weapons[0].Weapon=oldSoldier;
                    crawler.Weapons[0].Weapon=oldCrawler;
                    gun->Bullet=nullptr;
                    gun->WarheadPtr=nullptr;
                }
                {
                    WeaponTypeClass deployGun("SIM_APPROACH");
                    const bool human=buyer.IsHuman;
                    buyer.IsHuman=false;
                    mover.Class=&crawler;
                    crawler.Deployer=crawler.DeployFire=true;
                    crawler.DeployFireWeapon=0;
                    crawler.Weapons[0].Weapon=&deployGun;
                    mover.TarCom=&cell;
                    mover.Doing=DoType(0);
                    mover.Approach_Target(false);
                    Verify(mover.action==0x1b,"F077 stationary AI approaches with a valid deploy weapon");
                    mover.action=-1;
                    mover.CurrentMission=MISSION_ATTACK;
                    motion->Move_To(Coord(cell.CellID));
                    mover.Approach_Target(false);
                    Verify(!motion->Is_Moving() && mover.ShouldDeploy && mover.action==-1,
                        "F077 a moving infantry stops and defers deployment to the AI tick");
                    mover.ShouldDeploy=false;
                    mover.Doing=DoType(0x1c);
                    mover.nearby=false;
                    mover.action=-1;
                    mover.Approach_Target(true);
                    Verify(mover.action==-1,"F077 forced approach does not undeploy");
                    mover.Approach_Target(false);
                    Verify(mover.action==0x1f,"F077 deployed AI leaves stance out of range");
                    mover.action=-1;
                    crawler.DeployFireWeapon=INT_MAX;
                    mover.Approach_Target(false);
                    Verify(mover.action==-1,"F077 invalid weapon is rejected before dereference");
                    mover.IsInLimbo=false;
                    mover.IsInPlayfield=true;
                    mover.CurrentMission=MISSION_ATTACK;
                    mover.NavCom=&nearCell;
                    mover.nearby=true;
                    mover.FootClass::Approach_Target(false);
                    Verify(!mover.assignments && mover.NavCom==&nearCell,"F127 stop-in-range wins over forced pursuit");
                    mover.nearby=false;
                    const auto originalSpeed=crawler.MaxSpeed;
                    crawler.MaxSpeed=MPHType(0);
                    mover.FootClass::Approach_Target(false);
                    Verify(!mover.assignments && mover.NavCom==&nearCell,"F133 fixed infantry cannot pursue");
                    crawler.MaxSpeed=MPHType(24);
                    mover.FootClass::Approach_Target(false);
                    mover.FootClass::Approach_Target(false);
                    crawler.MaxSpeed=originalSpeed;
                    Verify(mover.assignments==1 && mover.NavCom==mover.TarCom,"F127 map enables pursuit without reassigning the same destination");
                    mover.NavCom=nullptr;
                    mover.IsInLimbo=true;
                    crawler.Weapons[0].Weapon=nullptr;
                    crawler.DeployFireWeapon=0;
                    crawler.Deployer=crawler.DeployFire=false;
                    mover.TarCom=nullptr;
                    mover.Doing=DoType(0);
                    mover.Class=&soldier;
                    buyer.IsHuman=human;
                }
                nearCell.OccupierPtr=&mover;
                const bool moved=motion->Mark_Head_To(Coord(cell.CellID));
                const int reserved=cell.Flag.Composite&31;
                cell.Flag.Composite|=32;
                cell.BridgeFlag.Composite=31;
                WatchOccupation(cell);
                Frame=85;
                CheckOccupation();
                Verify(moved && reserved && cell.Flag.Composite==reserved && !cell.BridgeFlag.Composite,
                    "X136 an adjacent walker keeps its step without protecting the other deck or vehicle bit");
                motion->Mark_Head_To(COORD_NONE);
                cell.Flag.Composite=reserved;
                Frame=102;
                CheckOccupation();
                Verify(!cell.Flag.Composite,"X136 a cancelled step on a watched cell expires without another dirty event");
                nearCell.OccupierPtr=nullptr;
                Map.Array[slot-1]=previous;
                Frame=now;
            }
            pad.ToBuild=RTTI_AIRCRAFTTYPE;
            pad.ExitCoordinate=Coord(0,0,0);
            BuildingClass airport(&pad,&buyer);
            airport.ObjectClass::Set_Coord(Coord(cell.CellID));
            Verify(Map.Is_Valid(cell.CellID) && Map.In_Local_Radar(cell.CellID,false) &&
                airport.Get_Coord().As_Cell()==cell.CellID,"jumpjet destination is inside the local playable area");
            Verify(Orders::Exit(paid,airport,product)==2 && product==paid.Get_Object() &&
                product->Fetch_RTTI()==RTTI_UNIT && product->House==&buyer && !product->IsInLimbo &&
                product->MissionQueue==MISSION_GUARD && jet.attempts==3 && Units.Count()==units+1 && buyer.Available_Money()==credits,
                "retry at a compatible airport commits one replacement to the original paid factory");
            Verify(paid.Completed() && !paid.Get_Object() && !paid.Completed(),
                "jumpjet order can be delivered exactly once");
            product->IsInLimbo=true;
            delete product;
            Map.Array[slot]=old;
            if (length<=slot) Map.Array.Resize(length);
            Map.PlayRect=play;
            Map.LocalRect=local;
        }
        {
            BuildingTypeClass otherPad("SIM_SECOND_PAD");
            otherPad.NumberOfDocks=1;
            BuildingClass spare(&otherPad,&receiver);
            dock.IsActive=spare.IsActive=true;
            dock.IsInLimbo=spare.IsInLimbo=false;
            dock.Strength=spare.Strength=100;
            wing.IsAirportBound=rotor.IsAirportBound=proxy.IsAirportBound=true;
            wing.Dock.Add(&pad);
            wing.Dock.Add(&otherPad);
            rotor.Dock.Add(&pad);
            proxy.Dock.Add(&pad);
            ProductionAdmission::Docks partial,full;
            partial.Add(dock);
            partial.Add(spare);
            partial.Reserve(wing,1);
            Verify(partial.Accept(rotor) && partial.Accept(rotor),
                "AI shifts flexible reservations to a compatible second airport and probes without consuming space");
            full.Add(dock);
            full.Add(spare);
            full.Reserve(wing,1);
            full.Reserve(rotor,1);
            Verify(!full.Accept(rotor) && !full.Accept(wing) && full.Accept(proxy),
                "full airports reject regular candidates while a jumpjet proxy takes no dock");
            wing.Dock.Clear();
            rotor.Dock.Clear();
            proxy.Dock.Clear();
            dock.IsInLimbo=spare.IsInLimbo=true;
        }
        {
            FactoryClass queue;
            BuildingClass defense(&part,&buyer);
            buyer.IsHuman=buyer.IsPlayerControl=false;
            part.BuildCat=5;
            queue.Set(defense);
            buyer.Primary_ForDefenses=&queue;
            Verify(ProductionAdmission::DefenseReserved(buyer,part.HeapID) &&
                !ProductionAdmission::DefenseReserved(buyer,pad.HeapID) &&
                !ProductionAdmission::DefenseReserved(receiver,part.HeapID),
                "AI defense reservation is scoped to one product and owner");
            buyer.Primary_ForDefenses=nullptr;
            queue.Completed();
            Verify(!ProductionAdmission::DefenseReserved(buyer,part.HeapID),"delivered defense frees its reservation");
        }
        Verify(Impact(reverse.Name()) && Impact(reverse.Name())->reverse && AresRequirements::Reverse(buyer,type) &&
            AresRequirements::Reversed(buyer,type) && !AresRequirements::Reverse(buyer,type) &&
            !AresRequirements::Reversed(receiver,type),"warhead research is owner-specific and idempotent");
        buyer.Power=100;
        buyer.Drain=50;
        buyer.PowerBlackoutTimer=0;
        shop.IsOn=second.IsOn=shop.IsPoweredOn=second.IsPoweredOn=true;
        shop.Strength=second.Strength=100;
        buyer.FactoryPlants.Add(&shop);
        buyer.FactoryPlants.Add(&second);
        buyer.CalculateCostMultipliers();
        Verify(buyer.FUN_0050BEB0(&type)==.5f && buyer.FUN_0050BEB0(&denied)==1.f &&
            buyer.FUN_0050BEB0(&unlisted)==1.f,"real plants respect allow, deny and a shared per-type cap");
        buyer.PowerBlackoutTimer=10;
        Verify(buyer.FUN_0050BEB0(&type)==1.f,"blackout suspends the merged discount");
        buyer.PowerBlackoutTimer=0;
        shop.DisableTemporal();
        second.DisableTemporal();
        Verify(buyer.FUN_0050BEB0(&type)==1.f,"temporally disabled plants leave the filtered roster");
        shop.EnableTemporal();
        second.EnableTemporal();
        Verify(buyer.FUN_0050BEB0(&type)==.5f,"power restoration rebuilds the filtered discount exactly once");
        using namespace GameExtensions::Counters;
        if (GameExtensions::Lookup<YR_CounterPolicyV1>(YR_COUNTER_SERVICE,1)) {
            Verify(GrantVirtual(buyer,restricted.HeapID,18)==1 && buyer.FUN_0050BEB0(&type)==.5f,
                "a real plant and a protocol plant share one discount limit");
            buyer.UnitFactories=2;
            Verify(VirtualFactoryCount(buyer,RTTI_UNITTYPE,false)==1 &&
                SpeedFactories(buyer,RTTI_UNITTYPE,false)==2,
                "excluded protocol factory provides support without contributing a speed bonus");
            RebuildVirtualProduction(buyer);
            Verify(SpeedFactories(buyer,RTTI_UNITTYPE,false)==2,"production rebuild restores hidden speed exclusions");
            buyer.UnitFactories=0;
            Verify(buyer.FUN_0050BEB0(&type)==.5f && RevokeVirtualGroup(buyer,18,1)==1 &&
                buyer.FUN_0050BEB0(&type)==.5f,"restoration and revocation preserve physical plant discounts");
        }
        buyer.FactoryPlants.Clear();
        buyer.CalculateCostMultipliers();
        receiver.Power=100;
        receiver.Drain=50;
        receiver.PowerBlackoutTimer=0;
        shop.House=&receiver;
        receiver.FactoryPlants.Add(&shop);
        receiver.CalculateCostMultipliers();
        Verify(receiver.FUN_0050BEB0(&type)==.5f && buyer.FUN_0050BEB0(&type)==1.f,
            "changing the plant roster moves discounts between owners");
        receiver.FactoryPlants.Clear();
        receiver.CalculateCostMultipliers();
        shop.House=&buyer;
        {
            const auto oldMode=Session.Type;
            Session.Type=GAME_SKIRMISH;
            buyer.IsStarted=true;
            buyer.Base.PlacementCenter=Cell(12,14);
            buyer.Base.Nodes.Add(BaseNodeClass(restricted.HeapID,Cell(12,14)));
            buyer.ConYards.Add(&shop);
            Verify(!ProductionAdmission::StartExpansion(shop),"first AI yard uses the ordinary base initializer");
            buyer.ConYards.Add(&second);
            Verify(ProductionAdmission::StartExpansion(second) && buyer.Base.PlacementCenter==Cell(12,14) &&
                buyer.Base.Nodes[0].CellID==Cell(12,14),"AI secondary deployment preserves the original base plan");
            Verify(ProductionAdmission::TakeProbe(200,2) && ProductionAdmission::TakeProbe(200,2) &&
                !ProductionAdmission::TakeProbe(200,2) && ProductionAdmission::TakeProbe(201,2),
                "expansion search shares and replenishes its frame budget");
            Verify(ProductionAdmission::ProbeCell(Cell(64,64),0)!=ProductionAdmission::ProbeCell(Cell(64,64),1),
                "consecutive deployment probes visit different sides of a yard");
            const int row=buyer.Base.Nodes.Count();
            buyer.Base.Nodes.Add(BaseNodeClass(restricted.HeapID,Cell(31,31)));
            buyer.Base.Nodes[row].Anchor=second.Fetch_ID();
            buyer.Planner.generated=1;
            buyer.Planner.demand=shape.HeapID+1;
            buyer.Expansion.step=19;
            buyer.Planner.order=0;
            Verify(ProductionAdmission::StartExpansion(second) && !buyer.Planner.demand && !buyer.Expansion.step,
                "deployment retires a pending expansion demand without duplicating it");
            ProductionAdmission::LostYard(buyer,second.Fetch_ID());
            Verify(buyer.Base.Nodes[row].Anchor==-1 && buyer.Base.Nodes[row].CellID==CELL_NONE &&
                buyer.Base.Nodes[0].CellID==Cell(12,14),"lost expansion yard releases only local unplaced sites");
            buyer.ConYards.Clear();
            buyer.Base.Nodes.Clear();
            Session.Type=oldMode;
        }
        Verify(buyer.FUN_0050BEB0(&type)==1.f,"removing the final real plant drops its price override");
    }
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
            {
                restricted.ToBuild=RTTI_UNITTYPE;
                restricted.Naval=false;
                BuildingClass site(&restricted,&owner);
                site.ObjectClass::Set_Coord(Coord(Cell(24,28)));
                site.WasOnline=site.IsOn=site.IsPoweredOn=site.IsDown=true;
                site.Strength=100;
                site.IsInLimbo=false;
                site.IsActive=true;
                BuildingIndex::Synchronize(&site);
                BuildingIndex::Synchronize(&site);
                const auto at=site.Get_Coord().As_Cell();
                auto rings=[&](int offset) {
                    return BuildingIndex::EnhancerPreview(&owner,pad.HeapID,Cell(at.X+offset,at.Y));
                };
                const auto edge=rings(3);
                Verify(edge.size()==1 && edge.front().radius==2 && edge.front().origin.As_Cell()==at &&
                    rings(3).data()==edge.data(),"enhancer preview map opt-in, truncated radius, inclusive 1.5 boundary and reuse");
                Verify(rings(4).empty() && BuildingIndex::EnhancerPreview(&owner,restricted.HeapID,at).empty() &&
                    BuildingIndex::EnhancerPreview(nullptr,pad.HeapID,at).empty(),"enhancer preview excludes distant and unrelated targets");
                site.IsPoweredOn=false;
                BuildingIndex::Synchronize(&site);
                Verify(rings(0).empty(),"enhancer preview hides unpowered sources");
                site.IsPoweredOn=true;
                BuildingIndex::Synchronize(&site);
                Verify(rings(0).size()==1,"enhancer preview recovers on power restoration");
                Verify(BuildingIndex::BonusFactories(&owner,RTTI_UNITTYPE,false,2)==1 &&
                    BuildingIndex::BonusFactories(&owner,RTTI_UNITTYPE,true,2)==2,
                    "bonus exclusion is idempotent and separates naval production");
                site.IsInLimbo=true;
                BuildingIndex::Synchronize(&site);
                Verify(rings(0).empty(),"enhancer preview removal clears cached area");
                Verify(BuildingIndex::BonusFactories(&owner,RTTI_UNITTYPE,false,2)==2,
                    "factory removal clears the production bonus exclusion");
            }
            const int a=factory.HeapID,b=other.HeapID;
            factory.BuildLimit=2;
            factory.Power=100; factory.Drain=30;
            other.BuildLimit=0;
            other.Power=7; other.Drain=1;
            Verify(GrantVirtual(owner,a,3) && GrantVirtual(owner,b,3) && GrantVirtual(owner,a,3) &&
                GrantVirtual(owner,a,4) && GrantVirtual(owner,b,4) && VirtualCount(owner,a)==2 &&
                VirtualCount(owner,b)==2,"a saturated protocol grant consumes the request without exceeding BuildLimit");
            auto& weed=*owner.SuperWeapon[absent.HeapID];
            weed.IsPresent=true;
            weed.IsSuspended=false;
            weed.IsReady=false;
            weed.Control.Start();
            weed.Control=100;
            owner.Weed.Increase_Amount(6,0);
            weed.SetCharge(100);
            weed.AI(false);
            Verify(!weed.IsReady && weed.Control.Value()==15 && weed.Anim_Stage()==32,
                "weed charge resists manual percentages and reports fractional storage");
            owner.Weed.Increase_Amount(6,1);
            weed.AI(false);
            weed.AI(false);
            Verify(weed.IsReady && owner.Weed.Get_Total_Amount()==2 && weed.Anim_Stage()==54,
                "weed charge consumes the exact cost once across storage slots");
            weed.IsPresent=false;
            weed.IsReady=false;
            auto& pulse=*owner.SuperWeapon[kill.HeapID];
            auto& resetSW=*owner.SuperWeapon[restart.HeapID];
            auto& readySW=*owner.SuperWeapon[ready.HeapID];
            const bool withK=GameExtensions::Counters::Policy()!=nullptr;
            if (withK) {
                resetSW.IsPresent=readySW.IsPresent=true;
                resetSW.SetReadiness(true); readySW.SetReadiness(false);
                resetSW.Control=0;
                readySW.Control=17;
                Verify(GrantVirtual(owner,restricted.HeapID,17) && GrantVirtual(owner,restricted.HeapID,17) &&
                    HiddenCost(owner,type,1.f)==.5f && HiddenCost(owner,denied,1.f)==1.f &&
                    HiddenCost(owner,unlisted,1.f)==1.f,"restricted hidden discounts apply deny, allow and count cap");
                RebuildVirtualProduction(owner);
                Verify(HiddenCost(owner,type,1.f)==.5f && RevokeVirtualGroup(owner,17,2)==2 &&
                    HiddenCost(owner,type,1.f)==1.f,"restricted hidden price rebuild and group removal");
            }
            Verify(!AresSW::Fire(pulse,CELL_NONE,false) && VirtualCount(owner,a)==2 && VirtualCount(owner,b)==2,
                "rejected superweapon order leaves both protocol groups intact");
            if (withK) Verify(resetSW.IsReady && !readySW.IsReady,"rejected launch cannot change linked charge");
            pulse.Grant(true,false,false);
            Verify(AresSW::Fire(pulse,CELL_NONE,false) && !AresSW::Fire(pulse,CELL_NONE,false) &&
                pulse.ShotsFired==1,"one-time native firing settles the configured revocation exactly once");
            if (withK) Verify(!resetSW.IsReady && resetSW.Control.Value()==resetSW.GetRechargeTime() &&
                readySW.IsReady && !readySW.Control.Value() && !owner.SuperWeapon[absent.HeapID]->Is_Present(),
                "super links reset before ready and skip ungranted or missing targets");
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
        Verify(!GameExtensions::RuleViews::FilterBox() && !GameExtensions::RuleViews::DeployGroup(2).Active(),
            "recording never consumes local selection overrides");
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
        RA2MDINI.Put_String("Phobos","PrioritySelectionFiltering","no");
        RA2MDINI.Put_String("Phobos","PriorityDeployFiltering","no");
        RA2MDINI.Put_String("Phobos","ShowPowerPlantEnhancerRange","");
        RA2MDINI.Put_String("Phobos","ShowFlashOnSelecting","");
        RA2MDINI.Put_String("Phobos","ShowPlacementPreview","no");
        RA2MDINI.Put_String("Phobos","DrawAdjacentBoundary","no");
        GameExtensions::ConfigureScenarioDisplay(&blankMap);
        {
            using namespace GameExtensions::RuleViews;
            Verify(!PreviewArt(&shapeA) && GridStyle() && !GridStyle()->corners && GridStyle()->alpha==25,
                "U009 client switch suppresses previews and restores normal grid alpha");
            RA2MDINI.Put_String("Phobos","ShowPlacementPreview","");
            RA2MDINI.Put_String("Phobos","DrawAdjacentBoundary","");
            DeployGroup mixed(2),blocked(2);
            mixed.Include(&gun); mixed.Include(&type);
            blocked.Include(&type); blocked.Include(&denied);
            Verify(!FilterBox() && mixed.Allows(&gun) && !blocked.Allows(&type) &&
                !SelectionFlash() && !BuildingTypeSelectable(),"player toggles do not bypass an explicit deployment prohibition");
        }
        RA2MDINI.Put_String("Phobos","PrioritySelectionFiltering","");
        RA2MDINI.Put_String("Phobos","PriorityDeployFiltering","");
        Verify(!GameExtensions::Phase3Rules::LimboKill(&kill),"reload empty IDs removes a previously bound kill rule");
        map.Put_String("SIM_KILL","LimboKill.IDs","bad");
        GameExtensions::ConfigureScenarioDisplay(&map);
        Verify(!GameExtensions::Phase3Rules::LimboKill(&kill),"read failure cannot retain a previously bound kill rule");
        map.Put_String("SIM_KILL","LimboKill.IDs","4");
        {
            HouseTypeClass country("SIM_RESTORE_OWNER");
            HouseClass owner(&country);
            BuildingClass site(&restricted,&owner);
            site.IsActive=true;
            site.IsInLimbo=false;
            site.Strength=100;
            owner.Buildings.Add(&site);
            // Reuse the real rule-binding pass at this existing reload point.
            // The callback has no borrowed context after synchronous restore.
            static CCINIClass* restoredMap;
            restoredMap=&map;
            const auto bindRules=+[] { GameExtensions::ConfigureScenarioDisplay(restoredMap); };
            map.Put_String("SIM_FILTER","ExcludeFromMultipleFactoryBonus","no");
            NativeSave::RebuildScenarioIndexes(bindRules);
            Verify(BuildingIndex::BonusFactories(&owner,RTTI_UNITTYPE,false,2)==2,
                "E12 restored factory indexes consume the newly bound map bonus exclusion");
            map.Put_String("SIM_FILTER","ExcludeFromMultipleFactoryBonus","");
            NativeSave::RebuildScenarioIndexes(bindRules);
            Verify(BuildingIndex::BonusFactories(&owner,RTTI_UNITTYPE,false,2)==1,
                "E12 repeated restore rebuilds the rule bonus exclusion exactly once");
            restoredMap=nullptr;
            owner.Buildings.Delete(&site);
            site.IsInLimbo=true;
            BuildingIndex::Remove(&site);
        }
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
    YRpp::Reader sdk;
    sdk.Connect(&sdkServices);
    YRpp::TypeView metadata;
    Verify(sdk.ReadType(YR_TECHNO_UNIT,type.Fetch_Heap_ID(),name,sizeof(name),metadata)==YR_TECHNO_OK &&
        metadata.HasLabel() && !std::strcmp(name,"MapN") && metadata.HasFixedWingInfo() &&
        !metadata.IsFixedWing() && sdk.ReadType(YR_TECHNO_UNIT,-1,name,sizeof(name),metadata)==YR_TECHNO_INVALID &&
        !metadata.flags && !*name,"S5 caller-owned type metadata resets on failure");
    sdk.Disconnect();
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
        Verify(actor.ShieldData.HP == 15 && actor.ShieldDeadline() == startFrame + 45,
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
        Verify(actor.ShieldData.HP == 15 && actor.ShieldDeadline() == startFrame + 45,
            "S0 shield remains unchanged before deadline");
        ++Frame;
        Verify(due() == 1, "E1 native shield reaches deadline");
        Shield::Tick(actor);
        timers.Sync(entity, actor);
        Verify(!due(), "E1 repeated native tick cannot consume old deadline");
        Shield::Tick(actor);
        Verify(actor.ShieldData.HP == 20 && actor.ShieldDeadline() == startFrame + 90,
            "S0 shield heals once on deadline even on repeated tick");
        Frame = actor.ShieldDeadline();
        actor.Deactivated = true;
        Shield::Tick(actor);
        Verify(due() == 0 && actor.ShieldData.HP == 20 && !actor.ShieldDeadline() &&
            !actor.ShieldData.Timers.SelfHealing.IsTicking() && !actor.ShieldData.Timers.SelfHealing.TimeLeft,
            "E1 offline Pause preserves zero remaining without a running deadline");
        ++Frame;
        actor.Deactivated = false;
        Shield::Tick(actor);
        timers.Sync(entity, actor);
        Verify(!due() && actor.ShieldData.HP == 25 && actor.ShieldDeadline() == Frame + 45,
            "E1 online recovery uses the current frame");
        WarheadTypeClass hitType("E1HIT");
        TechnoClass* attacker=nullptr;
        Frame = actor.ShieldDeadline();
        Verify(due() == 1, "E1 due before damage");
        for (int i = 0; i < 2; ++i) {
            int hit = 2;
            Verify(Shield::PrepareReceipt(actor) && Shield::Receive(actor,attacker,hitType,hit,0,&player) && !hit,"E1 ordinary receipt");
            timers.Sync(entity, actor);
            Shield::Tick(actor);
            Verify(!due() && timers.Size() == 1 && actor.ShieldData.HP == 23 - i * 2 &&
                   actor.ShieldDeadline() == Frame + 45, "E1 damage precedes tick and restarts healing");
            ++Frame;
        }
        int fatal = 100;
        Verify(Shield::PrepareReceipt(actor) && Shield::Receive(actor,attacker,hitType,fatal,0,&player) && !actor.ShieldData.HP, "E1 shield breaks");
        timers.Sync(entity, actor);
        Frame += 89;
        Verify(!due() && actor.ShieldDeadline() == Frame + 1, "E1 respawn replaces healing");
        ++Frame;
        Verify(due() == 1, "E1 respawn candidate");
        Shield::Tick(actor);
        timers.Sync(entity, actor);
        Verify(!due() && actor.ShieldData.HP == 20, "E1 native respawn");
        UnitTypeClass plain("E1PLAIN");
        actor.Class = &plain;
        Shield::Tick(actor);
        timers.Sync(entity, actor);
        Verify(!timers.Size() && !actor.ShieldDeadline() && !actor.ShieldData.HP,
            "E1 unshielded conversion cancels timer");
        actor.Class = &type;
        Frame = startFrame;
        Shield::Tick(actor);
        timers.Sync(entity, actor);
        Verify(timers.Size() == 1 && actor.ShieldData.HP == 15 && actor.ShieldDeadline() == Frame + 45,
            "E1 conversion back binds the original profile");
        {
            TemporalClass freeze(&actor);
            actor.TemporalTargetingMe=&freeze;
            Shield::Temporal(actor,true);
            Shield::Tick(actor);
            Frame+=50;
            Shield::Tick(actor);
            Verify(actor.ShieldData.HP==15 && actor.ShieldData.Temporal &&
                !actor.ShieldData.Timers.SelfHealing.IsTicking() &&
                actor.ShieldData.Timers.SelfHealing.TimeLeft==45 && !actor.ShieldDeadline(),"E6 frozen shield keeps its original deadline");
            actor.TemporalTargetingMe=nullptr;
            Shield::Tick(actor);
            Shield::Tick(actor);
            Verify(actor.ShieldData.HP==15 && !actor.ShieldData.Temporal && actor.ShieldDeadline()==Frame+45,
                "E6 thaw shifts the deadline exactly once");
            Frame=startFrame;
            actor.ShieldData.Timers.SelfHealing.Start(45);
        }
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
        Verify(!GameExtensions::HasPhobosEffect(actor,"LATEFX") &&
            !GameExtensions::HasPhobosEffect(actor,"LATEFX") && int(actor.Arm)==40,
            "606 frame jumps and repeated reads do not consume legacy initial delay");
        // Mix AttachEffectClass::AI returns even when InitialDelay reaches zero.
        for (int step=1;step<=3;++step) {
            if (step>1) ++Frame;
            actor.Arm=40;
            GameExtensions::PauseForObservation(actor);
            Verify(!GameExtensions::HasPhobosEffect(actor,"LATEFX") && int(actor.Arm)==40,
                "606 legacy wait update leaves the current timer intact");
        }
        ++Frame;
        actor.Arm=40;
        GameExtensions::PauseForObservation(actor);
        Verify(GameExtensions::HasPhobosEffect(actor,"LATEFX") &&
            GameExtensions::HasPhobosEffect(actor,"LATEFX") && int(actor.Arm)==20,
            "606 fourth legacy update activates and scales once");
        GameExtensions::PauseForObservation(actor);
        Verify(int(actor.Arm)==20 && GameExtensions::RemovePhobosEffect(actor,"LATEFX"),
            "606 repeated legacy update does not scale the current timer again");

        Frame=savedFrame;
        actor.Arm=savedArm;
        const YR_EffectItemV1 sharedDelay{"LATEAE",12,3,-1,-1,0};
        Verify(GameExtensions::CommandAttach(actor,nullptr,&sharedDelay,1)==1 &&
            !GameExtensions::HasPhobosEffect(actor,"LATEAE"),"606 shared delay does not activate immediately");
        Frame+=3;
        actor.Arm=40;
        Verify(GameExtensions::HasPhobosEffect(actor,"LATEAE") &&
            GameExtensions::HasPhobosEffect(actor,"LATEAE") && int(actor.Arm)==40,
            "606 early reads see the projected effect without consuming activation");
        GameExtensions::PauseForObservation(actor);
        GameExtensions::PauseForObservation(actor);
        Verify(int(actor.Arm)==20 && GameExtensions::RemovePhobosEffect(actor,"LATEAE"),
            "606 simulation commits the delayed activation exactly once after preview");
        Frame=savedFrame;
        actor.Arm=savedArm;
    }
    // P06. Probe the native clock and magazine entry points on live
    // registered units. Keep the random stream and shared type pristine.
    if (p06Clock) {
        namespace Battle=GameExtensions::Battle;
        Verify(Battle::Enabled(YR_B_PRE_FIRE) && Battle::Enabled(YR_B_WEAPON_TIME),
            "P06 active pre-fire and weapon timing channels");
        struct Shooter final : UnitClass {
            ~Shooter() override { IsInLimbo=true;Class=nullptr;House=nullptr; }
        };
        auto host=std::make_unique<Shooter>();
        auto front=std::make_unique<Shooter>();
        auto rear=std::make_unique<Shooter>();
        host->Class=front->Class=rear->Class=&type;
        host->House=front->House=rear->House=&player;
        host->IsActive=front->IsActive=rear->IsActive=true;
        host->Strength=front->Strength=rear->Strength=50;
        host->IsInLimbo=false;
        front->IsInLimbo=rear->IsInLimbo=true;
        const bool open=type.OpenTopped;
        const int cap=type.MaxAmmo;
        type.OpenTopped=true;type.MaxAmmo=3;
        host->Ammo=1;front->Ammo=rear->Ammo=0;
        host->Cargo.Attach(rear.get());
        host->Cargo.Attach(front.get());
        host->StartReloading();
        Verify(!host->Ammo && front->Ammo==1 && !rear->Ammo,
            "N114 only the front eligible rider receives the last round");
        front->Ammo=3;host->Ammo=2;
        host->StartReloading();
        Verify(host->Ammo==1 && front->Ammo==3 && rear->Ammo==1,
            "N114 a full rider is skipped and the next rider gets exactly one round");
        auto* first=host->Cargo.Detach_Object();
        auto* last=host->Cargo.Detach_Object();
        host->StartReloading();
        Verify(first==front.get() && last==rear.get() && host->Ammo==1 && rear->Ammo==1,
            "N114 detached riders receive nothing");
        type.OpenTopped=open;type.MaxAmmo=cap;

        auto& w=*p06Clock;
        const auto random=Scen->RandomNumber;
        auto expected=random;
        host->BurstIndex=1;
        const int gap=Battle::WeaponTime(*host,w,0,3,YR_B_BURST_WAIT,22);
        host->BurstIndex=2;
        const int second=Battle::WeaponTime(*host,w,0,3,YR_B_BURST_WAIT,22);
        Verify(!gap && second==7 && Scen->RandomNumber.Diagnostic_State_Hash()==random.Diagnostic_State_Hash(),
            "N171 explicit zero and fixed waits consume no extra draw");
        host->BurstIndex=3;
        const int jitter=Battle::WeaponTime(*host,w,0,3,YR_B_JITTER,0);
        const int check=expected(4,8);
        Verify(jitter==check && Scen->RandomNumber.Diagnostic_State_Hash()==expected.Diagnostic_State_Hash(),
            "F192 final jitter consumes exactly one native ranged draw");
        Scen->RandomNumber=random;
        Verify(!Battle::Recoil(*host,w,0),"F164 configured weapon suppresses native recoil");
        host->Class=&gun;host->GattlingValue=5;
        Verify(Battle::ShotDamage(*host,nullptr,w,0,10)==17,"X012 native damage adds the truncated charge");
        host->Class=&type;
        const auto savedWeapon=type.Weapons[0].Weapon;
        type.Weapons[0].Weapon=&w;
        host->BurstIndex=0;
        const auto epoch=Frame;
        const int began=Battle::PreFire::Gate(*host,&actor,0,1);
        ++Frame;
        const int waiting=Battle::PreFire::Gate(*host,&actor,0,1);
        ++Frame;
        const int ready=Battle::PreFire::Gate(*host,&actor,0,1);
        Frame=epoch;
        type.Weapons[0].Weapon=savedWeapon;
        Verify(began==2 && waiting==1 && !ready,"N174 native gate starts, waits and releases at the deadline");
        struct Footman final : InfantryClass {
            ~Footman() override { IsInLimbo=true;Class=nullptr;House=nullptr; }
        };
        auto foot=std::make_unique<Footman>();
        foot->Class=&soldier;foot->IsActive=true;foot->IsInLimbo=false;foot->House=&player;foot->Strength=50;
        {
            Battle::SequenceScope preserve(foot.get(),w.Fetch_ID());
            Verify(!Battle::SequenceScope::reset(foot.get()) && Battle::SequenceScope::reset(host.get()),
                "F195 keep only this infantry firing sequence");
        }
        Verify(Battle::SequenceScope::reset(foot.get()),"F195 sequence exception ends with the shot");
    }
    Probe state{GameExtensions::TechnoRefs::Make(actor),player.Fetch_Heap_ID(),player.Fetch_ID()};
    Vehicle other;
    other.Class=&type;
    other.House=&player;
    other.IsActive=true;
    other.IsInLimbo=false;
    other.Strength=55;
    actor.IronCurtainTimer=21;
    actor.ForceShielded=1;
    actor.IronTintStage=3;
    YR::Common::Conversion::Engine::CommitLinks({actor,other,type});
    Verify(other.IsIronCurtained() && other.ForceShielded && other.IronTintStage==3 &&
        other.IronCurtainTimer.Value()==actor.IronCurtainTimer.Value(),"replacement inherits remaining force shield time");
    actor.IronCurtainTimer=other.IronCurtainTimer=0;
    actor.ForceShielded=other.ForceShielded=0;
    {
        using namespace GameExtensions;
        const auto savedFrame=Frame;
        const auto maximum=type.MaxStrength;
        const int ammo=actor.Ammo;
        const auto power=player.Power,drain=player.Drain;
        player.Power=player.Drain=1;
        type.MaxStrength=100;
        actor.Ammo=1;
        const auto tick=[&] {
            ++Frame;
            PauseForObservation(actor);
            return HasPhobosEffect(actor,"E3WATCH");
        };
        const auto passive=[](TechnoClass& recipient) {
            ++Frame;
            PauseForObservation(recipient);
            return HasPhobosEffect(recipient,"E6PASSIVE");
        };
        Verify(ApplyPhobosEffect(actor,"E6PASSIVE") && passive(actor) && passive(actor),
            "E6 no target or drain keeps a passive lease");
        actor.DrainingMe=&other;
        Verify(!passive(actor),"E6 drain wakes the recipient before expiry");
        actor.DrainingMe=nullptr;
        Verify(ApplyPhobosEffect(actor,"E6PASSIVE") && passive(actor),"E6 rearm range watch");
        actor.TarCom=&other;
        Verify(!passive(actor),"E6 acquiring a target wakes the range check");
        actor.TarCom=nullptr;
        {
            BuildingClass site(&restricted,&player);
            site.Strength=50;
            site.IsInLimbo=false;
            site.IsActive=true;
            Verify(ApplyPhobosEffect(site,"E6PASSIVE") && passive(site),"E6 building awaits sale");
            site.CurrentMission=MISSION_DECONSTRUCTION;
            site.ArchiveTarget=&other;
            Verify(passive(site),"E6 undeploy does not satisfy a selling rule");
            site.ArchiveTarget=nullptr;
            Verify(!passive(site),"E6 sale wakes the same building in deconstruction");
            site.IsInLimbo=true;
        }
        Frame=savedFrame;
        Verify(ApplyPhobosEffect(actor,"E3WATCH") && tick() && tick() && PhobosSpeed(actor)==1.5,
            "E3 unchanged powered effect retains its factor");
        // Phobos OnlineCheck consults grid power only for buildings. Vehicles
        // respond to their own EMP and deactivation conditions.
        --player.Power;
        Verify(tick() && PhobosSpeed(actor)==1.5,"E3 grid deficit alone keeps a vehicle online");
        ++player.Power;
        actor.EMPLockRemaining=2;
        Verify(!tick() && PhobosSpeed(actor)==1.,"E3 EMP suspends the vehicle factor");
        actor.EMPLockRemaining=0;
        Verify(tick() && PhobosSpeed(actor)==1.5,"E3 EMP recovery wakes the same lease");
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
        Verify(HasPhobosEffect(other,"FX"),"E3 transfer preserves unspent legacy updates across a frame jump");
        for (int step=1;step<=3;++step) {
            if (step>1) ++Frame;
            PauseForObservation(other);
            Verify(HasPhobosEffect(other,"FX")==(step<3),"E3 transferred legacy effect lasts three updates");
        }
        Verify(ApplyPhobosEffect(actor,"FXAE",3,nullptr,1) && CommandTransfer(actor,other)==1 &&
            !HasPhobosEffect(actor,"FXAE") && HasPhobosEffect(other,"FXAE") && !CommandTransfer(actor,other),
            "E3 shared transfer invalidates both recipients without duplicating a source");
        Frame+=3;
        Verify(!HasPhobosEffect(other,"FXAE"),"E3 transferred shared effect projects expiry before update");
        PauseForObservation(other);
        Verify(!HasPhobosEffect(other,"FXAE"),"E3 transferred effect keeps its deadline");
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
            Verify(ApplyPhobosEffect(actor,"E3WATCH",4) && ApplyPhobosEffect(actor,"E3AE",4) &&
                tick() && HasPhobosEffect(actor,"E3AE") &&
                SUCCEEDED(CreateStreamOnHGlobal(nullptr,TRUE,&stream)) &&
                SUCCEEDED(Obs::Save(actor,stream)) && SUCCEEDED(stream->Seek({},STREAM_SEEK_SET,nullptr)) &&
                SUCCEEDED(Obs::Load(restored,stream)), "E3 restore actor effect section into a fresh recipient");
            if (stream) stream->Release();
            // Preview both power states before spending any of the three saved updates.
            Verify(!HasPhobosEffect(restored,"E3WATCH") && !HasPhobosEffect(restored,"E3AE"),
                "E3 loaded layers respect the recipient's current power on first read");
            restored.Deactivated=false;
            Verify(HasPhobosEffect(restored,"E3WATCH") && HasPhobosEffect(restored,"E3AE") &&
                HasPhobosEffect(actor,"E3WATCH") && HasPhobosEffect(actor,"E3AE"),
                "E3 both clocks are live on both recipients before the frame jump");
            Frame+=3;
            Verify(HasPhobosEffect(restored,"E3WATCH") && HasPhobosEffect(actor,"E3WATCH") &&
                !HasPhobosEffect(restored,"E3AE") && !HasPhobosEffect(actor,"E3AE"),
                "E3 only the shared layers project expiry without object updates");
            const auto tickBoth=[&] {
                PauseForObservation(restored);
                PauseForObservation(actor);
            };
            restored.Deactivated=true;
            tickBoth();
            Verify(!HasPhobosEffect(restored,"E3WATCH") && HasPhobosEffect(actor,"E3WATCH") &&
                !HasPhobosEffect(restored,"E3AE") && !HasPhobosEffect(actor,"E3AE"),
                "E3 restore uses live power state");
            restored.Deactivated=false;
            ++Frame;
            tickBoth();
            Verify(HasPhobosEffect(restored,"E3WATCH") && HasPhobosEffect(actor,"E3WATCH") &&
                !HasPhobosEffect(restored,"E3AE") && !HasPhobosEffect(actor,"E3AE"),
                "E3 restore rebuilds the power watch");
            ++Frame;
            tickBoth();
            Verify(!HasPhobosEffect(restored,"E3WATCH") && !HasPhobosEffect(actor,"E3WATCH") &&
                !HasPhobosEffect(restored,"E3AE") && !HasPhobosEffect(actor,"E3AE"),
                "E3 original and restored leases expire together");
            restored.IsInLimbo=true;
            restored.Class=nullptr;
            restored.House=nullptr;
        }
        actor.Ammo=ammo;
        player.Power=power;
        player.Drain=drain;
        type.MaxStrength=maximum;
        Frame=savedFrame;
    }
    state.other=GameExtensions::TechnoRefs::Make(other);
    state.simulation.Connect(&sdkServices);
    probe = &state;
    Verify(Native::ObserveSimulationMap(31,OnSimulation) && Native::ObserveMap(31,OnLocal),
        "install test-only map observers");
    const auto publish = [&] { Native::Detail::mapEvents.Publish({75,state.id,-1,Native::Scenario()}); };
    publish();
    {
        Native::Engine::SimulationBatch batch;
        Session.Record = true;
        publish();
        Session.Record = false;
        Session.Play = true;
        publish();
        Session.Play = false;
        Session.Type = GAME_INTERNET;
        publish();
        Session.Type = GAME_NORMAL;
        Verify(!state.authorized && !actor.calls && Native::Engine::CanSave(),
            "S7 no command in recording, playback or network session");
        state.collecting = true;
        publish();
        Verify(!actor.calls && !Native::Engine::CanSave() && Native::Engine::DrainCaptures() == 1 &&
            actor.calls == 1 && !Native::Engine::DrainCaptures() && Native::Engine::CanSave(),
            "native batch executes the queued request once");
        publish();
        actor.DestructionSettled = true;
        Verify(!Native::Engine::DrainCaptures() && actor.calls == 1 && Native::Engine::CanSave() &&
            state.local == 6 && state.authorized == 2, "drain rechecks targets after settlement");
    }
    state.simulation.Disconnect();
    CheckEffectRestore(player,type,other);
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
    Verify(Planning_Terminal_Mission(MISSION_ENTER) && Planning_Terminal_Mission(MISSION_CAPTURE) &&
        Planning_Terminal_Mission(MISSION_EATEN) && !Planning_Terminal_Mission(MISSION_MOVE),
        "teardown restores native terminal missions");
    Verify(!GameExtensions::RuleViews::UpgradeArt(&pad,0),"upgrade art released on teardown");
    Verify(!GameExtensions::RuleViews::FilterBox() && !GameExtensions::RuleViews::DeployGroup(2).Active() &&
        !GameExtensions::RuleViews::BuildingTypeSelectable(),"gesture state does not survive scenario teardown");
    Verify(!GameExtensions::RuleViews::Type(&type) && !GameExtensions::RuleViews::Defense("SIM_SHIELD") &&
        !GameExtensions::Phase3Rules::Scenario() && !GameExtensions::Phase3Rules::LimboKill(&kill),
        "clearing a session invalidates borrowed rule views");
    Verify(!GameExtensions::RuleViews::ExtendedUpgrade(part.Name()) &&
        GameExtensions::RuleViews::FactoryDirection(&restricted)==-1 &&
        !GameExtensions::RuleViews::ThroughRoof(&type,false) &&
        !GameExtensions::RuleViews::KeepProtection(&type,false) &&
        GameExtensions::RuleViews::SyncDockedOwner(&restricted) &&
        !GameExtensions::RuleViews::AmphibiousEnter(&unlisted) &&
        GameExtensions::RuleViews::DamagedSpeed(&unlisted)==0.75 &&
        GameExtensions::Phase3Rules::SparkleDelay()==24,
        "session clear restores native defaults without stale General values");
    Scen->IsGlobalChanged=changed;
    Session.Type=mode;
    RuleINI=prior;
    Scen->RandomNumber = original;
}
