// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "type_updates.h"
#include "game/ecs/type_components.h"
#include "choice_route.h"
#include "counter_replay.h"
#include "choice_command.h"
#include "counter_runtime.h"
#include "yrpp_a_guard.h"
#include "unit_parts.h"
#include "service_lookup.h"
#include "globals.h"
#include "yrpp_a_spawn.h"
#include "yrpp_a_loss.h"
#include "warhead.h"
#include "_warhead.h"
#include <map>
#include <string>
#include "airctype.h"
#include "house.h"
#include "houstype.h"
#include "bullettype.h"
#include "aircraft.h"
#include "spawnmgr.h"
#include "yrpp_a_refs.h"
#include "yrpp_b_native.h"
#include "yrpp_a_choices.h"
#include "yrpp_a_modules.h"
#include "simulation_bridge.h"
#include "rules_session.h"
#include "map_rules.h"
#include "techno_ref.h"
#include "control_session.h"
#include "game/common_sync.h"
#include "game/common_counts.h"
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include "game/production_index.h"
#include "game/ares_radar_jam.h"
#include "game/spawn.h"
#include "game/spawn_playback.h"
#include "foot.h"
#include "cell.h"
#include "_rules.h"
#include "scenario.h"
#include "rules.h"
#include "animtype.h"
#include "anim.h"
#include "_map.h"
#include "map.h"
#include "psystype.h"
#include "infatype.h"
#include "terrtype.h"
#include "unittype.h"
#include "weapon.h"
#include "_weapon.h"
#include <bit>
#include <cmath>

