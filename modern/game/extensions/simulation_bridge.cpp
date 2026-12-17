// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "simulation_bridge.h"
#include "game/common_contract.h"
#include "scenario.h"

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
