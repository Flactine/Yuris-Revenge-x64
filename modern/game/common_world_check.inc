// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/engine_conversion.h"
#include "game/common_space.h"
#include "game/common_coverage.h"
#include "game/common_orders.h"
#include "game/engine_relations.h"
#include "taskforc.h"

namespace CommonWorldChecks {
using namespace YR::Common;
// The production fixture has no tactical map or locomotor. Preserve native
// mission dispatch, suspension, detach, tracking, cargo and team operations.
struct Actor final : UnitClass {
    void Assign_Target(AbstractClass* target) override { TarCom = target; }
    void Assign_Destination(AbstractClass* target, bool) override { NavCom = target; }
    bool Ready_To_Next_Mission() const override { return true; }
    bool Limbo() override { return false; } // Already in limbo for cargo tests.
    int Risk() const override { return 0; }
    ~Actor() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
};

static void Tiles(Actor& actor, BuildingClass& site) {
    CellClass tile;
    const int length = Map.Array.Length();
    const auto rect = Map.PlayRect;
    const int index = MAP_CELL_H + 1;
    if (length <= index) Map.Array.Resize(index + 1);
    auto* saved = length > index ? Map.Array[index] : nullptr;
    Map.Array[index] = &tile;
    Map.PlayRect.Width = Map.PlayRect.Height = 1;
    const Cell edge(1,1);
    const Coord at(edge);
    Check(Space::Lookup(Map, at) == &tile && Map.Is_Valid(edge) &&
        !Space::Lookup(Map, Coord(-1, at.Y, 0)) && !Space::Lookup(Map, Cell(-1,1)) &&
        !Space::Lookup(Map, Cell(MAP_CELL_W,0)) && !Space::Lookup(Map, Cell(0,MAP_CELL_H)) &&
        !Space::Lookup(Map, Coord(MAP_CELL_W * CELL_LEPTON_W, 0, 0)),
        "world rejects negative and wrapped coordinates before indexing");
    tile.CellID = edge;
    tile.IsUnderBridge = false;
    Check(Space::Landing(Map, at, SPEED_WINGED, false) == &tile &&
        !Space::Landing(Map, at, SPEED_COUNT, false) && !Space::Landing(Map, at, SPEED_WINGED, true), "edge landing requires requested deck");
    tile.IsUnderBridge = true;
    tile.OccupierPtr = &site;
    tile.BridgeOccupierPtr = &actor;
    Check(Space::Landing(Map, at, SPEED_WINGED, true) == &tile && Coverage::First(tile) == &site &&
        Coverage::First(tile, true) == &actor, "deck and ground use separate chains");
    Check(Map.Close_Object(at) == &site, "native close lookup sees the ground foundation below a deck");
    tile.Flag.Composite = 1;
    tile.BridgeFlag.Composite = 1;
    Check(!Space::Landing(Map, at, SPEED_TRACK, false) && !Space::Landing(Map, at, SPEED_TRACK, true),
        "occupied ground and deck reject tracked movement");
    tile.OccupierPtr = tile.BridgeOccupierPtr = nullptr;
    Map.PlayRect = rect;
    Map.Array[index] = saved;
    if (length <= index) Map.Array.Resize(length);

    Coverage::Closest pick;
    pick.Consider(site, 150);
    pick.Consider(site, 80);
    pick.Consider(actor, 80);
    pick.Consider(actor, -1);
    Check(pick.object == &site && pick.leptons == 80, "one building result, closest footprint, stable ties");
    tile.IsMapped = tile.IsVisible = true;
    tile.ShroudCounter = 1;
    tile.IsToShroud = true;
    tile.ReduceShroudCounter();
    Check(Coverage::Revealed(tile) && !tile.IsToShroud && tile.ShroudCounter < 0,
        "restoring sight cancels pending shroud");
    tile.Sensed_By(HOUSE_FIRST);
    tile.Sensed_By(HOUSE_FIRST);
    tile.Unsensed_By(HOUSE_FIRST);
    Check(Coverage::Sensed(tile, HOUSE_FIRST) && !Coverage::Sensed(tile, HOUSE_NONE) &&
        !Coverage::Sensed(tile, HOUSE_FIRST, true), "overlapping sensor coverage and invalid house");
    tile.Unsensed_By(HOUSE_FIRST);
    Check(!Coverage::Sensed(tile, HOUSE_FIRST) &&
        Coverage::Cross(true,false) == Coverage::Crossing::Leave &&
        Coverage::Cross(false,true) == Coverage::Crossing::Enter &&
        Coverage::Cross(true,true) == Coverage::Crossing::None, "last sensor and region boundaries");
    const auto last=HousesType(std::size(tile.SensorsOfHouses)-1);
    const auto outside=HousesType(std::size(tile.SensorsOfHouses));
    tile.Sensed_By(outside);
    tile.Disguise_Sensed_By(HOUSE_NONE);
    Check(!tile.Is_Sensed(outside) && !tile.Is_Disguise_Sensed(HOUSE_NONE) &&
        !tile.SensorsOfHouses[last] && !tile.DisguiseSensorsOfHouses[0],
        "E8 invalid detection slots cannot alias adjacent cell fields");
    tile.Unsensed_By(last);
    tile.Disguise_Unsensed_By(last);
    tile.Sensed_By(last);
    tile.Disguise_Sensed_By(last);
    tile.Disguise_Sensed_By(last);
    tile.Disguise_Unsensed_By(last);
    Check(tile.Is_Sensed(last) && tile.Is_Disguise_Sensed(last) && tile.SensorsOfHouses[last]==1 &&
        tile.DisguiseSensorsOfHouses[last]==1,"E8 extra leave cannot cancel the next real detection source");
    tile.Unsensed_By(last);
    tile.Disguise_Unsensed_By(last);
    Check(!tile.Is_Sensed(last) && !tile.Is_Disguise_Sensed(last),
        "E8 last cloak and disguise detector withdraw independently");
    tile.DisguiseSensorsOfHouses[last]=USHRT_MAX;
    const bool legacy=!tile.Is_Disguise_Sensed(last);
    tile.Disguise_Sensed_By(last);
    Check(legacy && tile.DisguiseSensorsOfHouses[last]==1,"E8 restored sensor underflow recovers at next entry");
    tile.Cloaked_By(HousesType(31));
    tile.Cloaked_By(HousesType(32));
    tile.Uncloaked_By(HOUSE_NONE);
    Check(tile.Is_Cloaked(HousesType(31)) && !tile.Is_Cloaked(HousesType(32)) &&
        !tile.Is_Cloaked(HOUSE_NONE) && !tile.Is_Cloaked(HOUSE_FIRST),
        "E8 invalid cloak masks never alias house zero or bit 31");
    tile.Uncloaked_By(HousesType(31));
}

static void Missions(Actor& actor, Actor& other) {
    actor.IsInLimbo = other.IsInLimbo = false;
    const auto ref = Reference(actor);
    actor.CurrentMission = MISSION_WAIT;
    actor.MissionQueue = MISSION_NONE;
    Check(Orders::Request(ref, MISSION_GUARD, false) == CommandResult::ConditionFailed &&
        Orders::Request({}, MISSION_MOVE, true) == CommandResult::InvalidReference &&
        Orders::Request(ref, MISSION_COUNT, false) == CommandResult::ConditionFailed,
        "mission validation rejects wait/guard, bad identity and invalid enum");
    Check(Orders::Request(ref, MISSION_MOVE, false) == CommandResult::Queued &&
        Orders::Request(ref, MISSION_HUNT, false) == CommandResult::Queued &&
        Orders::Read(actor).current == MISSION_WAIT && Orders::Read(actor).queued == MISSION_HUNT &&
        actor.Commence() && !actor.Commence() && Orders::Read(actor).current == MISSION_HUNT,
        "only the last pending mission commences");
    Check(Orders::Request(ref, MISSION_MOVE, true) == CommandResult::Executed &&
        Orders::Assign(ref, Reference(other), Orders::Slot::Target) == CommandResult::Executed &&
        Orders::Assign(ref, Reference(other), Orders::Slot::Destination) == CommandResult::Executed &&
        Orders::Assign(ref, {}, Orders::Slot::Destination) == CommandResult::InvalidReference, "live target and destination commands");
    actor.Override_Mission(MISSION_HUNT, nullptr, nullptr);
    Check(actor.Restore_Mission() && actor.TarCom == &other && actor.NavCom == &other,
        "override restores both targets");
    actor.Override_Mission(MISSION_HUNT, nullptr, nullptr);
    actor.FootClass::Detach(&other, true);
    Check(actor.Restore_Mission() && !actor.TarCom && !actor.NavCom &&
        !actor.Restore_Mission(), "detach prevents stale suspended targets from returning");
    actor.CurrentMission = MISSION_NONE;
    actor.IsInLimbo = other.IsInLimbo = true;
}

static void Membership(Actor& actor, Actor& other, BuildingClass& site, HouseClass& owner) {
    namespace Links = Relations::Engine;
    other.Cargo.Attach(&actor);
    actor.Transporter = &other;
    Check(other.Cargo.Detach_Object() == &actor && actor.Transporter == &other, "unload pending placement");
    other.Cargo.Attach(&actor);
    Check(other.Cargo.Attached_Object() == &actor && other.Cargo.Detach_Object() == &actor &&
        !other.Cargo.Detach_Object(), "blocked unload rollback and forced extraction");
    actor.Transporter = nullptr;
    site.Cargo.Attach(&actor);
    actor.Transporter = &site;
    Check(actor.Transporter == &site && site.Cargo.Detach_Object() == &actor, "transfer between hosts");
    ++ScenarioInit;
    actor.FootClass::Detach(&site, true);
    --ScenarioInit;
    Check(!actor.Transporter, "retiring host detaches passenger");
    TechnoRef departed;
    ++ScenarioInit;
    {
        UnitClass temporary;
        departed = Reference(temporary);
        actor.Transporter = &temporary;
    }
    --ScenarioInit;
    Check(!Resolve(departed).object && !actor.Transporter, "host destructor invalidates the pending link");
    InfantryClass soldier;
    Check(site.Occupants.Add(&soldier) && Relations::Occupant(site, 0) == &soldier &&
        !Relations::Occupant(site, -1) && !Relations::Occupant(site, 1), "bounded garrison membership");
    site.Occupants.Delete_All();
    Check(!Relations::Occupant(site, 0), "evacuation clears all slots");

    TeamTypeClass kind("CW_TEAM");
    TaskForceClass force("CW_FORCE");
    kind.TaskForce = &force;
    force.ClassCount = 1;
    force.Members[0].Class = actor.Class;
    force.Members[0].Quantity = 1;
    actor.IsTeamRecruitable = true;
    const bool active = GameActive;
    ++ScenarioInit;
    GameActive = true;
    {
        TeamClass team(nullptr, &owner);
        team.Class = &kind;
        ++kind.Number;
        team.Zone = &site;
        Check(Links::Join(team, actor) && !Links::Join(team, actor) && actor.Team == &team &&
            team.Total == 1 && Links::Leave(actor) && !Links::Leave(actor) && Links::Join(team, actor),
            "team entry, duplicate rejection, exit and reentry");
    }
    GameActive = active;
    --ScenarioInit;
    kind.TaskForce = nullptr;
    Check(!actor.Team && !actor.Member, "disband releases membership");
}
}