namespace GameExtensions::Modules {
namespace {
namespace N=YR::Common;
static_assert(WireLimit>=MAX_EVENTS*128);
Hub hub;
struct Mounts {
    std::vector<YR_FiringPortV1> offsets;
    uint32_t flags{};
};
std::unordered_map<int,Mounts> ports;
struct DisguiseOptions {
    int fixed=-1;
    bool inherit=true;
    std::vector<int32_t> terrain;
};
std::unordered_map<int,DisguiseOptions> disguises;
std::unordered_map<int,SpawnPlan> spawnPlans;
struct LossTable {
    unsigned defaults{};
    std::map<std::string,Loss,std::less<>> entries;
};
std::unordered_map<int,LossTable> lossTables;
template<class T> struct TypeOverrides {
    T defaults{};
    std::map<std::string,T,std::less<>> entries;
    const T& Get(const char* key) const noexcept {
        if (!entries.empty() && key) {
            const auto found=entries.find(key);
            if (found!=entries.end()) return found->second;
        }
        return defaults;
    }
};
std::unordered_map<int,TypeOverrides<HitRule>> hitTables;
struct ParasiteBinding {
    YR_ParasiteV1 row{sizeof(YR_ParasiteV1),YR_CULL_INFANTRY,-1,-1,-1};
    std::string system,grapple;
};
std::unordered_map<int,TypeOverrides<ParasiteBinding>> parasiteTables;
std::unordered_map<int,TypeOverrides<unsigned>> omniTables;
std::unordered_map<int,int> boardDistances;
struct CloakBinding {
    unsigned flags{};
    std::vector<int> enter,exit;
};
std::unordered_map<int,CloakBinding> cloakBindings;
std::unordered_map<int,YR_CrushLevelsV1> crushBindings;
std::unordered_map<int,YR_CabinV1> cabins;
std::unordered_map<int,YR_JetTiltV1> tilts;
std::unordered_map<int,MovementRules> movement;
std::unordered_map<int,int> facing;
std::unordered_set<int> dockRules;
std::unordered_map<int,QuickBinding> quickBindings;
std::unordered_map<int,uint32_t> slaveRules;
struct BoardingRules {
    unsigned categories{};
    std::unordered_map<int,bool> overrides;
};
std::unordered_map<int,BoardingRules> boardingRules;
std::unordered_map<int,uint32_t> survivorRules;
struct HealthPlan { int32_t initial; double low,high; };
std::unordered_map<int,HealthPlan> healthPlans;
struct LocalClock {
    YR_TechnoRefV1 hover{};
    uint64_t revision{},generation{};
    int remaining{};
    bool held{},viewer{};
};
LocalClock localClock;
int bindingType=-1;
Slot* bindingProvider{};
uint64_t criticalRuleProvider{}; // only during the exact configure callback, including reset
struct CargoWatch {
    void* user;
    YR_CargoWatchV1 callback;
    bool separateRetirement{};
    unsigned types{};
};
std::map<uint64_t,CargoWatch> cargoProviders;
// One shared component row per configured type. Keep the provider table
// ordered for retirement, but never consult it on a normal unit tick.
struct TypeUpdate {
    TransitionBinding transition{};
    CargoWatch* cargo{};
};
YR::ECS::TypeComponents<TypeUpdate> typeUpdates;
constexpr uint32_t TickReasons = YR_TRANSITION_AMMO | YR_TRANSITION_HEALTH;
unsigned transitionTypes{}, periodicTypes{}, carrierTypes{};
void RefreshActivity() noexcept {
    transitionsActive=transitionTypes!=0;
    cargoWatchActive=carrierTypes!=0;
    typeTicksActive=periodicTypes!=0 || cargoWatchActive;
}
void SetTransition(TypeUpdate& row,TransitionBinding plan) noexcept {
    if (row.transition.mask) --transitionTypes;
    if (row.transition.mask & TickReasons) --periodicTypes;
    row.transition=plan;
    if (plan.mask) ++transitionTypes;
    if (plan.mask & TickReasons) ++periodicTypes;
}
void UnbindType(int key) noexcept {
    auto* row=typeUpdates.Find(key);
    if (!row || (!row->transition.mask && !row->cargo)) return;
    if (row->cargo) {
        --row->cargo->types;
        --carrierTypes;
    }
    SetTransition(*row,{});
    typeUpdates.Erase(key);
    RefreshActivity();
}
void ClearBindings() noexcept {
    localClock={};
    transitionTypes=periodicTypes=carrierTypes=0;
    RefreshActivity();
    typeUpdates.Clear();
    cargoProviders.clear();
    bindingProvider=nullptr;
    ports.clear();
    disguises.clear();
    spawnPlans.clear();
    lossTables.clear();
    hitTables.clear();
    parasiteTables.clear();
    parasiteActive=false;
    hitRulesActive=false;
    omniTables.clear();
    omniActive=false;
    boardingRules.clear();
    boardingHealActive=false;
    survivorRules.clear();
    survivorsActive=false;
    slaveRules.clear();
    slaveRulesActive=false;
    cloakBindings.clear();
    crushBindings.clear();
    cloakActive=crushActive=false;
    cabins.clear();
    tilts.clear();
    cabinActive=jetTiltActive=false;
    movement.clear();
    facing.clear();
    movementActive=facingActive=false;
    dockRules.clear();
    reserveDockActive=false;
    quickBindings.clear();
    quickUnloadActive=false;
    boardDistances.clear();
    fastBoardActive=false;
    healthPlans.clear();
    bindingType=-1;
}
bool crewActive{},warpActive{},watching{},restoring{},needsTypes{},badOwner{},loadedState{};
namespace P=ModuleProtocol;
std::array<uint32_t,32> posted{};
bool afterRegistered{},afterDue{},radarPending{};
Slot* inputOwner{};
bool submitted{};
bool Approved() noexcept {
    if (Session.Play || Session.Record) return false;
    if (YR::Spawn::Replay::Playing()) return P::Playback();
    if (Session.Type==GAME_IPX) return P::Network();
    const auto* cfg=YR::Spawn::Current();
    return OfflineSession() && (!cfg || !cfg->recordReplay || cfg->mode==YR::Spawn::Mode::Load || P::ready);
}
void Activate() noexcept {
    hub.enabled=Approved();
    parameterMask=rateMask=0;
    crewActive=warpActive=scatterActive=animationPlacementActive=false;
    if (hub.enabled) for (const auto& [key,s]:hub.slots) {
        parameterMask|=s.parameters;
        rateMask|=s.rates;
        warpActive|=s.warp!=nullptr;
        crewActive|=s.crew!=nullptr;
        scatterActive|=s.scatter!=nullptr;
        animationPlacementActive|=s.plan!=nullptr;
    }
    missionActive=false;
    if (hub.enabled) for (auto& [key,slot]:hub.slots) missionActive |= slot.api.mission!=nullptr;
    Battle::EnableSimulation(hub.enabled);
}
bool Sender(int slot,int32_t id) noexcept {
    if (unsigned(slot)>=posted.size() || unsigned(slot)>=unsigned(Houses.Count())) return false;
    const auto* h=Houses[slot];
    return h && h->HeapID==slot && h->Fetch_ID()==id && !h->IsDefeated && (h->IsHuman || h->IsPlayerControl);
}
bool Receive(const P::Wire& wire,int slot,bool commit,uint32_t pending) noexcept {
    return N::OnSimulationThread() && N::Scenario().phase==N::Phase::Running && !ReadOnlyScope::Active() &&
        Approved() && Sender(slot,wire.sender) && hub.Accept(wire,slot,N::Scenario().frame,commit,pending);
}
int32_t __cdecl Enable(const YR_SyncOptionsV1* o) noexcept {
    return N::OnSimulationThread() && hub.Enable(o);
}
int32_t Post(uint32_t type,const uint8_t* bytes,uint32_t n,bool selection) noexcept {
    if (!N::OnSimulationThread() || !inputOwner || submitted || !PlayerPtr || !N::CommandsAllowed() ||
        !P::ready || !hub.enabled || !Approved() || Session.MultiplayerObserver || YR::Spawn::Replay::Playing())
        return YR_SIM_DENIED;
    if (!inputOwner->Allows(type) || !(inputOwner->sync.wire_mask & (1u<<(type-1))) ||
        n>YR_MODULE_BYTES || (n && !bytes)) return YR_SIM_BAD_ARGUMENT;
    const int slot=PlayerPtr->HeapID;
    const int id=PlayerPtr->Fetch_ID();
    if (!Sender(slot,id) || Houses[slot]!=PlayerPtr) return YR_SIM_EXPIRED;
    auto& previous=posted[slot];
    if (previous<hub.received[slot]) previous=hub.received[slot];
    if (previous==UINT32_MAX) return YR_SIM_REJECTED;
    P::Wire wire{inputOwner->api.key,hub.manifest,previous+1,type,n,id};
    if (n) std::memcpy(wire.bytes,bytes,n);
    // Only a local unbound key inspects the selection. The existing vector
    // is the sole source of user order. No world scan or temporary vector.
    // Roll back only this synchronous append if FIFO growth fails.
    const int start=OutList.Count;
    const int count=selection ? CurrentObject.Count() : 1;
    try {
        for (int i=0;i<count;++i) {
            if (selection) {
                auto* obj=CurrentObject[i];
                if (!obj || !obj->Is_Techno()) continue;
                const auto& actor=*static_cast<const TechnoClass*>(obj);
                if (actor.House!=PlayerPtr || !actor.IsActive || actor.IsInLimbo ||
                    actor.Strength<=0 || actor.DestructionSettled) continue;
                const auto ref=TechnoRefs::Make(actor);
                if (!ref.registration || ref.id<=0) continue;
                wire.actor=ref.id;
                wire.kind=ref.kind;
            }
            const auto added=uint32_t(OutList.Count-start);
            if (added>=WireLimit || previous>=UINT32_MAX-added) {
                OutList.Count=start;
                return YR_SIM_QUEUE_FULL;
            }
            wire.sequence=previous+added+1;
            EventClass command(slot,EventClass::MODULE_INPUT);
            command.IsExecuted=false;
            static_assert(sizeof(command.Data.DataBuffer)==sizeof(wire));
            std::memcpy(command.Data.DataBuffer,&wire,sizeof(wire));
            if (!OutList.Add(command)) { OutList.Count=start; return YR_SIM_QUEUE_FULL; }
        }
    } catch (const std::bad_alloc&) { OutList.Count=start; return YR_SIM_QUEUE_FULL; }
    const int added=OutList.Count-start;
    if (!added) return 0;
    previous=wire.sequence;
    submitted=true;
    return selection ? added : YR_SIM_QUEUED;
}
int32_t __cdecl Submit(uint32_t type,const uint8_t* bytes,uint32_t n) noexcept {
    return Post(type,bytes,n,false);
}
int32_t __cdecl SubmitSelection(uint32_t type,const uint8_t* bytes,uint32_t n) noexcept {
    return Post(type,bytes,n,true);
}
bool ResolveSelection(const Event& event,YR_TechnoRefV1& out) noexcept {
    if (!Sender(event.source,event.owner)) return false;
    auto* node=TargetTracker.Find_Index(event.selected.id);
    auto* obj=node ? node->Data : nullptr;
    if (!obj || !obj->Is_Techno() || obj->Fetch_ID()!=event.selected.id || !node->Registration) return false;
    const auto& actor=*static_cast<const TechnoClass*>(obj);
    if (actor.House!=Houses[event.source] || !actor.IsActive || actor.IsInLimbo ||
        actor.Strength<=0 || actor.DestructionSettled) return false;
    out=TechnoRefs::Make(N::TechnoRef{N::Scenario().generation,event.selected.id,obj->Fetch_RTTI(),node->Registration});
    return out.registration && out.kind==event.selected.kind;
}
void Scenario(const N::ScenarioNotice& n) noexcept {
    switch (n.event) {
    case N::ScenarioEvent::Clearing:
    case N::ScenarioEvent::RestoreFailed:
        parameterMask=rateMask=0;
        crewActive=warpActive=false;
        ClearBindings();
        References::Reset();
        afterDue=false;
        posted={};
        claimed=false;
        P::network=0;
        missionActive=scatterActive=animationPlacementActive=false;
        Battle::EnableSimulation(false);
        if (hub.enabled || loadedState) hub.Clear();
        radarPending=loadedState=false;
        break;
    case N::ScenarioEvent::Ready:
    case N::ScenarioEvent::Restored:
        Activate();
        // A restored targeting timer and its random draw already belong to
        // the loaded simulation. Only fresh maps need the initial pass.
        StartSharedEffects(n.event==N::ScenarioEvent::Restored);
        if (n.event==N::ScenarioEvent::Ready) Battle::InitialMapScans();
        break;
    default: break;
    }
}
int32_t __cdecl Subscribe(const YR_SimModuleV1* api) noexcept {
    if (!N::OnSimulationThread() || !watching || N::Scenario().phase==N::Phase::Running || !hub.Subscribe(api))
        return 0;
    needsTypes |= api->configure!=nullptr;
    return 1;
}
int32_t __cdecl Enqueue(uint64_t token,uint32_t type,const uint8_t* p,uint32_t n) noexcept {
    return SimulationBridge::Authorized(token) && hub.current ? hub.Queue(type,p,n) : YR_SIM_DENIED;
}
int32_t __cdecl Variable(uint64_t token,uint32_t op,int32_t key,int32_t* value) noexcept {
    return SimulationBridge::Authorized(token) && hub.current ? hub.Variable(op,key,value) : YR_SIM_DENIED;
}
int32_t __cdecl Access(uint64_t token,uint32_t scope,uint32_t operation,int32_t key,int32_t* value) noexcept {
    if (!SimulationBridge::Authorized(token) || !hub.current) return YR_SIM_DENIED;
    if (!value || scope>1 || !operation || operation>YR_DYNAMIC_GET_OR_ZERO) return YR_SIM_BAD_ARGUMENT;
    // Keep the provider's declared slot authoritative, including timer
    // pointers and trigger notifications. Unnamed keys never resize that array.
    int known{};
    if (MapRules::Get(scope!=0,key,known)) {
        if (operation==YR_DYNAMIC_DEFINE) return YR_SIM_REJECTED;
        if (operation==YR_DYNAMIC_READ || operation==YR_DYNAMIC_GET_OR_ZERO) { *value=known; return 1; }
        ReadOnlyScope guard;
        return MapRules::Set(scope!=0,key,*value) ? 1 : YR_SIM_REJECTED;
    }
    return hub.Access(scope,operation,key,value);
}
int32_t __cdecl Toggle(const YR_TechnoRefV1* ref) noexcept {
    if (!N::OnSimulationThread() || N::Detail::localAccess!=N::Detail::Input ||
        ReadOnlyScope::Active() || !N::CommandsAllowed()) return YR_SIM_DENIED;
    if (!ref || ref->kind!=YR_TECHNO_BUILDING) return YR_SIM_BAD_ARGUMENT;
    switch (N::QueueTogglePower(PlayerPtr,{ref->generation,ref->id,RTTI_BUILDING,ref->registration})) {
    case N::CommandResult::Queued: return YR_SIM_QUEUED;
    case N::CommandResult::QueueFull: return YR_SIM_QUEUE_FULL;
    case N::CommandResult::InvalidReference: return YR_SIM_EXPIRED;
    case N::CommandResult::WrongPhase: return YR_SIM_DENIED;
    default: return YR_SIM_REJECTED;
    }
}
int32_t __cdecl Persist(const YR_TechnoRefV1* ref,YR_SavedActorV1* out) noexcept {
    const TechnoClass* actor{};
    if (!out || TechnoRefs::ResolveRef(ref,-1,actor)<=0) return 0;
    *out={ref->id,ref->kind};
    return 1;
}
int32_t __cdecl Rebind(YR_SavedActorV1 id,YR_TechnoRefV1* out) noexcept {
    if (!N::OnSimulationThread() || !restoring || !out || id.id<=0 || unsigned(id.kind)>3) return 0;
    auto* node=TargetTracker.Find_Index(id.id);
    auto* obj=node ? node->Data : nullptr;
    if (!obj || !obj->Is_Techno() || obj->Fetch_ID()!=id.id || !node->Registration) return 0;
    const auto ref=TechnoRefs::Make(N::TechnoRef{N::Scenario().generation,id.id,obj->Fetch_RTTI(),node->Registration});
    if (!ref.registration || ref.kind!=id.kind) return 0;
    const auto* actor=static_cast<const TechnoClass*>(obj);
    if (!actor->IsActive || actor->Strength<=0 || actor->DestructionSettled) return 0;
    *out=ref;
    return 1;
}
struct Delivery { const YR_SimModuleV1& api; const YR_SimNoticeV1& notice; };
void __cdecl Send(void* context,uint64_t token) noexcept {
    auto& d=*static_cast<Delivery*>(context);
    d.api.dispatch(d.api.user,token,&d.notice);
}
}
int32_t __cdecl RegisterParameters(uint64_t key,uint32_t mask,YR_ParameterQueryV1 callback) noexcept {
    if (!N::OnSimulationThread() || !hub.connecting || !hub.subscribed || !callback || !key ||
        key!=hub.connectingKey || !mask || (mask>>(YR_PARAM_COUNT-1))) return 0;
    auto& slot=hub.slots.at(key);
    if (slot.query) return 0;
    slot.parameters=mask;
    slot.query=callback;
    return 1;
}
int32_t __cdecl RegisterAnimationPlacement(uint64_t key,YR_AnimationPlanV1 plan,YR_AnimationResultV1 receipt) noexcept {
    if (!N::OnSimulationThread() || !hub.connecting || !hub.subscribed || !plan || !receipt ||
        !key || key!=hub.connectingKey) return 0;
    auto& slot=hub.slots.at(key);
    if (slot.plan) return 0;
    slot.plan=plan;
    slot.receipt=receipt;
    return 1;
}
void AnimationPlacement(const AnimClass& effect) noexcept {
    if (!N::OnSimulationThread() || !animationPlacementActive || !hub.enabled || !Approved() ||
        ReadOnlyScope::Active() || N::Detail::localAccess || N::Scenario().phase!=N::Phase::Running ||
        !effect.Type || !effect.IsActive || effect.IsInLimbo || effect.IsInert || effect.TimeToDie ||
        effect.UnableToContinue || effect.RemainingIterations || effect.Type->Next) return;
    const auto pos=effect.Center_Coord();
    const auto id=pos.As_Cell();
    if (!Map.Is_Valid(id)) return;
    const auto generation=N::Scenario().generation;
    const auto* house=effect.Owner;
    YR_AnimationOriginV1 facts{};
    auto& event=facts.base;
    event={sizeof(event),effect.Fetch_ID(),effect.Type->Fetch_Heap_ID(),
        N::Scenario().frame,pos.X,pos.Y,pos.Z,
        {generation,house ? int(house->HeapID) : -1,house ? house->Fetch_ID() : -1},
        effect.AnimationInvoker ? TechnoRefs::Make(*effect.AnimationInvoker) : YR_TechnoRefV1{}};
    // New placement semantics require matching simulation capability. Keep
    // the original prefix for synchronized sessions and recorded games.
    const auto* settings=YR::Spawn::Current();
    if (OfflineSession() && !YR::Spawn::Replay::Playing() && (!settings || !settings->recordReplay)) {
        event.struct_size=sizeof(facts);
        facts.flags=YR_ANIM_CAN_RANDOM;
        const auto* origin=effect.AnimationInvoker ? effect.AnimationInvoker->House : nullptr;
        if (origin && unsigned(origin->HeapID)<unsigned(Houses.Count()) &&
            Houses[origin->HeapID]==origin && !origin->IsDefeated && event.invoker.registration) {
            facts.invoker_house={generation,int(origin->HeapID),origin->Fetch_ID()};
            facts.flags|=YR_ANIM_INVOKER;
        }
    }
    if (effect.FiringOwnerResolved) {
        event.struct_size=sizeof(facts);
        facts.flags|=YR_ANIM_OWNER_RESOLVED|YR_ANIM_CAN_RANDOM;
    }
    const auto center=Map[id].Center_Coord();
    const int deck=Map[id].IsBridgeTraversable && pos.Z>=center.Z+BRIDGE_CELL_HEIGHT*LEVEL_LEPTON_H;
    for (const auto& [key,s]:hub.slots) if (s.plan) {
        YR_PlacementV1 request{sizeof(request),0,{generation,-1,-1},event.owner,
            {id.X,id.Y,deck},pos.X-center.X,pos.Y-center.Y,0};
        {
            ReadOnlyScope guard;
            if (s.plan(s.api.user,&event,&request)!=1) continue;
        }
        YR_TechnoRefV1 out{};
        // Snapshot source membership before placement. Unlimbo can trigger
        // callbacks that invalidate either the animation or its invoker.
        if (effect.AnimationInvoker) Control::PlanSpawn(effect,effect.AnimationInvoker,request.owner.slot);
        const int result=request.facing==YR_ANIM_RANDOM_FACING && !(facts.flags&YR_ANIM_CAN_RANDOM)
            ? YR_SIM_BAD_ARGUMENT : PlaceFromAnimation(request,&out);
        if (result==1) {
            const TechnoClass* placed{};
            if (TechnoRefs::ResolveRef(&out,YR_TECHNO_ANY_TYPE,placed)==YR_TECHNO_OK && placed)
                Control::SpawnPlaced(event.instance,*placed);
        }
        ReadOnlyScope guard;
        s.receipt(s.api.user,&event,result,&out);
        return;
    }
}
int32_t __cdecl RegisterScatterParent(uint64_t key,YR_ScatterParentV1 callback) noexcept {
    if (!N::OnSimulationThread() || !hub.connecting || !hub.subscribed || !callback || !key ||
        key!=hub.connectingKey) return 0;
    auto& slot=hub.slots.at(key);
    if (slot.scatter) return 0;
    slot.scatter=callback;
    return 1;
}
TechnoClass* ScatterParent(const TechnoClass& child,bool& occupies) noexcept {
    occupies=false;
    if (N::OnSimulationThread() && !ReadOnlyScope::Active() && !N::Detail::localAccess &&
        N::Scenario().phase==N::Phase::Running && child.IsActive && !child.IsInLimbo &&
        !child.DestructionSettled) {
        if (auto* parent=Units::Parts::Parent(child); parent && parent!=&child &&
            parent->IsActive && !parent->IsInLimbo && !parent->DestructionSettled && parent->Strength>0) {
            occupies=Units::Parts::Occupies(child);return parent;
        }
    }
    if (!N::OnSimulationThread() || !scatterActive || !hub.enabled || !Approved() ||
        ReadOnlyScope::Active() || N::Detail::localAccess || N::Scenario().phase!=N::Phase::Running ||
        !child.IsActive || child.IsInLimbo || child.DestructionSettled) return nullptr;
    const auto ref=TechnoRefs::Make(child);
    if (!ref.registration) return nullptr;
    ReadOnlyScope guard;
    for (const auto& [key,s]:hub.slots) if (s.scatter) {
        YR_TechnoRefV1 parent{};
        const int flags=s.scatter(s.api.user,&ref,&parent);
        if (!(flags&YR_SCATTER_PARENT) || (flags&~(YR_SCATTER_PARENT|YR_SCATTER_OCCUPIES))) continue;
        const TechnoClass* unit{};
        if (TechnoRefs::ResolveRef(&parent,-1,unit)!=YR_TECHNO_OK || unit==&child ||
            !unit->IsActive || unit->DestructionSettled || unit->Strength<=0) continue;
        occupies=(flags&YR_SCATTER_OCCUPIES)!=0;
        return const_cast<TechnoClass*>(unit);
    }
    return nullptr;
}
int32_t __cdecl RegisterCrew(uint64_t key,YR_CrewQueryV1 callback) noexcept {
    if (!N::OnSimulationThread() || !hub.connecting || !hub.subscribed || !callback || !key ||
        key!=hub.connectingKey) return 0;
    auto& slot=hub.slots.at(key);
    if (slot.crew) return 0;
    slot.crew=callback;
    return 1;
}
int CountryCrew(const char* country,int owner,int fallback) noexcept {
    if (!N::OnSimulationThread() || !crewActive || !country || !*country || owner<=0 ||
        ReadOnlyScope::Active() || N::Detail::localAccess || !Approved() ||
        N::Scenario().phase!=N::Phase::Running) return -1;
    ReadOnlyScope guard;
    // Only at an actual crew decision, after the original provider abstains.
    // The first valid reply terminates the ordered provider lookup.
    for (const auto& [key,s]:hub.slots) if (s.crew) {
        const int i=s.crew(s.api.user,country,owner,fallback);
        if (unsigned(i)<unsigned(InfantryTypes.Count()) && InfantryTypes[i]) return i;
    }
    return -1;
}
int32_t __cdecl RegisterWarp(uint64_t key,YR_WarpQueryV1 callback) noexcept {
    if (!N::OnSimulationThread() || !hub.connecting || !hub.subscribed || !callback || !key ||
        key!=hub.connectingKey) return 0;
    auto& slot=hub.slots.at(key);
    if (slot.warp) return 0;
    slot.warp=callback;
    return 1;
}
YR_WarpEffectV1 WarpEffect(const TechnoClass& actor,uint32_t stage,int distance) noexcept {
    YR_WarpEffectV1 result{sizeof(result),0,-1,-1,0};
    if (!N::OnSimulationThread() || !warpActive || ReadOnlyScope::Active() || !Approved() ||
        stage<YR_WARP_OUT || stage>YR_WARP_AWAY || distance<0 || !actor.House ||
        !actor.Techno_Type_Class() || N::Scenario().phase!=N::Phase::Running) return result;
    const auto ref=TechnoRefs::Make(actor);
    if (!ref.registration) return result;
    const bool normal=stage<=YR_WARP_IN;
    const int threshold=normal ? Parameter(actor,YR_PARAM_WARP_MIN_DISTANCE,Rule->ChronoRangeMinimum,0,INT_MAX) : 0;
    const Coord pos=actor.PositionCoord;
    const YR_WarpStageV1 q{sizeof(q),stage,ref,actor.Techno_Type_Class()->Fetch_Heap_ID(),
        actor.House->Fetch_ID(),N::Scenario().frame,pos.X,pos.Y,pos.Z,normal ? distance : 0,threshold,-1};
    ReadOnlyScope guard;
    // Only at a stage transition. Ordered reduction asks the provider for
    // one indexed element only when it supplies a list, never the list itself.
    for (const auto& [key,s]:hub.slots) if (s.warp) {
        auto v=result;
        if (s.warp(s.api.user,&q,&v)!=1 || v.struct_size!=sizeof(v) ||
            (v.flags && (stage!=YR_WARP_IN || v.flags!=YR_WARP_DAMAGE_CELLS || v.weapon<0))) continue;
        if (v.animation!=-1 && (unsigned(v.animation)>=unsigned(AnimTypes.Count()) || !AnimTypes[v.animation])) continue;
        if (v.weapon!=-1) {
            if (!normal || unsigned(v.weapon)>=unsigned(Weapons.Count())) continue;
            auto* w=Weapons[v.weapon];
            if (!w || !w->Bullet || !w->WarheadPtr) continue;
        }
        if (v.choices) {
            if (!Scen || v.choices<2 || v.choices>INT_MAX) continue;
            auto selected=q;
            selected.choice=Scen->RandomNumber(0,int(v.choices)-1);
            auto pick=v;
            pick.animation=-1;
            if (s.warp(s.api.user,&selected,&pick)!=1 || pick.struct_size!=sizeof(pick) ||
                pick.flags!=v.flags || pick.weapon!=v.weapon || pick.choices!=v.choices ||
                unsigned(pick.animation)>=unsigned(AnimTypes.Count()) || !AnimTypes[pick.animation]) continue;
            v.animation=pick.animation;
            v.choices=0;
        }
        result=v;
    }
    return result;
}
int32_t __cdecl RegisterRates(uint64_t key,uint32_t mask,YR_RateQueryV1 callback) noexcept {
    if (!N::OnSimulationThread() || !hub.connecting || !hub.subscribed || !callback || !key ||
        key!=hub.connectingKey || !mask || (mask&~3u)) return 0;
    auto& slot=hub.slots.at(key);
    if (slot.rate) return 0;
    slot.rates=mask;
    slot.rate=callback;
    return 1;
}
void Rates(const TechnoClass& actor,uint32_t kind,double& low,double& high) noexcept {
    static thread_local bool evaluating=false;
    if (!N::OnSimulationThread() || evaluating || !(rateMask&kind) || !Approved() ||
        !actor.House || !actor.Techno_Type_Class() || N::Scenario().phase!=N::Phase::Running) return;
    const auto ref=TechnoRefs::Make(actor);
    if (!ref.registration) return;
    ReadOnlyScope guard;
    evaluating=true;
    YR_ParameterV1 q{sizeof(q),kind,ref,actor.Techno_Type_Class()->Fetch_Heap_ID(),actor.House->Fetch_ID(),0,N::Scenario().frame};
    for (const auto& [k,s]:hub.slots) if (s.rates & kind) {
        YR_RateV1 v{std::bit_cast<uint64_t>(low),std::bit_cast<uint64_t>(high)};
        if (s.rate(s.api.user,&q,&v)!=1) continue;
        const double l=std::bit_cast<double>(v.lower_bits),h=std::bit_cast<double>(v.upper_bits);
        if (std::isfinite(l) && std::isfinite(h) && l>=0 && h>=l && h<=INT_MAX &&
            (kind!=YR_RATE_DUMP || l==h)) { low=l; high=h; }
    }
    evaluating=false;
}
int Parameter(const TechnoClass& actor,uint32_t n,int value,int low,int high,bool* applied) noexcept {
    if (applied) *applied=false;
    static thread_local bool evaluating=false;
    if (!N::OnSimulationThread() || evaluating || !n || n>=YR_PARAM_COUNT || !Interested(n) || !Approved() || !actor.House ||
        !actor.Techno_Type_Class() || N::Scenario().phase!=N::Phase::Running) return value;
    const auto ref=TechnoRefs::Make(actor);
    if (!ref.registration) return value;
    ReadOnlyScope guard;
    evaluating=true;
    YR_ParameterV1 q{sizeof(q),n,ref,actor.Techno_Type_Class()->Fetch_Heap_ID(),actor.House->Fetch_ID(),value,N::Scenario().frame};
    for (const auto& [k,s]:hub.slots) if (s.parameters & (1u<<(n-1))) {
        int32_t next=q.value;
        if (s.query(s.api.user,&q,&next)==1 && next>=low && next<=high) {
            q.value=next;
            if (applied) *applied=true;
        }
    }
    evaluating=false;
    return q.value;
}
Claims& Reservations() noexcept { return hub.claims; }
uint64_t CurrentProvider() noexcept { return hub.current ? hub.current->api.key : 0; }
void ForgetClaims(int32_t id) noexcept {
    hub.claims.Forget(id);
    claimed=!hub.claims.Empty();
}
const YR_ModuleSyncV1* SyncService() noexcept {
    static constexpr YR_ModuleSyncV1 table{sizeof(table),Enable,Submit,SubmitSelection};
    return &table;
}
uint32_t SyncWord() noexcept {
    return Coordinated() ? hub.SyncWord() : 0;
}
bool Active() noexcept { return hub.enabled && !hub.slots.empty() && Approved(); }
bool NetworkState() noexcept { return P::ready; }
bool SharedRulesConfirmed() noexcept { return P::ready && Approved(); }
bool EffectProvider(uint64_t key,uint64_t config) noexcept {
    if (!key || !config || !P::ready || !P::manifest) return false;
    const auto it=hub.slots.find(key);
    return it!=hub.slots.end() && it->second.sync.provider==key &&
        it->second.api.config==config && it->second.sync.configuration==config;
}
bool CounterReplayProvider() noexcept {
    if (!P::ready || !P::manifest) return false;
    const auto* svc=Lookup<YR_CounterReplayV1>(YR_COUNTER_REPLAY_SERVICE,1);
    if (!svc || svc->struct_size<sizeof(*svc) || svc->reserved || !svc->provider ||
        !svc->configuration || !svc->policy || svc->policy!=Counters::Policy()) return false;
    const auto it=hub.slots.find(svc->provider);
    if (it==hub.slots.end() || it->second.sync.provider!=svc->provider ||
        it->second.api.config!=svc->configuration || it->second.sync.configuration!=svc->configuration)
        return false;
    P::Mix(0x43545201u); P::Mix(svc->provider); P::Mix(svc->configuration);
    return true;
}
bool Coordinated() noexcept {
    return hub.enabled && P::ready && Approved() && N::Scenario().phase==N::Phase::Running;
}
void RebuildRestoredRadar() {
    // A network resume can still be waiting for peers to agree on the
    // restored rules. Only that case defers the single native grid rebuild.
    radarPending=loadedState && P::ready && Session.Type==GAME_IPX && !hub.enabled;
    if (!radarPending) AresRadarJam::Rebuild();
}
void ConfirmNetwork() noexcept {
    if (!N::OnSimulationThread() || Session.Type!=GAME_IPX || !YR::Spawn::NetworkConfig()) return;
    P::network=P::Loaded();
    if (!loadedState && N::Scenario().phase==N::Phase::Running) StartSharedEffects();
    if (loadedState && N::Scenario().phase==N::Phase::Running) {
        Activate();
        if (radarPending && hub.enabled) RebuildRestoredRadar();
    }
}
static const YR_ChoiceRouteV1* ChoiceRoute() {
    auto* r=Lookup<YR_ChoiceRouteV1>(YR_CHOICE_ROUTE_SERVICE,1);
    return r && r->provider && r->event && r->event<=32 ? r : nullptr;
}
// Zero means legacy provider. A rejected coordinated order must never
// fall through to local execution.
int PostChoice(int index,int level,const char* id) noexcept {
    const auto* route=ChoiceRoute();
    if (!route) return 0;
    const auto it=hub.slots.find(route->provider);
    if (it==hub.slots.end()) return OfflineSession() ? 0 : -1;
    if (inputOwner || !N::OnSimulationThread() || ReadOnlyScope::Active() || !Coordinated() ||
        unsigned(index)>=4096 || level<0 || !id || !*id) return -1;
    uint8_t bytes[64]{};
    const auto size=ChoiceCommand::Encode(bytes,index,level,id);
    if (!size) return -1;
    ReadOnlyScope guard;
    inputOwner=&it->second;
    submitted=false;
    const int result=Post(route->event,bytes,size,false);
    inputOwner=nullptr;
    return result==YR_SIM_QUEUED ? 1 : -1;
}
static void ChoiceOrder(uint64_t provider,const YR_SimNoticeV1& event) {
    const auto* route=ChoiceRoute();
    if (!route || provider!=route->provider || event.event!=route->event ||
        event.struct_size<sizeof(YR_SyncNoticeV1) || !event.data || event.size<7 || event.size>64 ||
        !Counters::Active(YR_CT_PICK) || (!RulesActive() && !SyncedRulesActive())) return;
    const auto& n=reinterpret_cast<const YR_SyncNoticeV1&>(event);
    if (!n.sequence || n.selected.registration || !Sender(n.source_slot,n.source_id)) return;
    ChoiceCommand::Selection selection;
    if (!selection.read(event.data,event.size)) return;
    const int index=selection.index;
    auto* owner=Houses[n.source_slot];
    YR_ChoiceV1 row{};
    YR_CounterViewV1 view{sizeof(view),index,1,&row};
    if (!(Counters::Run(YR_CT_PANEL,owner,nullptr,nullptr,nullptr,0,nullptr,nullptr,-1,-1,&view)&YR_CT_HANDLED) ||
        !row.enabled || !selection.matches(row.id,row.level)) return;
    Counters::Run(YR_CT_PICK,owner,row.id,nullptr,nullptr,index);
}
bool Input(uint32_t key,uint32_t modifiers) noexcept {
    if (!N::OnSimulationThread() || !P::ready || !N::CommandsAllowed() || ReadOnlyScope::Active() || !Coordinated() ||
        !PlayerPtr || Session.MultiplayerObserver || YR::Spawn::Replay::Playing() ||
        !Sender(PlayerPtr->HeapID,PlayerPtr->Fetch_ID())) return false;
    ReadOnlyScope guard;
    const YR_SyncInputV1 n{sizeof(n),key,modifiers,N::Scenario().frame,PlayerPtr->HeapID,PlayerPtr->Fetch_ID()};
    // Unbound key-down only. Stable first successful consumer wins.
    for (auto& [id,s]:hub.slots) if (s.sync.input) {
        inputOwner=&s;
        submitted=false;
        s.sync.input(s.api.user,&n);
        inputOwner=nullptr;
        if (submitted) return true;
    }
    return false;
}
const YR_DictionaryV1* Dictionary() noexcept {
    static constexpr YR_DictionaryV1 table{sizeof(table),Access};
    return &table;
}
const YR_ModulesV1* Service() noexcept {
    static constexpr YR_ModulesV1 table{sizeof(table),Subscribe,Enqueue,Variable,Persist,Toggle};
    return &table;
}
bool Lifecycle(Module::Stage stage) noexcept {
    switch (stage) {
    case Module::Stage::Connecting:
        if (!watching) watching=N::ObserveScenario(30,Scenario);
        References::Connecting(true);
        hub.connecting=true;
        hub.subscribed=false;
        hub.connectingKey=0;
        Battle::Connecting(true);
        break;
    case Module::Stage::Connected:
        References::Connecting(false);
        hub.connecting=false;
        badOwner |= !Battle::ConnectedOwner(hub.connectingKey);
        Battle::Connecting(false);
        hub.manifest=badOwner || !Battle::SimulationOwners([](uint64_t key) {
            auto it=hub.slots.find(key);
            return it!=hub.slots.end() && it->second.sync.provider==key;
        }) ? 0 : hub.Fingerprint(Battle::SimulationManifest());
        P::bound=P::manifest=hub.manifest;
        P::ready=hub.manifest!=0;
        P::route=Receive;
        terrainAdmission=[]() noexcept {
            // Map objects enter before Ready. Recheck the current handshake
            // on each subscribed admission, never inherit it across a load.
            return N::OnSimulationThread() && N::Scenario().phase==N::Phase::Initializing &&
                watching && !hub.connecting && !restoring && !ReadOnlyScope::Active() &&
                Approved();
        };
        criticalRuleAdmission=[](uint64_t provider) noexcept {
            return N::OnSimulationThread() && provider && criticalRuleProvider==provider;
        };
        break;
    case Module::Stage::CanStop:
        return N::OnSimulationThread() && !hub.busy && !ReadOnlyScope::Active() && !Battle::InCallback();
    case Module::Stage::Stopping:
        terrainAdmission=nullptr;
        criticalRuleAdmission=nullptr;
        criticalRuleProvider=0;
        missionActive=scatterActive=animationPlacementActive=false;
        Battle::EnableSimulation(false);
        if (watching) N::StopObservingScenario(30,Scenario);
        watching=false;
        ProductionIndex::StopIndependent();
        if (hub.enabled || loadedState) hub.Clear();
        claimed=false;
        retirementActive=false;
        afterRegistered=afterDue=false;
        radarPending=loadedState=badOwner=false;
        hub.manifest=0;
        posted={};
        P::Reset();
        P::route=nullptr;
        parameterMask=rateMask=0;
        crewActive=warpActive=false;
        ClearBindings();
        References::Reset(true);
        hub.slots.clear();
        needsTypes=false;
        break;
    case Module::Stage::Disconnected:
        Battle::Disconnect();
        break;
    }
    return true;
}
static const YR_LocalSessionV1* LocalProvider() noexcept {
    if (!N::OnSimulationThread()) return nullptr;
    const auto* cfg=YR::Spawn::Current();
    if (!OfflineSession() || Session.Play || Session.Record || Session.MultiplayerObserver ||
        YR::Spawn::Replay::Playing() || (cfg && cfg->recordReplay) ||
        N::Scenario().phase!=N::Phase::Running) {
        localClock={};
        return nullptr;
    }
    const auto revision=GameModule().ServiceRevision();
    const auto generation=N::Scenario().generation;
    if (localClock.revision!=revision || localClock.generation!=generation) {
        localClock={};
        localClock.revision=revision;
        localClock.generation=generation;
    }
    return Lookup<YR_LocalSessionV1>(YR_LOCAL_SESSION_SERVICE,1);
}

int LocalDelay(int native) noexcept {
    const auto* api=LocalProvider();
    if (!api || !api->delay) return native;
    ReadOnlyScope scope;
    const int result=api->delay(Frame,native,Session.Type==GAME_NORMAL);
    return unsigned(result)<=6 ? result : native;
}

void LocalHover(const TechnoClass* actor) noexcept {
    if (!actor) { localClock.hover={}; return; }
    const auto* api=LocalProvider();
    if (api && api->inspect) localClock.hover=TechnoRefs::Make(*actor);
}

bool LocalKey(uint32_t key,uint32_t modifiers) noexcept {
    const auto* api=LocalProvider();
    if (!api || !api->key || ReadOnlyScope::Active()) return false;
    ReadOnlyScope scope;
    const int request=api->key(key,modifiers,localClock.held);
    const int result=ActionChoices::LocalCommand(request,Rule && Rule->DebugKeysEnabled);
    if (!result) return false;
    if (result==YR_LOCAL_TOGGLE) {
        localClock.held=!localClock.held;
        localClock.remaining=0;
        return true;
    }
    if (result>0 && result<=60 && localClock.held) {
        localClock.remaining=result;
        return true;
    }
    if (!api->inspect || (result!=YR_LOCAL_INSPECT && result!=YR_LOCAL_TOOL)) return false;
    if(result==YR_LOCAL_TOOL) localClock.viewer=!localClock.viewer;
    const TechnoClass* t=nullptr;
    const bool hover=request==result && localClock.hover.registration &&
        TechnoRefs::ResolveRef(&localClock.hover,-1,t)==YR_TECHNO_OK;
    if (!hover) {
        auto* selected=CurrentObject.Count() ? CurrentObject[CurrentObject.Count()-1] : nullptr;
        t=selected && selected->Is_Techno() ? static_cast<TechnoClass*>(selected) : nullptr;
    }
    if (!t || !t->IsActive || t->IsInLimbo || !t->House || !t->Techno_Type_Class())
        return api->inspect(result,nullptr)==1;
    const auto* type=t->Techno_Type_Class();
    const auto pos=t->Get_Coord();
    const YR_LocalObjectV1 view{sizeof(view),TechnoRefs::Make(*t),type->Name(),
        t->House->Fetch_ID(),type->Fetch_Heap_ID(),t->Strength,type->MaxStrength,t->Ammo,
        int(t->CurrentMission),pos.X,pos.Y,pos.Z,Frame,hover};
    return api->inspect(result,&view)==1;
}

bool LocalViewer() noexcept {return LocalProvider() && localClock.viewer;}

bool LocalHold() noexcept {
    if (!localClock.held) return false;
    if (!LocalProvider() || !localClock.held || !Rule || !Rule->DebugKeysEnabled) {
        localClock.held=false;
        localClock.remaining=0;
        return false;
    }
    if (!localClock.remaining) return true;
    --localClock.remaining;
    return false;
}

void Mission(const MissionClass& object,int32_t previous,uint32_t reason) noexcept {
    if (!N::OnSimulationThread() || !missionActive || !object.Is_Techno() || !Approved() ||
        N::Detail::localAccess || N::Detail::dispatch==N::Detail::Dispatch::ReadOnly) return;
    auto& actor=static_cast<const TechnoClass&>(object);
    const auto ref=TechnoRefs::Make(actor);
    if (!ref.registration) return;
    ReadOnlyScope guard;
    YR_MissionNoticeV1 n{sizeof(n),reason,N::Scenario().frame,previous,actor.CurrentMission,
        actor.House ? actor.House->Fetch_ID() : -1,ref,Battle::Ref(actor.TarCom),{},-1,-1};
    if (actor.Is_Foot()) {
        auto* dest=static_cast<const FootClass&>(actor).NavCom;
        n.destination=Battle::Ref(dest);
        if (dest && dest->Fetch_RTTI()==RTTI_CELL) {
            auto cell=static_cast<const CellClass*>(dest)->CellID;
            n.destination_x=cell.X;
            n.destination_y=cell.Y;
        }
    }
    for (auto& [key,s]:hub.slots) if (s.api.mission) s.api.mission(s.api.user,&n);
}
bool Registered() noexcept { return !hub.slots.empty(); }
bool NeedsTypes() noexcept { return needsTypes; }

int32_t __cdecl BindPorts(const YR_FiringPortV1* data,uint32_t count,uint32_t flags) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || count>65536 ||
        (count && !data) || (flags & ~(YR_PORT_ON_BODY|YR_PORT_VEHICLES))) return 0;
    // Validate every supplied record once at bind time. No dense allocation
    // for a high slot and no runtime INI lookup or callback per projectile.
    int previous=-1;
    for (uint32_t i=0;i<count;++i) {
        const auto& v=data[i];
        if (v.slot<=previous || v.slot>65535 || v.forward< -32768 || v.forward>32767 ||
            v.lateral< -32768 || v.lateral>32767 || v.height< -32768 || v.height>32767) return 0;
        previous=v.slot;
    }
    if (!count && !flags) ports.erase(bindingType);
    else {
        Mounts value;
        value.flags=flags;
        if (count) value.offsets.assign(data,data+count);
        ports.insert_or_assign(bindingType,std::move(value));
    }
    if (P::ready) {
        P::Mix(0x504f5254u); P::Mix(flags); P::Mix(count);
        // Hash accepted fixed-width values only, never padding or addresses.
        for (uint32_t i=0;i<count;++i) {
            const auto& v=data[i];
            P::Mix(v.slot); P::Mix(uint32_t(v.forward)); P::Mix(uint32_t(v.lateral)); P::Mix(uint32_t(v.height));
        }
    }
    return 1;
} catch (...) { return 0; }

