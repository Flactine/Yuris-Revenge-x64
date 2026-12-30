// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "simulation_bridge.h"
#include "yrpp_a_guard.h"
#include "yrpp_a.h"
#include "game/common_contract.h"
#include "scenario.h"
#include "techno_ref.h"
#include "yrpp_space.hpp"
#include "map_rules.h"
#include "attach_runtime.h"
#include "unit_parts.h"
#include "rules_session.h"
#include "extension.h"
#include "airctype.h"
#include "foot.h"
#include "parasite.h"
#include "game/common_space.h"
#include "game/ecs/spatial.h"
#include "game/common_house.h"
#include "game/common_economy.h"
#include "weapon.h"
#include "_map.h"
#include "mouse.h"
#include <cstring>
#include <string>
#include <unordered_map>

namespace GameExtensions::SimulationBridge {
#include "local_events.inc"
namespace {
namespace Native = YR::Common;
namespace Runtime = YR::Common::Detail;

// Only the simulation thread accesses these, after CanDispatch. There is no
// per-frame subscriber or separate RNG state. Never recycle a token on load.
uint64_t sequence{}, active{};
bool CanDispatch() noexcept
{
    return !ReadOnlyScope::Active() && Native::OnSimulationThread() && !Runtime::localAccess && (OfflineSession() || Modules::Coordinated()) &&
        Runtime::phase == Native::Phase::Running && Runtime::dispatch == Runtime::Dispatch::Simulation &&
        Runtime::batch.phase == Runtime::BatchPhase::Collecting;
}

}

bool Authorized(uint64_t token) noexcept
{
    return CanDispatch() && token && token == active;
}

namespace {
int32_t __cdecl RandomRange(uint64_t token, int32_t low, int32_t high, int32_t* out) noexcept
{
    if (!Authorized(token)) return YR_SIM_DENIED;
    // Pick_Random_Number computes magnitude + 1 as a signed int.
    if (!out || low > high || int64_t(high)-low >= INT32_MAX) return YR_SIM_BAD_ARGUMENT;
    if (!Scen || !Scen->RandomNumber.Valid_State() || Scen->RandomNumber.unknown_00) return YR_SIM_REJECTED;
    *out = Scen->RandomNumber(low,high);
    return YR_SIM_SAMPLED;
}

int32_t __cdecl DeferCapture(uint64_t token, const YR_TechnoRefV1* subject,
    int32_t slot, int32_t id, int32_t announce) noexcept
{
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!subject || slot < 0 || slot >= Houses.Count() || (announce != 0 && announce != 1))
        return YR_SIM_BAD_ARGUMENT;
    const auto* owner = Houses[slot];
    if (!owner || owner->Fetch_ID() != id) return YR_SIM_EXPIRED;
    RTTIType kind;
    switch (subject->kind) {
        case YR_TECHNO_INFANTRY: kind = RTTI_INFANTRY; break;
        case YR_TECHNO_UNIT: kind = RTTI_UNIT; break;
        case YR_TECHNO_AIRCRAFT: kind = RTTI_AIRCRAFT; break;
        case YR_TECHNO_BUILDING: kind = RTTI_BUILDING; break;
        default: return YR_SIM_BAD_ARGUMENT;
    }
    // The native queue handles reference validation, capacity, ordering,
    // revalidation at execution and cancellation on scenario retirement.
    const Native::TechnoRef ref{subject->generation,subject->id,kind,subject->registration};
    switch (Native::DeferCapture(ref,*owner,announce != 0)) {
        case Native::CommandResult::Queued: return YR_SIM_QUEUED;
        case Native::CommandResult::QueueFull: return YR_SIM_QUEUE_FULL;
        case Native::CommandResult::InvalidReference: return YR_SIM_EXPIRED;
        case Native::CommandResult::WrongPhase: return YR_SIM_DENIED;
        default: return YR_SIM_REJECTED;
    }
}

TechnoClass* Actor(const YR_TechnoRefV1* ref) noexcept
{
    const TechnoClass* object{};
    // The native tracker only lends const views. Upgrade only for the duration
    // of a live authorized command, never for UI or normal reader requests.
    return TechnoRefs::ResolveRef(ref,YR_TECHNO_ANY_TYPE,object)==YR_TECHNO_OK ?
        const_cast<TechnoClass*>(object) : nullptr;
}
int32_t Result(int count,int32_t* out) noexcept
{
    if (count<0) return YR_SIM_REJECTED;
    *out=count;
    return 1;
}
bool ValidName(const char* id) noexcept { return id && *id && strnlen(id,64)<64; }
int32_t __cdecl Attach(uint64_t token,const YR_TechnoRefV1* target,const YR_TechnoRefV1* source,
                       const YR_EffectItemV1* items,uint32_t count,int32_t* out) noexcept
{
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!target || !out || !items || !count || count>YR_EFFECT_MAX_ITEMS) return YR_SIM_BAD_ARGUMENT;
    // Only this command's borrowed list. Validate it before changing any actor.
    for (uint32_t i=0;i<count;++i) {
        const auto& row=items[i];
        if (!ValidName(row.id) || row.initial<0 || row.delay< -1 || row.recreate< -1 ||
            unsigned(row.self_owned)>1) return YR_SIM_BAD_ARGUMENT;
    }
    auto* unit=Actor(target);
    auto* invoker=source ? Actor(source) : nullptr;
    if (!unit || (source && !invoker)) return YR_SIM_EXPIRED;
    ReadOnlyScope guard;
    return Result(CommandAttach(*unit,invoker,items,count),out);
}
int32_t __cdecl Detach(uint64_t token,const YR_TechnoRefV1* target,int32_t filter,
                       const char* const* ids,uint32_t count,int32_t* out) noexcept
{
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!target || !out || !ids || !count || count>YR_EFFECT_MAX_ITEMS ||
        (filter!=YR_EFFECT_TYPE && filter!=YR_EFFECT_GROUP)) return YR_SIM_BAD_ARGUMENT;
    for (uint32_t i=0;i<count;++i) if (!ValidName(ids[i])) return YR_SIM_BAD_ARGUMENT;
    auto* unit=Actor(target);
    if (!unit) return YR_SIM_EXPIRED;
    ReadOnlyScope guard;
    return Result(CommandDetach(*unit,filter==YR_EFFECT_GROUP,ids,count),out);
}
int32_t __cdecl Transfer(uint64_t token,const YR_TechnoRefV1* from,const YR_TechnoRefV1* to,
                         int32_t* out) noexcept
{
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!from || !to || !out) return YR_SIM_BAD_ARGUMENT;
    auto* source=Actor(from);
    auto* target=Actor(to);
    if (!source || !target) return YR_SIM_EXPIRED;
    if (source==target) return YR_SIM_BAD_ARGUMENT;
    ReadOnlyScope guard;
    return Result(CommandTransfer(*source,*target),out);
}
int32_t __cdecl ReadVariable(uint64_t token,int32_t scope,int32_t index,int32_t* out) noexcept
{
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!out || unsigned(scope)>1 || index<0) return YR_SIM_BAD_ARGUMENT;
    try {
        return MapRules::Get(scope==YR_VARIABLE_GLOBAL,index,*out) ? 1 : YR_SIM_REJECTED;
    } catch (...) { return YR_SIM_REJECTED; }
}
int32_t __cdecl WriteVariable(uint64_t token,int32_t scope,int32_t index,int32_t value) noexcept
{
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (unsigned(scope)>1 || index<0) return YR_SIM_BAD_ARGUMENT;
    try {
        ReadOnlyScope guard;
        return MapRules::Set(scope==YR_VARIABLE_GLOBAL,index,value) ? 1 : YR_SIM_REJECTED;
    } catch (...) { return YR_SIM_REJECTED; }
}
int32_t __cdecl GetOrZero(uint64_t token,int32_t scope,int32_t index,int32_t* out) noexcept
{
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (!out || unsigned(scope)>1 || index<0) return YR_SIM_BAD_ARGUMENT;
    if (!MapRules::Active()) return YR_SIM_REJECTED;
    if (MapRules::Get(scope==YR_VARIABLE_GLOBAL,index,*out)) return 1;
    *out=0;
    return YR_VARIABLE_MISSING;
}
int32_t __cdecl PutVariable(uint64_t token,int32_t scope,int32_t index,int32_t value) noexcept
{
    if (!Authorized(token)) return YR_SIM_DENIED;
    if (unsigned(scope)>1 || index<0) return YR_SIM_BAD_ARGUMENT;
    try {
        ReadOnlyScope guard;
        return MapRules::Put(scope==YR_VARIABLE_GLOBAL,index,value);
    } catch (...) { return YR_SIM_REJECTED; }
}
}

