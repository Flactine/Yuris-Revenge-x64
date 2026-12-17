// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/drop_crate.h"
#include "game/engine_combat.h"
#include "ground.hh"
#include "_tactica.h"
#include "tactical.h"
#include "overtype.h"
#include "tag.h"
#include "trigtype.h"

static void CheckNativeDropCrate(HouseClass& player, UnitTypeClass& type, BuildingTypeClass& building)
{
    namespace D = GameExtensions::DropCrate;
    Verify(D::Available() && (GameExtensions::TechnoRules().features & PH_HAS_DROP_CRATE) &&
        D::Default(&type) == CRATE_VETERAN && D::Default(&building) == -1,
        "DropCrate type policy merges map over rules and rejects numeric text");
    TriggerTypeClass match("P5CRATE"), other("P5NONE");
    TriggerClass trigger(&match), shared(&match), head(&other);
    TagClass first, second;
    first.Trigger = &head;
    head.LinkedTo = &trigger;
    second.Trigger = &shared;
    UnitClass unit, untouched;
    unit.Class = untouched.Class = &type;
    unit.House = untouched.House = &player;
    BuildingClass site;
    site.Class = &building;
    site.House = &player;
    unit.Tag = &first;
    site.Tag = &second;
    char line[] = "1,600,0,1,11,0,0,0,A";
    strtok(line,",");
    TActionClass action;
    action.Read_INI();
    char saved[96]{};
    action.Build_INI_Entry(saved);
    auto apply = [&](TriggerClass* link) { return action(&player,nullptr,link,CELL_NONE); };
    Verify(!strcmp(saved,"600,0,1,11,0,0,0,A") && apply(nullptr) && D::Selected(unit) == CRATE_VETERAN,
        "600 numeric operands roundtrip and unattached action ignored");
    Verify(apply(&trigger) && D::Selected(unit) == CRATE_FIREPOWER && D::Selected(site) == CRATE_FIREPOWER &&
        D::Selected(untouched) == CRATE_VETERAN, "600 all matching tagged types including secondary trigger links");
    action.TriggerRect.X = 19;
    Verify(apply(&trigger) && D::Selected(site) == CRATE_FIREPOWER, "600 invalid crate leaves previous override");
    action.Data.Value = 0;
    Verify(apply(&trigger) && D::Selected(unit) == -1 && D::Selected(site) == -1, "600 disable including default");
    action.Data.Value = -1;
    Verify(apply(&trigger) && D::Selected(unit) == CRATE_VETERAN && D::Selected(site) == -1,
        "600 restore distinct type defaults");
    unit.Tag = site.Tag = nullptr;
    head.LinkedTo = nullptr;
    first.Trigger = second.Trigger = nullptr;

    const auto play = Map.PlayRect, local = Map.LocalRect;
    auto* oldView = TacticalMap;
    auto* oldZones = Map.CellZones;
    auto* oldSub = Map.CellSubzones;
    const int oldCount = Map.CellZoneCount;
    const auto cost = Ground[LAND_CLEAR].Cost[SPEED_TRACK];
    const auto* image = Rule->WoodCrateImg;
    const auto rng = Scen->RandomNumber;
    const auto losses = player.UnitsLost;
    const int length = Map.Array.Length();
    const int slot = 10 + 10*MAP_CELL_H;
    if (length <= slot) {
        Map.Array.Resize(slot+1);
        for (int i = length; i <= slot; ++i) Map.Array[i] = nullptr;
    }
    auto* prior = Map.Array[slot];
    auto* previousNeighbor = Map.Array[slot-1];
    {
        Tactical view;
        const bool active = GameActive;
        Map.PlayRect = Map.LocalRect = Rect(0,0,12,12);
        CellZoneStruct zone{};
        CellSubzoneStruct subzone{};
        Map.CellZones = &zone;
        Map.CellSubzones = &subzone;
        Map.CellZoneCount = 1;
        Ground[LAND_CLEAR].Cost[SPEED_TRACK] = 1;
        OverlayTypeClass box("P5BOX");
        box.IsCrate = true;
        box.Land = LAND_CLEAR;
        Rule->WoodCrateImg = &box;
        CellClass center, next;
        center.CellID = Cell(10,10);
        next.CellID = Cell(9,10);
        center.Land = next.Land = LAND_CLEAR;
        Map.Array[slot] = &center;
        Map.Array[slot-1] = &next;
        unit.ObjectClass::Set_Coord(Coord(center.CellID));
        unit.IsInLimbo = false;
        center.Overlay = box.HeapID;
        center.OverlayData = 8;
        auto* crate = Map.Free_Crate_Slot();
        Verify(crate && Map.In_Local_Radar(next.CellID) && next.Is_Clear_To_Move(SPEED_TRACK,false,false),
            "DropCrate native cell ready");
        GameActive = false;
        D::OnDeath(unit);
        Verify(!crate->Is_Valid() && next.Overlay == OVERLAY_NONE, "DropCrate refuses inactive map");
        GameActive = true;
        unit.Transporter = &untouched;
        D::OnDeath(unit);
        Verify(!crate->Is_Valid() && next.Overlay == OVERLAY_NONE, "DropCrate excludes passengers");
        unit.Transporter = nullptr;
        {
            YR::Common::Combat::Engine::CaptureLoss capture(unit);
            unit.RegisterDestruction(nullptr);
        }
        Verify(!unit.DestructionSettled && !crate->Is_Valid(),"DropCrate capture accounting never creates a crate");
        unit.RegisterDestruction(nullptr);
        Verify(unit.DestructionSettled && crate->Is_Here(next.CellID) && center.OverlayData == 8 &&
            next.Overlay == box.HeapID && next.OverlayData == CRATE_VETERAN,
            "DropCrate death creates native crate next to blocked origin without replacing overlay");
        crate->Remove_It();
        unit.RegisterDestruction(nullptr);
        Verify(!crate->Is_Valid(),"DropCrate no drop after duplicate destruction");
        GameActive = active;
        unit.IsInLimbo = true;
        center.Overlay = OVERLAY_NONE;
        Rule->WoodCrateImg = image;
        Map.Array[slot] = prior;
        Map.Array[slot-1] = previousNeighbor;
        Map.CellZones = oldZones;
        Map.CellSubzones = oldSub;
        Map.CellZoneCount = oldCount;
    }
    if (length <= slot) Map.Array.Resize(length);
    TacticalMap = oldView;
    Map.PlayRect = play;
    Map.LocalRect = local;
    Ground[LAND_CLEAR].Cost[SPEED_TRACK] = cost;
    Scen->RandomNumber = rng;
    player.UnitsLost = losses;
    site.Class = nullptr;
    site.House = nullptr;
    unit.Class = untouched.Class = nullptr;
    unit.House = untouched.House = nullptr;
}