int32_t __cdecl BindInitialHealth(int32_t initial,double low,double high) noexcept try {
    // Validate the bit patterns even in a fast-math host build.
    auto finite=[](double n) { return ((std::bit_cast<uint64_t>(n)>>52)&2047)!=2047; };
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || initial<0 ||
        !finite(low) || !finite(high)) return 0;
    const bool clones=low!=-1.0 || high!=-1.0;
    if (clones && (bindingType%4!=YR_TECHNO_BUILDING || low<0 || high<low || high>1)) return 0;
    if (!initial && !clones) healthPlans.erase(bindingType);
    else healthPlans.insert_or_assign(bindingType,HealthPlan{initial,low,high});
    if (P::ready) {
        P::Mix(0x48504c4eu); P::Mix(uint32_t(initial));
        P::Mix(std::bit_cast<uint64_t>(low)); P::Mix(std::bit_cast<uint64_t>(high));
    }
    return 1;
} catch (...) { return 0; }

static const HealthPlan* HealthFor(const TechnoTypeClass& type) noexcept {
    if (!N::OnSimulationThread() || healthPlans.empty() || !Approved() ||
        (!hub.enabled && N::Scenario().phase!=N::Phase::Initializing)) return nullptr;
    const auto it=healthPlans.find(N::TypeKey::From(type).UnscoredIndex());
    return it==healthPlans.end() ? nullptr : &it->second;
}
int InitialStrength(const TechnoTypeClass& type) noexcept {
    const auto* plan=HealthFor(type);
    return plan && plan->initial>0 && plan->initial<type.MaxStrength ? plan->initial : type.MaxStrength;
}
void CloneStrength(const TechnoTypeClass& source,TechnoClass& copy) noexcept {
    if (copy.Fetch_RTTI()!=RTTI_INFANTRY) return;
    const auto* plan=HealthFor(source);
    if (!plan || plan->low<0) return;
    const auto* type=copy.Techno_Type_Class();
    if (!type || type->MaxStrength<=0) return;
    double ratio=plan->low;
    if (plan->high>ratio) {
        if (!Scen) return;
        ratio=Scen->RandomNumber(int(ratio*100),int(plan->high*100))/100.0;
    }
    const int hp=int(type->MaxStrength*ratio);
    copy.EstimatedHealth=copy.Strength=hp>0 ? hp : 1;
}

