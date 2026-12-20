// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "simulation_bridge.h"
#include "game/common_contract.h"
#include "scenario.h"
#include "techno_ref.h"
#include "map_rules.h"
#include "attach_runtime.h"
#include "rules_session.h"
#include "extension.h"
#include "airctype.h"
#include "foot.h"
#include "game/common_space.h"
#include "_map.h"
#include "mouse.h"
#include <cstring>
#include <string>
#include <unordered_map>

namespace GameExtensions::SimulationBridge {
namespace {
namespace Native = YR::Common;
namespace Runtime = YR::Common::Detail;

// Only the simulation thread accesses these, after CanDispatch. There is no
// per-frame subscriber or separate RNG state. Never recycle a token on load.
uint64_t sequence{}, active{};
bool CanDispatch() noexcept
{
    return Native::OnSimulationThread() && !Runtime::localAccess &&
        Runtime::phase == Native::Phase::Running && Runtime::dispatch == Runtime::Dispatch::Simulation &&
        Runtime::batch.phase == Runtime::BatchPhase::Collecting;
}

bool Authorized(uint64_t token) noexcept
{
    return CanDispatch() && token && token == active;
}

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
        return MapRules::Set(scope==YR_VARIABLE_GLOBAL,index,value) ? 1 : YR_SIM_REJECTED;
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
    static constexpr YR_ScenarioVariablesV1 service{sizeof(service),ReadVariable,WriteVariable};
    return &service;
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
    const auto point = foot.Position;
    const auto* tile = YR::Common::Space::Lookup(Map,point);
    if (!tile || !Map.In_Radar(point.As_Cell())) return YR_TECHNO_INVALID;
    const Cell cell = point.As_Cell();
    uint32_t flags = 0;
    if (foot.IsOnBridge) flags |= YR_FOOT_ON_BRIDGE;
    if (tile->IsUnderBridge) flags |= YR_FOOT_HAS_BRIDGE;
    if (foot.NavCom) flags |= YR_FOOT_HAS_DESTINATION;
    if (foot.Locomotion && foot.Locomotion->Is_Moving_Now()) flags |= YR_FOOT_MOVING;
    *out = {basic,point.X,point.Y,point.Z,cell.X,cell.Y,tile->Height,flags};
    return YR_TECHNO_OK;
}

namespace {
struct TypeMetadata { std::string label; uint32_t flags{}; };
std::unordered_map<int,TypeMetadata> metadata;
}

void ClearTypes() noexcept { metadata.clear(); }
void BindType(const YR_SidebarConfigV2& cfg,const TechnoTypeClass& type)
{
    const int key=YR::Common::TypeKey::From(type).UnscoredIndex();
    if (key<0 || !cfg.read) return;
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
