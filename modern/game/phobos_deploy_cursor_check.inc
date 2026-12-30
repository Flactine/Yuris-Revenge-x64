// SPDX-License-Identifier: GPL-3.0-or-later
// Include at file scope after native game headers.
#include "crc.h"
#include "jumpjet.h"
#include "teleport.h"
#include "game/ecs/unit_draw.h"
#include "game/ecs/aircraft_draw.h"
#include "game/ecs/infantry_draw.h"
#include "game/ecs/building_draw.h"
#include "spawnmgr.h"

namespace YR::Tests {
struct JumpjetChecks {
    static void Run(void (*check)(bool,const char *), HouseClass &owner, CellClass &tile, int slot)
    {
        using Jet = JumpjetLocomotionClass;
        UnitTypeClass type("B06JET");
    type.MaxSpeed = MPHType(24);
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
        {
            const auto oldZ = unit.Position.Z;
            const bool down = unit.IsDown, span = tile.IsUnderBridge, falling = unit.IsFalling;
            const bool occupied = unit.IsOnBridge;
            unit.IsDown = true;
            unit.IsFalling = unit.IsOnBridge = false;
            tile.IsUnderBridge = true;
            unit.Position.Z = Map.Get_Height_GL(unit.Position) + BRIDGE_LEPTON_HEIGHT;
            check(jet->In_Which_Layer() == LAYER_GROUND, "E7 unregistered jumpjet at deck height touches the deck");
            unit.IsFalling = true;
            check(jet->In_Which_Layer() != LAYER_GROUND, "E7 falling jumpjet does not snap to the deck");
            unit.IsFalling = false;
            unit.IsOnBridge = true;
            unit.Position.Z += BRIDGE_LEPTON_HEIGHT;
            check(jet->In_Which_Layer() != LAYER_GROUND, "E7 registered jumpjet subtracts the deck only once");
            unit.IsOnBridge = occupied;
            unit.IsFalling = falling;
            tile.IsUnderBridge = span;
            unit.IsDown = down;
            unit.Position.Z = oldZ;
        }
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
            ObjectTypeClass* mask = nullptr;
            bool IsClearlyVisibleTo(HouseClass *) const override { return !mask; }
            ObjectTypeClass* GetDisguise(bool) const override { return mask; }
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
        {
            auto* viewer = PlayerPtr;
            PlayerPtr = &owner;
            InfantryTypeClass disguise("E7MASK");
            soldier.Position = tile.Center_Coord();
            soldier.Position.X -= 64;
            soldier.TarCom = &tile;
            soldier.PrimaryFacing.Set(DIR_N);
            soldier.Doing = DoType(4);
            soldier.Animation.Set_Stage(5);
            auto& firing = infantry.DoControls[4];
            firing.Frame = 30;
            firing.Jump = 3;
            firing.Count = 3;
            infantry.JumpJetTurn = false;
            check(soldier.Shape_Number() == 30 + 2 + 3 * 5,
                "E7 a jumpjet facing north draws its eastward target row when JumpJetTurn is off");
            infantry.JumpJetTurn = true;
            check(soldier.Shape_Number() == 30 + 2 + 3 * 7,
                "E7 turning jumpjet infantry use their own north row");
            infantry.JumpJetTurn = false;
            soldier.TarCom = nullptr;
            check(soldier.Shape_Number() == 53, "E7 loss of target restores the body row");
            disguise.DoControls[4].Frame = 90;
            disguise.DoControls[4].Count = 2;
            soldier.mask = &disguise;
            check(soldier.Shape_Number() == 91, "E7 disguise selects its own sequence, length and zero stride");
            soldier.mask = &type;
            check(soldier.Shape_Number() == 0, "E7 a vehicle disguise cannot be indexed as infantry controls");
            soldier.mask = nullptr;
            check(soldier.Shape_Number() == 53, "E7 disguise removal takes effect without a simulation tick");
            soldier.Doing = DO_NOTHING;
            infantry.DoControls[DO_STAND_READY].Frame = 72;
            infantry.DoControls[0x10].Frame = 89;
            const auto land = tile.Land;
            tile.Land = LAND_WATER;
            soldier.IsOnBridge = false;
            const int swimming = soldier.Shape_Number();
            soldier.IsOnBridge = true;
            check(swimming == 89 && soldier.Shape_Number() == 72,
                "E7 idle infantry switch from treading water to standing on the same bridge tile");
            tile.Land = land;
            PlayerPtr = viewer;
        }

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
            Coord reserved{};
            void Set_Occupy_Bit(Coord const &at) override { reserved = at; ++marks; }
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
        const int ground = Map.Get_Height_GL(unit.ChronoDestCoords);
        check(!unit.IsOnBridge && unit.reserved.Z == ground, "E7 reservation follows ground height");
        tile.IsUnderBridge = true;
        teleport.Clear_Arrival(unit.ChronoDestCoords, true);
        check(unit.IsOnBridge && unit.marks == 3 && unit.reserved.Z == ground + BRIDGE_LEPTON_HEIGHT,
              "E7 bridge reservation raises the destination exactly once");
        tile.IsUnderBridge = false;
        teleport.Clear_Arrival(unit.ChronoDestCoords, true);
        check(!unit.IsOnBridge && unit.marks == 4 && unit.reserved.Z == ground,
              "E7 next reservation samples the current layer");
        unit.unknown_280 = 4;
        teleport.Process();
        unit.IsInLimbo = true;
        teleport.Process();
        check(!unit.unknown_280 && unit.marks == 4, "D288 interrupted arrival cannot place an absent unit");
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
        {
            using YR::ECS::SpatialLayer;
            struct Surface { int Height; bool IsUnderBridge; };
            const Surface ramp{BRIDGE_CELL_HEIGHT,false}, span{0,true}, river{0,false};
            const SpatialLayer ground{false}, deck{true};
            check(ground.Cross(ramp,span) && deck.Cross(span,span) && !deck.Cross(span,ramp),
                "E7 ground locomotors enter, cross and leave a level bridge");
            check(!ground.Cross(river,span) && !ground.Cross(span,span) && !ground.Cross(span,river),
                "E7 movement under a bridge stays on the lower layer");
            int reads=0;
            const auto high=[&] { ++reads; return BRIDGE_LEPTON_HEIGHT; };
            check(!ground.Hover(false,high) && deck.Hover(true,high) && !deck.Hover(false,high) && !reads,
                "E7 hover checks altitude only on deck entry");
            check(ground.Hover(true,high) && reads==1 &&
                !ground.Hover(true,[] { return BRIDGE_LEPTON_HEIGHT-1; }), "E7 hover deck threshold is inclusive");
            reads=0;
            const auto bridge=[&] { ++reads; return true; };
            check(!ground.FlightOffset(BRIDGE_LEPTON_HEIGHT-1,bridge) &&
                !deck.FlightOffset(BRIDGE_LEPTON_HEIGHT,bridge) && !reads,
                "E7 flight below the deck or already deck-relative needs no tile query");
            check(ground.FlightOffset(BRIDGE_LEPTON_HEIGHT,bridge)==BRIDGE_LEPTON_HEIGHT && reads==1,
                "E7 airborne unit reaches a deck without occupying it");
        }
        {
            using namespace YR::ECS;
            const Point2D pixel(94,42);
            const auto ground = UnitDrawOrigin::Read(pixel, 6, false);
            const auto aboard = UnitDrawOrigin::Read(pixel, 6, true);
            const auto unloaded = UnitDrawOrigin::Read(pixel, 6, false);
            check(aboard.raw == ground.raw && aboard.raw.Y == 36 && aboard.body.Y == 50 &&
                unloaded.body == ground.raw && aboard.body.Y - UnitDrawOrigin::TransportOffset(true) == 36,
                "E7 transport offsets disappear on unload at an unchanged projected center");
            check(aboard.Hook(Point2D(100,80), Point2D(96,97)) == Point2D(90,67),
                "E7 suspended art retains clip, ion blast and relative hook offsets");
            struct Direction { DirType value; DirType Current() const { return value; } };
            struct Actor { Direction PrimaryFacing, SecondaryFacing; };
            Actor actor{{DirType(0)}, {DirType(1023)}};
            const auto before = UnitDrawFacing::Read(actor);
            actor.SecondaryFacing.value = DirType(1024);
            const auto after = UnitDrawFacing::Read(actor);
            check(before.RelativeYaw() == 0 && after.RelativeYaw() != 0 &&
                UnitDrawFacing::ShapeFacing(before.turret) == 4 &&
                UnitDrawFacing::ShapeFacing(after.turret) == 5 &&
                UnitDrawFacing::ShapeFacing(DirType(65535)) == 4,
                "E7 native facing keeps the exact 32-way boundary across a pivot callback and wrap");
            check(!UnitDrawFacing::BarrelAbove(DirType(8191)) && UnitDrawFacing::BarrelAbove(DirType(8192)) &&
                UnitDrawFacing::BarrelAbove(DirType(40959)) && !UnitDrawFacing::BarrelAbove(DirType(40960)),
                "E7 barrel ordering uses native quadrants independently of shape frames");
            struct Surface {
                bool IsUnderBridge, IsBridgeEastWest, IsOvershadowed;
                int Brightness;
                FacingType neighbor;
                Surface Adjacent_Cell(FacingType which) const {
                    auto next = *this;
                    next.IsUnderBridge = which == neighbor;
                    return next;
                }
            };
            Surface span{true,true,false,120,FACING_N};
            const Surface terrain{false,false,true,900,FACING_W};
            int weatherReads=0, airReads=0;
            auto sample = [&](bool deck, int agl, bool flying) {
                return UnitDrawLight::Read(SpatialLayer{deck}, agl, span, terrain,
                    [&] { ++weatherReads; return 25; }, [&] { ++airReads; return flying; });
            };
            const auto below = sample(false,0,false);
            const auto above = sample(true,0,false);
            check(above.Brightness(8) == 1008 && below.Brightness(8) == 408 && weatherReads == 1 && airReads == 1,
                "E7 a deck change alone selects span lighting and retains the virtual cell brightness");
            span.IsBridgeEastWest = false;
            check(sample(true,0,true).Brightness(0) == 900 && weatherReads == 1 && airReads == 2,
                "E7 incomplete west span falls back to airborne terrain light");
            span.neighbor = FACING_W;
            check(!UnitDrawLight::OverSpan({true},-1,span) &&
                !UnitDrawLight::OverSpan({false},BRIDGE_LEPTON_HEIGHT-1,span) &&
                UnitDrawLight::OverSpan({false},BRIDGE_LEPTON_HEIGHT,span),
                "E7 carried vehicle shadow and lighting share the continuous span height");
        }
        {
            using namespace YR::ECS;
            const auto origin = AircraftDrawOrigin::Read({50,61}, {2,-3}, 77, 40);
            check(origin.body == Point2D(52,58) && origin.frame == 37 &&
                AircraftDrawOrigin::Read({0,0}, {0,0}, 9, 0).frame < 0 &&
                AircraftDrawOrigin::Read({0,0}, {0,0}, 9, -1).frame < 0,
                "E7 aircraft keep long HVA frames and reject empty clips before modulo");
            struct Span {
                bool IsUnderBridge, IsBridgeEastWest;
                FacingType neighbor;
                mutable int heights = 0, adjacent = 0;
                int Get_Height(const Coord& p) const { ++heights; return p.X == 75 && p.Y == 31 ? 33 : 0; }
                Span Adjacent_Cell(FacingType face) const {
                    ++adjacent;
                    return {face == neighbor, false, FACING_N};
                }
            } span{true,true,FACING_N};
            const int bridge = BRIDGE_LEPTON_HEIGHT;
            const auto read = [&](bool deck, int aboveGround) {
                return AircraftReceiver::Read({Coord(75,31,33 + aboveGround), {deck}}, span);
            };
            const auto below = read(false,bridge-1);
            check(!below.span && below.Z() == 33 && below.clearance == bridge-1 &&
                span.heights == 1 && !span.adjacent,
                "E7 low aircraft sample their slope once without a neighbor query");
            const auto over = read(false,bridge+9);
            const auto on = read(true,bridge);
            check(over.span && over.Z() == 33 + bridge && over.clearance == 9 &&
                on.span && !on.clearance && span.heights == 3 && span.adjacent == 2,
                "E7 airborne and deck occupants lift the receiver exactly once");
            check(!read(true,bridge-1).span && span.adjacent == 2,
                "E7 negative deck-relative altitude falls back to terrain");
            span.IsBridgeEastWest = false;
            const auto broken = read(true,bridge+4);
            span.neighbor = FACING_W;
            check(!broken.span && broken.clearance == bridge+4 && read(false,bridge).span,
                "E7 broken and intact west spans at the inclusive deck threshold");
            struct Camera {
                int projects = 0, lifts = 0;
                bool Coord_To_Pixel(const Coord& p, Point2D& pixel) {
                    ++projects;
                    pixel = Point2D(p.X, p.Y+p.Z);
                    return false;
                }
                int Z_Lepton_To_Pixel(int z) { ++lifts; return z == BRIDGE_LEPTON_HEIGHT ? 17 : 0; }
            } camera;
            check(over.Project(camera) == Point2D(75,47) && below.Project(camera) == Point2D(75,64) &&
                camera.projects == 2 && camera.lifts == 1,
                "E7 shadow projects terrain before rounded deck lift even outside the viewport");
            const AircraftLight lowLight{2*LEVEL_LEPTON_H-1, 37, 610};
            const AircraftLight high{2*LEVEL_LEPTON_H, 37, 610};
            check(lowLight.Native() == 610 && high.Native() == 647 && lowLight.base == high.base,
                "E7 aircraft lighting rounds altitude before applying level light");
        }
        {
            using namespace YR::ECS;
            int directions = 0;
            auto facing = [&] { ++directions; return 3; };
            DoInfoStruct sequence{};
            sequence.Frame = 16;
            const auto stationary = InfantryFrame::Read(sequence, 11, facing);
            check(stationary.Number() == 16 && !directions, "E7 zero stride and count require no direction lookup");
            sequence.Count = 4;
            sequence.Jump = 7;
            int stage = 11;
            const InfantryWalkFrame walk{stage, sequence.Count, 6, 64};
            check(walk.Try([](int s, int n, int row, int limit) {
                return s == 11 && n == 4 && row == 6 ? limit-1 : -1;
            }) == 63, "E7 walking fire receives a raw stage and accepts the final SHP frame");
            const int rejected = walk.Try([&](int, int, int, int limit) { stage = 12; return limit; });
            const auto native = InfantryFrame::Read(sequence, stage, facing);
            sequence.Frame = 0;
            check(rejected == -1 && walk.Try([](int,int,int,int) { return -2; }) == -1 &&
                native.Number() == 37 && directions == 1,
                "E7 rejected walking frames fall back to a detached post-callback sequence");
            int levels = 0, tiles = 0;
            auto level = [&] { ++levels; return 15; };
            const int half = BRIDGE_LEPTON_HEIGHT / 2;
            const auto low = InfantryLighting::Read({false}, half, 810, true, level);
            check(low.Brightness(7) == 317 && !levels, "E7 infantry exactly at half span remain shaded");
            const auto high = InfantryLighting::Read({false}, half+1, 810, true, level);
            check(high.Brightness(7) == 832 && levels == 1, "E7 airborne infantry use target light and complete height levels");
            const auto deck = InfantryLighting::Read({true}, 0, 810, true, level);
            check(deck.Brightness(7) == 817 && levels == 1, "E7 deck infantry bypass ground shade and zero-level weather");
            struct Span {
                bool IsUnderBridge, IsBridgeEastWest;
                Span Adjacent_Cell(FacingType f) const { return {f == FACING_N, false}; }
            } span{true,true};
            auto surface = [&]() -> const Span& { ++tiles; return span; };
            const auto jet = InfantryLighting::Read({false}, BRIDGE_LEPTON_HEIGHT+9, 810, false, level);
            check(low.ShadowHeight(surface) == half && !tiles && jet.ShadowHeight(surface) == 9 && tiles == 1,
                "E7 low infantry shadows skip terrain and high shadows land on continuous spans");
            span.IsUnderBridge = false;
            check(jet.ShadowHeight(surface) == jet.height && jet.Brightness(7) == 817 && levels == 1,
                "E7 shadow uses the post-callback span without changing the captured brightness");
        }
        {
            using YR::ECS::BuildingFrame;
            using YR::ECS::BuildingDoorFrame;
            const auto yellow = Rule->ConditionYellow, red = Rule->ConditionRed;
            Rule->ConditionYellow = 0.5;
            Rule->ConditionRed = 0.25;
            BuildingTypeClass art("E7POSE");
            art.MaxStrength = 100;
            struct Site final : BuildingClass {
                using BuildingClass::BuildingClass;
                int occupants = 0;
                int GetOccupantCount() const override { return occupants; }
            } site(&art, &owner);
            site.Strength = 100;
            site.BState = BSTATE_CONSTRUCTION;
            site.CurrentMission = MISSION_CONSTRUCTION;
            art.Anims[BSTATE_CONSTRUCTION] = {4, 8, 1};
            site.Animation.Set_Stage(3);
            check(site.Shape_Number() == 3, "E7 construction retains the original animation stage");
            site.CurrentMission = MISSION_DECONSTRUCTION;
            check(site.Shape_Number() == 8, "E7 selling reverses the actual buildup range");
            art.IsGate = true;
            check(site.Shape_Number() == 3, "E7 selling a gate reverses the reversed buildup");
            site.CurrentMission = MISSION_CONSTRUCTION;
            check(site.Shape_Number() == 8, "E7 gate construction starts from the opposite end");
            site.CurrentMission = MISSION_GUARD;
            site.BState = BSTATE_IDLE;
            art.GateStages = 6;
            site.Strength = 50;
            check(site.Shape_Number() == 7, "E7 damaged gate skips the separator frame");
            art.IsGate = false;
            art.CanBeOccupied = true;
            art.Level = 1;
            site.occupants = 1;
            check(site.Shape_Number() == 3, "E7 leveled occupied building changes at yellow health");
            art.Level = -1;
            check(site.Shape_Number() == 2, "E7 civilian garrison keeps normal art above red health");
            site.Strength = 25;
            check(site.Shape_Number() == 1, "E7 damaged civilian garrison uses the vacant damaged frame");
            site.occupants = 0;
            site.Strength = 100;
            check(site.Shape_Number() == 0, "E7 an empty repaired garrison clears the occupancy frame");
            art.CanBeOccupied = false;
            site.Strength = 50;
            check(site.Shape_Number() == 4, "E7 damaged idle buildings advance by only one frame");
            art.Anims[BSTATE_IDLE] = {0, 4, 1};
            art.Anims[BSTATE_ACTIVE] = {4, 3, 1};
            art.Anims[BSTATE_AUX1] = {11, 6, 1};
            art.Anims[BSTATE_AUX2] = {8, 2, 1};
            site.BState = BSTATE_ACTIVE;
            check(site.Shape_Number() == 20, "E7 damage strip starts after the longest animation range");
            site.LaserFenceFrame = 6;
            site.FirestormWallFrame = 9;
            art.IsLaserFence = art.IsFirestormWall = true;
            check(site.Shape_Number() == 6, "E7 laser fence bypasses animation and damage");
            art.IsLaserFence = false;
            check(site.Shape_Number() == 9, "E7 firestorm bypasses animation and damage");
            check(BuildingFrame::Body(20, 16) == 8 && BuildingFrame::Body(-1, 16) == -1 &&
                BuildingFrame::Body(4, 16) == 4, "E7 only body submission applies the native half-image limit");
            const BuildingDoorFrame closing{6, 2, true, false};
            check(closing.Number(false, 6) == 10 && closing.Number(false, 7) == 11,
                "E7 closing factory and gate use distinct damaged strips");
            check(BuildingDoorFrame{6, 3, false, true}.Number(false, 0) == 0 &&
                BuildingDoorFrame{6, 1, false, false}.Number(true, 0) == 5 &&
                BuildingDoorFrame{6, 6, false, false}.Number(false, 0) == 5,
                "E7 closed, fully open and terminal door stages preserve their endpoints");
            art.IsFirestormWall = false;
            // The offline fixture constructs a tracked site outside GameActive.
            // Its native destructor only retires the house count in a live game.
            if (!GameActive && site.CountedAsOwned) owner.Tracking_Remove(&site);
            Rule->ConditionYellow = yellow;
            Rule->ConditionRed = red;
        }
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