int32_t __cdecl BindTransitions(uint32_t mask,YR_TransitionQueryV1 query,void* user) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || (mask&~7u) ||
        bool(mask)!=bool(query) || (!mask && user) ||
        ((mask&YR_TRANSITION_CAPTURE) && bindingType%4==YR_TECHNO_BUILDING)) return 0;
    if (mask) SetTransition(typeUpdates.Ensure(bindingType),{mask,query,user});
    else if (auto* row=typeUpdates.Find(bindingType)) {
        SetTransition(*row,{});
        if (!row->cargo) typeUpdates.Erase(bindingType);
    }
    RefreshActivity();
    if (P::ready) { P::Mix(0x54524e53u); P::Mix(mask); }
    return 1;
} catch (...) { return 0; }

const TransitionBinding* TransitionFor(const TechnoTypeClass& type) noexcept {
    const auto* row=typeUpdates.Find(N::TypeKey::From(type).UnscoredIndex());
    return row && row->transition.mask ? &row->transition : nullptr;
}

int32_t __cdecl BindParasite(const YR_ParasiteV1* v) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 ||
        bindingType%4==YR_TECHNO_BUILDING || !v || v->struct_size<sizeof(*v) ||
        (v->cull&~7u) || v->warhead< -1 || v->system< -2 || v->grapple< -2) return 0;
    const char* key=nullptr;
    if (v->warhead>=0) {
        if (v->warhead>=Warheads.Count() || !Warheads[v->warhead]) return 0;
        key=Warheads[v->warhead]->Name();
        if (!key || !*key) return 0;
    }
    ParasiteBinding next;
    next.row=*v;
    next.row.struct_size=sizeof(*v);
    if (v->system>=0) {
        if (v->system>=ParticleSystemTypes.Count() || !ParticleSystemTypes[v->system]) return 0;
        const auto* name=ParticleSystemTypes[v->system]->Name();
        if (!name || !*name) return 0;
        next.system=name;
    }
    if (v->grapple>=0) {
        if (v->grapple>=AnimTypes.Count() || !AnimTypes[v->grapple]) return 0;
        const auto* name=AnimTypes[v->grapple]->Name();
        if (!name || !*name) return 0;
        next.grapple=name;
    }
    auto& table=parasiteTables[bindingType];
    if (key) table.entries.insert_or_assign(key,std::move(next));
    else table.defaults=std::move(next);
    parasiteActive=true;
    if (P::ready) {
        P::Mix(0x50525354u); P::Mix(v->cull); P::Mix(uint32_t(v->warhead));
        if (key) P::Text(key);
        P::Mix(uint32_t(v->system)); P::Mix(uint32_t(v->grapple));
        if (v->system>=0) P::Text(ParticleSystemTypes[v->system]->Name());
        if (v->grapple>=0) P::Text(AnimTypes[v->grapple]->Name());
    }
    return 1;
} catch (...) { return 0; }

YR_ParasiteV1 ParasiteFor(const TechnoTypeClass& type,const WarheadTypeClass& wh) noexcept {
    constexpr YR_ParasiteV1 native{sizeof(YR_ParasiteV1),YR_CULL_INFANTRY,-1,-1,-1};
    if (!parasiteActive || !N::OnSimulationThread() || !hub.enabled || !Approved() ||
        N::Scenario().phase!=N::Phase::Running) return native;
    const auto it=parasiteTables.find(N::TypeKey::From(type).UnscoredIndex());
    if (it==parasiteTables.end()) return native;
    const auto& binding=it->second.Get(wh.Name());
    auto result=binding.row;
    // Heap slots can be reused. A missing visual must not select a different
    // effect or alter the damage mode. Return values only, never cached pointers.
    const int s=result.system,g=result.grapple;
    if (s>=0 && (s>=ParticleSystemTypes.Count() || !ParticleSystemTypes[s] ||
        !ParticleSystemTypes[s]->Name() || binding.system!=ParticleSystemTypes[s]->Name())) result.system=-1;
    if (g>=0 && (g>=AnimTypes.Count() || !AnimTypes[g] ||
        !AnimTypes[g]->Name() || binding.grapple!=AnimTypes[g]->Name())) result.grapple=-1;
    return result;
}

