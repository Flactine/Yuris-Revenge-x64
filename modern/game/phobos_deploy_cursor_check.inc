// SPDX-License-Identifier: GPL-3.0-or-later
// Include at file scope after native game headers.
#include "crc.h"
#include "jumpjet.h"
#include "teleport.h"
#include "spawnmgr.h"

namespace YR::Tests {
struct JumpjetChecks {
    static void Run(void (*check)(bool,const char *), HouseClass &owner, CellClass &tile, int slot)
    {
        using Jet = JumpjetLocomotionClass;
        UnitTypeClass type("B06JET");
        type.JumpjetTurnRate = 8;
        type.JumpjetSpeed = 16;
        type.JumpjetClimb = 4;
        type.JumpjetWobbles = 1;
        type.JumpjetDeviation = 0;
        type.JumpjetNoWobbles = false;
        type.BalloonHover = false;
        struct Vehicle final : UnitClass {
            bool idle = false, stopped = false, inRange = false;
            Coord Fire_Coord(int, Point3D) const override { return Position; }
            bool Enter_Idle_Mode(bool, bool) override { idle = true; return true; }
            bool Stop_Driver() override { stopped = true; return false; }
            bool IsCloseEnoughToAttack(AbstractClass *) const override { return inRange; }
            ~Vehicle() override { NavCom = TarCom = nullptr; Class = nullptr; House = nullptr; IsInLimbo = true; }
        } unit;
        unit.Class = &type;
        unit.House = &owner;
        unit.IsInLimbo = false;
        unit.Position = Coord(tile.CellID, 512);
        unit.PrimaryFacing.Set(DIR_N);
        struct Motion final : Jet {
            Coord ordered = COORD_NONE;
            void STDMETHODCALLTYPE Move_To(CoordStruct coord) override { ordered = coord; }
        };
        auto *jet = new Motion;
        unit.Locomotion = static_cast<ILocomotion *>(jet);
        jet->Link_To_Object(&unit);
        check(jet->Facing.Current() == DirType(DIR_N), "B06 linking preserves jumpjet heading");
        unit.PrimaryFacing.Set(DIR_W);
        jet->Unlimbo();
        check(jet->Facing.Current() == DirType(DIR_W), "B06 placement replaces the previous heading");
        jet->IsMoving = true;
        jet->CurrentState = Jet::HOVERING;
        jet->HeadToCoord = unit.Position;
        jet->FlightLevel = unit.Position.Z;
        jet->Face_Target(DIR_S);
        check(jet->Facing.Desired() == DirType(DIR_S) && unit.SecondaryFacing.Desired() == DirType(DIR_S),
            "B06 stationary jumpjet turns its own locomotor toward a target");
        unit.NavCom = &tile;
        unit.Set_Mission(MISSION_MOVE);
        unit.FootClass::Do_MISSION_MOVE();
        check(unit.idle && jet->Is_Moving() && !jet->Is_Moving_Now(),
            "B06 hovering over the destination completes a move at altitude");
        type.IsTurretEquipped = true;
        unit.LastFireBulletFrame = Frame - Rule->GuardAreaTargetingDelay - 10;
        unit.PrimaryFacing.Set(DIR_N);
        unit.SecondaryFacing.Set(DIR_S);
        unit.Rotation_AI();
        check(unit.SecondaryFacing.Desired() == DirType(DIR_N),
            "B06 idle turret follows the body instead of facing the arrival cell");
        unit.SecondaryFacing.Set(DIR_W);
        type.TurretSpins = true;
        unit.EMPLockRemaining = 1;
        jet->CurrentWobble = 1;
        unit.Rotation_AI();
        jet->Movement_AI();
        check(unit.SecondaryFacing.Desired() == DirType(DIR_W) && !jet->CurrentWobble,
            "B06 EMP suspends both turret spin and hover wobble");
        unit.EMPLockRemaining = 0;
        unit.Rotation_AI();
        jet->Movement_AI();
        check(unit.SecondaryFacing.Desired() != DirType(DIR_W) && jet->CurrentWobble > 0,
            "B06 turret and wobble resume after EMP");
        jet->CurrentState = Jet::CRUISING;
        jet->Facing.Set(DIR_E);
        jet->Face_Target(DIR_N);
        check(jet->Facing.Desired() == DirType(DIR_E) && jet->Can_Fire() == FIRE_OK,
            "B06 cruising preserves travel direction and can fire");
        unit.Set_Mission(MISSION_HUNT);
        unit.MissionQueue = MISSION_GUARD;
        check(unit.Ready_To_Next_Mission(), "B06 moving berserk jumpjet can leave hunt for a stop order");
        unit.Set_Mission(MISSION_MOVE);
        check(!unit.Ready_To_Next_Mission(), "B06 ordinary jumpjet move still waits while cruising");
        type.BalloonHover = true;
        unit.TarCom = &tile;
        unit.Assign_Destination(nullptr, true);
        check(!unit.stopped && unit.Get_Mission() == MISSION_ATTACK,
            "B06 airborne vehicle pursues an out-of-range target");
        unit.inRange = true;
        unit.Assign_Destination(nullptr, true);
        check(unit.stopped, "B06 airborne vehicle stops when its target comes into range");
        unit.TarCom = unit.NavCom = nullptr;
        type.BalloonHover = false;
        CellClass previous;
        previous.CellID = tile.CellID + Cell(-1, 0);
        previous.Ramp = 0;
        previous.Height = 0;
        previous.IsUnderBridge = false;
        auto *saved = Map.Array[slot - 1];
        Map.Array[slot - 1] = &previous;
        unit.Position.X = tile.CellID.X * CELL_LEPTON_W - 1;
        type.SensorsSight = 1;
        unit.AddSensorsAt(previous.CellID);
        jet->HeadToCoord = unit.Position;
        jet->CurrentSpeed = jet->TargetSpeed = 8;
        jet->Movement_AI();
        check(tile.Is_Sensed(owner.HeapID) && !previous.Is_Sensed(owner.HeapID),
            "B06 crossing a cell boundary transfers jumpjet detector coverage");
        unit.RemoveSensorsAt(CELL_NONE);
        check(!tile.Is_Sensed(owner.HeapID), "B06 removing a jumpjet clears its last detector cell");
        Map.Array[slot - 1] = saved;
        jet->HeadToCoord = unit.Position;
        jet->CurrentSpeed = jet->TargetSpeed = 0;
        jet->FlightLevel = unit.Position.Z + 32;
        unit.IsCrashing = unit.IsAttackedByLocomotor = true;
        jet->Movement_AI();
        check(unit.Position.Z == jet->HeadToCoord.Z, "B06 a pulled crashing jumpjet stops climbing");
        unit.IsCrashing = unit.IsAttackedByLocomotor = false;
        jet->CurrentState = Jet::CRASHING;
        check(jet->Can_Fire() == FIRE_CANT, "B06 crashing jumpjet cannot fire");

        struct Rocketeer final : InfantryClass {
            bool inRange = false, stopped = false;
            bool Stop_Driver() override { stopped = true; return false; }
            bool IsCloseEnoughToAttack(AbstractClass *) const override { return inRange; }
            ~Rocketeer() override { NavCom = TarCom = nullptr; Class = nullptr; House = nullptr; }
        };
        InfantryTypeClass infantry("B06INF");
        infantry.JumpJet = infantry.BalloonHover = true;
        Rocketeer soldier;
        soldier.Class = &infantry;
        soldier.House = &owner;
        soldier.Locomotion = static_cast<ILocomotion *>(new Motion);
        soldier.Locomotion->Link_To_Object(&soldier);
        soldier.NavCom = soldier.TarCom = &tile;
        soldier.Set_Mission(MISSION_MOVE);
        soldier.Assign_Destination(nullptr, true);
        check(!soldier.stopped && soldier.NavCom == &tile && soldier.Get_Mission() == MISSION_ATTACK,
            "B06 jumpjet infantry keep approaching a distant target");
        soldier.inRange = true;
        soldier.Assign_Destination(nullptr, true);
        check(soldier.stopped, "B06 jumpjet infantry stop within attack range");

        struct Pad final : BuildingClass {
            using BuildingClass::BuildingClass;
            bool accept = false;
            Coord center{1030, 1050, 10};
            Coord Center_Coord() const override { return center; }
            Coord Destination_Coord(TechnoClass *) const override { return Coord(1600, 1100, 20); }
            RadioMessageType Receive_Message(RadioClass *, RadioMessageType msg, RadioMessageParam &) override {
                return msg == RADIO_CAN_LOAD && accept ? RADIO_ROGER : RADIO_NEGATIVE;
            }
        };
        BuildingTypeClass airfield("B06PAD");
        airfield.NumberOfDocks = 1;
        airfield.IsHasStupidGuardMode = false;
        airfield.IsHelipad = airfield.IsCanUnitReload = true;
        Pad pad(&airfield, &owner);
        jet->CurrentState = Jet::HOVERING;
        unit.FootClass::Assign_Destination(&pad, true);
        check(jet->ordered == Coord(1152, 1152, 10), "B06 non-docking order uses the building center cell");
        pad.accept = true;
        unit.FootClass::Assign_Destination(&pad, true);
        check(jet->ordered == Coord(1600, 1100, 20), "B06 accepted docking order keeps the pad offset");
        unit.NavCom = nullptr;
        struct Plane final : AircraftClass {
            bool In_Air() const override { return false; }
            bool Limbo() override {
                SpawnOwner->Detach(this, true);
                return IsInLimbo = true;
            }
            bool Unlimbo(Coord const &, Dir256) override { return true; }
            void Assign_Destination(AbstractClass *dest, bool) override { NavCom = dest; }
            RadioMessageType Receive_Message(RadioClass *, RadioMessageType msg, RadioMessageParam &) override {
                return msg == RADIO_PREPARED || msg == RADIO_NEED_TO_MOVE ? RADIO_ROGER : RADIO_NEGATIVE;
            }
            ~Plane() override { Class = nullptr; House = nullptr; }
        };
        AircraftTypeClass planeType("B06PLANE");
        planeType.MaxStrength = 100;
        Plane plane;
        plane.Class = &planeType;
        plane.House = &owner;
        plane.Strength = 75;
        plane.CurrentMission = MISSION_GUARD;
        pad.RadioLinks[0] = &plane;
        pad.Set_Mission(MISSION_GUARD);
        pad.Status = 1;
        pad.Do_MISSION_GUARD();
        check(pad.MissionQueue == MISSION_REPAIR, "B06 damaged full-ammo aircraft on its original pad requests repair");
        pad.RadioLinks[0] = nullptr;
        infantry.Occupier = true;
        soldier.Set_Mission(MISSION_CAPTURE);
        pad.Strength = 100;
        pad.IsActive = true;
        // Detach(false) queries the destination cell's sensors. The offset
        // test above uses a synthetic coordinate outside the populated tile.
        pad.center = Coord(tile.CellID);
        soldier.NavCom = &pad;
        soldier.Detach(&pad, false);
        check(soldier.NavCom == &pad, "D211 temporary disappearance preserves a pending garrison order");
        soldier.Detach(&pad, true);
        check(!soldier.NavCom, "D211 final removal clears a garrison destination even at full health");
        owner.Tracking_Remove(&pad);

        WeaponTypeClass launcher("B06SPAWN");
        launcher.Spawner = true;
        type.Weapons[0].Weapon = &launcher;
        SpawnManagerClass manager;
        manager.Owner = &unit;
        manager.SpawnType = &planeType;
        manager.Target = &tile;
        auto *node = new SpawnManagerClass::SpawnControl{};
        node->Unit = &plane;
        node->IsSpawnMissile = 1;
        node->Status = SPAWN_IDLE;
        manager.SpawnedNodes.Add(node);
        jet->CurrentState = Jet::CRUISING;
        manager.AI();
        check(node->Status == SPAWN_IDLE && !plane.NavCom, "B06 missile carrier waits during cruise");
        manager.UpdateTimer = 0;
        manager.Status = 0;
        jet->CurrentState = Jet::HOVERING;
        manager.AI();
        check(node->Status == SPAWN_PREPARING && plane.NavCom == &tile,
            "B06 stationary hovering carrier sends its missile to the assigned target");
        manager.UpdateTimer = 0;
        manager.Status = 0;
        manager.Target = manager.NewTarget = nullptr;
        manager.ReloadRate = 14;
        manager.RegenRate = 37;
        unit.SpawnManager = &manager;
        plane.SpawnOwner = &unit;
        plane.Position = unit.Position;
        plane.IsInLimbo = plane.IsKamikaze = false;
        node->IsSpawnMissile = 0;
        node->Status = SPAWN_RETURNING;
        manager.AI();
        check(node->Unit == &plane && node->Status == SPAWN_RELOADING && node->SpawnTimer.Value() == 14,
            "D212 returning aircraft remains attached while entering reload limbo");
        unit.Detach(&plane, false);
        check(node->Unit == &plane && node->Status == SPAWN_RELOADING,
            "D212 temporary disappearance preserves the living aircraft");
        unit.Detach(&plane, true);
        check(!node->Unit && node->Status == SPAWN_DEAD && node->SpawnTimer.Value() == 37,
            "D212 final expiry releases even a full-health spawn and starts regeneration");
        unit.SpawnManager = nullptr;
        plane.SpawnOwner = nullptr;
        node->Status = SPAWN_DEAD;
        node->Unit = nullptr;
        plane.NavCom = nullptr;
        type.Weapons[0].Weapon = nullptr;
    }
};

struct ChronoArrival {
    static void Run(void (*check)(bool, const char*), HouseClass &owner, CellClass &tile)
    {
        struct Traveller final : UnitClass {
            int marks = 0;
            void Set_Occupy_Bit(Coord const &) override { ++marks; }
            void Clear_Occupy_Bit(Coord const &) override {}
            Coord Center_Coord() const override { return PositionCoord; }
            ~Traveller() override { Class = nullptr; House = nullptr; IsInLimbo = true; }
        };
        UnitTypeClass type("D288UNIT");
        Traveller unit;
        unit.Class = &type;
        unit.House = &owner;
        unit.Position = Coord(tile.CellID, 0);
        unit.Strength = 100;
        unit.IsActive = true;
        unit.IsInLimbo = false;
        TeleportLocomotionClass teleport;
        teleport.Link_To_Object(&unit);
        const Rect play = Map.PlayRect;
        const bool traversable = tile.IsBridgeTraversable;
        // No bridge connection and no available terrain in the search radius.
        Map.PlayRect = Rect(0, 0, 0, 0);
        tile.IsUnderBridge = true;
        tile.IsBridgeTraversable = false;
        auto *zero = Map.Array[0];
        Map.Array[0] = nullptr;
        const auto invalid = InvalidCell.CellID;
        unit.ChronoDestCoords = unit.PositionCoord + Coord(10, 11, 0);
        const bool done = teleport.Clear_Arrival(unit.ChronoDestCoords, false);
        check(done && unit.ChronoDestCoords == unit.PositionCoord && !unit.marks,
            "D288 missing nearby tile keeps the original position without reserving the map origin");
        Map.Array[0] = zero;
        InvalidCell.CellID = invalid;
        tile.IsBridgeTraversable = traversable;
        tile.IsUnderBridge = false;
        Map.PlayRect = play;
        unit.marks = 0;
        unit.IsSinking = true;
        teleport.Clear_Arrival(unit.PositionCoord, false);
        check(!unit.marks, "D288 sinking objects leave no occupancy reservation");
        unit.marks = 0;
        unit.IsSinking = false;
        unit.Strength = 0;
        teleport.Clear_Arrival(unit.PositionCoord, false);
        check(!unit.marks, "D288 lethally damaged objects cannot retain an arrival reservation");
        unit.marks = 0;
        unit.Strength = 100;
        teleport.Clear_Arrival(unit.PositionCoord, false);
        check(unit.marks == 1, "D288 live objects still reserve a valid arrival");
        unit.ChronoDestCoords = unit.PositionCoord;
        teleport.Clear_Arrival(unit.PositionCoord, true);
        check(unit.marks == 2, "D288 final arrival reserves the destination exactly once");
        unit.unknown_280 = 4;
        teleport.Process();
        unit.IsInLimbo = true;
        teleport.Process();
        check(!unit.unknown_280 && unit.marks == 2, "D288 interrupted arrival cannot place an absent unit");
    }
};

struct DeployCursor {
    struct OneCell final : BuildingTypeClass {
        OneCell() : BuildingTypeClass("F06DEPLOY") {}
        Cell const *Occupy_List(bool = false) const override {
            static Cell const foundation[] = {Cell(0,0), REFRESH_EOL};
            return foundation;
        }
    };
    static void Run(void (*check)(bool,const char *), HouseClass &owner)
    {
        const auto oldRect = Map.PlayRect;
        const auto oldDebug = Debug_Map;
        const auto oldInit = ScenarioInit;
        const auto oldSession = Session.Type;
        const auto oldCost = Ground[LAND_CLEAR].Cost[SPEED_TRACK];
        const int oldLength = Map.Array.Length();
        constexpr int slot = 20 + 20 * MAP_CELL_W;
        if (oldLength <= slot) Map.Array.Resize(slot+1);
        auto *oldCell = oldLength > slot ? Map.Array[slot] : nullptr;
        CellClass tile;
        tile.CellID = Cell(20,20);
        tile.Land = LAND_CLEAR;
        tile.Overlay = OVERLAY_NONE;
        tile.Ramp = 0;
        tile.Height = 0;
        tile.IsMapped = false;
        Map.Array[slot] = &tile;
        Map.PlayRect = Rect(0,0,20,30);
        Debug_Map = true;
        ScenarioInit = 0;
        Session.Type = GAME_NORMAL;
        Ground[LAND_CLEAR].Cost[SPEED_TRACK] = 1;
        tile.IsUnderBridge = false;
        ChronoArrival::Run(check, owner, tile);
        JumpjetChecks::Run(check, owner, tile, slot);
        UnitTypeClass unitType("F06MCV");
        OneCell foundation;
        foundation.Speed = SPEED_TRACK;
        auto make = []<class T>() { return new (new unsigned char[sizeof(T)]{}) T(NoInitClass()); };
        auto *self = make.operator()<UnitClass>();
        auto *other = make.operator()<UnitClass>();
        auto *building = make.operator()<BuildingClass>();
        self->Class = other->Class = &unitType;
        self->House = other->House = building->House = &owner;
        building->Class = &foundation;
        self->AbstractFlags = other->AbstractFlags = building->AbstractFlags = 7;
        const int oldStrength = unitType.MaxStrength, oldBuildingStrength = foundation.MaxStrength;
        unitType.MaxStrength = foundation.MaxStrength = 100;
        self->Strength = 29;
        building->Set_Health_Ratio(self->Get_Health_Ratio());
        self->Set_Health_Ratio(building->Get_Health_Ratio());
        check(self->Strength == 29 && building->Strength == 29,
            "D297 a damaged vehicle retains its exact health through a same-strength deployment");
        foundation.MaxStrength = 150;
        building->Set_Health_Ratio(self->Get_Health_Ratio());
        check(building->Strength == 44, "D297 deploy rounds fractional health to the nearest point");
        building->Strength = 25;
        self->Set_Health_Ratio(building->Get_Health_Ratio());
        check(self->Strength == 17, "D297 undeploy rounds independently of the direction of conversion");
        self->Set_Health_Ratio(0.001);
        check(self->Strength == 1, "D297 a living unit retains at least one point");
        self->Set_Health_Ratio(0);
        building->Set_Health_Ratio(1);
        check(self->Strength == 0 && building->Strength == 150, "D297 zero and full health stay exact");
        unitType.MaxStrength = oldStrength;
        foundation.MaxStrength = oldBuildingStrength;
        building->Strength = 0;
        self->Position = other->Position = building->Position = Coord(tile.CellID);
        self->Position.Z = other->Position.Z = Map.Get_Height_GL(self->Position);
        self->IsOccupyingCell = other->IsOccupyingCell = true;
        self->IsOnBridge = other->IsOnBridge = false;
        tile.IsUnderBridge = false;
        tile.OccupierPtr = self;
        tile.Flag.Composite = 0x20;
        auto digest = [&] {
            CRCEngine crc;
            crc(&tile, sizeof(tile)); crc(self,sizeof(*self)); crc(other,sizeof(*other));
            return crc();
        };
        // The former cursor path calls Mark UP/DOWN, which in turn removes
        // and reinserts cell occupiers. Exercise those native operations with
        // another vehicle before self, so the destructive side effect is visible.
        tile.OccupierPtr = other;
        other->Next = self;
        const auto legacyBefore = digest();
        tile.Occupy_Up(self);
        check(tile.OccupierPtr == other && !tile.Flag.Occupy.Vehicle,
            "F06 legacy cursor removal clears the vehicle bit despite another occupier");
        tile.Occupy_Down(self);
        check(legacyBefore != digest() && tile.OccupierPtr == self && self->Next == other,
            "F06 legacy cursor reinsertion changes the cell chain and state CRC");
        tile.OccupierPtr = other;
        other->Next = self;
        self->Next = nullptr;
        const auto blockedBefore = digest();
        check(!foundation.Legal_Placement_Except(tile.CellID,nullptr,self) && blockedBefore == digest() &&
            tile.OccupierPtr == other && other->Next == self && tile.Flag.Occupy.Vehicle,
            "F06 read-only cursor rejects another occupier without legacy state corruption");
        tile.OccupierPtr = self;
        other->Next = nullptr;
        const auto before = digest();
        check(!foundation.Legal_Placement(tile.CellID,nullptr) &&
            foundation.Legal_Placement_Except(tile.CellID,nullptr,self),
            "F06 deployment cursor ignores its own vehicle without allowing ordinary placement");
        check(before == digest() && tile.OccupierPtr == self && !self->Next && tile.Flag.Composite == 0x20,
            "F06 deployment placement query leaves cell and object CRC and occupation unchanged");
        self->Next = other;
        check(!foundation.Legal_Placement_Except(tile.CellID,nullptr,self) && self->Next == other,
            "F06 deployment cursor preserves another vehicle in the same cell chain");
        self->Next = building;
        check(!foundation.Legal_Placement_Except(tile.CellID,nullptr,self),
            "F06 deployment cursor keeps an overlapping building as an obstacle");
        self->Next = nullptr;
        tile.Flag.Composite = 0x21;
        check(!foundation.Legal_Placement_Except(tile.CellID,nullptr,self),
            "F06 deployment cursor cannot discard infantry reservation bits");
        tile.Flag.Composite = 0x20;
        self->IsOccupyingCell = false;
        const auto reservationBefore = digest();
        check(!foundation.Legal_Placement_Except(tile.CellID,nullptr,self) &&
            reservationBefore == digest() && tile.Flag.Occupy.Vehicle,
            "F06 a non-occupying deployer cannot discard a vehicle reservation");
        self->IsOccupyingCell = true;
        self->IsOnBridge = true;
        check(!foundation.Legal_Placement_Except(tile.CellID,nullptr,self),
            "F06 bridge deployer cannot discard ground vehicle reservation bits");
        self->IsOnBridge = false;
        Ground[LAND_CLEAR].Cost[SPEED_TRACK] = 0;
        check(!foundation.Legal_Placement_Except(tile.CellID,nullptr,self),
            "F06 deployment exclusion retains terrain movement restrictions");
        Ground[LAND_CLEAR].Cost[SPEED_TRACK] = 1;
        foundation.Speed = SPEED_NONE;
        tile.Ramp = 1;
        check(!foundation.Legal_Placement_Except(tile.CellID,nullptr,self),
            "F06 deployment exclusion retains ordinary ramp building restrictions");
        tile.OccupierPtr = nullptr;
        self->Next = nullptr;
        Technos.Delete(self); Technos.Delete(other); Technos.Delete(building);
        delete [] reinterpret_cast<unsigned char*>(self);
        delete [] reinterpret_cast<unsigned char*>(other);
        delete [] reinterpret_cast<unsigned char*>(building);
        Map.Array[slot] = oldCell;
        if (oldLength <= slot) Map.Array.Resize(oldLength);
        Ground[LAND_CLEAR].Cost[SPEED_TRACK] = oldCost;
        Map.PlayRect = oldRect;
        Debug_Map = oldDebug;
        ScenarioInit = oldInit;
        Session.Type = oldSession;
    }
};
}
