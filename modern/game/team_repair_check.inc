// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/team_repair.h"
#include "_map.h"
#include "map.h"
#include "cell.h"
#include "infantry.h"
#include "infatype.h"
#include "building.h"
#include "side.h"
#include "script.h"
#include "team.h"
#include "teamtype.h"

static void CheckTeamRepair(HouseClass& player)
{
    namespace Repair = GameExtensions::TeamRepair;
    Verify(Repair::Available(), "10105 waypoint repair service");
    {
        CCINIClass map;
        ScriptTypeClass type("P5REPAIR");
        map.Put_String(type.Name(), "Name", "Repair waypoint");
        map.Put_String(type.Name(), "0", "10105,7");
        Verify(type.Read_INI(map) && type.MissionCount == 1, "10105 native script parser");
        ScriptClass script(&type);
        TeamTypeClass group("P5ENGTEAM");
        TeamClass empty(nullptr,&player);
        empty.Class = &group;
        empty.Script = &script;
        empty.IsAltered = empty.IsUnderStrength = false;
        empty.IsMoving = empty.IsFullStrength = true;
        empty.AI();
        Verify(empty.IsNextMission, "10105 empty team advances through native dispatch");
        empty.Script = nullptr;
        empty.Class = nullptr;
    }

    struct Engineer final : InfantryClass {
        int destinations{};
        void Assign_Destination(AbstractClass* target, bool) override {
            NavCom = target;
            if (target) ++destinations;
        }
        void Assign_Target(AbstractClass* target) override { TarCom = target; }
        void Init(InfantryTypeClass& type, HouseClass& owner) {
            House = &owner;
            Class = &type;
            IsDown = IsActive = true;
            IsInLimbo = IsSinking = Absorbed = IsInTransport = false;
            Strength = 100;
            Set_Mission(MISSION_GUARD);
        }
        ~Engineer() override {
            Member = nullptr;
            NavCom = nullptr;
            IsDown = false;
            IsInLimbo = true;
            Class = nullptr;
            House = nullptr;
        }
    };
    InfantryTypeClass specialist("P5ENG"), ordinary("P5GUY");
    specialist.IsEngineer = true;
    specialist.Occupier = false;
    ordinary.IsEngineer = false;
    BuildingTypeClass type("P5REPAIRABLE");
    type.MaxStrength = 500;
    type.IsRepairable = false;
    type.IsBridgeRepairHut = false;
    type.CanBeOccupied = false;
    SideClass civilians("Civilian");
    HouseTypeClass neutral("P5NEUTRAL");
    neutral.Side = SideType(Sides.ID(&civilians));
    neutral.IsMultiplayPassive = true;
    HouseClass other(&neutral);
    BuildingClass site;
    site.Class = &type;
    site.House = &player;
    site.IsActive = site.IsDown = true;
    site.IsInLimbo = false;
    site.Strength = 200;
    site.Set_Mission(MISSION_GUARD);
    site.ObjectClass::Set_Coord(Coord(Cell(7,7)));
    Engineer a, b, soldier;
    a.Init(specialist,player);
    b.Init(specialist,player);
    soldier.Init(ordinary,player);
    TeamClass team(nullptr,&player);
    team.Member = &a;
    a.Member = &soldier;
    soldier.Member = &b;

    const auto oldPoint = Scen->Get_Waypoint_Cell(7);
    Scen->Set_Waypoint(7, Cell(7,7));
    const int length = Map.Array.Length();
    const int size = 9 + 9 * MAP_CELL_H + 1;
    if (length < size) Map.Array.Resize(size);
    // The native bridge query examines the 5x5 neighborhood of its hut.
    CellClass cells[25];
    CellClass* previous[25]{};
    for (int i = 0; i < 25; ++i) {
        auto& tile = cells[i];
        tile.CellID = Cell(5 + i % 5, 5 + i / 5);
        tile.ITType = IsometricTileType(1000);
        tile.Overlay = OVERLAY_NONE;
        const int slot = tile.CellID.X + tile.CellID.Y * MAP_CELL_H;
        if (slot < length) previous[i] = Map.Array[slot];
        Map.Array[slot] = &tile;
    }
    cells[12].OccupierPtr = &site;
    const bool active = GameActive;
    GameActive = true;
    const auto step = [&] { return Repair::Step(team,7); };
    Verify(Repair::Step(team,-1) && Repair::Step(team,WAYPT_COUNT) && !a.destinations,
        "10105 out of bounds waypoints advance");
    Verify(step() && !a.destinations, "10105 repair disabled by building type");
    type.Fort.EngineerRepairable = 1;
    Verify(!step() && a.NavCom == &site && b.NavCom == &site && a.CurrentMission == MISSION_CAPTURE &&
        b.CurrentMission == MISSION_CAPTURE && !soldier.destinations, "10105 native capture mode for both engineers only");
    const auto random = Scen->RandomNumber;
    const bool human = player.IsHuman, controlled = player.IsPlayerControl;
    player.IsHuman = player.IsPlayerControl = false;
    a.Do_MISSION_CAPTURE();
    Verify(a.TarCom == &site && a.NavCom == &site && a.MissionQueue == MISSION_NONE,
        "10105 AI repair survives native capture update without switching to Hunt");
    player.IsHuman = human;
    player.IsPlayerControl = controlled;
    Scen->RandomNumber = random;
    Verify(!step() && a.destinations == 1 && b.destinations == 1, "10105 does not restart ongoing repair orders");
    site.Strength = type.MaxStrength;
    Verify(step() && a.CurrentMission == MISSION_GUARD && !a.NavCom && !b.NavCom && !a.TarCom && !b.TarCom,
        "10105 restored building releases remaining engineers");
    type.Fort.Intact.Remove = true;
    Verify(!step() && a.NavCom == &site, "10105 full strength allied rubble is restorable");
    type.Fort.Intact.Remove = false;
    site.Strength = 300;
    site.House = &other;
    Verify(step() && !a.NavCom && !b.NavCom, "10105 stops on ownership change instead of capturing an enemy");
    type.CanBeOccupied = true;
    type.Level = -1;
    Verify(!step() && a.NavCom == &site, "10105 damaged neutral civilian garrison");
    site.BeingWarpedOut = true;
    Verify(step() && !a.NavCom, "10105 temporal removal cancels repair");
    site.BeingWarpedOut = false;
    site.MissionQueue = MISSION_DECONSTRUCTION;
    Verify(step() && !a.NavCom, "10105 queued sale cannot be repaired");
    site.MissionQueue = MISSION_NONE;
    type.IsBridgeRepairHut = true;
    Verify(step(), "10105 hut without a broken bridge advances");
    cells[13].Overlay = OVERLAY_LOWBRIDGE_27;
    b.IsInTransport = true;
    Verify(!step() && a.NavCom == &site && !b.NavCom, "10105 broken low bridge uses hut and excludes passengers");
    cells[13].Overlay = OVERLAY_LOWBRIDGE_01;
    Verify(step() && !a.NavCom, "10105 intact bridge releases the engineer");
    site.House = &player;
    type.IsBridgeRepairHut = type.CanBeOccupied = false;
    type.IsRepairable = true;
    type.Fort.EngineerRepairable = 0;
    Verify(step(), "10105 explicit EngineerRepairable=no overrides Repairable=yes");
    type.Fort.EngineerRepairable = -1;
    a.IsInLimbo = true;
    Verify(step(), "10105 no active engineer advances");
    a.IsInLimbo = false;
    Verify(!step() && a.NavCom == &site, "10105 fallback to native repairability");
    cells[12].OccupierPtr = nullptr;
    Verify(step() && !a.NavCom, "10105 removed target clears obsolete order");

    GameActive = active;
    team.Member = nullptr;
    site.IsDown = false;
    site.IsInLimbo = true;
    site.Class = nullptr;
    site.House = nullptr;
    Scen->Set_Waypoint(7,oldPoint);
    for (int i = 0; i < 25; ++i) {
        const auto cell = cells[i].CellID;
        Map.Array[cell.X + cell.Y * MAP_CELL_H] = previous[i];
    }
    if (length < size) Map.Array.Resize(length);
}