int32_t __cdecl BindHitRule(int32_t warhead,uint32_t duration,uint32_t keepCloak) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 ||
        duration>YR_DURATION_DIVIDE || keepCloak>1 || warhead< -1) return 0;
    const char* key=nullptr;
    if (warhead>=0) {
        if (warhead>=Warheads.Count() || !Warheads[warhead]) return 0;
        key=Warheads[warhead]->Name();
        if (!key || !*key) return 0;
    }
    const HitRule rule{duration,keepCloak!=0};
    auto& table=hitTables[bindingType];
    if (key) table.entries.insert_or_assign(key,rule);
    else table.defaults=rule;
    hitRulesActive=true;
    if (P::ready) {
        P::Mix(0x48495431u); P::Mix(uint32_t(warhead));
        if (key) P::Text(key);
        P::Mix(duration); P::Mix(keepCloak);
    }
    return 1;
} catch (...) { return 0; }

HitRule HitFor(const TechnoTypeClass& type,const WarheadTypeClass& warhead) noexcept {
    if (!N::OnSimulationThread() || !hitRulesActive || !Approved() ||
        (!hub.enabled && N::Scenario().phase!=N::Phase::Initializing)) return {};
    const auto it=hitTables.find(N::TypeKey::From(type).UnscoredIndex());
    if (it==hitTables.end()) return {};
    return it->second.Get(warhead.Name());
}

int32_t __cdecl BindBoardingHeal(int32_t kind,int32_t index,uint32_t enable) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 ||
        (bindingType%4!=YR_TECHNO_UNIT && bindingType%4!=YR_TECHNO_AIRCRAFT) ||
        unsigned(kind)>YR_TECHNO_AIRCRAFT || index < -1 || index>=INT_MAX/4 || enable>1) return 0;
    if (index>=0) {
        const auto valid=[index](const auto& types) { return index<types.Count() && types[index]; };
        if (!(kind==YR_TECHNO_INFANTRY ? valid(InfantryTypes) :
              kind==YR_TECHNO_UNIT ? valid(UnitTypes) : valid(AircraftTypes))) return 0;
        boardingRules[bindingType].overrides.insert_or_assign(4*index+kind,enable!=0);
    } else {
        auto& mask=boardingRules[bindingType].categories;
        if (enable) mask|=1u<<kind;
        else mask&=~(1u<<kind);
    }
    boardingHealActive=true;
    if (P::ready) { P::Mix(0x42484C31u); P::Mix(kind); P::Mix(uint32_t(index)); P::Mix(enable); }
    return 1;
} catch (...) { return 0; }

void BoardingHeal(const TechnoClass& host,FootClass& rider) noexcept {
    if (!N::OnSimulationThread() || !hub.enabled || !Approved() || N::Scenario().phase!=N::Phase::Running ||
        !host.IsActive || !rider.IsActive || rider.Strength<=0 || host.Cargo.Attached_Object()!=&rider) return;
    const auto* carrier=host.Techno_Type_Class();
    if (!carrier) return;
    const auto it=boardingRules.find(N::TypeKey::From(*carrier).UnscoredIndex());
    if (it==boardingRules.end()) return;
    const auto* type=rider.Techno_Type_Class();
    if (!type || rider.Strength>=type->MaxStrength) return;
    const int key=N::TypeKey::From(*type).UnscoredIndex();
    if (key<0 || key%4==YR_TECHNO_BUILDING) return;
    const auto& rules=it->second;
    const auto match=rules.overrides.find(key);
    if (match!=rules.overrides.end() ? match->second : (rules.categories&(1u<<(key%4)))!=0)
        rider.EstimatedHealth=rider.Strength=Battle::UnitRule(YR_B_RULE_BOARD_HEAL,host,&rider,
            type->MaxStrength,rider.Strength,type->MaxStrength,rider.Strength,type->MaxStrength);
}

int32_t __cdecl BindSurvivors(uint32_t flags) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 ||
        (bindingType%4!=YR_TECHNO_UNIT && bindingType%4!=YR_TECHNO_AIRCRAFT) ||
        (flags&~(YR_DRIVER_KEEP_PASSENGERS|YR_DRIVER_KILL_PASSENGERS|YR_SURVIVOR_DEFAULT|YR_SURVIVOR_TAG_PASSENGERS))) return 0;
    if (flags==YR_SURVIVOR_DEFAULT) survivorRules.erase(bindingType);
    else survivorRules.insert_or_assign(bindingType,flags);
    survivorsActive=!survivorRules.empty();
    if (P::ready) { P::Mix(0x53555256u); P::Mix(flags); }
    return 1;
} catch (...) { return 0; }

uint32_t Survivors(const TechnoTypeClass& type) noexcept {
    if (!survivorsActive || !N::OnSimulationThread() || !hub.enabled || !Approved() ||
        N::Scenario().phase!=N::Phase::Running) return YR_SURVIVOR_DEFAULT;
    const auto it=survivorRules.find(N::TypeKey::From(type).UnscoredIndex());
    return it==survivorRules.end() ? uint32_t(YR_SURVIVOR_DEFAULT) : it->second;
}

int32_t __cdecl BindSlaveRelease(uint32_t policy) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || bindingType%4!=YR_TECHNO_INFANTRY ||
        policy>YR_SLAVE_SUICIDE) return 0;
    if (policy) slaveRules.insert_or_assign(bindingType,policy);
    else slaveRules.erase(bindingType);
    slaveRulesActive=!slaveRules.empty();
    if (P::ready) { P::Mix(0x534C4156u); P::Mix(policy); }
    return 1;
} catch (...) { return 0; }

uint32_t SlaveRelease(const TechnoTypeClass& type) noexcept {
    if (!slaveRulesActive || !N::OnSimulationThread() || !hub.enabled || !Approved() ||
        N::Scenario().phase!=N::Phase::Running) return YR_SLAVE_NATIVE;
    const auto it=slaveRules.find(N::TypeKey::From(type).UnscoredIndex());
    return it==slaveRules.end() ? uint32_t(YR_SLAVE_NATIVE) : it->second;
}

static int32_t BindQuickPair(YR_QuickReceiptV1 receipt,YR_QuickQuoteFnV1 quote,void* user) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || bindingType%4!=YR_TECHNO_UNIT ||
        (!receipt && user)) return 0;
    if (receipt) quickBindings.insert_or_assign(bindingType,QuickBinding{receipt,user,quote});
    else quickBindings.erase(bindingType);
    quickUnloadActive=!quickBindings.empty();
    if (P::ready) { P::Mix(0x51554C44u); P::Mix(quote ? 2u : receipt ? 1u : 0u); }
    return 1;
} catch (...) { return 0; }

int32_t __cdecl BindQuickUnload(YR_QuickReceiptV1 receipt,void* user) noexcept {
    return BindQuickPair(receipt,nullptr,user);
}

int32_t __cdecl BindQuickQuote(YR_QuickReceiptV1 receipt,YR_QuickQuoteFnV1 quote,void* user) noexcept {
    if (bool(receipt)!=bool(quote)) return 0;
    return BindQuickPair(receipt,quote,user);
}

int32_t __cdecl BindCrush(const YR_CrushV1* v) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0) return 0;
    const bool vehicle=bindingType%4==YR_TECHNO_UNIT;
    YR_CrushLevelsV1 row{};
    if (v) {
        if (v->struct_size<sizeof(*v) || (v->flags&~63u) || !std::isfinite(v->step) ||
            !std::isfinite(v->extra) || !(v->cap>=0 && v->cap<=1)) return 0;
        const bool native=(v->flags&YR_CRUSH_NATIVE_MOTION)!=0;
        if ((!vehicle && !native) || (native && v->flags!=(YR_CRUSH_NATIVE_MOTION|YR_CRUSH_LEVELS))) return 0;
        row.motion=*v;
        if (v->flags&YR_CRUSH_LEVELS) {
            if (v->struct_size<sizeof(row)) return 0;
            row=*reinterpret_cast<const YR_CrushLevelsV1*>(v);
            if (row.crusher<0 || row.omni<0 || row.wall<0 ||
                row.attack[0]<-1 || row.attack[1]<-1 || row.attack[2]<-1 ||
                row.resistance[0]<0 || row.resistance[1]<0 || row.resistance[2]<0 ||
                row.deployed[0]<0 || row.deployed[1]<0 || row.deployed[2]<0) return 0;
        }
        crushBindings.insert_or_assign(bindingType,row);
    } else if (!crushBindings.erase(bindingType) && !vehicle) return 0;
    crushActive=!crushBindings.empty();
    if (P::ready) {
        P::Mix(0x43525348u); P::Mix(v ? 1u : 0u);
        if (v) {
            P::Mix(v->flags); P::Mix(std::bit_cast<uint32_t>(v->step));
            P::Mix(std::bit_cast<uint32_t>(v->extra)); P::Mix(std::bit_cast<uint64_t>(v->cap));
            if (v->flags&YR_CRUSH_LEVELS) {
                const auto& r=row;
                P::Mix(r.attack[0]); P::Mix(r.attack[1]); P::Mix(r.attack[2]);
                P::Mix(r.resistance[0]); P::Mix(r.resistance[1]); P::Mix(r.resistance[2]);
                P::Mix(r.deployed[0]); P::Mix(r.deployed[1]); P::Mix(r.deployed[2]);
                P::Mix(r.crusher); P::Mix(r.omni); P::Mix(r.wall);
            }
        }
    }
    return 1;
} catch (...) { return 0; }

template<class T>
static const T* RuntimeBinding(const TechnoTypeClass& t,const std::unordered_map<int,T>& rules) noexcept {
    if (!N::OnSimulationThread() || !hub.enabled || !Approved() ||
        N::Scenario().phase!=N::Phase::Running) return nullptr;
    const auto it=rules.find(N::TypeKey::From(t).UnscoredIndex());
    return it==rules.end() ? nullptr : &it->second;
}

const YR_CrushV1* CrushFor(const TechnoTypeClass& type) noexcept {
    const auto* row=crushActive ? RuntimeBinding(type,crushBindings) : nullptr;
    return row && !(row->motion.flags&YR_CRUSH_NATIVE_MOTION) ? &row->motion : nullptr;
}

const YR_CrushLevelsV1* CrushLevels(const TechnoTypeClass& type) noexcept {
    const auto* row=crushActive ? RuntimeBinding(type,crushBindings) : nullptr;
    return row && (row->motion.flags&YR_CRUSH_LEVELS) ? row : nullptr;
}

static int CrushRank(const TechnoClass& t) noexcept {
    return t.Veterancy.Is_Elite() ? 2 : t.Veterancy.Is_Veteran() ? 1 : 0;
}

int CrushPower(const TechnoClass& t,const TechnoTypeClass& type,const YR_CrushLevelsV1& row) noexcept {
    const int value=row.attack[CrushRank(t)];
    if (value>=0) return value;
    if (type.OmniCrusher) return row.omni;
    return type.IsCrusher || t.Has_Ability(ABILITY_CRUSHER) ? row.crusher : 0;
}

int CrushDefense(const TechnoClass& t,const YR_CrushLevelsV1& row) noexcept {
    const auto* levels=t.Fetch_RTTI()==RTTI_INFANTRY && t.Uncrushable ? row.deployed : row.resistance;
    return levels[CrushRank(t)];
}

bool CrushCap(const TechnoTypeClass& type,double& cap) noexcept {
    if (const auto* v=CrushFor(type)) {
        if (v->flags&YR_CRUSH_SKIP) return false;
        cap=v->cap;
    } else cap=.2;
    return true;
}

float CrushStep(const TechnoTypeClass& type,bool overlay,float native) noexcept {
    const auto* v=CrushFor(type);
    if (!v) return native;
    if (!(v->flags&(overlay ? YR_CRUSH_OVERLAY : YR_CRUSH_VEHICLE))) return 0;
    return v->flags&YR_CRUSH_CUSTOM_STEP ? v->step : native;
}

int32_t __cdecl BindCloak(const YR_CloakV1* v) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0) return 0;
    if (v) {
        if (v->struct_size<sizeof(*v) || (v->flags&~15u)) return 0;
        CloakBinding next{v->flags};
        const auto copy=[](auto& list,const int32_t* data,uint32_t n) {
            if (n>65536 || (n && !data)) return false;
            list.reserve(n);
            for (uint32_t i=0;i<n;++i) {
                const int index=data[i];
                if (index<0 || index>=AnimTypes.Count() || !AnimTypes[index]) return false;
                list.push_back(index);
            }
            return true;
        };
        if (!copy(next.enter,v->enter,v->enter_count) || !copy(next.exit,v->exit,v->exit_count)) return 0;
        const auto& row=cloakBindings.insert_or_assign(bindingType,std::move(next)).first->second;
        if (P::ready) {
            P::Mix(0x434C4F41u); P::Mix(row.flags);
            const auto mix=[](const auto& list) {
                P::Mix(uint32_t(list.size()));
                for (int index:list) { P::Mix(uint32_t(index)); P::Text(AnimTypes[index]->Name()); }
            };
            mix(row.enter); mix(row.exit);
        }
    } else {
        cloakBindings.erase(bindingType);
        if (P::ready) P::Mix(0x434C4F58u);
    }
    cloakActive=!cloakBindings.empty();
    return 1;
} catch (...) { return 0; }

bool CloakFlag(const TechnoTypeClass& type,unsigned flag) noexcept {
    const auto* v=cloakActive ? RuntimeBinding(type,cloakBindings) : nullptr;
    return v && (v->flags&flag);
}