const YR_EffectCommandsV1* Effects() noexcept
{
    static constexpr YR_EffectCommandsV1 service{sizeof(service),Attach,Detach,Transfer};
    return &service;
}
const YR_ScenarioVariablesV1* Variables() noexcept
{
    static constexpr YR_ScenarioUpsertV1 service{
        {sizeof(service),ReadVariable,WriteVariable},GetOrZero,PutVariable};
    return &service.base;
}
const YR_SimulationV1* Service() noexcept
{
    static constexpr YR_SimulationV1 service{sizeof(service),RandomRange,DeferCapture};
    return &service;
}

bool Invoke(YR_SimulationCallbackV1 callback, void* context) noexcept
{
    if (!CanDispatch() || active || !callback || sequence == UINT64_MAX) return false;
    active = ++sequence;
    struct Close { ~Close() { active = 0; } } close;
    callback(context,active);
    return true;
}
}

namespace GameExtensions::TechnoRefs {
#include "techno_space.inc"

int32_t __cdecl ReadStatus(const YR_TechnoRefV1* ref,int32_t expected,int32_t slot,
    YR_ActorStatusV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    if (slot < YR_STATUS_NO_SLOT || slot >= TechnoTypeClass::MAX_WEAPONS) return YR_TECHNO_INVALID;
    const TechnoClass* actor{};
    YR_TechnoSnapshotV1 basic{};
    const auto result=ResolveRef(ref,expected,actor,&basic);
    if (result!=YR_TECHNO_OK) return result;
    if (!(OfflineSession() || Modules::Coordinated())) return YR_TECHNO_WRONG_PHASE;
    const auto* type=actor->Techno_Type_Class();
    out->techno=basic;
    out->max_strength=type->MaxStrength;
    out->ammo=actor->Ammo;
    out->capacity=type->MaxAmmo;
    out->mission=int32_t(actor->CurrentMission);
    out->queued_mission=int32_t(actor->MissionQueue);
    if (actor->IsDown) out->flags|=YR_STATUS_ON_MAP;
    if (ref->kind==YR_TECHNO_BUILDING) out->flags|=YR_STATUS_BUILDING;
    if (type->Reload) out->flags|=YR_STATUS_SELF_RELOAD;
    if (actor->CurrentMission==MISSION_ATTACK || actor->MissionQueue==MISSION_ATTACK)
        out->flags|=YR_STATUS_ATTACKING;
    if (const AbstractClass* target=actor->TarCom) {
        out->flags|=YR_STATUS_HAS_TARGET;
        if (target->Is_Techno()) {
            const auto& unit=*static_cast<const TechnoClass*>(target);
            const auto handle=Make(unit);
            if (!handle.registration) { *out={}; return YR_TECHNO_EXPIRED; }
            out->target=handle;
            out->flags|=YR_STATUS_TECHNO_TARGET;
        }
    }
    // Dynamic weapon selection can invoke effects. Read only the requested
    // normal type slot and keep the actual fire decision in the host.
    if (slot>=0) {
        const auto* data=type->GetWeapon(slot);
        if (data && data->Weapon) {
            const auto& weapon=*data->Weapon;
            out->weapon_id=weapon.Fetch_ID();
            out->range=weapon.Range;
            out->minimum_range=weapon.MinimumRange;
            out->ammo_cost=weapon.AmmoCost;
            out->flags|=YR_STATUS_BASE_WEAPON;
        }
    }
    return YR_TECHNO_OK;
}

// Both SDK readers resolve identity/phase first. The playable anchor can
// differ from a building's center. Validate leptons before narrowing to Cell.
// Neither the tile nor an entity pointer leaves this synchronous lookup.
struct PlayableAnchor {
    YR::ECS::SpatialPosition position;
    Cell cell;
    int terrain;
    bool hasDeck;

