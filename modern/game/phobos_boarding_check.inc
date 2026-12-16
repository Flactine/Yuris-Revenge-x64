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

static void PhobosBoardingChecks(HouseClass &owner)
{
    UnitTypeClass vehicle("D207BUS");
    InfantryTypeClass passenger("D207RIDER");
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