int CloakAnimation(const TechnoTypeClass& type,bool entering) noexcept {
    const auto* v=cloakActive ? RuntimeBinding(type,cloakBindings) : nullptr;
    if (!v || !Scen) return -1;
    const auto& list=entering ? v->enter : v->exit;
    if (list.empty()) return -1;
    const int index=list.size()==1 ? list.front() : list[Scen->RandomNumber(0,int(list.size()-1))];
    return index>=0 && index<AnimTypes.Count() && AnimTypes[index] ? index : -1;
}

int32_t __cdecl BindCabin(const YR_CabinV1* v) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || bindingType%4==YR_TECHNO_BUILDING) return 0;
    if (v) {
        if (v->struct_size<sizeof(*v) || (v->flags&~2047u) ||
            ((v->flags&YR_CABIN_KEEP_OWNER) && !(v->flags&YR_CABIN_SYNC_OWNER)) ||
            ((v->flags&YR_CABIN_SYNC_OWNER) && (v->flags&YR_CABIN_NO_SYNC_OWNER)) ||
            v->carrier_cells< -65535 || v->carrier_cells>65535 || v->rider_cells< -65535 || v->rider_cells>65535 ||
            !(v->carrier_factor>=0 && v->carrier_factor<=65535 && v->rider_factor>=0 && v->rider_factor<=65535)) return 0;
        cabins.insert_or_assign(bindingType,*v);
    } else cabins.erase(bindingType);
    cabinActive=!cabins.empty();
    if (P::ready) {
        P::Mix(0x43414231u); P::Mix(v ? 1u : 0u);
        if (v) {
            P::Mix(v->flags); P::Mix(uint32_t(v->carrier_cells)); P::Mix(uint32_t(v->rider_cells));
            P::Mix(std::bit_cast<uint64_t>(v->carrier_factor)); P::Mix(std::bit_cast<uint64_t>(v->rider_factor));
        }
    }
    return 1;
} catch (...) { return 0; }

const YR_CabinV1* CabinFor(const TechnoTypeClass& type) noexcept {
    if (!cabinActive || !N::OnSimulationThread() || !hub.enabled || !Approved() ||
        N::Scenario().phase!=N::Phase::Running) return nullptr;
    const auto it=cabins.find(N::TypeKey::From(type).UnscoredIndex());
    return it==cabins.end() ? nullptr : &it->second;
}

bool CabinAllows(const TechnoClass& actor,const WeaponTypeClass& weapon) noexcept {
    const TechnoClass* host=actor.Transporter;
    if (!host || !host->Is_Foot()) return true;
    const auto* carrier=CabinFor(*host->Techno_Type_Class());
    const auto* rider=CabinFor(*actor.Techno_Type_Class());
    if (!carrier && !rider) return true;
    const unsigned flags=carrier ? carrier->flags : 0;
    const auto& foot=static_cast<const FootClass&>(*host);
    if ((flags&YR_CABIN_NO_EMP_FIRE) && (host->Deactivated || host->EMPLockRemaining)) return false;
    if ((flags&YR_CABIN_NO_LOCO_FIRE) && foot.IsAttackedByLocomotor) return false;
    if (!weapon.FireWhileMoving || (flags&YR_CABIN_STOP_CARRIER) || (rider && (rider->flags&YR_CABIN_STOP_RIDER))) {
        ILocomotion* loco=foot.Locomotion;
        if (loco && loco->Is_Moving_Now()) return false;
    }
    return true;
}

double CabinPower(const TechnoClass& actor,double base,double native) noexcept {
    const TechnoClass* host=actor.Transporter;
    const auto* carrier=host ? CabinFor(*host->Techno_Type_Class()) : nullptr;
    const auto* rider=CabinFor(*actor.Techno_Type_Class());
    return base*(carrier ? carrier->carrier_factor : native)*(rider ? rider->rider_factor : 1.);
}
int CabinDamage(const TechnoClass& actor,int base,double native) noexcept {
    const double value=CabinPower(actor,base,native);
    return value>=INT_MAX ? INT_MAX : value<=INT_MIN ? INT_MIN : int(value);
}

int CabinRange(const TechnoClass& actor,int base,int native) noexcept {
    const TechnoClass* host=actor.Transporter;
    const auto* carrier=host ? CabinFor(*host->Techno_Type_Class()) : nullptr;
    const auto* rider=CabinFor(*actor.Techno_Type_Class());
    const int64_t cells=int64_t(carrier ? carrier->carrier_cells : native)+(rider ? rider->rider_cells : 0);
    const int64_t value=base+cells*CELL_LEPTON;
    return value>=INT_MAX ? INT_MAX : value<=0 ? 0 : int(value);
}

int32_t __cdecl BindJetTilt(const YR_JetTiltV1* v) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || bindingType%4!=YR_TECHNO_UNIT) return 0;
    if (v) {
        if (v->struct_size<sizeof(*v) || !std::isfinite(v->acceleration) || !std::isfinite(v->speed) ||
            !std::isfinite(v->rotation) || !std::isfinite(v->turn_speed)) return 0;
        tilts.insert_or_assign(bindingType,*v);
    } else tilts.erase(bindingType);
    jetTiltActive=!tilts.empty();
    return 1;
} catch (...) { return 0; }

bool JetTilt(const TechnoTypeClass& type,double speed,float accel,int16_t turn,float& forward,float& side) noexcept {
    if (!jetTiltActive || !(speed>0) || !N::OnSimulationThread() || !hub.enabled || !Approved() ||
        N::Scenario().phase!=N::Phase::Running) return false;
    const auto it=tilts.find(N::TypeKey::From(type).UnscoredIndex());
    if (it==tilts.end()) return false;
    const auto& v=it->second;
    constexpr double limit=1.5707963267948966,unit=limit/128.;
    forward=float(std::clamp((double(accel)*v.acceleration+speed*v.speed)*unit,-limit,limit));
    side=float(std::clamp(speed*v.turn_speed*turn*v.rotation*(unit/32768.),-limit,limit));
    return true;
}

int32_t __cdecl BindMovement(uint32_t key,int32_t value) noexcept try {
    static_assert(YR_MOVE_COUNT<=32);
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || key>=YR_MOVE_COUNT || value< -1) return 0;
    const int kind=bindingType%4;
    if (key<=YR_MOVE_TRACE_MISSILE) {
        if (kind!=YR_TECHNO_AIRCRAFT || value>(key<=YR_MOVE_FLIGHT_DESCENT ? 65535 : 1)) return 0;
    } else if (key<=YR_MOVE_JET_NO_STOP || key==YR_MOVE_BALLOON_PATH || key==YR_MOVE_DISGUISE_SPEED) {
        if ((kind!=YR_TECHNO_UNIT && kind!=YR_TECHNO_INFANTRY) ||
            value>(key==YR_MOVE_JET_SPEED_TYPE ? SPEED_COUNT-1 : 1)) return 0;
    } else if (key==YR_MOVE_BUILDING_ENTER || key==YR_MOVE_BUILDING_EXIT) {
        if (kind!=YR_TECHNO_BUILDING || value>1) return 0;
    } else if (kind!=YR_TECHNO_UNIT || (key==YR_MOVE_SINK_SPEED ? (!value || value>65535) : value>1)) return 0;
    if (value<0) {
        const auto it=movement.find(bindingType);
        if (it!=movement.end() && !(it->second.set&=~(1u<<key))) movement.erase(it);
    } else {
        auto& m=movement[bindingType];
        m.set|=1u<<key;
        m.values[key]=value;
    }
    movementActive=!movement.empty();
    if (P::ready) { P::Mix(0x4D4F5645u); P::Mix(key); P::Mix(uint32_t(value)); }
    return 1;
} catch (...) { return 0; }

const MovementRules* MovementFor(const TechnoTypeClass& type) noexcept {
    if (!movementActive || !N::OnSimulationThread() || !hub.enabled || !Approved() ||
        N::Scenario().phase!=N::Phase::Running) return nullptr;
    const auto it=movement.find(N::TypeKey::From(type).UnscoredIndex());
    return it==movement.end() ? nullptr : &it->second;
}

const TechnoTypeClass* DisguiseType(const TechnoClass& t) noexcept {
    if (!t.IsDisguised() || !t.House || (t.Fetch_RTTI()!=RTTI_UNIT && t.Fetch_RTTI()!=RTTI_INFANTRY)) return nullptr;
    const auto* mask=t.GetDisguise(true);
    if (!mask || (mask->Fetch_RTTI()!=RTTI_INFANTRYTYPE && mask->Fetch_RTTI()!=RTTI_UNITTYPE)) return nullptr;
    return static_cast<const TechnoTypeClass*>(mask);
}

int DisguiseView(const TechnoClass& t,const HouseClass* viewer) noexcept {
    if (!t.IsDisguised() || !viewer || !t.House || !t.House->Class || !N::OnSimulationThread() ||
        Session.MultiplayerObserver) return -1;
    const auto* api=Lookup<YR_DisguiseViewV1>(YR_DISGUISE_VIEW_SERVICE,1);
    if (!api || !api->audience) return -1;
    ReadOnlyScope scope;
    const int mask=api->audience(t.House->Class->Name());
    if (unsigned(mask)>15) return -1;
    const int bit=t.House==viewer || (Session.Type==GAME_NORMAL && viewer==PlayerPtr && t.House->Is_Player_Control())
        ? YR_BLINK_OWNER : t.House->Class->IsMultiplayPassive ? YR_BLINK_NEUTRAL :
          viewer->Is_Ally(t.House) ? YR_BLINK_ALLY : YR_BLINK_ENEMY;
    return (mask&bit)!=0;
}

bool BlinkVisible(const TechnoClass& t) noexcept {
    if (!t.IsDisguised() || !t.House) return false;
    const int policy=DisguiseView(t,PlayerPtr);
    return policy<0 ? t.House->Is_Player_Control() : policy!=0;
}

bool BalloonPath(const FootClass& u,bool distributing) noexcept {
    const int option=Rule ? Rule->BalloonHoverPathingFix : -1;
    if (!option || (option<0 && !movementActive) || !u.IsActive || u.IsInLimbo || u.IsCrashing || u.Strength<=0)
        return false;
    const auto* type=u.Techno_Type_Class();
    if (!type || !type->BalloonHover) return false;
    // Formation slots are allocated before takeoff. Occupancy and approach
    // checks must still respect the ground until the mover is in the air.
    if (option>0) return distributing || u.In_Air();
    return u.In_Air() && Movement(*type,YR_MOVE_BALLOON_PATH,0);
}

int32_t __cdecl BindInitialFacing(int32_t index,int32_t mode) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || mode< -1 || mode>2 ||
        index<0 || index>=BulletTypes.Count() || !BulletTypes[index]) return 0;
    if (mode<0) facing.erase(index);
    else facing.insert_or_assign(index,mode);
    facingActive=!facing.empty();
    if (P::ready) { P::Mix(0x50495443u); P::Mix(uint32_t(index)); P::Text(BulletTypes[index]->Name()); P::Mix(uint32_t(mode)); }
    return 1;
} catch (...) { return 0; }

int32_t __cdecl BindTrajectory(int32_t index,uint32_t flags,int32_t distance) noexcept {
    if (!N::OnSimulationThread() || !P::binding || (flags&~2047u) || distance==INT_MIN ||
        ((flags&YR_SHOT_TRACING) && (flags&YR_SHOT_PHYSICAL)) ||
        ((flags&YR_SHOT_GROUND_FOOT) && (!(flags&YR_SHOT_CUSTOM) || !(flags&YR_SHOT_PHYSICAL) ||
            (flags&(YR_SHOT_THROUGH|YR_SHOT_MISSILE)))) ||
        ((flags&YR_SHOT_DROP_LEAD) && !(flags&YR_SHOT_PHYSICAL)) ||
        ((flags&YR_SHOT_SCATTER) && (flags&YR_SHOT_BOMBARD_FAN)) ||
        index<0 || index>=BulletTypes.Count() || !BulletTypes[index]) return 0;
    auto& t=*BulletTypes[index];
    t.TrajectoryFlags=flags;
    t.TrajectoryDistance=distance;
    if (flags&YR_SHOT_CUSTOM) {
        t.IsArcing=t.IsInvisible=t.Vertical=false;
        t.ROT=t.Arming=0;
        t.TrajectoryRanged=(flags&YR_SHOT_PHYSICAL) && (t.IsFueled || t.TrajectoryRanged);
        t.IsFueled=false;
    }
    if (P::ready) { P::Mix(0x53484F54u); P::Mix(uint32_t(index)); P::Mix(flags); P::Mix(uint32_t(distance)); }
    return 1;
}

bool InitialFacing(const BulletTypeClass& type) noexcept {
    if (facingActive && N::OnSimulationThread() && hub.enabled && Approved() &&
        N::Scenario().phase==N::Phase::Running) {
        const auto it=facing.find(type.Fetch_Heap_ID());
        if (it!=facing.end()) return it->second==2 ? type.Vertical || type.IsVoxel : it->second!=0;
    }
    return type.IsVoxel;
}

int32_t __cdecl BindReserveDock(uint32_t enable) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || bindingType%4!=YR_TECHNO_UNIT || enable>1) return 0;
    if (enable) dockRules.insert(bindingType);
    else dockRules.erase(bindingType);
    reserveDockActive=!dockRules.empty();
    if (P::ready) { P::Mix(0x444F434Bu); P::Mix(enable); }
    return 1;
} catch (...) { return 0; }

bool ReserveDockEnabled(const TechnoTypeClass& type) noexcept {
    return reserveDockActive && N::OnSimulationThread() && hub.enabled && Approved() &&
        N::Scenario().phase==N::Phase::Running && dockRules.count(N::TypeKey::From(type).UnscoredIndex());
}