    bool Read(const TechnoClass& actor) {
        position=YR::ECS::SpatialPosition::Read(actor);
        const auto* tile=YR::Common::Space::Lookup(Map,position.point);
        if (!tile) return false;
        cell=position.point.As_Cell();
        if (!Map.In_Radar(cell)) return false;
        terrain=tile->Height;
        hasDeck=tile->IsUnderBridge;
        return true;
    }
};

int32_t __cdecl ReadPose(const YR_TechnoRefV1* ref,int32_t expected,YR_ObjectPoseV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    const TechnoClass* actor{};
    YR_TechnoSnapshotV1 snapshot{};
    const auto status=ResolveRef(ref,expected,actor,&snapshot);
    if (status!=YR_TECHNO_OK) return status;
    if (!(OfflineSession() || Modules::Coordinated())) return YR_TECHNO_WRONG_PHASE;
    // In_Air may read ground height at the object's location.
    PlayableAnchor anchor;
    if (!anchor.Read(*actor)) return YR_TECHNO_INVALID;
    const auto at=anchor.cell;
    const auto center=actor->Center_Coord();
    uint32_t flags=0;
    if (actor->IsDown) flags|=YR_POSE_ON_MAP;
    if (actor->In_Air()) flags|=YR_POSE_AIRBORNE;
    if (anchor.position.layer.deck) flags|=YR_POSE_ON_BRIDGE;
    if (actor->IsMindControlled()) flags|=YR_POSE_MIND_CONTROLLED;
    *out={snapshot,center.X,center.Y,center.Z,at.X,at.Y,actor->Get_Height(),
        actor->Techno_Type_Class()->MaxStrength,flags};
    return YR_TECHNO_OK;
}

static int32_t OwnerInfo(const HouseClass* h,YR_OwnerInfoV1* out) noexcept
{
    if (!h || !h->Class) return YR_TECHNO_INVALID;
    const auto relation=HouseFlags(h,h);
    uint32_t flags=0;
    if (h->IsHuman) flags|=YR_OWNER_HUMAN;
    if (h->Is_Human_Player()) flags|=YR_OWNER_HUMAN_CONTROL;
    if (relation&YR_HOUSE_PASSIVE) flags|=YR_OWNER_PASSIVE;
    if (relation&YR_HOUSE_NEUTRAL_ID) flags|=YR_OWNER_NEUTRAL_ID;
    if (relation&YR_HOUSE_SPECIAL_ID) flags|=YR_OWNER_SPECIAL_ID;
    if (h->IsDefeated) flags|=YR_OWNER_DEFEATED;
    const int difficulty=Scen ? int(h->AI_Difficulty()) : -1;
    *out={h->Fetch_ID(),h->Fetch_Heap_ID(),int(h->Class->HeapID),int(h->Class->Side),
        unsigned(difficulty)<DIFF_COUNT ? difficulty : -1,flags};
    return YR_TECHNO_OK;
}

int32_t __cdecl ReadOwner(const YR_TechnoRefV1* ref,YR_OwnerInfoV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    const TechnoClass* actor{};
    const auto status=ResolveRef(ref,YR_TECHNO_ANY_TYPE,actor);
    if (status!=YR_TECHNO_OK) return status;
    if (!(OfflineSession() || Modules::Coordinated())) return YR_TECHNO_WRONG_PHASE;
    return OwnerInfo(actor->House,out);
}

#include "techno_facts.inc"

int32_t __cdecl ReadEconomy(const YR_TechnoRefV1* ref,YR_OwnerEconomyV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out={};
    const TechnoClass* actor{};
    const auto result=ResolveRef(ref,YR_TECHNO_ANY_TYPE,actor);
    if (result!=YR_TECHNO_OK) return result;
    if (!(OfflineSession() || Modules::Coordinated())) return YR_TECHNO_WRONG_PHASE;
    HouseClass* owner=actor->House;
    if (!owner || !owner->Class) return YR_TECHNO_INVALID;
    *out={owner->Fetch_ID(),owner->Fetch_Heap_ID(),YR::Common::Economy::Available(*owner),
          int32_t(owner->Power_Output()),int32_t(owner->Power_Drain())};
    return YR_TECHNO_OK;
}

int32_t __cdecl ReadFoot(const YR_TechnoRefV1* ref,int32_t expected,YR_FootSnapshotV1* out) noexcept
{
    if (!out) return YR_TECHNO_INVALID;
    *out = {};
    const TechnoClass* actor{};
    YR_TechnoSnapshotV1 basic{};
    const auto status = ResolveRef(ref,expected,actor,&basic);
    if (status != YR_TECHNO_OK) return status;
    if (!actor->Is_Foot()) return YR_TECHNO_INVALID;
    const auto& foot = static_cast<const FootClass&>(*actor);
    PlayableAnchor anchor;
    if (!anchor.Read(foot)) return YR_TECHNO_INVALID;
    const auto& point = anchor.position.point;
    const auto motion = YR::ECS::SpatialMotion::Read(foot);
    uint32_t flags = 0;
    if (anchor.position.layer.deck) flags |= YR_FOOT_ON_BRIDGE;
    if (anchor.hasDeck) flags |= YR_FOOT_HAS_BRIDGE;
    if (motion.destination) flags |= YR_FOOT_HAS_DESTINATION;
    if (motion.moving) flags |= YR_FOOT_MOVING;
    *out = {basic,point.X,point.Y,point.Z,anchor.cell.X,anchor.cell.Y,anchor.terrain,flags};
    return YR_TECHNO_OK;
}

namespace {
struct TypeMetadata { std::string label; uint32_t flags{}; };
std::unordered_map<int,TypeMetadata> metadata;
}

void ClearTypes() noexcept { metadata.clear(); Modules::Configure(nullptr,-1,-1,nullptr); }
void BindType(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& type)
{
    const int key=YR::Common::TypeKey::From(type).UnscoredIndex();
    if (key<0 || !cfg.read) return;
    Modules::Configure(&cfg,key%4,key/4,type.Name());
    char value[256]{};
    const auto read=[&](const char* field) {
        return cfg.read(cfg.context,YR_INI_MAP,type.Name(),field,value,sizeof(value)) ||
               cfg.read(cfg.context,YR_INI_RULES,type.Name(),field,value,sizeof(value));
    };
    TypeMetadata info{};
    if (read("UIDescription") && *value) {
        info.label=value;
        info.flags|=YR_TYPE_LABEL_VALID;
    }
    info.flags|=YR_TYPE_FIXED_WING_VALID;
    if (type.Fetch_RTTI()==RTTI_AIRCRAFTTYPE) {
        const auto& plane=static_cast<const AircraftTypeClass&>(type);
        const bool jumpjet=read("ThisIsAJumpjet") && (*value=='1' || *value=='y' || *value=='Y' ||
            *value=='t' || *value=='T');
        if (!plane.IsRotorEquipped && !plane.MissileSpawn && !jumpjet) info.flags|=YR_TYPE_FIXED_WING;
    }
    metadata.insert_or_assign(key,std::move(info));
}

int32_t __cdecl TypeInfo(int32_t kind,int32_t index,char* label,uint32_t capacity,uint32_t* flags) noexcept
{
    if (flags) *flags=0;
    if (label && capacity) *label=0;
    if (!flags || !label || !capacity || unsigned(kind)>3 || index<0 || index>=INT_MAX/4)
        return YR_TECHNO_INVALID;
    if (YR::Common::Scenario().phase!=YR::Common::Phase::Running || !RulesActive()) return YR_TECHNO_WRONG_PHASE;
    const auto it=metadata.find(index*4+kind);
    if (it==metadata.end()) return YR_TECHNO_INVALID;
    const auto& info=it->second;
    const size_t size=(std::min)(info.label.size(),size_t(capacity-1));
    std::memcpy(label,info.label.data(),size);
    label[size]=0;
    *flags=info.flags;
    return YR_TECHNO_OK;
}
int32_t __cdecl EffectSummary(const YR_TechnoRefV1* ref,int32_t* count) noexcept
{
    if (!count) return YR_TECHNO_INVALID;
    *count=0;
    const TechnoClass* object{};
    const auto status=ResolveRef(ref,YR_TECHNO_ANY_TYPE,object);
    if (status!=YR_TECHNO_OK) return status;
    const int n=ActivePhobosTypes(*object);
    if (n<0) return YR_TECHNO_INVALID;
    *count=n;
    return YR_TECHNO_OK;
}
}
