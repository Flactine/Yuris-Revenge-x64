// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_raid_orders.h"
#include "globals.h"
#include "_map.h"
#include "game/common_space.h"
#include "team.h"
#include "building.h"
#include "infantry.h"
#include "infatype.h"
#include <cstdint>

namespace GameExtensions::TeamRaidOrders {
namespace {
bool Eligible(const FootClass& unit, const TeamClass& team, bool capture)
{
    if (!unit.IsActive || !unit.IsDown || unit.IsInLimbo || unit.Strength <= 0 ||
        !unit.House || unit.House != team.House || unit.DestructionSettled ||
        unit.IsSinking || unit.IsInTransport || unit.Transporter || unit.Absorbed ||
        unit.TemporalTargetingMe || unit.IsBeingWarpedOut() || !unit.Techno_Type_Class() ||
        unit.CurrentMission == MISSION_DECONSTRUCTION || unit.MissionQueue == MISSION_DECONSTRUCTION)
        return false;
    if (!capture) return unit.Cargo.Is_Something_Attached();
    return unit.Fetch_RTTI() == RTTI_INFANTRY && static_cast<const InfantryClass&>(unit).Class->IsEngineer;
}

int64_t Distance2(Cell a, Cell b)
{
    const int64_t dx = a.X - b.X, dy = a.Y - b.Y;
    return dx*dx + dy*dy;
}

bool Requested(const FootClass& unit, MissionType mission)
{
    return (unit.MissionQueue == MISSION_NONE ? unit.CurrentMission : unit.MissionQueue) == mission;
}

bool Nearby(Cell tile, Cell center)
{
    return abs(tile.X-center.X) <= 3 && abs(tile.Y-center.Y) <= 3;
}

bool StagingCell(const CellClass* tile)
{
    // Native script 8 refuses to start unloading on a building, even in flight.
    return tile && !tile->Flag.Occupy.Building && !tile->Cell_Building();
}

struct Route {
    const TechnoTypeClass& type;
    int zone;
    bool airborne;

    explicit Route(FootClass& unit)
        : type(*unit.Techno_Type_Class()), zone(-1), airborne(unit.In_Air())
    {
        if (airborne || type.MZone == MZONE_NONE) return;
        zone = 0;
        const auto origin = unit.Get_Cell();
        if (unsigned(type.MZone)<MZONE_COUNT && Map.Zones[type.MZone] && Map.CellZones &&
            Map.CellZoneCount>0 && YR::Common::Space::Lookup(Map,origin))
            zone = Map.Get_Cell_Zone(&origin,type.MZone,unit.IsOnBridge);
    }