QuickBinding QuickRule(const TechnoTypeClass& type) noexcept {
    if (!quickUnloadActive || !N::OnSimulationThread() || !hub.enabled || !Approved() ||
        N::Scenario().phase!=N::Phase::Running) return {};
    const auto it=quickBindings.find(N::TypeKey::From(type).UnscoredIndex());
    return it==quickBindings.end() ? QuickBinding{} : it->second;
}

int32_t __cdecl BindFastBoard(int32_t distance) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 ||
        (bindingType%4!=YR_TECHNO_UNIT && bindingType%4!=YR_TECHNO_BUILDING) ||
        distance<0 || distance>131072) return 0;
    if (distance) boardDistances.insert_or_assign(bindingType,distance);
    else boardDistances.erase(bindingType);
    fastBoardActive=!boardDistances.empty();
    if (P::ready) { P::Mix(0x424F4152u); P::Mix(uint32_t(distance)); }
    return 1;
} catch (...) { return 0; }

int FastBoardDistance(const TechnoTypeClass& type) noexcept {
    if (!fastBoardActive || !N::OnSimulationThread() || !hub.enabled || !Approved() ||
        N::Scenario().phase!=N::Phase::Running) return 0;
    const auto it=boardDistances.find(N::TypeKey::From(type).UnscoredIndex());
    return it==boardDistances.end() ? 0 : it->second;
}

int32_t __cdecl BindOmniAim(int32_t weapon,uint32_t flags) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || bindingType%4!=YR_TECHNO_UNIT ||
        weapon< -1 || (flags&~(YR_OMNI_BODY|YR_OMNI_REARM|YR_OMNI_TURRET)) ||
        ((flags&YR_OMNI_REARM) && !(flags&YR_OMNI_BODY))) return 0;
    const char* key=nullptr;
    if (weapon>=0) {
        if (weapon>=Weapons.Count() || !Weapons[weapon]) return 0;
        key=Weapons[weapon]->Name();
        if (!key || !*key) return 0;
    }
    auto& table=omniTables[bindingType];
    if (key) table.entries.insert_or_assign(key,flags);
    else table.defaults=flags;
    omniActive=true;
    if (P::ready) {
        P::Mix(0x4F4D4E49u); P::Mix(uint32_t(weapon));
        if (key) P::Text(key);
        P::Mix(flags);
    }
    return 1;
} catch (...) { return 0; }

unsigned OmniAim(const TechnoTypeClass& type,const WeaponTypeClass& weapon) noexcept {
    if (!omniActive || !weapon.OmniFire || !N::OnSimulationThread() || !Approved() ||
        (!hub.enabled && N::Scenario().phase!=N::Phase::Initializing)) return 0;
    const auto it=omniTables.find(N::TypeKey::From(type).UnscoredIndex());
    return it==omniTables.end() ? 0u : it->second.Get(weapon.Name());
}

int HitRule::Duration(int current,int incoming) const noexcept {
    int64_t value=incoming;
    switch (duration) {
    case YR_DURATION_IF_ZERO: if (current!=0) value=current; break;
    case YR_DURATION_MIN: value=(std::min)(current,incoming); break;
    case YR_DURATION_MAX: value=(std::max)(current,incoming); break;
    case YR_DURATION_ADD: value=int64_t(current)+incoming; break;
    case YR_DURATION_SUBTRACT: value=int64_t(current)-incoming; break;
    case YR_DURATION_MULTIPLY: value=int64_t(current)*incoming; break;
    case YR_DURATION_DIVIDE: value=incoming ? int64_t(current)/incoming : current; break;
    }
    return value<=0 ? 0 : value>INT_MAX ? INT_MAX : int(value);
}

int32_t __cdecl BindLossRules(uint32_t defaults,const YR_LossRuleV1* rules,uint32_t count) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || (defaults&~15u) ||
        count>65536 || (count && !rules)) return 0;
    LossTable table;
    table.defaults=defaults;
    for (uint32_t i=0;i<count;++i) {
        const auto& r=rules[i];
        if (unsigned(r.warhead)>=unsigned(Warheads.Count()) || !Warheads[r.warhead] ||
            (r.flags&~(15u|YR_LOSS_REPLACE_FLAGS)) || r.sequence<0) return 0;
        const auto* key=Warheads[r.warhead]->Name();
        if (!key || !*key || !table.entries.try_emplace(key,Loss{ActionChoices::LossFlags(defaults,r.flags),(std::min)(5,r.sequence)}).second)
            return 0;
    }
    if (!defaults && !count) lossTables.erase(bindingType);
    else lossTables.insert_or_assign(bindingType,std::move(table));
    if (P::ready) {
        P::Mix(0x4c4f5353u); P::Mix(defaults); P::Mix(count);
        for (uint32_t i=0;i<count;++i) {
            P::Mix(rules[i].warhead); P::Text(Warheads[rules[i].warhead]->Name());
            P::Mix(rules[i].flags); P::Mix(rules[i].sequence);
        }
    }
    return 1;
} catch (...) { return 0; }
Loss LossFor(const TechnoTypeClass* type,const WarheadTypeClass* warhead) noexcept {
    if (!type || !N::OnSimulationThread() || lossTables.empty() || !Approved() ||
        (!hub.enabled && N::Scenario().phase!=N::Phase::Initializing)) return {};
    const auto table=lossTables.find(N::TypeKey::From(*type).UnscoredIndex());
    if (table==lossTables.end()) return {};
    if (warhead && warhead->Name()) {
        const auto& entries=table->second.entries;
        const auto rule=entries.find(warhead->Name());
        if (rule!=entries.end()) return rule->second;
    }
    return {table->second.defaults,0};
}
int Loss::DeathSequence() const noexcept {
    const int native=(flags&YR_LOSS_RANDOM_SEQUENCE) && Scen ? Scen->RandomNumber(1,5) : 1;
    return sequence ? sequence : native;
}

int32_t __cdecl BindSpawnSlots(const YR_SpawnSlotsV1* cfg) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || !cfg ||
        cfg->struct_size<offsetof(YR_SpawnSlotsV1,recovery) || (cfg->flags&~(511u|YR_SPAWN_LAST_MISSING)) || cfg->initial< -1 || cfg->delay< -1 ||
        cfg->count>65536 || (cfg->count && !cfg->aircraft)) return 0;
    SpawnPlan plan;
    plan.initial=cfg->initial;
    plan.delay=cfg->delay;
    plan.flags=cfg->flags;
    if (cfg->flags & YR_SPAWN_LIMIT_RANGE) {
        if (cfg->struct_size<sizeof(*cfg) || cfg->normal_range<0 || cfg->elite_range<0) return 0;
        plan.normalRange=cfg->normal_range;
        plan.eliteRange=cfg->elite_range;
    }
    if (cfg->struct_size>=offsetof(YR_SpawnSlotsV1,normal_range) && cfg->recovery) {
        const auto* r=cfg->recovery;
        auto valid=[](int v) { return v>=-32768 && v<=32767; };
        if (r->struct_size<sizeof(*r) || !valid(r->forward) || !valid(r->lateral) ||
            !valid(r->height) || r->range< -1 || r->count>65536 || (r->count && !r->animations)) return 0;
        plan.recovery=true;
        plan.forward=r->forward;
        plan.lateral=r->lateral;
        plan.height=r->height;
        plan.range=r->range;
        plan.animations.reserve(r->count);
        for (uint32_t i=0;i<r->count;++i) {
            const int id=r->animations[i];
            if (unsigned(id)>=unsigned(AnimTypes.Count()) || !AnimTypes[id]) return 0;
            plan.animations.push_back(id);
        }
    }
    plan.aircraft.reserve(cfg->count);
    for (uint32_t i=0;i<cfg->count;++i) {
        const int id=cfg->aircraft[i];
        if (id!=-1) {
            if (unsigned(id)>=unsigned(AircraftTypes.Count()) || !AircraftTypes[id] || AircraftTypes[id]->Spawns ||
                (bindingType%4==YR_TECHNO_AIRCRAFT && bindingType/4==id)) return 0;
            plan.live.try_emplace(id,0);
        }
        plan.aircraft.push_back(id);
    }
    const auto& saved=spawnPlans.insert_or_assign(bindingType,std::move(plan)).first->second;
    if (P::ready) {
        P::Mix(0x5350574eu); P::Mix(saved.flags); P::Mix(saved.initial); P::Mix(saved.delay);
        P::Mix(cfg->count);
        for (int id:saved.aircraft) P::Mix(id);
        P::Mix(saved.normalRange); P::Mix(saved.eliteRange);
        P::Mix(saved.recovery);
        if (saved.recovery) {
            P::Mix(saved.forward); P::Mix(saved.lateral); P::Mix(saved.height); P::Mix(saved.range);
            P::Mix(uint32_t(saved.animations.size()));
            for (int id:saved.animations) P::Mix(id);
        }
    }
    return 1;
} catch (...) { return 0; }

SpawnPlan* Spawns(const TechnoTypeClass* type) noexcept {
    if (!type || !N::OnSimulationThread() || spawnPlans.empty() || !Approved() ||
        (!hub.enabled && N::Scenario().phase!=N::Phase::Initializing)) return nullptr;
    const auto it=spawnPlans.find(N::TypeKey::From(*type).UnscoredIndex());
    return it==spawnPlans.end() ? nullptr : &it->second;
}
bool InterceptDeath(const AircraftTypeClass* type) noexcept {
    if (!type || (!type->MissileSpawn && !type->CustomMissile && type!=Rule->V3Rocket.Type &&
        type!=Rule->DMisl.Type && type!=Rule->CMisl.Type)) return false;
    const auto* plan=Spawns(type);
    return plan && (plan->flags & YR_SPAWN_INTERCEPT_DEATH);
}
AircraftTypeClass* SpawnPlan::Select(const SpawnManagerClass& manager,int slot) noexcept {
    if (aircraft.empty()) return manager.SpawnType;
    int selected=-1;
    if (slot>=0) {
        if (size_t(slot)<aircraft.size()) selected=aircraft[slot];
    } else {
        // Loss order and slot order differ. Once per due replacement, account
        // only for this manager's live bays, including duplicate aircraft.
        for (auto& entry:live) entry.second=0;
        for (int i=0;i<manager.SpawnedNodes.Count();++i) {
            const auto* plane=manager.SpawnedNodes[i]->Unit;
            if (!plane || !plane->Class) continue;
            auto it=live.find(plane->Class->Fetch_Heap_ID());
            if (it!=live.end()) ++it->second;
        }
        selected=ActionChoices::Missing(aircraft,live,flags);
    }
    if (unsigned(selected)>=unsigned(AircraftTypes.Count())) return manager.SpawnType;
    auto* type=AircraftTypes[selected];
    return type && !type->Spawns ? type : manager.SpawnType;
}

static ObjectTypeClass* FixedDisguise(int kind,int index) noexcept {
    if (kind==YR_TECHNO_UNIT && unsigned(index)<unsigned(UnitTypes.Count())) return UnitTypes[index];
    if (kind==YR_TECHNO_INFANTRY && unsigned(index)<unsigned(InfantryTypes.Count())) return InfantryTypes[index];
    return nullptr;
}
int32_t __cdecl BindDisguises(int32_t kind,int32_t fixed,const int32_t* terrain,int32_t count) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || kind!=bindingType%4 ||
        (kind!=YR_TECHNO_UNIT && kind!=YR_TECHNO_INFANTRY) || (kind==YR_TECHNO_INFANTRY && count!=-1) ||
        (fixed!=-1 && !FixedDisguise(kind,fixed)) || count< -1 || count>65536 || (count>0 && !terrain)) return 0;
    // Validate this layer before replacing the prior set. Duplicate entries
    // deliberately keep their original order and random selection weight.
    for (int i=0;i<count;++i)
        if (unsigned(terrain[i])>=unsigned(TerrainTypes.Count()) || !TerrainTypes[terrain[i]]) return 0;
    DisguiseOptions options;
    options.fixed=fixed;
    options.inherit=count==-1;
    if (count>0) options.terrain.assign(terrain,terrain+count);
    disguises.insert_or_assign(bindingType,std::move(options));
    if (P::ready) {
        P::Mix(0x44495347u); P::Mix(uint32_t(fixed)); P::Mix(uint32_t(count));
        for (int i=0;i<count;++i) P::Mix(terrain[i]);
    }
    return 1;
} catch (...) { return 0; }

