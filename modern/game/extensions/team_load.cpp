// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "unit.h"
#include "geometry.h"
#include "team_load.h"
#include "team_load_api.h"
#include "service_lookup.h"
#include "techno_ref.h"
#include "team.h"
#include "foot.h"
#include "techtype.h"
#include "unit_runtime.h"
#include "counter_runtime.h"

namespace GameExtensions::TeamLoad {
namespace {
static_assert(sizeof(PhobosTeamLoadV1) == 16 && sizeof(YR_CarryallBoardingV1) == 16);
static_assert(sizeof(PH_LoadOpsV1) == 40 && sizeof(PH_LoadCarrierV1) == 16 && sizeof(PH_LoadRiderV1) == 16);

const PhobosTeamLoadV1* Service()
{
    const auto* api = Lookup<PhobosTeamLoadV1>(PH_TEAM_LOAD_SERVICE, 1);
    return api && api->semantics == 1 && api->step ? api : nullptr;
}

const YR_CarryallBoardingV1* Boarding()
{
    const auto* api = Lookup<YR_CarryallBoardingV1>(YR_CARRYALL_BOARDING_SERVICE, 1);
    return api && api->semantics == 1 && api->request ? api : nullptr;
}

// A short-lived, forward-only cursor over the native team chain. No copies
// of the roster, retained references, or cargo traversal per passenger.
struct Cursor {
    FootClass* head;
    const YR_CarryallBoardingV1* bridge;
    FootClass* carrier{};
    FootClass* rider{};
    const TechnoTypeClass* carrierType{};
    bool lift{};
};

bool Active(const FootClass& unit)
{
    return unit.IsActive && !unit.IsInLimbo && unit.Strength > 0 && !unit.DestructionSettled &&
        !unit.IsSinking && !unit.IsInTransport && !unit.Transporter &&
        unit.CurrentMission != MISSION_DECONSTRUCTION;
}

bool Entering(const FootClass& unit)
{
    return unit.CurrentMission == MISSION_ENTER || unit.MissionQueue == MISSION_ENTER;
}

int32_t __cdecl NextCarrier(void* context, PH_LoadCarrierV1* out)
{
    auto& cursor = *static_cast<Cursor*>(context);
    FootClass* unit = cursor.head;
    if (cursor.carrier) unit = cursor.carrier->Member;
    for (; unit; unit = unit->Member) {
        if (!Active(*unit) || Entering(*unit)) continue;
        const auto* type = unit->Techno_Type_Class();
        if (!type || type->MaxPassengers<=0) continue;
        const auto* policy=unit->Fetch_RTTI()==RTTI_UNIT && type->BalloonHover ? Units::LiftTraits(type->Name()) : nullptr;
        cursor.lift=policy && (policy->flags&YR_LIFT_ENABLE);
        if (!cursor.lift && type->MaxPassengers<=unit->Cargo.How_Many()) continue;
        const int used=cursor.lift ? 0 : unit->Cargo.GetTotalSize();
        if (used>=type->MaxPassengers) continue;
        cursor.carrier = unit;
        cursor.carrierType = type;
        cursor.rider = nullptr;
        *out = {type->SizeLimit, type->MaxPassengers - used, unit->In_Air() ? 1 : 0};
        return 1;
    }
    return 0;
}

int32_t __cdecl NextRider(void* context, PH_LoadRiderV1* out)
{
    auto& cursor = *static_cast<Cursor*>(context);
    if (!cursor.carrier) return 0;
    FootClass* unit = cursor.head;
    if (cursor.rider) unit = cursor.rider->Member;
    for (; unit; unit = unit->Member) {
        if (unit == cursor.carrier || !Active(*unit)) continue;
        const auto* type = unit->Techno_Type_Class();
        if (!type || !cursor.carrierType->Passengers.Permits(type)) continue;
        if (cursor.lift && !Counters::HasRoom(*cursor.carrier,unit)) continue;
        cursor.rider = unit;
        *out = {type->Size, Entering(*unit) ? 1 : 0,
            (unit->Fetch_RTTI() == RTTI_AIRCRAFT || type->ConsideredAircraft) ? 1 : 0};
        return 1;
    }
    return 0;
}

void __cdecl Enter(void* context);
int32_t __cdecl RequestBoarding(void* context)
{
    const auto& cursor = *static_cast<Cursor*>(context);
    if (!cursor.rider) return YR_BOARD_DECLINED;
    // The native enter mission and the SDK share one boarding seat.
    // Never redirect another rider, nor send a second request for a held seat.
    if (cursor.carrier->Fetch_RTTI()==RTTI_UNIT) {
        const auto& carrier=*static_cast<const UnitClass*>(cursor.carrier);
        if (carrier.BoardingRider>=0)
            return carrier.BoardingRider==cursor.rider->Fetch_ID() ? YR_BOARD_PENDING : YR_BOARD_DECLINED;
        if (carrier.LiftRequest>=0) return YR_BOARD_DECLINED;
    }
    if (!cursor.bridge) {
        if (!cursor.lift || !cursor.carrier->In_Air()) return YR_BOARD_NATIVE;
        if (!cursor.carrier->House || !cursor.rider->House ||
            !cursor.carrier->House->Is_Ally(cursor.rider) || !cursor.rider->House->Is_Ally(cursor.carrier))
            return YR_BOARD_DECLINED;
        Enter(context);
        return Entering(*cursor.rider) ? YR_BOARD_PENDING : YR_BOARD_DECLINED;
    }
    const auto carrier = TechnoRefs::Make(*cursor.carrier);
    const auto rider = TechnoRefs::Make(*cursor.rider);
    if (!carrier.registration || !rider.registration) return YR_BOARD_DECLINED;
    return cursor.bridge->request(&carrier, &rider);
}

void __cdecl Enter(void* context)
{
    const auto& cursor = *static_cast<Cursor*>(context);
    auto* unit = cursor.rider;
    if (!unit || Entering(*unit)) return;
    unit->QueueMission(MISSION_ENTER, false);
    if (!Entering(*unit)) return;
    unit->Assign_Target(nullptr);
    unit->Assign_Destination(cursor.carrier, true);
}
}

bool Available() { return Service() != nullptr; }
bool BoardingAvailable() { return Boarding() != nullptr; }

bool Step(TeamClass& team)
{
    const auto* api = Service();
    if (!api) return false;
    Cursor cursor{team.Get_Member(), Boarding()};
    const PH_LoadOpsV1 ops{&cursor, NextCarrier, NextRider, RequestBoarding, Enter};
    return api->step(&ops) == 1;
}
}
