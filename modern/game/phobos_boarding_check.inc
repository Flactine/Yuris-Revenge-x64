// SPDX-License-Identifier: GPL-3.0-or-later
#include "tactical.h"
#include "walk.h"

static void PhobosDockChecks(HouseClass &owner)
{
    UnitTypeClass hull("D194UNIT");
    BuildingTypeClass dock("D194DOCK");
    BuildingClass site(&dock, &owner);
    site.BState = BSTATE_IDLE;
    site.IsOn = true;
    site.CurrentMission = MISSION_GUARD;
    dock.Naval = dock.IsDockUnload = true;
    hull.Naval = false;
    hull.Harvester = true;
    struct Miner final : UnitClass {
        ~Miner() override { Class = nullptr; House = nullptr; }
    } miner;
    miner.Class = &hull;
    miner.House = &owner;
    RadioMessageParam param = 0;
    auto accepts = [&]() { return site.Receive_Message(&miner, RADIO_CAN_LOAD, param) == RADIO_ROGER; };
    ++ScenarioInit;
    hull.MZone = MZONE_NORMAL;
    Check(!accepts(), "D194 a land-only vehicle still cannot dock on water");
    hull.MZone = MZONE_AMPHIBIOUS;
    Check(accepts(), "D194 a regular amphibious vehicle can dock on water");
    hull.MZone = MZONE_AMPHIBIOUS_CRUSHER;
    Check(accepts(), "D194 amphibious crushers can dock on water");
    hull.MZone = MZONE_AMPHIBIOUS_DESTROYER;
    Check(accepts(), "D194 amphibious destroyers can dock on water");
    site.IsOn = false;
    Check(!accepts(), "D194 amphibious admission still requires an online dock");
    --ScenarioInit;
}