static void CheckCommonWorld(HouseClass& owner) {
    using namespace YR::Common;
    using namespace CommonWorldChecks;
    YR::Common::Engine::Transition start(Phase::Initializing);
    start.Begin(GAME_NORMAL);
    Check(Orders::Request({}, MISSION_MOVE, false) == CommandResult::WrongPhase &&
        Orders::Assign({}, {}, Orders::Slot::Destination) == CommandResult::WrongPhase, "orders gated during initialization");
    start.Commit();
    UnitTypeClass base("CW_BASE"), next("CW_NEXT");
    base.MaxSpeed = next.MaxSpeed = MPHType(24);
    base.MaxStrength = next.MaxStrength = 100;
    Actor other;
    other.Class = &base;
    other.Set_Owner(&owner);
    other.IsActive = true;
    other.Strength = 100;
    BuildingTypeClass facility("CW_SITE");
    BuildingClass site(&facility, &owner);
    TechnoRef old;
    {
        Actor actor;
        actor.Class = &base;
        actor.Set_Owner(&owner);
        actor.Strength = 100;
        actor.IsActive = true;
        owner.Tracking_Add(&actor);
        old = Reference(actor);
        base.Conversion.Script = &base;
        Check(!Ares_Convert_Script(actor) && Owned(owner, TypeKey::From(base)) == 1,
            "failed conversion retains count");
        base.Conversion.Script = &next;
        Check(Ares_Convert_Script(actor) && Resolve(old).object == &actor &&
            !Owned(owner, TypeKey::From(base)) && Owned(owner, TypeKey::From(next)) == 1,
            "in-place conversion moves ownership without changing identity");
        Tiles(actor, site);
        Missions(actor, other);
        Membership(actor, other, site, owner);
        actor.Group = 41;
        Conversion::Change deploy{actor, site, next};
        YR::Common::Conversion::Engine::CommitLinks(deploy);
        Check(!deploy.RetainsIdentity() && site.Group == 41 && Reference(site).registration != old.registration,
            "deploy links distinct registrations");
        owner.Tracking_Remove(&actor);
    }
    Check(!Resolve(old).object && Resolve(Reference(site)).object == &site &&
        !Owned(owner, TypeKey::From(next)), "removed predecessor cannot resolve to its replacement");
    Conversion::Change undeploy{site, other, facility};
    YR::Common::Conversion::Engine::CommitLinks(undeploy);
    Check(!undeploy.RetainsIdentity() && other.Group == 41 && Resolve(Reference(other)).object == &other,
        "undeployment transfers group to independent successor");
    Check(Orders::Request(Reference(other), MISSION_MOVE, true) == CommandResult::ConditionFailed &&
        Orders::Assign(Reference(other), old, Orders::Slot::Target) == CommandResult::InvalidReference,
        "orders reject withdrawn actor and removed target");
    if (!GameActive && site.CountedAsOwned) owner.Tracking_Remove(&site);
    YR::Common::Engine::Retire();
}
