// SPDX-License-Identifier: GPL-3.0-or-later
#include "_tactica.h"
#include "game/phobos_ai.h"

static void PhobosBaseCenterChecks(HouseClass &owner)
{
    // Record admissions in the real Recalc_Center loop without asking the
    // headless fixture to run the passability search (zero weight).
    struct ProbeType final : BuildingTypeClass {
        using BuildingTypeClass::BuildingTypeClass;
        mutable int admissions = 0;
        int Cost_Of(HouseClass *) const override { ++admissions; return -1000; }
    } probe("D141PROBE");
    HouseClass house(owner.Class);
    BuildingClass first(&probe, &house), second(&probe, &house), invalid(&probe, &house);
    const auto play = Map.PlayRect, local = Map.LocalRect;
    auto *player = PlayerPtr;
    auto *tactical = TacticalMap;
    const auto home = Scen->AltHome;
    const auto views = std::to_array(Scen->Views);
    PlayerPtr = &house;
    TacticalMap = nullptr;
    Map.PlayRect = Rect(0, 0, 16, 16);
    Map.LocalRect = Rect(0, 0, 2, 2);
    Check(!YR::AI::Valid_Start_Position(Coord(Cell(8, 8))) &&
        YR::AI::Valid_Start_Position(Coord(Cell(8, 9))) &&
        YR::AI::Valid_Start_Position(Coord(Cell(24, 24))) &&
        !YR::AI::Valid_Start_Position(Coord(Cell(24, 25))),
        "D141 opening positions respect both diagonal edges of the map");
    Check(!YR::AI::Valid_Start_Position(Coord((-65536 + 10) * CELL_LEPTON_W, 10 * CELL_LEPTON_H)),
        "D141 negative world coordinates cannot wrap into a valid cell");
    first.Position = Coord(Cell(10, 10));
    second.Position = Coord(Cell(12, 12));
    invalid.Position = Coord(Cell(1, 1));
    first.IsOwnedByPlayer = second.IsOwnedByPlayer = invalid.IsOwnedByPlayer = true;
    first.IsInLimbo = second.IsInLimbo = invalid.IsInLimbo = false;
    first.Strength = second.Strength = invalid.Strength = 100;
    house.Buildings.Add(&first);
    house.Buildings.Add(&second);
    house.Buildings.Add(&invalid);
    house.CurBuildings = 3;
    probe.admissions = 0;
    house.Recalc_Center();
    Check(probe.admissions == 2, "D141 AI accepts full-map buildings outside the local view and ignores the void");
    Map.Compute_Start_Pos();
    Check(Scen->Views[0] == Cell(11, 11) && Scen->Views[3] == Cell(11, 11),
        "D141 opening view averages only valid owned positions");
    first.IsInLimbo = second.IsInLimbo = true;
    invalid.Position = Coord((65536 + 10) * CELL_LEPTON_W, 10 * CELL_LEPTON_H);
    probe.admissions = 0;
    house.Recalc_Center();
    Check(!probe.admissions && house.BaseSpawnCell == CELL_NONE,
        "D141 wrapped coordinates cannot be narrowed into a valid base");
    house.BaseCenter = CELL_NONE;
    Map.Compute_Start_Pos();
    Check(Scen->Views[0] == Cell(COORD_NONE), "D141 no valid owned unit retains the base fallback");
    house.Buildings.Clear();
    invalid.IsInLimbo = true;
    Map.PlayRect = play;
    Map.LocalRect = local;
    TacticalMap = tactical;
    PlayerPtr = player;
    Scen->AltHome = home;
    std::copy(views.begin(), views.end(), Scen->Views);
}
