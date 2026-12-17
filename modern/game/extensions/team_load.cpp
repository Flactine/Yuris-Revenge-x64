// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_load.h"
#include "team_load_api.h"
#include "service_lookup.h"
#include "techno_ref.h"
#include "team.h"
#include "foot.h"
#include "techtype.h"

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
        if (!type || type->MaxPassengers <= unit->Cargo.How_Many()) continue;
        const int used = unit->Cargo.GetTotalSize();
        if (used >= type->MaxPassengers) continue;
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
        cursor.rider = unit;
        *out = {type->Size, Entering(*unit) ? 1 : 0,
            (unit->Fetch_RTTI() == RTTI_AIRCRAFT || type->ConsideredAircraft) ? 1 : 0};
        return 1;
    }
    return 0;
}

int32_t __cdecl RequestBoarding(void* context)
{
    const auto& cursor = *static_cast<Cursor*>(context);
    if (!cursor.rider) return YR_BOARD_DECLINED;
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
    const PH_LoadOpsV1 ops{&cursor, NextCarrier, NextRider, cursor.bridge ? RequestBoarding : nullptr, Enter};
    return api->step(&ops) == 1;
}
}
