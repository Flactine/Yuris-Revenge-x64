// SPDX-License-Identifier: GPL-3.0-or-later
#include "jumpjet.h"
#include "terrain.h"

namespace YR::Tests {
// Use the native unlink operation, but keep victims alive for assertions.
template<class Base>
struct DropOccupant : Base {
    using Base::Base;
    TechnoClass *killer = nullptr;
    HouseClass *credit = nullptr;
    int removed = 0, hits = 0;
    void RegisterDestruction(TechnoClass *source) override { killer = source; }
    void Record_The_Kill(HouseClass *house) override { credit = house; }
    bool Occupies_Cells() const override { return false; }
    bool Mark(MarkType mark) override {
        if (mark == MARK_UP) this->Get_Cell_Ptr()->Occupy_Up(this, this->IsOnBridge);
        return true;
    }
    bool Limbo() override { return true; }
    void Delete_Me() override { ++removed; }
    ResultType Take_Damage(int &damage, int, WarheadTypeClass const *warhead, TechnoClass *source,
        bool forced, bool, HouseClass *house) override {
        ++hits;
        if (forced && damage == this->Strength && warhead == Rule->CrushWarhead) {
            killer = source;
            credit = house;
        }
        return RESULT_NONE;
    }
};
}

static void PhobosFallingChecks(HouseClass &owner)
{
    using YR::Tests::DropOccupant;
    const auto play = Map.PlayRect;
    const int length = Map.Array.Length();
    constexpr int slot = 4 + 4 * MAP_CELL_W;
    if (length <= slot) Map.Array.Resize(slot + 1);
    auto *saved = length > slot ? Map.Array[slot] : nullptr;
    CellClass tile;
    tile.CellID = Cell(4, 4);
    tile.Height = tile.Ramp = 0;
    tile.IsUnderBridge = false;
    tile.Land = LAND_CLEAR;
    Map.Array[slot] = &tile;
    Map.PlayRect = Rect(0, 0, 4, 8);

    UnitTypeClass tank("D266TANK");
    tank.JumpjetCrash = 2;
    tank.JumpJet = false;
    InfantryTypeClass soldier("D266INF");
    TerrainTypeClass tree("D266TREE");
    tree.IsImmune = true;
    tree.MaxStrength = 50;
    AircraftTypeClass aircraft("D266AIR");
    struct Drop final : DropOccupant<UnitClass> {
        int crashes = 0, landings = 0;
        LayerType In_Which_Layer() const override { return LAYER_NONE; }
        bool Mark(MarkType) override { return true; }
        void Set_Coord(Coord const &coord) override { Position = coord; }
        MoveType Can_Enter_Cell(CellClass const *, FacingType, int, CellClass const *, bool) const override {
            return MOVE_OK;
        }
        void Assign_Destination(AbstractClass *, bool) override { ++landings; }
        bool INoticeSink_Unknown(DWORD event, DWORD) override { if (event == 0x117C) ++crashes; return true; }
    } drop;
    UnitClass magnet;
    DropOccupant<InfantryClass> first, last;
    DropOccupant<TerrainClass> terrain(&tree, CELL_NONE);
    DropOccupant<AircraftClass> plane;
    plane.Class = &aircraft;
    first.Class = last.Class = &soldier;
    drop.Class = magnet.Class = &tank;
    drop.House = magnet.House = &owner;
    drop.IsBeingManipulated = drop.IsAttackedByLocomotor = true;
    JumpjetLocomotionClass motion;
    motion.Link_To_Object(&drop);
    drop.Position = Coord(tile.CellID, 1);
    first.Position = last.Position = plane.Position = terrain.Position = Coord(tile.CellID);
    drop.BeingManipulatedBy = &magnet;
    tile.OccupierPtr = &drop;
    drop.Next = &first;
    first.Next = &terrain;
    terrain.Next = &plane;
    plane.Next = &last;
    motion.Process_Crashing();
    Check(first.removed == 1 && last.removed == 1 && first.killer == &magnet && last.killer == &magnet,
        "D266 a magnetic drop crushes infantry on both sides of a blocker and credits the attacker");
    Check(tile.OccupierPtr == &drop && drop.Next == &terrain && terrain.Next == &plane && !plane.Next &&
        !terrain.removed && !terrain.hits && !plane.removed && !plane.hits,
        "D266 immune terrain and an aircraft survive in their original cell order");
    Check(drop.crashes == 1 && !drop.landings, "D266 a buried aircraft blocks the vehicle landing");

    tree.IsImmune = false;
    drop.Position.Z = 1;
    drop.BeingManipulatedBy = nullptr;
    drop.ChronoWarpedByHouse = &owner;
    tile.OccupierPtr = &terrain;
    terrain.Next = &drop;
    drop.Next = &first;
    first.Next = nullptr;
    motion.Process_Crashing();
    Check(terrain.hits == 1 && terrain.killer == &drop && terrain.credit == &owner &&
        first.removed == 2 && first.credit == &owner, "D266 terrain damage and infantry kills retain house credit");
    Check(drop.landings == 1 && !drop.removed && !drop.hits && terrain.Next == &drop && !drop.Next,
        "D266 the falling vehicle never blocks or crushes itself inside the chain");

    terrain.Next = nullptr;
    drop.Position.Z = BRIDGE_LEPTON_HEIGHT + 1;
    drop.ChronoWarpedByHouse = nullptr;
    tile.IsUnderBridge = true;
    tile.OccupierPtr = &first;
    tile.BridgeOccupierPtr = &last;
    last.IsOnBridge = true;
    motion.Process_Crashing();
    Check(drop.IsOnBridge && drop.landings == 2 && tile.OccupierPtr == &first && !tile.BridgeOccupierPtr &&
        first.removed == 2 && last.removed == 2 && last.killer == &drop,
        "D266 bridge impact crushes only deck infantry and falls back to the vehicle for credit");

    tile.OccupierPtr = tile.BridgeOccupierPtr = nullptr;
    drop.Class = magnet.Class = nullptr;
    drop.House = magnet.House = nullptr;
    first.Class = last.Class = nullptr;
    plane.Class = nullptr;
    Map.Array[slot] = saved;
    if (length <= slot) Map.Array.Resize(length);
    Map.PlayRect = play;
}