    bool CanUse(const CellClass* tile) const
    {
        if (!tile || !Map.In_Local_Radar(tile->CellID,false) || !StagingCell(tile)) return false;
        return airborne || (unsigned(type.Speed)<SPEED_COUNT &&
            tile->Is_Clear_To_Move(type.Speed,true,true,zone,type.MZone,-1,tile->IsUnderBridge));
    }
};

CellClass* Destination(FootClass& unit, Cell center)
{
    Route route(unit);
    if (route.zone<=0 && !route.airborne && route.type.MZone!=MZONE_NONE) return nullptr;
    // Keep a valid existing destination instead of restarting pathfinding.
    AbstractClass* nav = unit.NavCom;
    if (nav && nav->Fetch_RTTI() == RTTI_CELL) {
        auto* tile = static_cast<CellClass*>(nav);
        if (Nearby(tile->CellID,center) && route.CanUse(tile)) return tile;
    }
    const Cell from = unit.Get_Cell();
    const CellClass* best = nullptr;
    int64_t shortest = INT64_MAX;
    // Only on initial acquisition or invalidation, at most the original 7x7
    // neighborhood. Order matters for equidistant cells.
    for (int x=-3;x<=3;++x) {
        for (int y=-3;y<=3;++y) {
            if (!x && !y) continue;
            const Cell at(short(center.X+x),short(center.Y+y));
            const auto distance = Distance2(from,at);
            if (distance>=shortest) continue;
            const auto* tile = YR::Common::Space::Lookup(Map,at);
            if (route.CanUse(tile)) {
                best = tile;
                shortest = distance;
            }
        }
    }
    return const_cast<CellClass*>(best);
}
}

FootClass* Leader(TeamClass& team, bool capture)
{
    FootClass* best = nullptr;
    for (auto* unit=team.Get_Member(); unit; unit=unit->Member) {
        if (!Eligible(*unit,team,capture)) continue;
        if (!best || unit->Techno_Type_Class()->LeadershipRating > best->Techno_Type_Class()->LeadershipRating)
            best = unit;
    }
    return best;
}

bool Reachable(FootClass& leader, BuildingClass& site)
{
    const Route route(leader);
    if (route.airborne || route.type.MZone == MZONE_NONE) return true;
    if (route.zone<=0) return false;
    const Cell center = site.Get_Cell();
    const auto* tile = YR::Common::Space::Lookup(Map,center);
    return tile && route.zone == Map.Get_Cell_Zone(&center,route.type.MZone,tile->IsUnderBridge);
}

bool Approach(TeamClass& team, BuildingClass& site, int radius)
{
    const Cell center = site.Get_Cell();
    bool ready = true;
    for (auto* member=team.Get_Member(); member;) {
        auto& unit = *member;
        member = unit.Member;
        if (!Eligible(unit,team,false)) continue;
        const Cell current = unit.Get_Cell();
        if (Distance2(current,center)<=int64_t(radius)*radius &&
            StagingCell(YR::Common::Space::Lookup(Map,current))) continue;
        ready = false;
        if (Requested(unit,MISSION_UNLOAD)) continue;
        auto* end = Destination(unit,center);
        if (!end) continue;
        if (unit.NavCom!=end) unit.Assign_Destination(end,true);
        if (!Requested(unit,MISSION_MOVE)) unit.QueueMission(MISSION_MOVE,true);
    }
    return ready;
}

bool Capture(TeamClass& team, BuildingClass& site, int radius)
{
    const Cell center = site.Get_Cell();
    bool done = true;
    for (auto* member=team.Get_Member(); member;) {
        auto& unit = *member;
        member = unit.Member;
        if (!Eligible(unit,team,true) || Distance2(unit.Get_Cell(),center)>int64_t(radius)*radius) continue;
        done = false;
        if (unit.NavCom!=&site) unit.Assign_Destination(&site,true);
        // Native AI capture falls back to Hunt without a target.
        if (unit.TarCom!=&site) unit.Assign_Target(&site);
        if (!Requested(unit,MISSION_CAPTURE)) unit.QueueMission(MISSION_CAPTURE,true);
    }
    return done;
}

void Stop(TeamClass& team, BuildingClass* site, bool capture)
{
    if (!site) return;
    const Cell center = site->Get_Cell();
    for (auto* member=team.Get_Member(); member;) {
        auto& unit = *member;
        member = unit.Member;
        if (!Eligible(unit,team,capture)) continue;
        if (capture) {
            if (!Requested(unit,MISSION_CAPTURE) || (unit.TarCom!=site && unit.NavCom!=site)) continue;
            if (unit.TarCom==site) unit.Assign_Target(nullptr);
            if (unit.NavCom==site) unit.Assign_Destination(nullptr,false);
        } else {
            AbstractClass* nav = unit.NavCom;
            if (!Requested(unit,MISSION_MOVE) || !nav || nav->Fetch_RTTI()!=RTTI_CELL ||
                !Nearby(static_cast<CellClass*>(nav)->CellID,center)) continue;
            unit.Assign_Destination(nullptr,false);
        }
        if (!unit.NavCom && !unit.TarCom) unit.QueueMission(MISSION_GUARD,true);
    }
}
}
