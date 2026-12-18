// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/terrain_refresh.h"
#include "ground.hh"
#include "overtype.h"

// The caller already has a sparse map. Exercise the normal map entry points
// without a theater or graphics assets.
static void TerrainRefreshChecks(RulesClass& rules, HouseClass& owner)
{
    const auto play = Map.PlayRect, local = Map.LocalRect;
    const auto session = Session.Type;
    const auto random = Scen->RandomNumber;
    const auto cliff = rules.CliffBackImpassability;
    const auto cost = Ground[LAND_CLEAR].Cost[SPEED_WHEEL];
    const auto track = Ground[LAND_CLEAR].Cost[SPEED_TRACK];
    const auto* wood = rules.WoodCrateImg;
    auto* tactical = TacticalMap;
    auto* zones = Map.CellZones;
    auto* subs = Map.CellSubzones;
    const auto count = Map.CellZoneCount;
    const int slot = 10 + 10 * MAP_CELL_W;
    auto* previous = Map.Array[slot];
    auto* east = Map.Array[slot + 1];
    const auto invalid = InvalidCell.CellID;
    {
        Tactical view;
        Map.PlayRect = Map.LocalRect = Rect(0, 0, 12, 12);
        CellZoneStruct zone[625]{};
        CellSubzoneStruct sub[625]{};
        Map.CellZones = zone;
        Map.CellSubzones = sub;
        Map.CellZoneCount = ARRAY_SIZE(zone);
        rules.CliffBackImpassability = 0;
        Ground[LAND_CLEAR].Cost[SPEED_WHEEL] = 1;
        Ground[LAND_CLEAR].Cost[SPEED_TRACK] = 1;
        OverlayTypeClass box("S8BOX");
        box.IsCrate = true;
        box.Land = LAND_CLEAR;
        rules.WoodCrateImg = &box;
        CellClass tile, neighbor;
        tile.CellID = Cell(10, 10);
        neighbor.CellID = Cell(11, 10);
        Map.Array[slot] = &tile;
        Map.Array[slot + 1] = &neighbor;
        const auto stale = [&](CellClass& c) {
            c.Height = 2;
            c.Land = LAND_WATER;
            c.Passability = PASSABLE_WATER;
            auto i = Map.Get_Cell_Zone_Index(c.CellID);
            zone[i].Passability = PASSABLE_WATER;
            zone[i].Height = sub[i].Height = 0;
        };
        const auto refreshed = [&](CellClass& c) {
            auto i = Map.Get_Cell_Zone_Index(c.CellID);
            return c.Land == LAND_CLEAR && c.Height == 2 && c.Passability == PASSABLE_LAND &&
                zone[i].Passability == c.Passability && zone[i].Height == 2 && sub[i].Height == 2;
        };
        Session.Type = GAME_NORMAL;
        stale(tile);
        tile.Overlay = box.HeapID;
        tile.OverlayData = 8;
        Check(Map.Remove_Crate(tile.CellID) && tile.Overlay == OVERLAY_NONE && !tile.OverlayData &&
            refreshed(tile), "terrain campaign crate removal restores the underlying cell and both height caches");
        stale(tile);
        Check(!Map.Remove_Crate(tile.CellID) && tile.Land == LAND_WATER,
            "terrain missing crate does not modify the cell");
        tile.Land = LAND_CLEAR;
        tile.Passability = PASSABLE_LAND;
        const bool active = GameActive;
        GameActive = true;
        Session.Type = GAME_IPX;
        auto* crate = Map.Free_Crate_Slot();
        const bool placed = crate && crate->Create_Crate(tile.CellID);
        Check(crate && Map.In_Local_Radar(tile.CellID), "terrain MP slot and radar available");
        Check(placed && crate->Is_Here(tile.CellID), "terrain MP crate tracked in slot");
        Check(tile.Overlay == box.HeapID,
            "terrain tracked crate is present before removal");
        stale(tile);
        Check(placed && Map.Remove_Crate(tile.CellID) && !crate->Is_Valid() && tile.Overlay == OVERLAY_NONE &&
            refreshed(tile), "terrain tracked multiplayer crate releases the slot and restores passability");
        if (placed && crate->Is_Valid()) crate->Remove_It();
        GameActive = active;

        const Cell home = owner.FlagHome;
        auto* flag = owner.FlagLocation;
        owner.FlagHome = tile.CellID;
        owner.FlagLocation = &tile;
        tile.IsFlagged = true;
        tile.Overlay = box.HeapID;
        tile.OverlayData = 7;
        stale(tile);
        Check(owner.Flag_Remove(&tile, true) && owner.FlagHome == CELL_NONE && !owner.FlagLocation &&
            tile.Overlay == OVERLAY_NONE && !tile.OverlayData && refreshed(tile),
            "terrain retiring a flag home restores its tile and clears the overlay frame");
        owner.FlagHome = home;
        owner.FlagLocation = flag;

        // Select the high bridge via a synthetic middle tile. Neither adjacent
        // tile belongs to the bridge tile set. The deck overlay is independent.
        const auto bridgeSet = IsometricTileTypeClass::BridgeSet;
        const auto middle = IsometricTileTypeClass::BridgeMiddle1;
        IsometricTileTypeClass::BridgeSet = IsometricTileType(4000);
        IsometricTileTypeClass::BridgeMiddle1 = IsometricTileType(20);
        tile.ITType = IsometricTileType(4019);
        tile.IsUnderBridge = tile.IsBridgeDeck = neighbor.IsBridgeDeck = true;
        tile.Overlay = neighbor.Overlay = box.HeapID;
        tile.OverlayData = neighbor.OverlayData = OVERLAYDATA_BRIDGE_EW_FULL1;
        stale(tile);
        stale(neighbor);
        Check(!Map.Damage_Bridge(tile.CellID) && tile.OverlayData == OVERLAYDATA_BRIDGE_EW_DAMAGED &&
            neighbor.OverlayData == OVERLAYDATA_BRIDGE_EW_TRANSITION1 && refreshed(tile) && refreshed(neighbor),
            "terrain bridge hit refreshes the deck and its transition neighbor");
        const auto trainSet = IsometricTileTypeClass::TrainBridgeSet;
        IsometricTileTypeClass::TrainBridgeSet = IsometricTileType(5000);
        auto* south = Map.Array[slot + MAP_CELL_W];
        Map.Array[slot + 1] = east;
        Map.Array[slot + MAP_CELL_W] = &neighbor;
        neighbor.CellID = Cell(10, 11);
        tile.ITType = IsometricTileType(5019);
        tile.OverlayData = neighbor.OverlayData = OVERLAYDATA_BRIDGE_NS_FULL1;
        stale(tile);
        stale(neighbor);
        Check(!Map.Damage_Bridge(tile.CellID) && tile.OverlayData == OVERLAYDATA_BRIDGE_NS_DAMAGED &&
            neighbor.OverlayData == OVERLAYDATA_BRIDGE_NS_TRANSITION2 && refreshed(tile) && refreshed(neighbor),
            "terrain railway bridge refreshes both north-south damage frames");
        IsometricTileTypeClass::TrainBridgeSet = trainSet;
        IsometricTileTypeClass::BridgeSet = bridgeSet;
        IsometricTileTypeClass::BridgeMiddle1 = middle;
        stale(neighbor);
        { YR::Terrain::BridgeNeighbor unchanged{neighbor}; }
        Check(neighbor.Land == LAND_WATER, "terrain untouched bridge neighbor avoids redundant recalculation");
        {
            YR::Terrain::BridgeNeighbor removed{neighbor};
            neighbor.Overlay = OVERLAY_NONE;
            neighbor.OverlayData = 0;
        }
        Check(refreshed(neighbor), "terrain destroyed bridge neighbor restores the underlying tile");
        Map.Array[slot] = previous;
        Map.Array[slot + MAP_CELL_W] = south;
        rules.WoodCrateImg = wood;
        Map.CellZones = zones;
        Map.CellSubzones = subs;
        Map.CellZoneCount = count;
    }
    InvalidCell.CellID = invalid;
    TacticalMap = tactical;
    Ground[LAND_CLEAR].Cost[SPEED_WHEEL] = cost;
    Ground[LAND_CLEAR].Cost[SPEED_TRACK] = track;
    rules.CliffBackImpassability = cliff;
    Scen->RandomNumber = random;
    Session.Type = session;
    Map.PlayRect = play;
    Map.LocalRect = local;
}