static void PhobosGrinderChecks(HouseClass &owner)
{
    UnitTypeClass tank("D59TANK");
    InfantryTypeClass soldier("D59INF");
    BuildingTypeClass grinder("D59MILL");
    struct Mill final : BuildingClass {
        using BuildingClass::BuildingClass;
        Coord Center_Coord() const override { return Position; }
        bool CanBeSelected() const override { return true; }
    } site(&grinder, &owner);
    struct Vehicle final : UnitClass {
        ~Vehicle() override { Class = nullptr; House = nullptr; }
    } unit;
    struct Troop final : InfantryClass {
        ~Troop() override { Class = nullptr; House = nullptr; }
    } man;
    const auto human = owner.IsHuman;
    const auto debug = Debug_Map;
    auto *player = PlayerPtr;
    const int init = ScenarioInit;
    owner.IsHuman = Debug_Map = true;
    PlayerPtr = &owner;
    ScenarioInit = 0;
    CellClass cell;
    cell.CellID = Cell(8, 8);
    const int length = Map.Array.Length(), slot = 8 + 8 * MAP_CELL_H;
    if (length <= slot) Map.Array.Resize(slot + 1);
    auto *old = slot < length ? Map.Array[slot] : nullptr;
    Map.Array[slot] = &cell;
    cell.IsMapped = true;
    site.Position = unit.Position = man.Position = Coord(cell.CellID);
    unit.Class = &tank;
    man.Class = &soldier;
    unit.House = man.House = &owner;
    site.BState = BSTATE_IDLE;
    site.IsOn = true;
    site.CurrentMission = MISSION_GUARD;
    site.Strength = grinder.MaxStrength = 100;
    grinder.Grinding = grinder.IsRepairable = true;
    grinder.MaxPassengers = 0;
    grinder.InfantryAbsorb = true;
    grinder.UnitAbsorb = false;
    tank.MZone = soldier.MZone = MZONE_NORMAL;
    RadioMessageParam param = 0;
    const auto accepted = [&](RadioClass &from) {
        return site.Receive_Message(&from, RADIO_CAN_LOAD, param) == RADIO_ROGER;
    };
    Check(!site.IsAbsorbAllowed(), "D59 grinder filters do not enable passenger storage");
    Check(accepted(man) && !accepted(unit), "D59 infantry-only grinder needs no passenger capacity");
    Check(unit.What_Action(&site, true) == ACTION_NO_ENTER, "D60 rejected vehicle has a no-enter cursor");
    Check(man.What_Action(&site, true) == ACTION_EATEN, "D59 accepted infantry use the grind command");
    grinder.InfantryAbsorb = false;
    grinder.UnitAbsorb = true;
    Check(!accepted(man) && accepted(unit), "D59 vehicle-only grinder rejects infantry");
    Check(unit.What_Action(&site, true) == ACTION_EATEN, "D60 accepted vehicles can enter a grinder");
    Check(man.What_Action(&site, true) == ACTION_NO_ENTER, "D59 rejected infantry have a no-enter cursor");
    soldier.IsEngineer = true;
    Check(man.What_Action(&site, true) == ACTION_NO_GREPAIR, "D61 full vehicle-only grinder refuses engineers");
    site.Strength = 50;
    Check(man.What_Action(&site, true) == ACTION_GREPAIR, "D61 damaged grinder still accepts repairs");
    site.Strength = 100;
    grinder.UnitAbsorb = false;
    Check(accepted(man) && accepted(unit), "D59 default grinders admit both categories");
    {
        HouseClass ally(owner.Class);
        ally.IsHuman = true;
        ally.Add_Starting_Allies(1u << owner.HeapID);
        PlayerPtr = man.House = &ally;
        Check(man.What_Action(&site, true) == ACTION_NO_GREPAIR && !BuildingStatus::Can_Grind(site, man),
            "D61 engineers cannot be recycled at a full allied grinder");
        PlayerPtr = man.House = &owner;
    }
    site.CurrentMission = MISSION_DECONSTRUCTION;
    Check(!accepted(unit) && !accepted(man), "D59 selling grinders refuse both categories");
    site.CurrentMission = MISSION_GUARD;
    site.IsOn = false;
    Check(!accepted(unit) && !accepted(man), "D59 disabled grinder refuses both categories");
    Map.Array[slot] = old;
    if (length <= slot) Map.Array.Resize(length);
    PlayerPtr = player;
    owner.IsHuman = human;
    Debug_Map = debug;
    ScenarioInit = init;
}