static const DisguiseOptions* Disguises(const TechnoTypeClass* type) noexcept {
    if (!type || !N::OnSimulationThread() || disguises.empty() || !Approved() ||
        (!hub.enabled && N::Scenario().phase!=N::Phase::Initializing)) return nullptr;
    const auto it=disguises.find(N::TypeKey::From(*type).UnscoredIndex());
    return it==disguises.end() ? nullptr : &it->second;
}
bool ApplyDisguise(TechnoClass& subject,bool reset) noexcept {
    auto* type=subject.Techno_Type_Class();
    const auto* binding=Disguises(type);
    if (!binding || !subject.House || (reset && !type->PermaDisguise)) return false;
    const bool vehicle=subject.Fetch_RTTI()==RTTI_UNIT;
    if (!vehicle && subject.Fetch_RTTI()!=RTTI_INFANTRY) return false;
    auto* image=FixedDisguise(vehicle ? YR_TECHNO_UNIT : YR_TECHNO_INFANTRY,binding->fixed);
    if (!image && vehicle && type->PermaDisguise && (reset || type->CanDisguise))
        image=const_cast<TechnoTypeClass*>(type);
    if (!image) return false;
    subject.Disguise=image;
    subject.DisguisedAsHouse=subject.House;
    subject.Disguised=true;
    return true;
}
bool ChooseTerrain(const TechnoTypeClass* type,ObjectTypeClass*& image) noexcept {
    const auto* binding=Disguises(type);
    if (!binding || binding->inherit) return false;
    image=nullptr;
    if (!binding->terrain.empty()) {
        const int i=binding->terrain[Scen->RandomNumber(0,int(binding->terrain.size())-1)];
        if (unsigned(i)<unsigned(TerrainTypes.Count())) image=TerrainTypes[i];
    }
    return true;
}
static const Mounts* PortList(const TechnoTypeClass* type) noexcept {
    if (!type || !N::OnSimulationThread() || ports.empty() || !hub.enabled || !Approved()) return nullptr;
    const auto it=ports.find(N::TypeKey::From(*type).UnscoredIndex());
    return it==ports.end() ? nullptr : &it->second;
}
bool VehiclePorts(const TechnoTypeClass* type) noexcept {
    const auto* list=PortList(type);
    return list && (list->flags & YR_PORT_VEHICLES);
}
unsigned FiringPort(const TechnoTypeClass* type,int slot,int& x,int& y,int& z) noexcept {
    const auto* list=PortList(type);
    if (!list || unsigned(slot)>65535u) return 0;
    const auto& rows=list->offsets;
    const auto it=std::lower_bound(rows.begin(),rows.end(),slot,
        [](const YR_FiringPortV1& row,int key) {return row.slot<key;});
    if (it!=rows.end() && it->slot==slot) { x=it->forward; y=it->lateral; z=it->height; }
    return list->flags;
}
int32_t __cdecl WatchRetirement(uint64_t key,YR_RetiredV1 fn) noexcept {
    if (!N::OnSimulationThread() || !hub.WatchRetirement(key,fn)) return 0;
    retirementActive=true;
    return 1;
}

int32_t __cdecl WatchCargo(YR_CargoWatchV1 fn) noexcept try {
    if (!N::OnSimulationThread() || !P::binding || bindingType<0 || !bindingProvider ||
        !bindingProvider->after || !fn) return 0;
    if (const auto* row=typeUpdates.Find(bindingType); row && row->cargo) return 0;
    const auto& api=bindingProvider->api;
    auto& watcher=cargoProviders.try_emplace(api.key,CargoWatch{api.user,fn,bindingProvider->retired!=nullptr}).first->second;
    if (watcher.callback!=fn) return 0;
    typeUpdates.Ensure(bindingType).cargo=&watcher;
    ++watcher.types;
    ++carrierTypes;
    RefreshActivity();
    if (P::ready) { P::Mix(0x43415247u); P::Mix(api.key); P::Mix(uint32_t(bindingType)); }
    return 1;
} catch (...) { return 0; }

static void NotifyCargo(const TechnoClass& actor,const CargoWatch& watch,int typeId) noexcept {
    if (!hub.enabled || hub.busy ||
        !actor.IsActive || actor.IsInLimbo || actor.Strength<=0 || actor.DestructionSettled ||
        ReadOnlyScope::Active() || N::Detail::localAccess ||
        N::Scenario().phase!=N::Phase::Running || !Approved()) return;
    const auto ref=TechnoRefs::Make(actor);
    if (!ref.registration) return;
    const YR_CargoNoticeV1 event{sizeof(event),YR_CARGO_TICK,ref,
        typeId,int(N::Scenario().frame),int(actor.Cargo.How_Many()),
        int(actor.IsUnderEMP()),int(actor.Deactivated)};
    ReadOnlyScope guard;
    try { watch.callback(watch.user,&event); } catch (...) {}
}

void CargoTick(const TechnoClass& actor) noexcept {
    if (!cargoWatchActive || !N::OnSimulationThread()) return;
    const auto* type=actor.Techno_Type_Class();
    if (!type) return;
    const auto key=N::TypeKey::From(*type);
    const auto* row=typeUpdates.Find(key.UnscoredIndex());
    if (row && row->cargo) NotifyCargo(actor,*row->cargo,key.id);
}

void TickTypeComponents(TechnoClass& actor) noexcept {
    if (!typeTicksActive || !N::OnSimulationThread() || !actor.IsActive || actor.IsInLimbo ||
        actor.Strength<=0 || actor.DestructionSettled) return;
    // TClass is a property backed by Techno_Type_Class. Resolve once.
    const auto* type=actor.Techno_Type_Class();
    if (!type) return;
    const auto key=N::TypeKey::From(*type);
    const auto* row=typeUpdates.Find(key.UnscoredIndex());
    if (!row) return;
    if (row->transition.mask & TickReasons) {
        const auto result=TypeUpdates::ApplyBoundTransitions(actor,nullptr,type,&row->transition);
        if (result==TypeUpdates::Result::Retired) return;
        // Rebind after both transitions, even if the old type had no watcher.
        if (result==TypeUpdates::Result::Converted) {
            if (cargoWatchActive) CargoTick(actor);
            return;
        }
    }
    if (row->cargo) NotifyCargo(actor,*row->cargo,key.id);
}

void CargoRetired(int32_t id) noexcept {
    if ((!cargoWatchActive && !retirementActive) || id<=0 || !N::OnSimulationThread() || !hub.enabled ||
        N::Scenario().phase!=N::Phase::Running || !Approved()) return;
    if (retirementActive) hub.Retire(id);
    if (!cargoWatchActive) return;
    YR_CargoNoticeV1 event{sizeof(event),YR_CARGO_RETIRED};
    event.actor.id=id;
    ReadOnlyScope guard;
    // Once per permanent removal or conversion. The departing type may
    // no longer identify its original observer. Notify only bound providers
    // (at most 32) in key order; no per-actor reverse index on every tick.
    for (const auto& entry:cargoProviders) if (entry.second.types && !entry.second.separateRetirement) {
        try { entry.second.callback(entry.second.user,&event); } catch (...) {}
    }
}

void Configure(const YR_SidebarConfigV2* cfg,int32_t kind,int32_t index,const char* name) noexcept {
    if (!cfg) { P::bound=P::Declared(); ClearBindings(); }
    const int current=cfg && unsigned(kind)<4 && unsigned(index)<INT_MAX/4 ? 4*index+kind : -1;
    if (current>=0) {
        if (cargoWatchActive || transitionsActive) UnbindType(current);
        if (!ports.empty()) ports.erase(current);
        if (!disguises.empty()) disguises.erase(current);
        if (!spawnPlans.empty()) spawnPlans.erase(current);
        if (!lossTables.empty()) lossTables.erase(current);
        if (hitRulesActive && hitTables.erase(current)) hitRulesActive=!hitTables.empty();
    if (parasiteActive && parasiteTables.erase(current)) parasiteActive=!parasiteTables.empty();
        if (omniActive && omniTables.erase(current)) omniActive=!omniTables.empty();
        if (boardingHealActive && boardingRules.erase(current)) boardingHealActive=!boardingRules.empty();
        if (survivorsActive && survivorRules.erase(current)) survivorsActive=!survivorRules.empty();
        if (slaveRulesActive && slaveRules.erase(current)) slaveRulesActive=!slaveRules.empty();
        if (cloakActive && cloakBindings.erase(current)) cloakActive=!cloakBindings.empty();
        if (crushActive && crushBindings.erase(current)) crushActive=!crushBindings.empty();
        if (cabinActive && cabins.erase(current)) cabinActive=!cabins.empty();
        if (jetTiltActive && tilts.erase(current)) jetTiltActive=!tilts.empty();
        if (movementActive && movement.erase(current)) movementActive=!movement.empty();
        if (reserveDockActive && dockRules.erase(current)) reserveDockActive=!dockRules.empty();
        if (quickUnloadActive && quickBindings.erase(current)) quickUnloadActive=!quickBindings.empty();
        if (fastBoardActive && boardDistances.erase(current)) fastBoardActive=!boardDistances.empty();
        if (!healthPlans.empty()) healthPlans.erase(current);
    }
    if (!needsTypes || (cfg && !OfflineSession() && !P::ready)) return;
    ReadOnlyScope guard;
    // During coordinated configuration the local player's side, localization,
    // UI and player INIs must never feed deterministic module settings.
    // read, keys and entry_exists share the original map context. Borrow
    // the reader only for this synchronous binding, even for a null map.
    static thread_local const YR_SidebarConfigV2* activeView=nullptr;
    const auto* previous=activeView;
    YR_SidebarConfigV2 shared{};
    if (cfg && P::ready) {
        activeView=cfg;
        shared.context=cfg->context;
        shared.read=[](void* context,uint32_t source,const char* section,const char* field,
                       char* out,uint32_t capacity) -> int32_t {
            const auto* view=activeView;
            if (!view || context!=view->context || !view->read || (source!=YR_INI_RULES && source!=YR_INI_MAP && source!=YR_INI_ART && source!=YR_INI_AI)) {
                if (out && capacity) *out=0;
                return 0;
            }
            const int32_t length=view->read(view->context,source,section,field,out,capacity);
            P::Mix(source);
            P::Text(section);
            P::Text(field);
            P::Mix(uint32_t(length));
            if (out && length>0) for (uint32_t i=0;i<uint32_t(length) && i<capacity;++i)
                P::Mix(static_cast<unsigned char>(out[i]));
            return length;
        };
        cfg=&shared;
    }
    // Only once per bound type, only registered modules; no runtime INI lookup.
    for (auto& [key,s]:hub.slots) if (s.api.configure) {
        if (cfg && P::ready) {
            P::Mix(key); P::Mix(uint32_t(kind)); P::Mix(uint32_t(index)); P::Text(name);
        }
        bindingType=current;
        bindingProvider=cfg ? &s : nullptr;
        P::binding=cfg!=nullptr;
        criticalRuleProvider=key;
        s.api.configure(s.api.user,cfg,kind,index,name);
        criticalRuleProvider=0;
        P::binding=false;
        bindingProvider=nullptr;
        bindingType=-1;
    }
    activeView=previous;
}
void Tick() noexcept {
    namespace D=N::Detail;
    if (!N::OnSimulationThread() || !hub.enabled || hub.slots.empty() || D::localAccess ||
        D::Dispatching() || D::phase!=N::Phase::Running || D::batch.phase!=D::BatchPhase::Collecting ||
        ReadOnlyScope::Active() || !Approved()) return;
    D::dispatch=D::Dispatch::Simulation;
    if (afterRegistered && hub.lastFrame!=N::Scenario().frame) afterDue=true;
    hub.Tick(N::Scenario().frame,[](const auto& api,const auto& event) {
        if (event.event) ChoiceOrder(api.key,event);
        Delivery delivery{api,event};
        SimulationBridge::Invoke(Send,&delivery);
    },ResolveSelection);
    D::dispatch=D::Dispatch::None;
}
int32_t __cdecl RegisterAfter(uint64_t key,YR_AfterLogicV1 callback) noexcept {
    if (!N::OnSimulationThread() || !hub.connecting || !hub.subscribed || !callback || !key ||
        key!=hub.connectingKey) return 0;
    auto& slot=hub.slots.at(key);
    if (slot.after) return 0;
    slot.after=callback;
    afterRegistered=true;
    return 1;
}
void AfterLogic() noexcept {
    namespace D=N::Detail;
    if (!N::OnSimulationThread() || !afterDue || !hub.enabled || hub.busy || D::localAccess ||
        D::Dispatching() || D::phase!=N::Phase::Running || D::batch.phase!=D::BatchPhase::Collecting ||
        ReadOnlyScope::Active() || !Approved() || hub.lastFrame!=N::Scenario().frame) return;
    afterDue=false;
    D::dispatch=D::Dispatch::Simulation;
    hub.busy=true;
    // Only explicit post-logic consumers. Events queued here stay in the
    // ordinary next-frame FIFO. A nested notification cannot reenter.
    for (auto& [key,s]:hub.slots) if (s.after) {
        hub.current=&s;
        SimulationBridge::Invoke([](void* context,uint64_t token) {
            const auto& slot=*static_cast<const Slot*>(context);
            slot.after(slot.api.user,token,hub.lastFrame);
        },&s);
    }
    hub.current=nullptr;
    hub.busy=false;
    D::dispatch=D::Dispatch::None;
}
static bool OrderProvider(uint64_t key) noexcept { return hub.slots.contains(key); }
bool Capture(Bytes& out) noexcept {
    if (!N::OnSimulationThread() || restoring || afterDue || ReadOnlyScope::Active()) return false;
    References::Saving(true);
    const bool ok=(!claimed || ValidateClaims()) && ProductionIndex::ValidateIndependent(OrderProvider) && hub.Capture(out);
    References::Saving(false);
    return ok;
}
bool Preflight(const Bytes& data,bool offline) noexcept {
    return N::OnSimulationThread() && !ReadOnlyScope::Active() && !restoring && hub.Decode(data,offline);
}
bool Restore(const Bytes& data,bool offline) noexcept {
    if (!N::OnSimulationThread() || ReadOnlyScope::Active() || restoring || N::Scenario().phase!=N::Phase::Loading) return false;
    restoring=true;
    References::Restoring(true);
    bool ok=hub.Restore(data,offline,Rebind);
    if (ok && (!ValidateClaims() || !ProductionIndex::ValidateIndependent(OrderProvider))) { hub.Clear(); ok=false; }
    claimed=!hub.claims.Empty();
    loadedState=ok && offline;
    References::Restoring(false);
    restoring=false;
    return ok;
}
}
