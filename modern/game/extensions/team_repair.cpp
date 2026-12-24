// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_repair.h"
#include "yrpp_b2_followup_access.h"
#include "team_repair_api.h"
#include "service_lookup.h"
#include "globals.h"
#include "_map.h"
#include "game/common_space.h"
#include "team.h"
#include "infantry.h"
#include "infatype.h"
#include "building.h"
#include "builtype.h"
#include "house.h"
#include "houstype.h"
#include "side.h"
#include "scenario.h"
#include <cstring>

namespace GameExtensions::TeamRepair {
namespace {
static_assert(sizeof(PhobosTeamRepairV1) == 16 && sizeof(PH_RepairSiteV1) == 32);

const PhobosTeamRepairV1* Service()
{
    const auto* api = Lookup<PhobosTeamRepairV1>(PH_TEAM_REPAIR_SERVICE, 1);
    return api && api->semantics == 1 && api->should_repair ? api : nullptr;
}

bool Civilian(const HouseClass& owner)
{
    // Mix uses the first house of the Civilian side. The native infantry
    // entry path also requires a passive owner for non-allied renovation.
    if (!owner.Class || !owner.Class->IsMultiplayPassive) return false;
    const int side = owner.Class->Side;
    if (side < 0 || side >= Sides.Count() || !Sides[side] || _stricmp(Sides[side]->Name(), "Civilian")) return false;
    for (int i = 0; i < Houses.Count(); ++i) {
        const auto* house = Houses[i];
        if (house && house->Class && house->Class->Side == side) return house == &owner;
    }
    return false;
}

PH_RepairSiteV1 Inspect(const BuildingClass* site)
{
    PH_RepairSiteV1 out{};
    if (!site || !site->Class || !site->House || !site->IsActive || site->IsInLimbo ||
        site->DestructionSettled || site->Strength <= 0) return out;
    const auto& type = *site->Class;
    out.repairable = AresDefence::Repairable(type);
    out.warping = site->IsBeingWarpedOut();
    out.selling = site->CurrentMission == MISSION_DECONSTRUCTION || site->MissionQueue == MISSION_DECONSTRUCTION;
    if (!out.repairable || out.warping || out.selling) return out;
    out.bridge_hut = type.IsBridgeRepairHut;
    if (out.bridge_hut) {
        out.broken_bridge = Map.Can_Repair_Bridge(site->Get_Coord().As_Cell());
    } else {
        out.damaged = site->Strength < type.MaxStrength;
        out.restorable_rubble = type.Fort.Intact.Enabled();
        out.civilian_garrison = type.CanBeOccupied && type.Level == -1 && Civilian(*site->House);
    }
    return out;
}
}

bool Available() { return Service() != nullptr; }

bool Step(TeamClass& team, int waypoint)
{
    const auto* api = Service();
    if (!api) return false;
    if (!Scen || !Scen->Is_Valid_Waypoint(waypoint)) return true;
    const auto* tile = YR::Common::Space::Lookup(Map,Scen->Get_Waypoint_Cell(waypoint));
    if (!tile) return true;

    bool inspected = false, pending = false;
    BuildingClass* target = nullptr;
    PH_RepairSiteV1 site{};
    // Only this team's engineers receive orders. Resolve the site once, on
    // the first live engineer, including the potentially costly bridge test.
    for (auto* unit = team.Get_Member(); unit;) {
        auto* current = unit;
        unit = current->Member;
        if (current->Fetch_RTTI() != RTTI_INFANTRY) continue;
        auto& engineer = *static_cast<InfantryClass*>(current);
        if (!engineer.Class || !engineer.Class->IsEngineer || !engineer.House || !engineer.IsActive ||
            !engineer.IsDown || engineer.IsInLimbo || engineer.Strength <= 0 || engineer.DestructionSettled ||
            engineer.IsInTransport || engineer.Transporter || engineer.Absorbed || engineer.IsSinking ||
            engineer.CurrentMission == MISSION_DECONSTRUCTION) continue;
        if (!inspected) {
            inspected = true;
            target = tile->Cell_Building();
            site = Inspect(target);
        }
        const bool capturing = engineer.CurrentMission == MISSION_CAPTURE || engineer.MissionQueue == MISSION_CAPTURE;
        if (!target || !target->House || !api->should_repair(&site, engineer.House->Is_Ally(target->House))) {
            if (capturing) engineer.Guard();
            continue;
        }
        if (!B2::Choose(YR_B2_REPAIR_MEMBER,team.Fetch_ID(),engineer.Fetch_ID(),target->Fetch_ID(),pending,1)) {
            if (capturing && engineer.TarCom==target) engineer.Guard();
            continue;
        }
        pending = true;
        if (engineer.NavCom != target) engineer.Assign_Destination(target, true);
        // FootClass::Do_MISSION_CAPTURE switches AI engineers to Hunt when
        // only NavCom is present. Keep both references on the same site.
        if (engineer.TarCom != target) engineer.Assign_Target(target);
        if (capturing) continue;
        engineer.QueueMission(MISSION_CAPTURE, false);
        if (engineer.MissionQueue == MISSION_CAPTURE) engineer.Commence();
    }
    return !pending;
}
}
