// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
// Native bindings for team.cpp, after the two native participation predicates.
#pragma once
#include "game/ecs/team_coordination.h"

namespace YR::ECS {
bool TeamArrival::HoldForNext(const FootClass& unit, const AbstractClass* goal, ScriptClass& script) {
    // Tunnels and airborne aircraft may pass through a waypoint en route
    // to another MOVE, but must surface or reach the cell for other orders.
    return (unit.HeightAGL < 0 || (unit.RTTI == RTTI_AIRCRAFT && unit.Height > 0 &&
        &Map[unit.Center_Coord()] != goal)) && script.Get_Next_Mission().Mission != TMISSION_MOVE;
}

bool TeamArrival::Navigating(const FootClass& unit, int distance, int radius) {
    if (!unit.NavCom) return false;
    if (unit.RTTI == RTTI_AIRCRAFT && unit.NavCom == unit.Get_Cell_Ptr()) return false;
    return !((unit.AbstractFlags & 1) && unit.TClass->BalloonHover && distance < radius);
}

namespace Formation {
// Both exit paths run the map's LEAVES_MAP triggers before deleting the
// empty team. Action 5 can already have destroyed it (and other teams of
// this type). A persistent tag can also fire without detaching itself.
template<bool Reverse>
static bool AnnounceDeparture(const TeamClass& team) {
    const TeamTurn departure(team);
    return TagPass::RunWhile<Reverse>(LogicTags,[&](TagClass& tag) {
        tag.Spring(TEVENT_LEAVES_MAP);
        return departure.Stable();
    });
}

static int Stray(const TeamClass& team) {
    const auto action = team.Script ? team.Script->Get_Current_Mission().Mission : TMISSION_NONE;
    return int(action) == 0x36 || int(action) == 0x35 ? Rule->RelaxedStray : Rule->StrayDistance;
}

enum class CenterUse { None, StandingGuard, Escort };

// Collect the center and (only for a continuing GUARD) prove that the
// regroup pass would issue no commands. The proof lasts until dispatch in
// this call. A moving center, a new recruit, a policy hook or a changed
// member falls back to the ordinary ordered coordination.
template<bool Guard>
static bool Center(const TeamClass& team, AbstractClass*& center, AbstractClass*& nearest,
                   const TeamTurn* turn = nullptr) {
    const auto* previous = team.Zone;
    bool settled = Guard;
    int x = 0, y = 0, count = 0, distance = 0;
    FootClass* closest = nullptr;
    for (FootClass* unit = team.Member; unit; unit = unit->Member) {
        if (!_Is_It_Breathing(unit)) continue;
        if constexpr (Guard) {
            if (settled && (!unit->IsInitiated ||
                (!TeamGuard::Standing(*unit) && unit->Mission != MISSION_GUARD_AREA) ||
                unit->Distance(previous) > Rule->StrayDistance)) settled = false;
        }
        if ((!unit->IsInitiated && unit->RTTI != RTTI_AIRCRAFT) || !unit->IsInPlayfield) continue;
        const int weight = team.Class->IsGuardSlower && unit->Is_Considered_Slow() ? 2 : 1;
        x += unit->PositionCoord.X * weight;
        y += unit->PositionCoord.Y * weight;
        count += weight;
        if (unit->TClass->MaxPassengers > 0 && unit->TClass->Naval) continue;
        const int d = unit->Relative_Distance(team.Target);
        if (!distance || d < distance) {
            closest = unit;
            distance = d;
        }
    }
    center = nullptr;
    if (count) {
        auto* cell = &Map[Coord(x / count, y / count)];
        if (!closest) closest = team.Member;
        const CallbackRegistration member(*closest,TargetTracker);
        const auto access = closest->Can_Enter_Cell(cell);
        if (!member.Current(TargetTracker)) {
            if (turn) turn->Interrupt();
            nearest = nullptr;
            return false;
        }
        if (access == MOVE_OK) center = cell;
        else center = closest;
    }
    nearest = closest;
    return settled && center == previous;
}

// The ordinary center walk and the escort search are mutually exclusive.
// A new script row, recruitment or a dynamic script policy may invalidate a
// result before dispatch. Do not persist any sampled position into a cache.
static bool UpdateCenter(TeamClass& team, const TeamTurn& turn, CenterUse& use) {
    const auto action = team.Script->Get_Current_Mission().Mission;
    const bool stable = turn.Stable();
    const bool reuse = stable && team.IsMoving && !team.IsReforming && !team.IsUnderStrength &&
        !team.IsNextMission && !team.TargetNotAssigned && !team.Flow.period &&
        (team.IsFullStrength || !team.Class->IsReinforcable);
    if (action == TMISSION_HOUND_DOG) {
        team.Update_Center();
        if (reuse) use = CenterUse::Escort;
    } else {
        AbstractClass *center, *nearest;
        if (reuse && action == TMISSION_GUARD && (!team.Zone || Is_Target_Cell(team.Zone))) {
            if (Center<true>(team,center,nearest,&turn)) use = CenterUse::StandingGuard;
        } else Center<false>(team,center,nearest,&turn);
        if (!turn.Continuing() || (stable && !turn.Stable())) return false;
        team.Zone = center;
        team.ClosestMember = nearest;
    }
    return turn.Continuing();
}

// The plan, extension fallback and distance comparisons retain their
// original order. A plan rejection is distinct from an absent plan.
static bool Rally(TeamClass& team, FootClass& unit, AbstractClass& goal, int distance,
                  int radius, bool moving, const TeamOrders& orders, bool& close) {
    const auto* pipeline = GameExtensions::Pipeline::Get();
    if (!pipeline && !GameExtensions::Battle::Enabled(YR_B_ECONOMY)) return true;
    const TeamOrders::Member action(orders,unit,&goal);
    const int mode = moving ? 1 : 0;
    const YR_PlanItemV1 item{mode,team.Fetch_ID(),unit.Fetch_ID(),distance,radius,0,nullptr};
    const int answer = GameExtensions::Pipeline::Ask(pipeline,
        YR_PLAN_RALLY,&item,1,0,2,-1);
    if (!action.Current()) return false;
    if (answer == 1) close = true;
    else {
        bool consult = answer == 2;
        if (answer < 0 && GameExtensions::Battle::Enabled(YR_B_ECONOMY)) {
            consult = GameExtensions::B2::Choose(YR_B2_STRAY_RANGE,team.Fetch_ID(),distance,radius,mode,
                distance <= 12*CELL_LEPTON_W && radius <= 12*CELL_LEPTON_W);
            if (!action.Current()) return false;
        }
        if (consult) {
            const Cell cell = goal.Center_Coord().As_Cell();
            close = GameExtensions::Battle::Rally::Close(team.House,&unit,team.Fetch_ID(),cell.X,cell.Y,radius,moving);
            if (!action.Current()) return false;
        }
    }
    return true;
}

enum class Join { Ready, EnRoute, Interrupted };

static Join Conscript(TeamClass& team, FootClass& unit, int radius, const TeamOrders& orders) {
    if (unit.IsInitiated || !_Is_It_Breathing(&unit)) return Join::Ready;
    auto* goal = team.Zone;
    const int distance = unit.Distance(goal);
    bool close = distance <= radius;
    if (!close && goal && radius > 0) {
        if (!Rally(team,unit,*goal,distance,radius,false,orders,close)) return Join::Interrupted;
    }
    if (close) {
        unit.IsInitiated = true;
        return Join::Ready;
    }
    if (!unit.NavCom && goal) {
        const TeamOrders::Member action(orders,unit,goal);
        if (!action.Queue(MISSION_MOVE)) return Join::Interrupted;
        unit.Assign_Target(nullptr);
        if (!action.Current()) return Join::Interrupted;
        unit.Assign_Destination(goal);
        if (!action.Current()) return Join::Interrupted;
    }
    return Join::EnRoute;
}

// Other native scripts also conscript members. A normal member on its
// way to the formation can still participate (notably aircraft). Only
// interrupted orders must stop the caller before it reads the member again.
static Join Conscript(TeamClass& team, FootClass& unit) {
    if (unit.IsInitiated || !_Is_It_Breathing(&unit)) return Join::Ready;
    const TeamOrders orders(team);
    return Conscript(team,unit,Stray(team),orders);
}

static bool Regroup(TeamClass& team) {
    const TeamOrders orders(team);
    const int radius = Stray(team);
    GameExtensions::TeamDecisions::Area area;
    bool ready = true;
    auto* goal = team.Zone;
    for (FootClass* unit = team.Member; unit; unit = unit->Member) {
        if (!unit->IsInitiated && Conscript(team,*unit,radius,orders) == Join::Interrupted) return false;
        if (!_Is_It_Playing(unit)) continue;
        bool close = unit->Distance(goal) <= radius;
        if (!close && goal && GameExtensions::TeamDecisions::Settings().extended_stray && goal->Fetch_RTTI() == RTTI_CELL) {
            const TeamOrders::Member action(orders,*unit,goal);
            close = GameExtensions::TeamDecisions::Close(*unit,static_cast<CellClass*>(goal),radius,false,area);
            if (!action.Current()) return false;
        }
        if (!close) {
            if (unit->NavCom || (unit->Mission == MISSION_GUARD_AREA && unit->TarCom)) continue;
            ready = false;
            if (!goal) continue;
            const TeamOrders::Member action(orders,*unit,goal);
            if (!action.Queue(MISSION_MOVE)) return false;
            const Cell dest = unit->Adjust_Dest(goal->Center_Coord().As_Cell());
            if (!action.Current()) return false;
            unit->Assign_Destination(&Map[dest]);
            if (!action.Current()) return false;
        } else if (!TeamGuard::Standing(*unit) && unit->Mission != MISSION_GUARD_AREA) {
            const TeamOrders::Member action(orders,*unit,goal);
            if (!action.Queue(MISSION_GUARD)) return false;
            unit->Assign_Destination(nullptr);
            if (!action.Current()) return false;
        }
    }
    if (ready) team.IsRegrouping = false;
    return ready;
}

static bool Lagging(TeamClass& team, const TeamOrders& orders, int radius) {
    if (!team.IsLagging) return false;
    auto* leader = team.ClosestMember;
    // A transport can temporarily have no on-map cohort. Leave the lag
    // check armed until a leader is available again.
    if (!leader) return true;
    bool lag = false;
    for (FootClass* unit = team.Member; unit; unit = unit->Member) {
        if (!_Is_It_Playing(unit)) continue;
        int stray = unit->RTTI == RTTI_AIRCRAFT ? TeamArrival::Scale(radius,3) : radius;
        if (team.Class->IsGuardSlower && !unit->Is_Considered_Slow()) stray /= 3;
        if (_Coord_Distance(unit->Center_Coord(),leader->Center_Coord()) > stray) {
            lag = true;
            if (unit->NavCom) continue;
            const TeamOrders::Member action(orders,*unit,leader);
            if (!action.Queue(MISSION_MOVE)) return true;
            unit->Assign_Destination(leader);
            if (!action.Current()) return true;
        } else if (unit->Mission != MISSION_GUARD) {
            const TeamOrders::Member action(orders,*unit,leader);
            if (!action.Queue(MISSION_GUARD)) return true;
            unit->Assign_Destination(nullptr);
            if (!action.Current()) return true;
        }
    }
    team.IsLagging = lag;
    return lag;
}

static bool Redirect(const FootClass& unit, const AbstractClass* goal) {
    return unit.NavCom != goal && (unit.TClass->BalloonHover ||
        (unit.RTTI == RTTI_AIRCRAFT && unit.NavCom == unit.Get_Cell_Ptr()));
}

static bool Travel(FootClass& unit, AbstractClass* goal, bool clearTarget, const TeamOrders& orders) {
    if (!clearTarget && unit.Mission == MISSION_MOVE && unit.NavCom && !Redirect(unit,goal)) return true;
    const TeamOrders::Member action(orders,unit,goal);
    if (clearTarget) {
        unit.Assign_Target(nullptr);
        if (!action.Current()) return false;
    }
    if (unit.Mission != MISSION_MOVE && !action.StartMove()) return false;
    if (!unit.NavCom) {
        unit.Assign_Destination(goal);
        if (!action.Current()) return false;
    }
    if (Redirect(unit,goal)) {
        unit.Assign_Destination(goal);
        if (!action.Current()) return false;
    }
    return true;
}

static void Move(TeamClass& team) {
    if (!team.Member) return;
    if (!team.Target) team.Target = team.MissionTarget;
    auto* goal = team.Target;
    if (!goal || !team.Script) return;
    const TeamOrders orders(team);
    const int radius = Stray(team);
    if (Lagging(team,orders,radius)) return;
    GameExtensions::TeamDecisions::Area area;
    TeamArrival result;
    for (FootClass* unit = team.Member; unit; unit = unit->Member) {
        if (!unit->IsInitiated) {
            const auto joined = Conscript(team,*unit,radius,orders);
            if (joined == Join::Interrupted) return;
            if (joined == Join::EnRoute) result.waiting = true;
        }
        if (TeamArrival::Unloading(*unit)) {
            result.waiting = true;
            continue;
        }
        if (!_Is_It_Playing(unit)) continue;
        result.found = true;
        // Hovering ground units use planar distance without increasing
        // horizontal reach. Aircraft retain their own map-cell admission.
        const bool airborne = unit->In_Air();
        const int stray = airborne ? TeamArrival::Scale(radius,2) : radius;
        int distance = airborne && unit->RTTI != RTTI_AIRCRAFT
            ? TeamArrival::Scale(unit->Planar_Distance(goal),2) : unit->Distance(goal);
        if (distance > stray && goal->Fetch_RTTI() == RTTI_CELL) {
            bool close = false;
            if (GameExtensions::TeamDecisions::Settings().extended_stray) {
                const TeamOrders::Member action(orders,*unit,goal);
                close = GameExtensions::TeamDecisions::Close(*unit,static_cast<CellClass*>(goal),stray,true,area);
                if (!action.Current()) return;
            }
            if (!close && stray > 0 && !Rally(team,*unit,*goal,distance,stray,true,orders,close)) return;
            if (close) distance = stray;
        }
        if (distance > stray || TeamArrival::HoldForNext(*unit,goal,*team.Script)) {
            const bool attacking = team.Class->IsAggressive && unit->TarCom;
            if (attacking && !unit->unknown_bool_68E) continue;
            if (!Travel(*unit,goal,attacking,orders)) return;
            result.waiting = true;
        } else if (unit->Mission == MISSION_MOVE && !unit->TarCom &&
            (!unit->NavCom || (unit->Distance(unit->NavCom) <= Rule->CloseEnoughDistance &&
                unit->Locomotion && !unit->Locomotion->Is_Moving()))) {
            const TeamOrders::Member action(orders,*unit,goal);
            unit->Assign_Destination(nullptr);
            if (!action.Current()) return;
            unit->Enter_Idle_Mode();
            if (!action.Current()) return;
        }
        if (TeamArrival::Navigating(*unit,distance,stray)) result.waiting = true;
    }
    if (result.Complete() && team.IsMoving) team.IsNextMission = true;
}

static void Escort(TeamClass& team) {
    const TeamTurn turn(team);
    team.Target = team.Zone;
    Move(team);
    if (!turn.Continuing()) return;
    auto* follow = Dynamic_Cast<TechnoClass*>(team.Zone);
    if (!follow) return;
    const TeamOrders orders(team);
    for (FootClass* unit = team.Member; unit; unit = unit->Member) {
        if (!_Is_It_Playing(unit)) continue;
        if (unit->TarCom && unit->TarCom != follow->TarCom) {
            const TeamOrders::Member action(orders,*unit,follow);
            unit->Assign_Target(nullptr);
            if (!action.Current()) return;
        }
        if (follow->TarCom && unit->Locomotion && !unit->Locomotion->Is_Moving() &&
            unit->Is_Weapon_Equipped() && unit->Mission == MISSION_GUARD) {
            const TeamOrders::Member action(orders,*unit,follow);
            if (!action.Queue(MISSION_ATTACK)) return;
            unit->Assign_Target(follow->TarCom);
            if (!action.Current()) return;
        }
    }
}

static void IndividualOrder(TeamClass& team, MissionType requested) {
    const TeamOrders orders(team);
    const int radius = Stray(team);
    for (FootClass* unit = team.Member; unit; unit = unit->Member) {
        if (!unit->IsInitiated && Conscript(team,*unit,radius,orders) == Join::Interrupted) return;
        if (!_Is_It_Playing(unit) || unit->TarCom || unit->NavCom) continue;
        auto* zone = team.Zone;
        if (zone && requested != MISSION_GUARD_AREA &&
            unit->Distance(zone) > TeamArrival::Scale(radius,2)) {
            const TeamOrders::Member action(orders,*unit,zone);
            // First ask for the formation's center, then its adjusted slot.
            // Both immediate operations have native locomotor side effects.
            if (!action.Queue(MISSION_MOVE)) return;
            unit->Assign_Destination(zone,true);
            if (!action.Current()) return;
            if (!action.Queue(MISSION_MOVE)) return;
            const Cell cell = unit->Adjust_Dest(zone->Center_Coord().As_Cell());
            if (!action.Current()) return;
            unit->Assign_Destination(&Map[cell],true);
            if (!action.Current()) return;
            continue;
        }
        const auto current = unit->Get_Mission();
        if (current == requested || (requested == MISSION_GUARD && current == MISSION_UNLOAD)) continue;
        const TeamOrders::Member action(orders,*unit,zone);
        unit->ArchiveTarget = nullptr;
        if (!action.Queue(requested)) return;
        unit->Assign_Target(nullptr);
        if (!action.Current()) return;
        unit->Assign_Destination(nullptr,true);
        if (!action.Current()) return;
    }
}

static bool SetTarget(TeamClass& team, AbstractClass* goal) {
    auto* previous = team.MissionTarget;
    if (previous && previous != goal) {
        const TeamOrders orders(team);
        for (FootClass* unit = team.Member; unit; unit = unit->Member) {
            const bool tar = unit->TarCom == previous;
            const bool nav = unit->NavCom == previous;
            if (!tar && !nav) continue;
            const TeamOrders::Member action(orders,*unit,goal);
            if (!action.Queue(MISSION_GUARD)) return false;
            if (nav && unit->NavCom == previous) {
                unit->Assign_Destination(nullptr);
                if (!action.Current()) return false;
            }
            if (tar && unit->TarCom == previous) {
                unit->Assign_Target(nullptr);
                if (!action.Current()) return false;
            }
        }
    }
    if (team.Target == previous || !team.Target) team.Target = goal;
    team.MissionTarget = goal;
    if (Is_Target_Cell(goal)) {
        team.IsLeaveMap = !Map.In_Local_Radar(static_cast<CellClass*>(goal));
        if (team.IsLeaveMap) {
            const TeamOrders orders(team);
            for (FootClass* unit = team.Member; unit; unit = unit->Member) {
                const TeamOrders::Member action(orders,*unit,goal);
                unit->Assign_Destination(nullptr);
                if (!action.Current()) return false;
            }
        }
    }
    return true;
}

// Target cleanup is the last part of entering a row. If a member leaves
// during cleanup, retry this entrance once the new roster is available.
// Do not rewind a script, target or cursor installed by a nested command.
static bool ClearForRow(TeamClass& team, const TeamTurn& turn, bool starting) {
    if (!team.MissionTarget) {
        team.Target = nullptr;
        return true;
    }
    auto* const script = team.Script;
    auto* const target = team.Target;
    auto* const original = team.MissionTarget;
    const int id = script->ID, line = script->Current_Line();
    if (SetTarget(team,nullptr)) {
        team.Target = nullptr;
        return true;
    }
    if (turn.Live() && team.Script == script && script->ID == id && script->Current_Line() == line &&
        team.Target == target && team.MissionTarget == original && !team.IsNextMission && !team.Suspended) {
        if (starting) {
            script->Set_Line(line - 1);
            team.IsNextMission = true;
        } else team.TargetNotAssigned = true;
    }
    return false;
}
}
}
