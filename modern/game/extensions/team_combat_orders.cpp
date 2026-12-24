// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "geometry.h"
#include "team_combat_orders.h"
#include "yrpp_b2_followup_access.h"
#include "yrpp_b2_access.h"
#include "globals.h"
#include "_map.h"
#include "game/common_space.h"
#include "team.h"
#include "aircraft.h"
#include "airctype.h"
#include "infantry.h"
#include "infatype.h"
#include "building.h"
#include "builtype.h"
#include "weapon.h"
#include "warhead.h"
#include "bullettype.h"
#include "rules.h"
#include "_rules.h"
#include <cstdint>

namespace GameExtensions::TeamCombatOrders {
namespace {
bool Has(const FootClass& member, MissionType mission)
{
    return member.CurrentMission == mission || member.MissionQueue == mission;
}

bool Requested(const FootClass& member, MissionType mission)
{
    return (member.MissionQueue != MISSION_NONE ? member.MissionQueue : member.CurrentMission) == mission;
}

bool Available(const FootClass& unit)
{
    return unit.IsActive && unit.IsDown && !unit.IsInLimbo && !unit.IsSinking && unit.Strength > 0 &&
        !unit.DestructionSettled && !unit.IsInTransport && !unit.Transporter && !unit.Absorbed &&
        !unit.TemporalTargetingMe && !unit.IsBeingWarpedOut() && !Has(unit, MISSION_DECONSTRUCTION);
}

bool AircraftBusy(const FootClass& unit)
{
    if (unit.Fetch_RTTI() != RTTI_AIRCRAFT) return false;
    const auto& type = *static_cast<const AircraftClass&>(unit).Class;
    if (type.MaxAmmo > 0 && unit.Ammo <= 0) return true;
    if (type.IsAirportBound && type.MaxAmmo > 0 && unit.Ammo < type.MaxAmmo && !unit.In_Air()) return true;
    return Has(unit, MISSION_ENTER) && unit.In_Air();
}

bool CanFire(FootClass& unit, TechnoClass* target, bool passenger)
{
    // A null target asks only whether the team has an armed member.
    if (!target) return unit.Get_Primary_Weapon() || unit.Get_Secondary_Weapon();
    const int index = unit.What_Weapon_Should_I_Use(target);
    if (index < 0) return false;
    const auto* slot = unit.Get_Class_Weapon_Data(index);
    const auto* weapon = slot ? slot->Weapon : nullptr;
    if (!weapon || !weapon->Bullet || !weapon->WarheadPtr ||
        (passenger && !weapon->FireInTransport) ||
        weapon->WarheadPtr->Versus(target->Techno_Type_Class()->Armor) == 0.0) return false;
    return target->In_Air() ? weapon->Bullet->IsAntiAircraft : weapon->Bullet->IsAntiGround;
}

bool Armed(FootClass& unit, TechnoClass* target)
{
    if (CanFire(unit,target,false)) return true;
    if (!unit.Techno_Type_Class()->OpenTopped) return false;
    // Only passengers of this particular open-topped carrier can contribute.
    for (auto* p = unit.Cargo.Attached_Object(); p; p = static_cast<FootClass*>(p->Next)) {
        if (p->IsActive && p->Strength > 0 && !p->DestructionSettled && p->Techno_Type_Class() &&
            CanFire(*p,target,true)) return true;
    }
    return false;
}

bool LandBlocked(const FootClass& unit, const TechnoClass& target)
{
    if (unit.Techno_Type_Class()->LandTargeting != 1 || target.In_Air()) return false;
    const auto* tile = YR::Common::Space::Lookup(Map,target.Get_Coord());
    return !tile || target.IsOnBridge || (tile->Land_Type() != LAND_WATER && tile->Land_Type() != LAND_BEACH);
}

MissionType MissionFor(FootClass& unit, TechnoClass& target)
{
    const auto* type = target.Techno_Type_Class();
    if (&unit == &target || !type || AircraftBusy(unit) || LandBlocked(unit,target)) return MISSION_NONE;
    if (target.Fetch_RTTI() == RTTI_BUILDING && unit.Fetch_RTTI() == RTTI_INFANTRY) {
        const auto& inf = *static_cast<InfantryClass&>(unit).Class;
        const auto& site = *static_cast<BuildingClass&>(target).Class;
        // Native infantry infiltrate Spyable buildings through MISSION_CAPTURE.
        // MISSION_ENTER would instead start the transport protocol.
        if ((inf.IsEngineer && site.IsCaptureable) || (inf.IsAgent && inf.IsCapture && site.Spyable))
            return MISSION_CAPTURE;
        if (!type->IsImmune && site.CanC4 && (inf.IsBomber || unit.Has_Ability(ABILITY_C4)))
            return MISSION_SABOTAGE;
    }
    return !type->IsImmune && Armed(unit,&target) ? MISSION_ATTACK : MISSION_NONE;
}

bool Nearby(const FootClass& member, Coord center, int64_t radius)
{
    const Coord pos = member.Get_Coord();
    const int64_t x = int64_t(pos.X) - center.X, y = int64_t(pos.Y) - center.Y;
    // Only horizontal displacement matters for aircraft and jumpjets.
    return radius >= int64_t(MAP_CELL_W + MAP_CELL_H) * CELL_LEPTON_W ||
        (radius >= 0 && x*x + y*y <= radius*radius);
}
}

FootClass* Leader(TeamClass& team, bool attack)
{
    FootClass* leader = nullptr;
    int rating = -1;
    bool ready = !attack;
    for (auto* member = team.Get_Member(); member; member = member->Member) {
        if (!Available(*member)) continue;
        const auto* type = member->Techno_Type_Class();
        if (!type) continue;
        const bool aircraft = member->Fetch_RTTI() == RTTI_AIRCRAFT;
        if (aircraft && static_cast<AircraftClass*>(member)->Class->IsAirportBound &&
            type->MaxAmmo > 0 && member->Ammo < type->MaxAmmo && !member->In_Air()) return nullptr;
        if (AircraftBusy(*member)) continue;
        if (!ready) {
            if (member->Fetch_RTTI() == RTTI_INFANTRY) {
                const auto& inf = *static_cast<InfantryClass*>(member)->Class;
                ready = inf.IsEngineer || (inf.IsAgent && inf.IsCapture) || inf.IsBomber || member->Has_Ability(ABILITY_C4);
            }
            if (!ready) ready = Armed(*member,nullptr);
        }
        if ((member->IsInitiated || aircraft) && type->LeadershipRating > rating) {
            leader = member;
            rating = type->LeadershipRating;
        }
    }
    return ready ? leader : nullptr;
}

bool CanAttack(FootClass& leader, TechnoClass& candidate)
{
    return MissionFor(leader,candidate) != MISSION_NONE;
}

bool CanMoveTo(FootClass& leader, TechnoClass& target)
{
    return !LandBlocked(leader,target) && YR::Common::Space::Lookup(Map,target.Get_Coord());
}

bool Attack(TeamClass& team, TechnoClass& target)
{
    bool engaged = false;
    for (auto* member = team.Get_Member(); member;) {
        auto& unit = *member;
        member = unit.Member;
        if (!Available(unit) || !unit.Techno_Type_Class()) continue;
        const auto order = MissionFor(unit,target);
        if (order == MISSION_NONE) continue;
        engaged = true;
        if (Has(unit,MISSION_UNLOAD)) continue;
        if (order != MISSION_ATTACK && unit.NavCom != &target) unit.Assign_Destination(&target,true);
        if (unit.TarCom != &target) unit.Assign_Target(&target);
        if (!Requested(unit,order)) unit.QueueMission(order,true);
    }
    return engaged;
}

bool Move(TeamClass& team, FootClass& leader, TechnoClass& target, int distanceCells, int mode)
{
    const int64_t native=distanceCells>0 ? int64_t(distanceCells)*CELL_LEPTON_W : Rule->CloseEnoughDistance;
    const int replacement=B2::Choose(YR_B2_MOVE_DISTANCE,team.Fetch_ID(),distanceCells,
        Rule->CloseEnoughDistance,mode,-1,0,INT_MAX);
    const int64_t distance=replacement<0 ? native : replacement;
    const Cell cell = target.Get_Cell();
    const Coord center(cell);
    if (const auto* p=B2::Team(); p && p->arrived) {
        // Only subscribers need the whole team's arrival counts before any
        // order. A cached count would go stale on motion or eligibility changes.
        int eligible=0,nearby=0;
        for (auto* unit=team.Get_Member();unit;unit=unit->Member) {
            if (!Available(*unit) || !unit->Techno_Type_Class() || AircraftBusy(*unit) || LandBlocked(*unit,target)) continue;
            ++eligible;
            nearby+=Nearby(*unit,center,distance);
        }
        const bool leading=Nearby(leader,center,distance);
        int32_t done=-1;
        const bool controlled=p->arrived(mode,leading,nearby,eligible,&done)==1 && unsigned(done)<=1;
        if (controlled ? done!=0 : mode==0 ? leading : mode==1 ? nearby>0 : nearby==eligible) return true;
        // A rejected plan has already evaluated the original completion rule.
        mode=0;
    } else if (mode == 0 && Nearby(leader,center,distance)) return true;
    // Any member can finish mode 1. Check arrival before issuing orders so
    // the result cannot depend on where that member sits in the team chain.
    if (mode == 1) {
        for (auto* unit = team.Get_Member(); unit; unit = unit->Member) {
            if (Nearby(*unit,center,distance) && Available(*unit) && unit->Techno_Type_Class() &&
                !AircraftBusy(*unit) && !LandBlocked(*unit,target)) return true;
        }
    }
    // Navigate to a cell: sending the object itself would authorize docking or
    // boarding an allied target. The native locomotor handles occupied cells.
    auto* dest = const_cast<CellClass*>(YR::Common::Space::Lookup(Map,cell));
    bool arrived = mode == 2;
    for (auto* member = team.Get_Member(); member;) {
        auto& unit = *member;
        member = unit.Member;
        if (!Available(unit) || !unit.Techno_Type_Class() || AircraftBusy(unit) || LandBlocked(unit,target)) continue;
        if (mode != 1 && Nearby(unit,center,distance)) continue;
        arrived = false;
        if (!dest || Has(unit,MISSION_UNLOAD)) continue;
        const bool moving = Requested(unit,MISSION_MOVE);
        if (moving && unit.NavCom && (unit.NavCom == dest || unit.Fetch_RTTI() == RTTI_AIRCRAFT)) continue;
        if (unit.TarCom) unit.Assign_Target(nullptr);
        if (!moving) unit.QueueMission(MISSION_MOVE,true);
        if (unit.NavCom != dest) unit.Assign_Destination(dest,true);
    }
    return arrived;
}

void Stop(TeamClass& team, TechnoClass* oldTarget)
{
    if (!oldTarget) return;
    const auto* tile = YR::Common::Space::Lookup(Map,oldTarget->Get_Cell());
    for (auto* member = team.Get_Member(); member;) {
        auto& unit = *member;
        member = unit.Member;
        if (!Available(unit)) continue;
        if (unit.SuspendedTarCom == oldTarget) unit.SuspendedTarCom = nullptr;
        const bool attacking = unit.TarCom == oldTarget;
        const bool moving = unit.NavCom == oldTarget || (tile && unit.NavCom == tile && Has(unit,MISSION_MOVE));
        if (!attacking && !moving) continue;
        if (attacking) unit.Assign_Target(nullptr);
        if (Has(unit,MISSION_ENTER) || Has(unit,MISSION_UNLOAD)) continue;
        if (moving) unit.Assign_Destination(nullptr,false);
        if (!unit.TarCom && !unit.NavCom && !Requested(unit,MISSION_GUARD)) unit.QueueMission(MISSION_GUARD,true);
    }
}
}