static void PhobosBoardingChecks(HouseClass &owner)
{
    UnitTypeClass vehicle("D207BUS");
    InfantryTypeClass passenger("D207RIDER");
    passenger.MaxSpeed = MPHType(24);
    passenger.Speed = SPEED_FOOT;
    struct Transport final : UnitClass {
        int requests = 0;
        RadioMessageType Receive_Message(RadioClass *, RadioMessageType msg, RadioMessageParam &) override {
            if (msg == RADIO_CAN_LOAD) ++requests;
            return RADIO_NEGATIVE;
        }
        ~Transport() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
    } transport;
    struct Rider final : InfantryClass {
        // Supply a one-step route without the global pathfinder or display layers.
        bool Mark(MarkType) override { return true; }
        MoveType Can_Enter_Cell(CellClass const *, FacingType, int, CellClass const *, bool) const override {
            return MOVE_OK;
        }
        void Assign_Destination(AbstractClass *dest, bool immediate) override {
            InfantryClass::Assign_Destination(dest, immediate);
            if (dest) Path[0] = FACING_E;
        }
        ~Rider() override { NavCom = nullptr; Class = nullptr; House = nullptr; IsInLimbo = true; }
    } rider;
    transport.Class = &vehicle;
    rider.Class = &passenger;
    transport.House = rider.House = &owner;
    transport.IsActive = rider.IsActive = true;
    transport.IsInLimbo = rider.IsInLimbo = false;
    auto *walk = new WalkLocomotionClass;
    rider.Locomotion = static_cast<ILocomotion *>(walk);
    walk->Link_To_Object(&rider);

    const auto play = Map.PlayRect, local = Map.LocalRect;
    const auto active = GameActive;
    const auto random = Scen->RandomNumber;
    const auto cost = Ground[LAND_CLEAR].Cost[SPEED_FOOT];
    auto *tactical = TacticalMap;
    auto view = std::make_unique<Tactical>();
    Map.PlayRect = Map.LocalRect = Rect(0, 0, 10, 10);
    Ground[LAND_CLEAR].Cost[SPEED_FOOT] = 1;
    GameActive = true;

    // The only open neighbour is east. Tactical projection also reads the
    // six cells diagonally behind it when checking the scatter destination.
    const int length = Map.Array.Length();
    constexpr int needed = 15 + 14 * MAP_CELL_H + 1;
    if (length < needed) Map.Array.Resize(needed);
    CellClass cells[15];
    CellClass *saved[15]{};
    for (int i = 0; i < 15; ++i) {
        const Cell c = i < 9 ? Cell(7 + i % 3, 7 + i / 3) : Cell(i + 1, i);
        cells[i].CellID = c;
        cells[i].Flag.Occupy.Vehicle = i != 5;
        const int slot = c.X + c.Y * MAP_CELL_H;
        if (slot < length) saved[i] = Map.Array[slot];
        Map.Array[slot] = &cells[i];
    }
    auto &origin = cells[4], &exit = cells[5];
    origin.OccupierPtr = &transport;
    transport.Position = origin.Center_Coord();
    rider.Position = transport.Position + Coord(64, 64, 0);
    rider.Set_Mission(MISSION_GUARD);
    rider.Scatter(COORD_NONE, true, true);
    Check(rider.NavCom == &exit && rider.Destination_Coord().As_Cell() == exit.CellID &&
        (exit.Flag.Composite & 0x1C), "D207 ordinary scatter still reserves its first step immediately");
    walk->Mark_Head_To(COORD_NONE);
    rider.Assign_Destination(nullptr, true);
    Check(exit.Is_Clear_To_Move(SPEED_FOOT, false, false) && origin.Flag.Occupy.Vehicle,
        "D207 cancelling movement releases the reserved spot and preserves vehicle occupancy");

    rider.Set_Mission(MISSION_ENTER);
    rider.NavCom = &transport;
    rider.Path[0] = FACING_NONE;
    walk->Move_To(rider.Position);
    walk->Force_Immediate_Destination(rider.Position);
    walk->Process();
    Check(transport.requests == 1 && rider.MissionQueue == MISSION_GUARD && rider.NavCom == &exit &&
        walk->Is_Moving(), "D207 failed boarding queues guard and retains the scatter destination");
    Check(exit.Is_Clear_To_Move(SPEED_FOOT, false, false) && (origin.Flag.Composite & 0x1C),
        "D207 arrival does not strand an infantry reservation in the neighbouring cell");
    walk->Process();
    Check(rider.Destination_Coord().As_Cell() == exit.CellID && (exit.Flag.Composite & 0x1C) &&
        !(origin.Flag.Composite & 0x1C), "D207 the next movement tick transfers the reservation to the exit");
    walk->Mark_Head_To(COORD_NONE);
    rider.Assign_Destination(nullptr, true);
    rider.Clear_Occupy_Bit(rider.Position);
    origin.OccupierPtr = nullptr;
    for (int i = 0; i < 15; ++i) {
        const auto c = cells[i].CellID;
        Map.Array[c.X + c.Y * MAP_CELL_H] = saved[i];
    }
    if (length < needed) Map.Array.Resize(length);
    GameActive = active;
    Ground[LAND_CLEAR].Cost[SPEED_FOOT] = cost;
    Scen->RandomNumber = random;
    Map.PlayRect = play;
    Map.LocalRect = local;
    view.reset();
    TacticalMap = tactical;
}
