// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_orders.h"
#include "yrpp_b2_followup_access.h"
#include "team_orders_api.h"
#include "service_lookup.h"
#include "team.h"
#include "foot.h"
#include "aircraft.h"
#include "airctype.h"
#include "building.h"
#include "fly.h"
#include "globals.h"
#include "rules.h"
#include "_rules.h"

namespace GameExtensions::TeamOrders {
namespace {
static_assert(sizeof(PhobosTeamOrdersV1) == 16 && sizeof(PH_OrderOpsV1) == 24 && sizeof(PH_OrderMemberV1) == 40);

const PhobosTeamOrdersV1* Service()
{
    const auto* api = Lookup<PhobosTeamOrdersV1>(PH_TEAM_ORDERS_SERVICE,1);
    return api && api->semantics == 1 && api->step ? api : nullptr;
}

bool Parked(AircraftClass& plane)
{
    BuildingClass* pad = plane.DockNowHeadingTo;
    if (!pad || !plane.ContainsLink(pad) || !pad->ContainsLink(&plane)
        || plane.Get_Height_AGL() != plane.Landing_Altitude()) return false;
    auto* fly = dynamic_cast<FlyLocomotionClass*>(plane.Locomotion.GetInterfacePtr());
    if (!fly || !fly->IsStationaryOnPad()) return false;
    const auto spot = pad->Docking_Coord(&plane);
    const auto pos = plane.Get_Coord();
    const int64_t x = int64_t(spot.X) - pos.X, y = int64_t(spot.Y) - pos.Y;
    return x >= -128 && x <= 128 && y >= -128 && y <= 128 && x*x + y*y <= 128*128;
}

bool Has(const FootClass& unit, MissionType mission)
{
    return unit.CurrentMission == mission || unit.MissionQueue == mission;
}

struct Cursor {
    TeamClass& team;
    int id;
    FootClass* next{};
    FootClass* current{};
    FootClass* leader{};
    bool following{};
    int followRadius{};
};

int32_t __cdecl Next(void* context, int32_t rewind, PH_OrderMemberV1* out)
{
    auto& c = *static_cast<Cursor*>(context);
    if (rewind) {
        c.next = c.team.Get_Member();
        c.following = c.leader != nullptr;
        if (c.following) c.followRadius=B2::Choose(YR_B2_FOLLOW_RADIUS,c.team.Fetch_ID(),
            c.leader->Fetch_ID(),Rule->CloseEnoughDistance,0,Rule->CloseEnoughDistance,0,INT_MAX);
    }
    while (c.next) {
        auto& unit = *c.next;
        c.next = unit.Member;
        if (!unit.IsActive || unit.IsInLimbo || unit.Strength <= 0 || unit.IsSinking ||
            unit.DestructionSettled || unit.IsInTransport || unit.Transporter || unit.Absorbed) continue;
        if (c.id == 10102 && !unit.IsDown) continue;
        c.current = &unit;
        *out = {};
        if (c.id == 10100) return 1;
        const auto* type = unit.Techno_Type_Class();
        if (!type) continue;
        out->ammo = unit.Ammo;
        out->capacity = type->MaxAmmo;
        out->self_reload = type->Reload != 0;
        out->aircraft = unit.Fetch_RTTI() == RTTI_AIRCRAFT;
        out->airport_bound = out->aircraft && static_cast<AircraftClass&>(unit).Class->IsAirportBound;
        out->leadership = type->LeadershipRating;
        out->initiated = unit.IsInitiated;
        if (c.following) {
            out->leader = &unit == c.leader;
            out->nearby = !out->leader && unit.Get_Coord().Distance_To(c.leader->Get_Coord()) <= c.followRadius;
            out->attacking = Has(unit,MISSION_ATTACK);
        }
        return 1;
    }
    c.current = nullptr;
    return 0;
}

void __cdecl Issue(void* context, int32_t order)
{
    auto& c = *static_cast<Cursor*>(context);
    if (!c.current) return;
    auto& unit = *c.current;
    switch (order) {
    case PH_ORDER_RETURN:
        if (unit.Fetch_RTTI() != RTTI_AIRCRAFT) break;
        if (unit.TarCom) unit.Assign_Target(nullptr);
        if (unit.SuspendedTarCom) unit.SuspendedTarCom = nullptr;
        if (!Has(unit,MISSION_ENTER) && unit.In_Air() && !Parked(static_cast<AircraftClass&>(unit)))
            unit.QueueMission(MISSION_ENTER,true);
        break;
    case PH_ORDER_AREA:
        if (!Has(unit,MISSION_GUARD_AREA)) unit.QueueMission(MISSION_GUARD_AREA,true);
        break;
    case PH_ORDER_SELECT:
        c.leader = &unit;
        break;
    case PH_ORDER_HOLD:
        if (unit.NavCom && unit.Locomotion && unit.Locomotion->Is_Moving_Now()) unit.Assign_Destination(nullptr,false);
        if (!Has(unit,MISSION_GUARD)) unit.QueueMission(MISSION_GUARD,false);
        break;
    case PH_ORDER_FOLLOW:
        if (c.leader && unit.NavCom != c.leader) {
            unit.Assign_Destination(c.leader,false);
            unit.QueueMission(MISSION_MOVE,false);
        }
        break;
    }
}
}

bool Available() { return Service() != nullptr; }

bool Step(TeamClass& team, int id, int argument, bool started)
{
    const auto* api = Service();
    if (!api) return false;
    Cursor cursor{team,id};
    const PH_OrderOpsV1 ops{&cursor,Next,Issue};
    int32_t delay = -1;
    const bool done = api->step(&ops,id,argument,started,int(team.TimeOut),&delay) == 1;
    if (started && delay >= 0) team.TimeOut = delay;
    return done;
}
}
