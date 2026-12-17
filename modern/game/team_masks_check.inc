// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/team_masks.h"
#include "infantry.h"
#include "infatype.h"
#include "building.h"
#include "weapon.h"
#include "warhead.h"
#include "_map.h"
#include "map.h"
#include "cell.h"

static void CheckTeamMasks(HouseClass& player)
{
    using GameExtensions::TeamMasks::Match;
    HouseTypeClass country("P5MASKH");
    country.IsMultiplayPassive = false;
    HouseClass enemy(&country);
    InfantryTypeClass soldier("P5MASKI");
    UnitTypeClass vehicle("P5MASKU");
    BuildingTypeClass base("P5MASKB");
    WarheadTypeClass control("P5MASKWH");
    WeaponTypeClass weapon("P5MASKW");
    InfantryClass leader;
    UnitClass tank;
    BuildingClass site;
    leader.Class = &soldier;
    leader.House = &player;
    tank.Class = &vehicle;
    site.Class = &base;
    site.House = tank.House = &enemy;
    const auto structure = [&](int id) { return Match(site,id,leader); };
    const auto mobile = [&](int id) { return Match(tank,id,leader); };
    Verify(!structure(0) && structure(1) && structure(2) && !mobile(2) && !structure(41),
        "target masks reject unknown IDs and separate buildings from vehicles");
    Verify(Match(leader,4,leader) && !mobile(4) && mobile(5) && mobile(17) && mobile(32),
        "target masks infantry and ground vehicles");
    vehicle.Harvester = vehicle.ResourceGatherer = true;
    Verify(mobile(3) && !mobile(12) && mobile(18), "harvester is economic but not a refinery");
    vehicle.Harvester = false;
    Verify(mobile(12), "mobile resource gatherer counts as refinery");
    base.OrePurifier = true;
    Verify(structure(18) && !structure(12), "purifier counts as economy only");
    base.Power = 10;
    base.ToBuild = RTTI_INFANTRYTYPE;
    Verify(structure(6) && structure(9) && structure(19) && structure(36), "infantry factory, power and ordinary structure");
    base.IsBaseDefense = true;
    base.ToBuild = RTTI_UNITTYPE;
    Verify(structure(7) && !structure(36) && structure(20) && structure(35) && !structure(24),
        "land production and base defence");
    base.Naval = true;
    Verify(!structure(20) && structure(24) && structure(35) && structure(15) && !structure(31),
        "naval factories are not naval units");
    base.Naval = false;
    base.IsHelipad = base.SpySat = true;
    base.ExtraSupers.Add(0);
    Verify(structure(21) && structure(22) && structure(25), "helipad, satellite and additional superweapon");
    base.ToBuild = RTTI_BUILDINGTYPE;
    base.IsConstructionYard = true;
    Rule->BaseUnit.Add(&vehicle);
    Rule->BuildTech.Add(&base);
    Verify(structure(23) && structure(26) && mobile(26), "technology type, construction yard and base vehicle");
    Rule->BaseUnit.Delete_Index(Rule->BaseUnit.Count() - 1);
    Rule->BuildTech.Delete_Index(Rule->BuildTech.Count() - 1);
    Verify(!structure(23) && !mobile(26), "rule list removal invalidates membership immediately");
    vehicle.JumpJet = true;
    vehicle.InhibitorRange = 0;
    Verify(mobile(14) && mobile(16) && mobile(30), "grounded jumpjet and explicit zero inhibitor range");
    vehicle.InhibitorRange = -1;
    vehicle.RadarJamRadius = 3;
    base.GapGenerator = true;
    Verify(mobile(29) && !mobile(30) && mobile(16) && structure(28) && structure(16),
        "radar jammers and gap generators");
    control.MindControl = true;
    weapon.WarheadPtr = &control;
    vehicle.Weapons[1].Weapon = &weapon;
    vehicle.TurretCount = 0;
    Verify(mobile(13), "secondary mind control weapon");
    vehicle.TurretCount = 2;
    tank.CurrentWeaponNumber = 0;
    Verify(!mobile(13), "inactive turret is ignored");
    vehicle.IsGattling = true;
    tank.CurrentGattlingStage = 1;
    Verify(!mobile(13), "inactive gatling stage is ignored");
    tank.CurrentGattlingStage = 0;
    Verify(mobile(13), "active gatling pair includes secondary");
    leader.ObjectClass::Set_Coord(Coord(Cell(6,7)));
    tank.ObjectClass::Set_Coord(Coord(Cell(7,7)));
    site.ObjectClass::Set_Coord(Coord(Cell(7,7)));
    soldier.ThreatRange = CELL_LEPTON;
    Verify(mobile(34) && !mobile(8), "nearby idle targets only match guard area");
    tank.TarCom = &leader;
    country.IsMultiplayPassive = true;
    Verify(mobile(8) && mobile(27) && !mobile(1) && !mobile(13), "neutral attacker may threaten the team");
    tank.TarCom = nullptr;
    base.IsCaptureable = base.NeedsEngineer = true;
    site.Occupants.Add(&leader);
    Verify(structure(10) && structure(11) && structure(33) && !structure(37),
        "neutral occupied civilian tech is capturable, not a repair hut");
    site.Occupants.Clear();
    const int oldLength = Map.Array.Length();
    const int last = 9 + 9 * MAP_CELL_H;
    if (oldLength <= last) Map.Array.Resize(last + 1);
    // Install only the hut's native 5x5 bridge search area.
    CellClass cells[25];
    CellClass* previous[25]{};
    for (int i = 0; i < 25; ++i) {
        auto& cell = cells[i];
        cell.CellID = Cell(5 + i % 5, 5 + i / 5);
        cell.ITType = IsometricTileType(1000);
        cell.Overlay = OVERLAY_NONE;
        const int slot = cell.CellID.X + cell.CellID.Y * MAP_CELL_H;
        if (slot < oldLength) previous[i] = Map.Array[slot];
        Map.Array[slot] = &cell;
    }
    base.IsCaptureable = false;
    base.IsBridgeRepairHut = true;
    cells[13].Overlay = OVERLAY_LOWBRIDGE_27;
    Verify(structure(33) && structure(37), "neutral repair hut on a broken low bridge");
    cells[13].Overlay = OVERLAY_LOWBRIDGE_01;
    Verify(!structure(33) && !structure(37), "repair hut stops matching immediately after bridge restoration");
    base.IsBridgeRepairHut = false;
    country.IsMultiplayPassive = false;
    auto& tile = cells[12];
    tile.Land = LAND_WATER;
    Verify(mobile(15) && mobile(31) && !structure(38) && !structure(39) && !mobile(40), "water excludes land masks");
    tile.Land = LAND_CLEAR;
    Verify(structure(38) && structure(39) && !mobile(39) && mobile(40), "land building mask excludes ordinary vehicles");
    vehicle.DeploysInto = &base;
    Verify(mobile(38) && mobile(39), "land deployer inherits factory category");
    for (int i = 0; i < 25; ++i) {
        const auto cell = cells[i].CellID;
        Map.Array[cell.X + cell.Y * MAP_CELL_H] = previous[i];
    }
    if (oldLength <= last) Map.Array.Resize(oldLength);
    vehicle.DeploysInto = nullptr;
    vehicle.Weapons[1].Weapon = nullptr;
    site.Class = nullptr;
    tank.Class = nullptr;
    leader.Class = nullptr;
    site.House = tank.House = leader.House = nullptr;
}
