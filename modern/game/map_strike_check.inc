// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/map_strike.h"
#include "game/engine_super.h"
#include "game/extensions/map_rules.h"
#include "persistence/policy_block.h"
#include <memory>

static void CheckMapStrike()
{
    Verify(GameExtensions::MapStrike::Available() && NativeSave::VariableVersion() >= 14,
        "505/506 map strike negotiated");
    const auto play = Map.PlayRect, local = Map.LocalRect;
    const auto random = Scen->RandomNumber;
    const auto waypoint = Scen->Get_Waypoint_Cell(105);
    const auto houseSlot = Scen->HouseIndices[0];
    const int length = Map.Array.Length();
    CellClass tile;
    tile.CellID = Cell(9,10);
    const int slot = tile.CellID.X + tile.CellID.Y * MAP_CELL_H;
    if (length <= slot) Map.Array.Resize(slot + 1);
    auto* priorTile = length <= slot ? nullptr : Map.Array[slot];
    Map.Array[slot] = &tile;
    Map.PlayRect = Rect(0,0,13,14);
    Map.LocalRect = Rect(2,2,8,7);
    Scen->Set_Waypoint(105,tile.CellID);
    {
        SuperWeaponTypeClass type("P5STRIKE");
        type.Type = SUPER_FORCE_SHIELD;
        type.SW.Outage = 17;
        type.SW.Radar = 0;
        type.SW.Animation = -1;
        type.SW.Sound = -1;
        type.SW.Amount = -500;
        type.StartSound = type.ActivationSound = -1;
        HouseTypeClass country("P5FIRE");
        auto owner = std::make_unique<HouseClass>(&country);
        Scen->HouseIndices[0] = owner->HeapID;
        auto& sw = *owner->SuperWeapon[type.HeapID];
        sw.IsPresent = sw.IsReady = false;
        sw.Control = 93;
        owner->Credits = 23;
        char row[192]{}, expected[192]{}, built[192]{};
        sprintf_s(row, "2,505,0,0,%d,4475,9,10,A,506,0,0,%d,%d,105,0,A",
            type.HeapID, type.HeapID, country.House);
        strcpy_s(expected, row+2);
        strtok(row,",");
        TActionClass cell, point;
        cell.Read_INI();
        point.Read_INI();
        cell.Build_INI_Entry(built);
        strcat_s(built,",");
        point.Build_INI_Entry(built);
        Verify(!strcmp(expected,built), "505/506 preserve adjacent action parameters and numeric waypoint");
        const auto run = [&](TActionClass& op) {
            owner->PowerBlackoutTimer = 0;
            Verify(op(nullptr,nullptr,nullptr,CELL_NONE), "trigger chain continues after strike");
            return int(owner->PowerBlackoutTimer);
        };
        const auto digest = [](const TActionClass& op) {
            CRCEngine crc;
            op.Compute_CRC(crc);
            return crc();
        };
        const auto before = digest(cell);
        const auto seed = Scen->RandomNumber.Diagnostic_State_Hash();
        Verify(run(cell) == 17 && !sw.IsPresent && !sw.IsReady && int(sw.Control) == 93 &&
            !sw.ShotsFired && !sw.Firing && owner->Credits == 23, "505 executes native ungranted effect with preserved cooldown and funds");
        sw.IsPresent = sw.IsReady = sw.IsOneTime = true;
        Verify(run(point) == 17 && sw.IsReady && sw.IsPresent && sw.IsOneTime && int(sw.Control) == 93,
            "506 executes waypoint over 100 without consuming a one-shot weapon");
        cell.TriggerRect.Height = INT_MAX;
        Verify(before != digest(cell) && !run(cell), "505 target checksum and invalid fixed coordinate");
        cell.TriggerRect.Width = -1;
        Verify(!run(cell), "505 impossible fixed axis never retries");
        cell.TriggerRect.Height = -1;
        cell.TriggerRect.X = INT_MAX;
        Verify(!run(cell), "505 invalid weapon skipped before random draws");
        cell.TriggerRect.X = type.HeapID;
        Scen->HouseIndices[0] = -1;
        Verify(!run(cell), "505 empty MP slot skipped before random draws");
        point.TriggerRect.Width = INT_MAX;
        Verify(!run(point) && seed == Scen->RandomNumber.Diagnostic_State_Hash(),
            "invalid strikes and fixed locations consume no scenario random numbers");
        point.TriggerRect.Width = 105;
        sw.Firing = true;
        Verify(!run(point) && sw.Firing, "506 cannot recursively fire the same weapon");
        sw.Firing = false;
        // Draw from the actual scenario stream and register just the expected
        // cell. Width 13, LocalRect (2,2,8,7) gives D=-8..6 and S=18..33.
        Scen->HouseIndices[0] = owner->HeapID;
        auto expectedRandom = Scen->RandomNumber;
        const int diff = expectedRandom(-8,6);
        const int sum = 18 + (diff % 2 != 0) + 2*expectedRandom(0,7);
        CellClass sampled;
        sampled.CellID = Cell((sum+diff)/2, (sum-diff)/2);
        const int sampledSlot = sampled.CellID.X + sampled.CellID.Y * MAP_CELL_H;
        const int initial = Map.Array.Length();
        if (initial <= sampledSlot) Map.Array.Resize(sampledSlot + 1);
        auto* previous = initial <= sampledSlot ? nullptr : Map.Array[sampledSlot];
        Map.Array[sampledSlot] = &sampled;
        Verify(run(cell) == 17 && Scen->RandomNumber.Diagnostic_State_Hash() ==
            expectedRandom.Diagnostic_State_Hash(), "505 uses the exact synchronized sample and draw count");
        Map.Array[sampledSlot] = previous;
        if (initial <= sampledSlot) Map.Array.Resize(initial);
        Map.LocalRect = Rect(3,2,1,1);
        Verify(!run(point), "506 outside current local radar skipped");
    }
    Map.Array[slot] = priorTile;
    if (length <= slot) Map.Array.Resize(length);
    Scen->Set_Waypoint(105,waypoint);
    Scen->HouseIndices[0] = houseSlot;
    Scen->RandomNumber = random;
    Map.PlayRect = play;
    Map.LocalRect = local;
}
