// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
#include "game/ecs/render_motion.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/rule_views.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/common_space.h"
#endif
#include "geometry.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ecs/spatial.h"
#endif
#include "jumpjet.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "anim.h"
#include "tactical.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/core_delivery.h"
#endif
#include "_map.h"
#include "_rules.h"
#include "building.h"
#include "cell.h"
#include "foot.h"
#include "globals.h"
#include "house.h"
#include "inline.h"
#include "ion.h"
#include "mouse.h"
#include "rules.h"
#include "infantry.h"
#include "unit.h"
#include "unittype.h"
#include "layer.hh"
#include <new.h>
#include "ccrand.h"
#include <math.h>
#include "slavemgr.h"
#include "cast.h"

// SYNTHETIC: GAMEMD 0x0054AA30 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0054AA60 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0054AA80 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0054AAA0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x0054AAC0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x0054AAE0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x0054AB00 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x0054AB40 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x0054AB70 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x0054ABA0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x0054ABD0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x0054ABE0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0054AC00 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0054AC20 SYMBOL
// _$E52


// FUNCTION: GAMEMD 0x0054AC40
JumpjetLocomotionClass::JumpjetLocomotionClass(void) :
	BASECLASS(),
	HeadToCoord(COORD_NONE),
	IsMoving(false),
	CurrentState(GROUNDED),
	Facing(Rule->JumpjetTurnRate),
	CurrentSpeed(0.0),
	TargetSpeed(0.0),
	FlightLevel(0),
	CurrentWobble(0.0),
	IsLanding(false),
	IsPiggyReady(false),
	Piggybacker(NULL)
{
	Facing.Set_Desired(DIR_E);
	Facing.Set(DIR_E);
}

// FUNCTION: GAMEMD 0x0054AD00
JumpjetLocomotionClass::~JumpjetLocomotionClass(void)
{
}

// FUNCTION: GAMEMD 0x0054AD30
HRESULT STDMETHODCALLTYPE JumpjetLocomotionClass::Link_To_Object(void * object)
{
	FootClass * foot = (FootClass *)object;
	TurnRate = foot->TClass->JumpjetTurnRate;
	Speed = foot->TClass->JumpjetSpeed;
	Climb = foot->TClass->JumpjetClimb;
	Crash = foot->TClass->JumpjetCrash;
	int height = foot->TClass->JumpjetHeight;
	Height = MAX(height, LEVEL_LEPTON_H * 2);
	Accel = foot->TClass->JumpjetAccel;
	Wobbles = foot->TClass->JumpjetWobbles;
	Deviation = foot->TClass->JumpjetDeviation;
	NoWobbles = foot->TClass->JumpjetNoWobbles;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Battle::Enabled(YR_B_JET_PROFILE)) {
		YR_BJetV1 p{sizeof(p),TurnRate,Speed,Height,Deviation,NoWobbles,Climb,Crash,Accel,Wobbles};
		if (GameExtensions::Battle::JetProfile(*foot,p)) {
			TurnRate=p.turn;
			Speed=p.speed;
			Height=MAX(p.height,LEVEL_LEPTON_H * 2);
			Deviation=p.deviation;
			NoWobbles=p.no_wobbles!=0;
			Climb=float(p.climb);
			Crash=float(p.crash);
			Accel=float(p.accel);
			Wobbles=float(p.wobbles);
		}
	}
#endif
	FacingClass turning(TurnRate);
	Facing = turning;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Facing.Set(foot->PrimaryFacing.Current());
	Facing.Set_Desired(foot->PrimaryFacing.Desired());
#else
	Facing.Set_Desired(DIR_E);
	Facing.Set(DIR_E);
#endif
	return(BASECLASS::Link_To_Object(object));
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
JumpjetLocomotionClass * JumpjetLocomotionClass::From(ILocomotion * motion)
{
	// Infantry can switch to walking, and a locomotor warhead can replace the type's locomotor.
	if (!motion) return nullptr;
	IPersistPtr persist(motion);
	CLSID id;
	return persist && SUCCEEDED(persist->GetClassID(&id)) && id == CLSID_JumpjetLocomotion
		? static_cast<JumpjetLocomotionClass *>(motion) : nullptr;
}

// No rally order: the selected exit is already occupied by this unit.
// Start the regular flight state machine without a second landing search
// or a synthetic navigation target. BalloonHover decides how the trip ends.
void JumpjetLocomotionClass::Take_Off_Here()
{
	if (!LinkedTo || CurrentState != GROUNDED || IsMoving) return;
	HeadToCoord = LinkedTo->PositionCoord;
	IsMoving = true;
}

// Keep Process() running in place so the normal climb restores Height.
// A jet in CRUISING will enter HOVERING through its usual arrival path.
void JumpjetLocomotionClass::Hover_In_Place()
{
	if (!LinkedTo || CurrentState == CRASHING || CurrentState == UNKNOWN) return;
	HeadToCoord = LinkedTo->PositionCoord;
	CurrentSpeed = TargetSpeed = 0.;
	FlightLevel = Height;
	IsMoving = true;
}

void JumpjetLocomotionClass::Cancel_Deploy_Landing()
{
	if (CurrentState != DESCENDING) return;
	if (IsLanding && HeadToCoord != COORD_NONE) LinkedTo->Clear_Occupy_Bit(HeadToCoord);
	IsLanding = false;
	FlightLevel = Height;
	CurrentState = ASCENDING;
}

void STDMETHODCALLTYPE JumpjetLocomotionClass::Unlimbo(void)
{
	Facing.Set(LinkedTo->PrimaryFacing.Current());
	Facing.Set_Desired(LinkedTo->PrimaryFacing.Desired());
}

FireErrorType STDMETHODCALLTYPE JumpjetLocomotionClass::Can_Fire(void)
{
	return CurrentState == CRASHING ? FIRE_CANT : FIRE_OK;
}

void JumpjetLocomotionClass::Face_Target(DirType dir)
{
	if (CurrentState == CRUISING || CurrentState == CRASHING) return;
	Facing.Set_Desired(dir);
	if (CurrentState == GROUNDED) LinkedTo->PrimaryFacing.Set_Desired(dir);
	LinkedTo->SecondaryFacing.Set_Desired(dir);
}
#endif

// FUNCTION: GAMEMD 0x0054AE50
boolean STDMETHODCALLTYPE JumpjetLocomotionClass::Is_Moving(void)
{
	return(IsMoving);
}

// FUNCTION: GAMEMD 0x0054AE60
CoordStruct STDMETHODCALLTYPE JumpjetLocomotionClass::Destination(void)
{
	if (Is_Moving()) {
		return(HeadToCoord);
	} else {
		return(COORD_NONE);
	}
}

// FUNCTION: GAMEMD 0x0054AEC0
boolean STDMETHODCALLTYPE JumpjetLocomotionClass::Process(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_X64_DX11)
	const YR::ECS::RenderMotion::Movement movementStep(LinkedTo);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (CurrentState!=GROUNDED && CurrentState!=CRASHING && GameExtensions::Core::HoldFlight(*LinkedTo) &&
		!LinkedTo->House->IonSensitivesShouldBeOffline()) return false;
#endif
	LayerType layer = In_Which_Layer();
	if (Is_Moving() || Is_Moving_Now()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		|| (LinkedTo->IsCrashing && LinkedTo->Strength <= 0 && CurrentState != UNKNOWN)
#endif
	) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Keep the native or extension profile's base Speed in the save.
		// Share one adjusted cap with acceleration and approach braking.
		const int flightSpeed = CurrentState == ASCENDING || CurrentState == CRUISING ||
			CurrentSpeed > 0 || TargetSpeed > 0 ? Flight_Speed(Speed) : Speed;
		Movement_AI(flightSpeed);
#else
		Movement_AI();
#endif
		if (!LinkedTo->IsActive) return false;
		if (LinkedTo->House->IonSensitivesShouldBeOffline()) {
			if (CurrentState != GROUNDED && CurrentState != CRASHING) LinkedTo->Crash(NULL);
		}
		if (LinkedTo->IsCrashing && CurrentState != CRASHING && CurrentState != UNKNOWN && LinkedTo->Get_Height_AGL() > 0) {
			Coord position = LinkedTo->Center_Coord();
			FootClass * moving = LinkedTo;
			Coord center = Map[moving->Center_Coord().As_Cell()].Center_Coord();
			if (!LinkedTo->IsAttackedByLocomotor || (position.X == center.X && position.Y == center.Y)) {
				FlightLevel = -5;
				CurrentState = CRASHING;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                // Match Mix: override once on entering the crash state, leaving
                // the locomotor's normal facing interpolation and save intact.
                if (LinkedTo->TClass->JumpjetRotateOnCrash && LinkedTo->TClass->JumpjetCrashROT>=0)
                    Facing.Set_ROT(LinkedTo->TClass->JumpjetCrashROT);
#endif
				if (LinkedTo->Fetch_RTTI() == RTTI_INFANTRY) ((InfantryClass *)LinkedTo)->Do_Action((DoType)34, false, false);
			} else HeadToCoord = center;
		}
		switch (CurrentState) {
		case GROUNDED: Process_Grounded(); break;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		case ASCENDING: Process_Ascent(flightSpeed); break;
		case CRUISING: Process_Cruise(flightSpeed); break;
#else
		case ASCENDING: Process_Ascent(); break;
		case CRUISING: Process_Cruise(); break;
#endif
		case HOVERING: Process_Hover(); break;
		case DESCENDING: Process_Descent(); break;
		case CRASHING: Process_Crashing(); break;
		case UNKNOWN: goto done;
		}
done:
		if (LinkedTo->IsSelected && LinkedTo->House != PlayerPtr) {
			if (Map.Is_Shrouded(LinkedTo->PositionCoord) || (Scen->Special.IsFogOfWar && Map.Is_Fogged(LinkedTo->PositionCoord))) LinkedTo->Unselect();
		}
		if (!LinkedTo->IsDiscoveredByPlayer && LinkedTo->House != PlayerPtr) {
			if (!Map.Is_Shrouded(LinkedTo->PositionCoord)) LinkedTo->Revealed(PlayerPtr);
		}
	}
	if (LinkedTo->IsActive && In_Which_Layer() != layer) {
		Map.Submit(LinkedTo);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Resubmit_Attached_Anims(LinkedTo);
#endif
	}
	return false;
}

// FUNCTION: GAMEMD 0x0054B1C0
void STDMETHODCALLTYPE JumpjetLocomotionClass::Move_To(CoordStruct to)
{
	if (HeadToCoord != COORD_NONE && CurrentState != GROUNDED && IsLanding) {
		LinkedTo->Clear_Occupy_Bit(HeadToCoord);
		IsLanding = false;
	}

	HeadToCoord = to;

	if ((Coord)to != COORD_NONE) {
		Cell cell;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto speed=SpeedType(GameExtensions::Modules::Movement(*LinkedTo->TClass,YR_MOVE_JET_SPEED_TYPE,SPEED_HOVER));
#else
		const auto speed=SPEED_HOVER;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// ImbueLocomotor links the source before its initial order and marks the victim afterwards.
		// Use the free landing spot for that pull, even for a balloon that normally flies over units.
		const bool pulled = LinkedTo->LocomotorSource && !LinkedTo->IsAttackedByLocomotor &&
			LinkedTo->NavCom == LinkedTo->LocomotorSource;
		const bool overflight=!pulled && GameExtensions::Modules::BalloonPath(*LinkedTo) && LinkedTo->Get_Mission()!=MISSION_ENTER &&
			LinkedTo->MissionQueue!=MISSION_ENTER && Map.In_Radar(((Coord&)to).As_Cell()) &&
			YR::Common::Space::Lookup(Map,(Coord)to);
		if (overflight) cell=((Coord&)to).As_Cell();
		else
#endif
		if (LinkedTo->RTTI == RTTI_UNIT && !((UnitClass *)LinkedTo)->Class->BalloonHover) {
			cell = Map.Nearby_Location(((Coord&)to).As_Cell(), speed, -1, MZONE_FLYER, false, Point2D(1, 1), false, false, false, false);
		} else {
			cell = Map.Nearby_Location(((Coord&)to).As_Cell(), speed, -1, MZONE_FLYER, Map[to].IsUnderBridge);
		}
		Coord free =
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			overflight ? (Coord)to :
#endif
			Closest_Free_Spot(Coord(cell, 0));
		if (free != COORD_NONE) {
			if (LinkedTo->RTTI != RTTI_UNIT ||
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				pulled ||
#endif
				(!LinkedTo->TClass->BalloonHover && LinkedTo->MissionQueue != MISSION_ENTER && LinkedTo->Get_Mission() != MISSION_ENTER)) {
				HeadToCoord = free;
			}
			if (LinkedTo->MissionQueue != MISSION_ENTER && LinkedTo->Get_Mission() != MISSION_ENTER) {
				LinkedTo->NavCom = &Map[HeadToCoord];
			}
			IsMoving = true;
			if (CurrentState == DESCENDING) {
				CurrentState = ASCENDING;
				FlightLevel = Height;
				LinkedTo->InAir = false;
				if (LinkedTo->Get_Mission() == MISSION_UNLOAD) {
					LinkedTo->QueueMission(MISSION_GUARD, true);
					LinkedTo->IsMissionUnloadStandby = true;
					if (LinkedTo->Ready_To_Next_Mission()) {
						LinkedTo->Commence();
					}
				}
			}
		}
	} else {
		IsMoving = false;
	}
}

// FUNCTION: GAMEMD 0x0054B4D0
void STDMETHODCALLTYPE JumpjetLocomotionClass::Stop_Moving(void)
{
	if (!ScenarioInit && IsMoving) {
		if (HeadToCoord != COORD_NONE && CurrentState != GROUNDED && IsLanding) {
			LinkedTo->Clear_Occupy_Bit(HeadToCoord);
			IsLanding = false;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A temporary speed hold saves the order in HeldSpeedDestination.
		// Balloon-hover units can wait above occupied cells even after a
		// pickup was cancelled. Searching for a landing site could kill them.
		if (LinkedTo->SpeedHeld && LinkedTo->RTTI == RTTI_UNIT && LinkedTo->TClass->BalloonHover &&
			(CurrentState == HOVERING || CurrentState == CRUISING || CurrentState == ASCENDING)) {
			Hover_In_Place();
			return;
		}
#endif
		Coord position = LinkedTo->Position;
		Cell cell = position.As_Cell();
		Cell nearby;
		nearby = Map.Nearby_Location(Cell(cell), LinkedTo->TClass->Speed, -1, LinkedTo->TClass->MZone, false, Point2D(1, 1), false, false, false, true);
		if (nearby != CELL_NONE) {
			Coord nearby_coord = nearby.As_Coord();
			nearby_coord.Z = Map.Get_Height_GL(nearby_coord);
			if (Map[nearby].IsUnderBridge) {
				nearby_coord.Z += BRIDGE_LEPTON_HEIGHT;
			}
			Move_To(nearby_coord);
		} else {
			if (LinkedTo->Strength > 0) {
				LinkedTo->Take_Damage(LinkedTo->Strength, 0, Rule->C4Warhead, NULL, true, true);
				HeadToCoord = COORD_NONE;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x0054B6E0
void STDMETHODCALLTYPE JumpjetLocomotionClass::Do_Turn(DirStruct coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Facing.Set_Desired(coord);
	LinkedTo->PrimaryFacing.Set_Desired(coord);
#else
	LinkedTo->PrimaryFacing.Set(coord);
#endif
}

// FUNCTION: GAMEMD 0x0054B710
HRESULT STDMETHODCALLTYPE JumpjetLocomotionClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_JumpjetLocomotion;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x0054B750
HRESULT STDMETHODCALLTYPE JumpjetLocomotionClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) JumpjetLocomotionClass(NoInitClass());

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return Load_Piggyback(stream, Piggybacker);
#else
		bool haspiggy;
		stream->Read(&haspiggy, sizeof(haspiggy), NULL);

		if (haspiggy) {
			result = OleLoadFromStream(stream, IID_ILocomotion, (void**)&Piggybacker);
		}
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0054B7E0
HRESULT STDMETHODCALLTYPE JumpjetLocomotionClass::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return Save_Piggyback(stream, Piggybacker);
#else
		bool haspiggy;
		if (Piggybacker != NULL) {
			haspiggy = true;
			stream->Write(&haspiggy, sizeof(haspiggy), NULL);
			IPersistStreamPtr ptr(Piggybacker);
			result = OleSaveToStream(ptr, stream);
		} else {
			haspiggy = false;
			stream->Write(&haspiggy, sizeof(haspiggy), NULL);
		}
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0054B8D0
LayerType STDMETHODCALLTYPE JumpjetLocomotionClass::In_Which_Layer(void)
{
	int height = LinkedTo->HeightAGL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	height -= YR::ECS::SpatialLayer{LinkedTo->IsOnBridge}.FlightOffset(height,
		[this] { return !LinkedTo->IsFalling && Map[LinkedTo->Get_Coord()].IsUnderBridge; });
#else
	if (!LinkedTo->IsOnBridge) {
		if (Map[LinkedTo->Get_Coord()].IsUnderBridge && height >= BRIDGE_LEPTON_HEIGHT && !LinkedTo->IsFalling) {
			height -= BRIDGE_LEPTON_HEIGHT;
		}
	}
#endif

	if (!LinkedTo->In_Air()) {
		return(LAYER_GROUND);
	}
	if (height == 0) {
		return(LAYER_GROUND);
	}
	int layer = LAYER_AIR;
	layer += (height >= Height);
	return((LayerType)layer);
}

// FUNCTION: GAMEMD 0x0054B980
void JumpjetLocomotionClass::Process_Grounded(void)
{
	if (Is_Moving()) {
		LinkedTo->Set_Speed(1.0);
		Facing.Set(LinkedTo->PrimaryFacing.Current());
		CurrentSpeed = 0;
		TargetSpeed = 0;
		FlightLevel = Height;
		if (!LinkedTo->House->IonSensitivesShouldBeOffline()) {
			if (LinkedTo->GetLastFlightMapCoords() == CELL_NONE) {
				AircraftTracker.Add(LinkedTo);
			}
			CurrentState = ASCENDING;
		}
	}
}

static inline DirType & Direction_To(DirType & dir, Coord const & coord1, Coord const & coord2)
{
	if (coord1.X == coord2.X && coord1.Y == coord2.Y) {
		dir.Facing = 0;
	}
	dir = DirType(fastmath::atan2((double)coord1.Y - (double)coord2.Y, (double)coord2.X - (double)coord1.X));
	return dir;
}

// FUNCTION: GAMEMD 0x0054BA30
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void JumpjetLocomotionClass::Process_Ascent(int flightSpeed)
{
#else
void JumpjetLocomotionClass::Process_Ascent(void)
{
	const int flightSpeed = Speed;
#endif
	int height = LinkedTo->HeightAGL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	height -= YR::ECS::SpatialLayer{LinkedTo->IsOnBridge}.FlightOffset(height,
		[this] { return Map[LinkedTo->Get_Coord()].IsUnderBridge; });
#else
	if (!LinkedTo->IsOnBridge) {
		if (Map[LinkedTo->Get_Coord()].IsUnderBridge && height >= BRIDGE_LEPTON_HEIGHT) {
			height -= BRIDGE_LEPTON_HEIGHT;
		}
	}
#endif

	Cell cell = LinkedTo->Get_Cell();
	if (cell != LinkedTo->LastFlightMapCoords) {
		AircraftTracker.Update(LinkedTo, LinkedTo->LastFlightMapCoords, cell);
	}

	if (height >= FlightLevel) {
		if (AircraftTracker.IsJumpjet(LinkedTo)) {
			int face = Random_Pick(0, 7);
			LinkedTo->Assign_Destination(&Map[cell].Adjacent_Cell((FacingType)face), true);
			bool down = LinkedTo->IsDown;
			LinkedTo->Mark(MARK_UP);
			LinkedTo->IsDown = down;
			CurrentState = CRUISING;
			return;
		} else {
			LinkedTo->Get_Cell_Ptr()->TryAssignJumpjet(LinkedTo);
			bool down = LinkedTo->IsDown;
			LinkedTo->Mark(MARK_UP);
			LinkedTo->IsDown = down;
			CurrentState = HOVERING;
			return;
		}
	}

	int limit;
	if (LinkedTo->Fetch_RTTI() == RTTI_UNIT && LinkedTo->TClass->BalloonHover) {
		limit = FlightLevel / 2;
	} else {
		limit = FlightLevel / 4;
	}
	if (height > limit) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A vertical takeoff must not accelerate away from its own cell.
		if (Point2D(LinkedTo->PositionCoord) != Point2D(HeadToCoord))
#endif
		{
			TargetSpeed = flightSpeed;
			DirType dir;
			Facing.Set_Desired(Direction_To(dir, LinkedTo->PositionCoord, HeadToCoord));
		}

		TechnoClass * contact = LinkedTo->FUN_0065AD30(0);
		if (contact != NULL && contact->Fetch_RTTI() == RTTI_BUILDING) {
			BuildingTypeClass * btype = ((BuildingClass *)contact)->Class;
			const bool barracks=btype->IsGDIBarracks || btype->IsNODBarracks || btype->IsYuriBarracks;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto* view=GameExtensions::RuleViews::Type(btype);
			if (btype->IsWeaponsFactory || barracks || (view && view->has_exit)) {
#else
			if (btype->IsWeaponsFactory || barracks) {
#endif
				LinkedTo->INoticeSink_Unknown(0x117b, 0);
			}
		}

		if (cell == HeadToCoord.As_Cell() && !LinkedTo->TClass->BalloonHover) {
			FlightLevel = LinkedTo->HeightAGL;
			bool down = LinkedTo->IsDown;
			LinkedTo->Mark(MARK_UP);
			CurrentState = CRUISING;
			LinkedTo->IsDown = down;
		}
	}
}

// FUNCTION: GAMEMD 0x0054BD30
void JumpjetLocomotionClass::Process_Hover(void)
{
	if (Is_Moving()) {
		Coord headto = HeadToCoord;
		Coord position = LinkedTo->PositionCoord;
		if (Point2D(headto) == Point2D(position)) {
			if (LinkedTo->TarCom == NULL) {
				FootClass * foot = LinkedTo;
				if (foot != NULL && foot->Fetch_RTTI() == RTTI_UNIT && ((UnitClass *)foot)->Class->IsSimpleDeployer && !LinkedTo->IsAttackedByLocomotor) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// InAir requests landing for deployment only when DeployToLand is set.
					if (foot->TClass->DeployToLand ? !foot->InAir : foot->TClass->BalloonHover) {
#else
					if (foot->Techno_Type_Class()->DeployToLand && !foot->InAir && !LinkedTo->IsAttackedByLocomotor) {
#endif
						FlightLevel = Height;
						bool down = LinkedTo->IsDown;
						LinkedTo->Mark(MARK_UP);
						LinkedTo->IsDown = down;
						CurrentState = HOVERING;
					} else {
						if (LinkedTo->Get_Cell_Ptr()->Jumpjet == LinkedTo) {
							LinkedTo->Get_Cell_Ptr()->TryAssignJumpjet(NULL);
						}
						CurrentState = DESCENDING;
					}
				} else if (LinkedTo->Techno_Type_Class()->BalloonHover) {
					bool down = LinkedTo->IsDown;
					LinkedTo->Mark(MARK_UP);
					LinkedTo->IsDown = down;
					CurrentState = HOVERING;
				} else {
					if (LinkedTo->Get_Cell_Ptr()->Jumpjet == LinkedTo) {
						LinkedTo->Get_Cell_Ptr()->TryAssignJumpjet(NULL);
					}
					CurrentState = DESCENDING;
				}
				LinkedTo->FUN_00705D60();
			}
		} else {
			DirType dir;
			Facing.Set_Desired(Direction_To(dir, LinkedTo->PositionCoord, HeadToCoord));
			if (LinkedTo->Get_Cell_Ptr()->Jumpjet == NULL && Map[LinkedTo->LastFlightMapCoords].Jumpjet == LinkedTo) {
				Map[LinkedTo->LastFlightMapCoords].TryAssignJumpjet(NULL);
			}
			LinkedTo->Get_Cell_Ptr()->TryAssignJumpjet(NULL);
			bool down = LinkedTo->IsDown;
			LinkedTo->Mark(MARK_UP);
			LinkedTo->IsDown = down;
			CurrentState = CRUISING;
		}
	}
}

// FUNCTION: GAMEMD 0x0054BFF0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void JumpjetLocomotionClass::Process_Cruise(int flightSpeed)
{
#else
void JumpjetLocomotionClass::Process_Cruise(void)
{
	const int flightSpeed = Speed;
#endif
	Coord position = LinkedTo->PositionCoord;

	Cell cell = LinkedTo->Get_Cell();
	if (cell != LinkedTo->LastFlightMapCoords) {
		AircraftTracker.Update(LinkedTo, LinkedTo->LastFlightMapCoords, cell);
	}

	DirType dir;
	Facing.Set_Desired(Direction_To(dir, position, HeadToCoord));
	DirType turn = Facing.Difference();
	bool balloon = LinkedTo->Techno_Type_Class()->BalloonHover;

	int distance = Point2D(position).Distance_To(Point2D(HeadToCoord));

	FootClass * foot = LinkedTo;
	UnitClass * unit;
	if (foot == NULL) {
		unit = NULL;
	} else {
		unit = (foot->Fetch_RTTI() == RTTI_UNIT) ? (UnitClass *)foot : NULL;
	}

	if (distance < 20) {
		CurrentSpeed = 0;
		TargetSpeed = 0;
		position.X = HeadToCoord.X;
		position.Y = HeadToCoord.Y;
		bool down = LinkedTo->IsDown;
		LinkedTo->IsDown = false;
		LinkedTo->Set_Coord(position);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (position.As_Cell() != cell && LinkedTo->TClass->SensorsSight > 0) LinkedTo->AddSensorsAt(position.As_Cell());
#endif
		LinkedTo->IsDown = down;
		if (LinkedTo->IsAttackedByLocomotor) {
			FlightLevel = 0;
			if (LinkedTo->LocomotorSource != NULL) {
				LinkedTo->LocomotorSource->ReleaseLocomotor(true);
			}
			CurrentState = DESCENDING;
		} else if (LinkedTo->TarCom == NULL && !balloon) {
			if (unit != NULL && unit->Class->IsSimpleDeployer && unit->Techno_Type_Class()->DeployToLand && !LinkedTo->IsAttackedByLocomotor) {
				if (AircraftTracker.IsJumpjet(LinkedTo)) {
					int face = Random_Pick(0, 7);
					LinkedTo->Assign_Destination(&Map[cell].Adjacent_Cell((FacingType)face), true);
					LinkedTo->FUN_00705D60();
				} else {
					LinkedTo->Get_Cell_Ptr()->TryAssignJumpjet(LinkedTo);
					FlightLevel = Height;
					bool d = LinkedTo->IsDown;
					LinkedTo->Mark(MARK_UP);
					LinkedTo->IsDown = d;
					CurrentState = HOVERING;
					LinkedTo->FUN_00705D60();
				}
			} else {
				FlightLevel = 0;
				CurrentState = DESCENDING;
				LinkedTo->FUN_00705D60();
			}
		} else {
			if (AircraftTracker.IsJumpjet(LinkedTo)) {
				int face = Random_Pick(0, 7);
				LinkedTo->Assign_Destination(&Map[cell].Adjacent_Cell((FacingType)face), true);
			} else {
				LinkedTo->Get_Cell_Ptr()->TryAssignJumpjet(LinkedTo);
				bool d = LinkedTo->IsDown;
				LinkedTo->Mark(MARK_UP);
				LinkedTo->IsDown = d;
				CurrentState = HOVERING;
			}
		}
	} else if (distance < flightSpeed) {
		TargetSpeed = flightSpeed / 8;
		if (LinkedTo->TarCom == NULL) {
			FlightLevel = Height / 2;
		}
	} else if (distance < flightSpeed * 2) {
		TargetSpeed = flightSpeed / 4;
		if (LinkedTo->TarCom == NULL) {
			FlightLevel = Height / 2;
		}
		if (turn.As_Dir256() > TurnRate) {
			TargetSpeed = flightSpeed / 10;
			if (TargetSpeed < 1.0) {
				TargetSpeed = 1.0;
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	} else if (TurnRate > 0 && distance < flightSpeed * 50 / TurnRate) {
#else
	} else if (distance < flightSpeed * 50 / TurnRate) {
#endif
		TargetSpeed = flightSpeed / 2;
		if (LinkedTo->TarCom == NULL) {
			FlightLevel = Height * 0.75;
		}
		if (turn.As_Dir256() > TurnRate * 5) {
			TargetSpeed = flightSpeed / 5;
			if (TargetSpeed < 1.0) {
				TargetSpeed = 1.0;
			}
		}
	} else {
		TargetSpeed = flightSpeed;
		FlightLevel = Height;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unit && unit->LiftedUnit>=0) {
		const double rate=GameExtensions::Units::LiftRules(*unit).speed;
		if (rate==0.) CurrentSpeed=TargetSpeed=0.;
		else if (rate!=1.) TargetSpeed=(std::min)(double(distance),TargetSpeed*rate);
	}
#endif
	CellClass * dest = &Map[HeadToCoord];
	if (balloon || dest->Land_Type() == LAND_WATER || dest->Land_Type() == LAND_BEACH || (unit != NULL && unit->Techno_Type_Class()->DeployToLand)) {
		FlightLevel = Height;
	}
}

// FUNCTION: GAMEMD 0x0054C550
void JumpjetLocomotionClass::Process_Descent(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (LinkedTo->InAir && !LinkedTo->IsAttackedByLocomotor && LinkedTo->Fetch_RTTI() == RTTI_UNIT) {
		auto& unit = *static_cast<UnitClass*>(LinkedTo);
		if (unit.Class->IsSimpleDeployer && unit.Class->DeployToLand && !unit.Deploying && !unit.Deployed &&
			!GameExtensions::RuleViews::DeploymentAllowed(unit,true)) {
			unit.InAir = false;
			Cancel_Deploy_Landing();
			if (unit.MissionQueue == MISSION_NONE || unit.MissionQueue == MISSION_UNLOAD)
				unit.QueueMission(MISSION_GUARD,true);
			return;
		}
	}
#endif
	CellClass * cellptr = &Map[HeadToCoord];

	if (!LinkedTo->IsAttackedByLocomotor) {
		if ((cellptr->Land_Type() == LAND_WATER || cellptr->Land_Type() == LAND_BEACH) && LinkedTo->MissionQueue != MISSION_ENTER && LinkedTo->Get_Mission() != MISSION_ENTER) {
			if (AircraftTracker.IsJumpjet(LinkedTo)) {
				int face = Random_Pick(0, 7);
				LinkedTo->Assign_Destination(&LinkedTo->Get_Cell_Ptr()->Adjacent_Cell((FacingType)face), true);
				bool down = LinkedTo->IsDown;
				LinkedTo->Mark(MARK_UP);
				LinkedTo->IsDown = down;
				CurrentState = CRUISING;
				return;
			} else {
				LinkedTo->Get_Cell_Ptr()->TryAssignJumpjet(LinkedTo);
				bool down = LinkedTo->IsDown;
				LinkedTo->Mark(MARK_UP);
				LinkedTo->IsDown = down;
				CurrentState = HOVERING;
				FlightLevel = Height;
				return;
			}
		}

		MoveType move = LinkedTo->Can_Enter_Cell(cellptr, FACING_NONE, -1, 0, true);
		int spot = CellClass::Spot_Index(HeadToCoord);
		bool landing = cellptr->Is_Spot_Free(spot, cellptr->IsUnderBridge) || IsLanding;
		if (LinkedTo->Fetch_RTTI() == RTTI_UNIT && spot == 0) {
			landing = true;
		}

		if (LinkedTo->MissionQueue != MISSION_ENTER && LinkedTo->Get_Mission() != MISSION_ENTER) {
			if (!landing || !(Map[HeadToCoord].IsUnderBridge || move <= MOVE_MOVING_BLOCK && (move != MOVE_MOVING_BLOCK || IsLanding))) {
				Stop_Moving();
				return;
			}
			if (!IsLanding) {
				IsLanding = true;
				LinkedTo->Set_Occupy_Bit(HeadToCoord);
			}
		}
	}

	FootClass * foot = LinkedTo;
	if (foot != NULL && foot->Fetch_RTTI() == RTTI_UNIT && ((UnitClass *)foot)->Class->IsSimpleDeployer && !LinkedTo->IsAttackedByLocomotor) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* deployArt=GameExtensions::RuleViews::Type(foot->TClass);
		if (foot->TClass->DeployingAnim || (deployArt && !deployArt->deploying_anims.empty())) {
			const DirType face(static_cast<Dir256>(foot->TClass->Deploy_Direction(Rule->DeployDir)));
			if (Facing.Desired() != face) Facing.Set_Desired(face);
		}
#else
		if (Facing.Current() != DirType((Dir256)Rule->DeployDir)) {
			Facing.Set_Desired(DirType((Dir256)Rule->DeployDir));
		}
#endif
	}

	FlightLevel = 0;

	int height = LinkedTo->HeightAGL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	height -= YR::ECS::SpatialLayer{LinkedTo->IsOnBridge}.FlightOffset(height,
		[this] { return Map[LinkedTo->Get_Coord()].IsUnderBridge; });
#else
	if (!LinkedTo->IsOnBridge) {
		if (Map[LinkedTo->Get_Coord()].IsUnderBridge && height >= BRIDGE_LEPTON_HEIGHT) {
			height -= BRIDGE_LEPTON_HEIGHT;
		}
	}
#endif

	if (height == 0) {
		LinkedTo->Set_Speed(0.0);
		LinkedTo->Mark(MARK_UP);
		if (!LinkedTo->IsAttackedByLocomotor) {
			LinkedTo->Set_Coord(HeadToCoord);
		}

		Coord position = LinkedTo->PositionCoord;
		if (position.Z > Map.Get_Height_GL(LinkedTo->PositionCoord)) {
			if (Map[LinkedTo->Get_Coord()].IsUnderBridge) {
				LinkedTo->IsOnBridge = true;
			}
		}

		LinkedTo->Mark(MARK_DOWN);
		HeadToCoord = COORD_NONE;
		IsMoving = false;
		LinkedTo->Per_Cell_Process(PCP_END);
		LinkedTo->Assign_Destination(NULL, true);

		if (LinkedTo->IsActive && !LinkedTo->IsInLimbo && !LinkedTo->IsFalling) {
			LinkedTo->vt_entry_48C(false, false, false, NULL);
			if (LinkedTo->IsActive) {
				LinkedTo->UpdateSight(false, false, false, NULL, 0);
			}
			if (LinkedTo->IsActive) {
				Map.RevealArea3(LinkedTo->PositionCoord, LinkedTo->LastSightRange - 3, LinkedTo->LastSightRange + 3, 0);
			}

			if (LinkedTo->Get_Cell_Ptr()->Jumpjet == LinkedTo) {
				LinkedTo->Get_Cell_Ptr()->TryAssignJumpjet(NULL);
			}
			AircraftTracker.Remove(LinkedTo);
			CurrentState = GROUNDED;
			LinkedTo->Get_Cell_Ptr()->Goodie_Check(LinkedTo);
			LinkedTo->IsLetGoByLocomotor = true;
			LinkedTo->IsBeingManipulated = false;
			LinkedTo->IsCrashing = false;
			IsLanding = false;

			if (LinkedTo != NULL && LinkedTo->Fetch_RTTI() == RTTI_UNIT) {
				foot = LinkedTo;
				UnitClass * unit;
				if (foot == NULL) {
					unit = NULL;
				} else {
					unit = (foot->Fetch_RTTI() == RTTI_UNIT) ? (UnitClass *)foot : NULL;
				}
				if (unit->Techno_Type_Class()->DeployToLand) {
					LinkedTo->InAir = false;
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x0054CA90
void JumpjetLocomotionClass::Process_Crashing(void)
{
	Coord coord = LinkedTo->Position;
	int oldz = LinkedTo->PositionCoord.Z;

	if (LinkedTo->IsAttackedByLocomotor) {
		CurrentSpeed = 0;
		TargetSpeed = 0;
		coord.Z -= Crash;
		Crash += 1.0f;
	} else {
		coord.Z -= Crash;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        if (LinkedTo->TClass->JumpjetRotateOnCrash)
#endif
            Facing.Set_Desired(Facing.Current() + DirType((Dir256)0x2D));
	}

	int bridge_height = Map.Get_Height_GL(coord) + BRIDGE_LEPTON_HEIGHT;
	bool hit_bridge = Map[coord].IsUnderBridge && oldz >= bridge_height && coord.Z < bridge_height;

	const bool in_radar = Map.In_Radar(coord.As_Cell());
	if (in_radar) {
		Map.Remove(LinkedTo);
		LinkedTo->Mark(MARK_UP);
		LinkedTo->Set_Coord(coord);
		LinkedTo->Mark(MARK_DOWN);
		Map.Submit(LinkedTo);
	}

	bool destroyed = false;
	if (LinkedTo->HeightAGL <= 0 || hit_bridge) {
		if (LinkedTo->IsBeingManipulated) {
			bool landed = false;
			Cell cell = LinkedTo->Center_Coord().As_Cell();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A magnetic drop can hit a mixed chain. Unlinking a victim clears
			// its Next, and a blocker does not shield infantry farther along.
			for (ObjectClass *obj = Map[cell].Cell_Occupier(hit_bridge || LinkedTo->IsOnBridge), *next; obj; obj = next) {
				next = obj->Next;
				if (obj == LinkedTo) continue;
				const auto kind = obj->RTTI;
				if (kind == RTTI_UNIT || kind == RTTI_BUILDING || kind == RTTI_AIRCRAFT) {
					destroyed = true;
					continue;
				}
				if (kind == RTTI_TERRAIN && obj->Class_Of()->IsImmune) continue;

				auto *attacker = LinkedTo->BeingManipulatedBy;
				auto *house = LinkedTo->ChronoWarpedByHouse;
				if (kind == RTTI_INFANTRY) {
					VocClass::PlayAt(obj->Class_Of()->CrushSound, obj->Get_Coord());
					if (attacker) obj->RegisterDestruction(attacker);
					else if (house) obj->Record_The_Kill(house);
					else obj->RegisterDestruction(LinkedTo);
					obj->Mark(MARK_UP);
					obj->Limbo();
					obj->Delete_Me();
				} else {
					int damage = obj->Strength;
					obj->Take_Damage(damage, 0, Rule->CrushWarhead, attacker ? attacker : LinkedTo,
						true, false, attacker ? attacker->House : (house ? house : LinkedTo->House));
				}
			}
			if (!destroyed) {
				landed = true;
#else
			ObjectClass * obj = Map[cell].Cell_Occupier();
			if (obj == LinkedTo) {
				obj = obj->Next;
			}
			if (obj != NULL && (obj->RTTI == RTTI_UNIT || obj->RTTI == RTTI_BUILDING)) {
				destroyed = true;
			} else {
				if (obj == NULL) {
					landed = true;
				} else {
					if (obj->RTTI == RTTI_INFANTRY) {
						while (obj != NULL) {
							ObjectClass * next = obj->Next;
							VocClass::PlayAt(obj->Class_Of()->CrushSound, LinkedTo->PositionCoord);
							if (LinkedTo->BeingManipulatedBy != NULL) {
								obj->RegisterDestruction(LinkedTo->BeingManipulatedBy);
							} else if (LinkedTo->ChronoWarpedByHouse != NULL) {
								obj->Record_The_Kill(LinkedTo->ChronoWarpedByHouse);
							} else {
								obj->RegisterDestruction(LinkedTo);
							}
							obj->Mark(MARK_UP);
							obj->Limbo();
							obj->Delete_Me();
							obj = next;
						}
						landed = true;
					} else {
						if (LinkedTo->BeingManipulatedBy != NULL) {
							obj->Take_Damage(obj->Strength, 0, Rule->CrushWarhead, LinkedTo->BeingManipulatedBy, true, false, NULL);
						} else if (LinkedTo->ChronoWarpedByHouse != NULL) {
							obj->Take_Damage(obj->Strength, 0, Rule->CrushWarhead, LinkedTo, true, false, LinkedTo->ChronoWarpedByHouse);
						} else {
							obj->Take_Damage(obj->Strength, 0, Rule->CrushWarhead, LinkedTo, true, false, NULL);
						}
						landed = true;
					}
				}

#endif
				CellClass * cellptr = &Map[LinkedTo->Get_Coord()];
				bool water = cellptr->Land_Type() == LAND_WATER && !hit_bridge;
				bool beach = cellptr->Land_Type() == LAND_BEACH && !hit_bridge;
				MoveType move = LinkedTo->Can_Enter_Cell(cellptr, FACING_NONE, -1, 0, true);
				if (LinkedTo != NULL && LinkedTo->RTTI == RTTI_AIRCRAFT && !cellptr->Is_Clear_To_Move(SPEED_WHEEL, true, true, -1, MZONE_NORMAL, -1, true)) {
					move = MOVE_NO;
				}

				if ((LinkedTo->Techno_Type_Class()->JumpJet && !cellptr->Is_Clear_To_Move(SPEED_WHEEL, true, true, -1, MZONE_NORMAL, -1, true)) || move != MOVE_OK) {
					if (water && !beach) {
						LinkedTo->IsSinking = true;
						LinkedTo->Stun();
						if (LinkedTo->SlaveManager != NULL) {
							LinkedTo->SlaveManager->Killed(LinkedTo->BeingManipulatedBy);
							delete LinkedTo->SlaveManager;
							LinkedTo->SlaveManager = NULL;
						}
						if (LinkedTo->BeingManipulatedBy != NULL) {
							LinkedTo->RegisterDestruction(LinkedTo->BeingManipulatedBy);
						} else if (LinkedTo->ChronoWarpedByHouse != NULL) {
							LinkedTo->Record_The_Kill(LinkedTo->ChronoWarpedByHouse);
						}
					} else {
						destroyed = true;
					}
				} else if ((LinkedTo->Speed == 5.0 || LinkedTo->Speed == 7.0) && (!water || beach)) {
					destroyed = true;
				} else {
					if (LinkedTo->Get_Cell_Ptr()->Jumpjet == LinkedTo) {
						LinkedTo->Get_Cell_Ptr()->TryAssignJumpjet(NULL);
					}
					CurrentState = DESCENDING;
					LinkedTo->Assign_Destination(NULL, true);
				}
			}

			if (LinkedTo != NULL && LinkedTo->HeightAGL > 0 && !hit_bridge) {
				if (!LinkedTo->IsAttackedByLocomotor || destroyed) {
					LinkedTo->BeingManipulatedBy = NULL;
					LinkedTo->ChronoWarpedByHouse = NULL;
				}
			} else if (hit_bridge && landed) {
				LinkedTo->IsOnBridge = true;
			}
		}
	}

	if ((LinkedTo->HeightAGL <= 0 || hit_bridge
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Outside radar the position update above cannot finish a dead unit's descent.
		|| (!in_radar && LinkedTo->IsCrashing && LinkedTo->Strength <= 0)
#endif
	) && (!LinkedTo->IsAttackedByLocomotor || destroyed)) {
		if (LinkedTo->Get_Cell_Ptr()->Jumpjet == LinkedTo) {
			LinkedTo->Get_Cell_Ptr()->TryAssignJumpjet(NULL);
		}
		AircraftTracker.Remove(LinkedTo);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (LinkedTo->TClass->SensorsSight > 0) LinkedTo->RemoveSensorsAt(CELL_NONE);
#endif
		CurrentState = UNKNOWN;
		TargetSpeed = 0;
		LinkedTo->INoticeSink_Unknown(0x117C, 0);
		if (LinkedTo != NULL) {
			LinkedTo->BeingManipulatedBy = NULL;
			LinkedTo->ChronoWarpedByHouse = NULL;
		}
	}
}

// FUNCTION: GAMEMD 0x0054D0C0
void JumpjetLocomotionClass::Process_Unknown(void)
{
}

// FUNCTION: GAMEMD 0x0054D0D0
boolean STDMETHODCALLTYPE JumpjetLocomotionClass::Is_Moving_Now(void)
{
	if (CurrentState != GROUNDED && CurrentState != HOVERING) {
		return(true);
	}
	return(false);
}

#include "infatype.h"

// FUNCTION: GAMEMD 0x0054D0F0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void JumpjetLocomotionClass::Movement_AI(int flightSpeed)
{
#else
void JumpjetLocomotionClass::Movement_AI(void)
{
	const int flightSpeed = Speed;
#endif
	bool need_to_mark = CurrentState != HOVERING && CurrentState != CRUISING;
	bool was_down = LinkedTo->IsDown;
	if (need_to_mark) LinkedTo->Mark(MARK_UP);
	else LinkedTo->IsDown = false;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Approach speed can be lower than one acceleration step. Accelerating
	// past it and braking in the same tick used to strand a jet in CRUISING.
	const double requested = (std::min)(TargetSpeed, double(flightSpeed));
	if (CurrentSpeed > flightSpeed) CurrentSpeed = flightSpeed;
	if (CurrentSpeed < requested)
		CurrentSpeed = (std::min)(CurrentSpeed + Accel, requested);
	else if (CurrentSpeed > requested)
		CurrentSpeed = (std::max)(CurrentSpeed - Accel * 1.5, requested);
	LinkedTo->Set_Speed(flightSpeed > 0 ? CurrentSpeed / flightSpeed : 0.);
#else
	if (TargetSpeed > CurrentSpeed) {
		CurrentSpeed += Accel;
		CurrentSpeed = MIN(CurrentSpeed, flightSpeed);
	}
	if (TargetSpeed < CurrentSpeed) {
		CurrentSpeed -= Accel * 1.5;
		CurrentSpeed = MAX(CurrentSpeed, 0);
	}
	LinkedTo->Set_Speed(CurrentSpeed / Speed);
#endif
	bool at_destination = LinkedTo->Get_Cell() == HeadToCoord.As_Cell();
	if ((CurrentState == HOVERING || CurrentState == CRUISING) && !NoWobbles
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& Wobbles>0 && !LinkedTo->Deactivated && !LinkedTo->EMPLockRemaining
#endif
	) {
		CurrentWobble += DEG_TO_RAD(360) / (15.0 / Wobbles);
	} else CurrentWobble = 0;

	int desired_height = fastmath::sin(CurrentWobble) * Deviation + FlightLevel;
	int height = LinkedTo->Height;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto sample = YR::ECS::SpatialPosition::Read(*LinkedTo);
	const auto& terrain = Map[sample.point];
	const int floorZ = terrain.Get_Height(sample.point);
	const YR::ECS::SpatialLayer support{terrain.IsUnderBridge &&
		sample.point.Z >= floorZ + BRIDGE_LEPTON_HEIGHT - Crash};
	const int ground_height = support.AboveTerrain(floorZ);
#else
	int ground_height = Map.Get_Height_GL(LinkedTo->PositionCoord);
	if (Map[LinkedTo->Get_Coord()].IsUnderBridge && LinkedTo->PositionCoord.Z >= ground_height + BRIDGE_CELL_HEIGHT * LEVEL_LEPTON_H - Crash) {
		ground_height += BRIDGE_LEPTON_HEIGHT;
	}
#endif
	int height_diff = 0;
	if (CurrentState != DESCENDING && CurrentState != GROUNDED && (!at_destination || LinkedTo->TClass->BalloonHover)) {
		height_diff = height - Desired_Flight_Level();
	} else height_diff = height - ground_height;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (LinkedTo->Fetch_RTTI()==RTTI_UNIT && LinkedTo->TClass->BalloonHover &&
		static_cast<UnitClass*>(LinkedTo)->LowerForCargo()) {
		desired_height=CargoClearance;
		height_diff=height-ground_height;
	}
#endif
	bool moved = false;
	if (height_diff < desired_height
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !LinkedTo->IsCrashing
#endif
	) {
		int height_agl = LinkedTo->HeightAGL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Desired_Flight_Level and cargo queries may have run since the
		// support sample. Read the current position for the takeoff test.
		height_agl -= YR::ECS::SpatialLayer{LinkedTo->IsOnBridge}.FlightOffset(height_agl,
			[this] { return Map[LinkedTo->Get_Coord()].IsUnderBridge; });
#else
		if (Map[LinkedTo->Get_Coord()].IsUnderBridge && !LinkedTo->IsOnBridge) {
			if (LinkedTo->PositionCoord.Z >= Map.Get_Height_GL(LinkedTo->PositionCoord) + BRIDGE_LEPTON_HEIGHT) height_agl -= BRIDGE_LEPTON_HEIGHT;
		}
#endif
		if (height_agl == 0) {
			LinkedTo->Clear_Occupy_Bit(LinkedTo->PositionCoord);
			LinkedTo->IsOnBridge = false;
		}
		if (height_diff + Climb > desired_height) height += desired_height - height_diff;
		else height += Climb;
		moved = true;
	} else if (height_diff > desired_height) {
		if (height_diff - Climb < desired_height) height += desired_height - height_diff;
		else height -= Climb;
		if (height <= ground_height) height = ground_height;
		height_diff = MAX(height_diff, 0);
		moved = true;
	}
	if (LinkedTo->Get_Cell() != HeadToCoord.As_Cell()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !LinkedTo->IsCrashing && !GameExtensions::Modules::Movement(*LinkedTo->TClass,YR_MOVE_JET_NO_STOP,0)
#endif
	) {
		if (height_diff < desired_height / 2) CurrentSpeed = 0;
		if (height_diff < desired_height / 4) CurrentSpeed = 0;
	}
	if (moved) {
		LinkedTo->Height = height;
		if (need_to_mark) LinkedTo->Mark(MARK_UP);
	}
	Coord new_coord = Move_Coord(LinkedTo->PositionCoord, Facing.Current(), CurrentSpeed);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool changed_cell = new_coord.As_Cell() != LinkedTo->Get_Cell();
#endif
	LinkedTo->Set_Coord(new_coord);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (changed_cell && LinkedTo->TClass->SensorsSight > 0) LinkedTo->AddSensorsAt(new_coord.As_Cell());
#endif
	if (!LinkedTo->IsAttackedByLocomotor) {
		if (LinkedTo != NULL && LinkedTo->Fetch_RTTI() == RTTI_INFANTRY
			&& As_Infantry(LinkedTo)->Class->JumpJetTurn
			&& CurrentState == HOVERING && LinkedTo->TarCom != NULL) {
			Facing.Set(LinkedTo->GetTargetDirection(LinkedTo->TarCom));
		} else LinkedTo->PrimaryFacing.Set(Facing.Current());
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (LinkedTo->Fetch_RTTI()==RTTI_UNIT && static_cast<UnitClass*>(LinkedTo)->LiftedUnit>=0)
		GameExtensions::Units::RefreshPayloadIndex(*static_cast<UnitClass*>(LinkedTo));
#endif
	if (need_to_mark) LinkedTo->Mark(MARK_DOWN);
	else LinkedTo->IsDown = was_down;
}

// FUNCTION: GAMEMD 0x0054D6D0
Coord JumpjetLocomotionClass::Closest_Free_Spot(Coord const & to) const
{
	Coord closest;
	if (LinkedTo != NULL && LinkedTo->Fetch_RTTI() == RTTI_UNIT) {
		closest = Map[to].Center_Coord();
		if (closest != COORD_NONE) {
			closest.Z = Map.Get_Height_GL(closest);
			if (Map[closest].IsUnderBridge) {
				closest.Z += BRIDGE_LEPTON_HEIGHT;
			}
		}
	} else {
		closest = Map.Closest_Free_Spot(to);
		if (closest != COORD_NONE) {
			closest.Z = Map.Get_Height_GL(closest);
			if (Map[closest].IsUnderBridge) {
				closest.Z += BRIDGE_LEPTON_HEIGHT;
			}
		}
	}
	return(closest);
}

// FUNCTION: GAMEMD 0x0054D820
int JumpjetLocomotionClass::Desired_Flight_Level(void) const
{
	Coord coord = LinkedTo->PositionCoord;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (const auto* rules=GameExtensions::Modules::MovementFor(*LinkedTo->TClass)) {
		const bool ignore=rules->Get(YR_MOVE_JET_IGNORE_BUILDINGS,0)!=0;
		const bool predict=rules->Get(YR_MOVE_JET_PREDICT,0)!=0;
		if (ignore || predict) {
			const auto level=[ignore](const CellClass& cell) {
				const int z=ignore && cell.Cell_Building() ? cell.Get_Height() : cell.Occupier_Height();
				return z+(cell.IsUnderBridge ? BRIDGE_LEPTON_HEIGHT : 0);
			};
			int result=level(Map[coord]);
			if (CurrentSpeed<=0) return result;
			const auto facing=FacingType(Facing.Current().As_Dir8());
			// One probe per intervening cell: endpoints alone miss narrow obstacles.
			const int probes=predict ? GameExtensions::Battle::UnitRule(YR_B_RULE_LOOKAHEAD,
				*LinkedTo,nullptr,5,1,5,predict,ignore) : 1;
			for (int i=0; i<probes && coord.As_Cell()!=HeadToCoord.As_Cell(); ++i) {
				coord=Adjacent_Cell(coord,facing);
				const auto* next=YR::Common::Space::Lookup(Map,coord);
				if (!next) break;
				const int z=level(*next);
				if (!predict && z<result) return (result+z)/2;
				if (z>result) result=z;
			}
			return result;
		}
	}
#endif
	int height = Map[coord].Occupier_Height();
	if (Map[coord].IsUnderBridge) {
		height += BRIDGE_LEPTON_HEIGHT;
	}

	if (CurrentSpeed > 0) {
		coord = Adjacent_Cell(coord, (FacingType)Facing.Current().As_Dir8());
		int adjacent_height = Map[coord].Occupier_Height();
		if (Map[coord].IsUnderBridge) {
			height += BRIDGE_LEPTON_HEIGHT;
		}
		if (adjacent_height > height) {
			return(adjacent_height);
		}
		return((height + adjacent_height) / 2);
	}
	return(height);
}

// FUNCTION: GAMEMD 0x0054D930
void STDMETHODCALLTYPE JumpjetLocomotionClass::Mark_All_Occupation_Bits(int mark)
{
	if (mark == MARK_UP) {
		Coord headto = Head_To_Coord();
		if (headto != COORD_NONE && (CurrentState == GROUNDED || IsLanding)) {
			LinkedTo->Clear_Occupy_Bit(headto);
			IsLanding = false;
		}
	}
}

// FUNCTION: GAMEMD 0x0054D9B0
CoordStruct STDMETHODCALLTYPE JumpjetLocomotionClass::Head_To_Coord(void)
{
	if (CurrentState == GROUNDED) {
		return(LinkedTo->PositionCoord);
	} else {
		return(HeadToCoord);
	}
}

// FUNCTION: GAMEMD 0x0054DA00
HRESULT STDMETHODCALLTYPE JumpjetLocomotionClass::Begin_Piggyback(ILocomotion * pointer)
{
	if (pointer == NULL) {
		return(E_POINTER);
	}
	if (Piggybacker == NULL) {
		Piggybacker = pointer;
		return(S_OK);
	}
	return(E_FAIL);
}

// FUNCTION: GAMEMD 0x0054DA50
HRESULT STDMETHODCALLTYPE JumpjetLocomotionClass::End_Piggyback(ILocomotion ** pointer)
{
	if (pointer == NULL) {
		return(E_POINTER);
	}
	if (LinkedTo != NULL) {
		if (LinkedTo->IsAttackedByLocomotor || LinkedTo->IsLetGoByLocomotor) {
			LinkedTo->IsAttackedByLocomotor = false;
			LinkedTo->IsLetGoByLocomotor = false;
			if (!LinkedTo->House->IsHuman) {
				if (LinkedTo->Techno_Type_Class()->ResourceGatherer) {
					LinkedTo->QueueMission(MISSION_HARVEST, false);
				}
			}
		}
		LinkedTo->BeingManipulatedBy = NULL;
		LinkedTo->ChronoWarpedByHouse = NULL;
	}
	if (Piggybacker != NULL) {
		*pointer = Piggybacker;
		Piggybacker.Detach();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Restore_Piggyback_Power(*pointer);
#endif
		return(S_OK);
	}
	return(S_FALSE);
}

// FUNCTION: GAMEMD 0x0054DB00
boolean STDMETHODCALLTYPE JumpjetLocomotionClass::Is_Ok_To_End(void)
{
	if (!Is_Moving() && Piggybacker != NULL && !IsPiggyReady) {
		if (!LinkedTo->IsAttackedByLocomotor || LinkedTo->IsLetGoByLocomotor) {
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0054DB50
HRESULT STDMETHODCALLTYPE JumpjetLocomotionClass::Piggyback_CLSID(GUID * classid)
{
	if (classid == NULL) {
		return(E_POINTER);
	}

	if (Piggybacker != NULL) {
		IPersistPtr ptr(Piggybacker);
		if (ptr == NULL) {
			return(E_FAIL);
		}
		return(ptr->GetClassID(classid));
	}

	IPersistPtr ptr(this);
	if (ptr == NULL) {
		return(E_FAIL);
	}
	return(ptr->GetClassID(classid));
}

// FUNCTION: GAMEMD 0x0054DC60
HRESULT STDMETHODCALLTYPE JumpjetLocomotionClass::QueryInterface(REFIID riid, LPVOID * ppvObject)
{
	HRESULT result = BASECLASS::QueryInterface(riid, ppvObject);

	if (result == E_NOINTERFACE) {
		if (riid == IID_IPiggyback) {
			*ppvObject = (IPiggyback*)this;
		}
		if (*ppvObject == NULL) {
			result = E_NOINTERFACE;
		} else {
			AddRef();
			result = S_OK;
		}
	}
	return(result);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
Point2DStruct STDMETHODCALLTYPE JumpjetLocomotionClass::Shadow_Point(void)
{
	// Airborne units do not reliably carry IsOnBridge. Use the deck only
	// above its surface and only where the adjacent span is continuous.
	const Coord position = LinkedTo->Get_Coord();
	CellClass& cell = Map[position];
	int height = position.Z - cell.Get_Height(position);
	height -= YR::ECS::SpatialLayer{false}.FlightOffset(height, [&cell] {
		return cell.IsUnderBridge && cell.Adjacent_Cell(cell.IsBridgeEastWest ? FACING_N : FACING_W).IsUnderBridge;
	});
	return Point2D(0, Tactical::Z_Lepton_To_Pixel(height));
}
#endif

// FUNCTION: GAMEMD 0x0054DCC0
Matrix3DStruct STDMETHODCALLTYPE JumpjetLocomotionClass::Draw_Matrix(int * key)
{
	float forward=LinkedTo->AngleRotatedForwards, side=LinkedTo->AngleRotatedSideways;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// TiltCrashJumpjet gates crash physics. Ordinary blast rocking still draws.
	const bool tilt=true;
	if (GameExtensions::Modules::jetTiltActive && CurrentState!=GROUNDED && CurrentState!=CRASHING &&
		LinkedTo->Strength>0 && !LinkedTo->IsAttackedByLocomotor && CurrentSpeed>0) {
		GameExtensions::Modules::JetTilt(*LinkedTo->TClass,CurrentSpeed,Accel,
			Facing.Is_Rotating() ? Facing.Difference().Facing : 0,forward,side);
	}
#else
	const bool tilt=LinkedTo->TClass->TiltCrashJumpjet;
#endif
	if (tilt && ((float)fabs(side) >= 0.005 || (float)fabs(forward) >= 0.005)) {
		if (key) {
			*key = -1;
		}

		Matrix3D m1(true), m2(true);

		float val = LinkedTo->TClass->VoxelCenterY;
		float val2 = LinkedTo->TClass->VoxelCenterX;

		float scos, fcos, fsin;
		fcos = fastmath::cos(forward);
		fsin = fastmath::sin(forward);

		scos = fastmath::cos(side);
		float ssin = fastmath::sin(side);

		int num = fabs(ssin) * val + fabs(fsin) * val2;

		int x_offset = (int)(val2 - (float)(int)(fcos * val2));
		int y_offset = (int)(val - (float)(int)(scos * val));
		if (forward < 0.0f) {
			x_offset = -x_offset;
		}
		if (side > 0.0f) {
			y_offset = -y_offset;
		}

		m1.Translate_Z(num);
		m2.Translate_X(x_offset);
		m2.Translate_Y(y_offset);
		m2.Rotate_X(side);
		m2.Rotate_Y(forward);

		return((Matrix3DStruct &)((m1 * BASECLASS::Draw_Matrix(key)) * m2));
	}

	return(BASECLASS::Draw_Matrix(key));
}

// FUNCTION: GAMEMD 0x0054DF50
ULONG STDMETHODCALLTYPE JumpjetLocomotionClass::AddRef(void)
{
	return(BASECLASS::AddRef());
}

// FUNCTION: GAMEMD 0x0054DF60
ULONG STDMETHODCALLTYPE JumpjetLocomotionClass::Release(void)
{
	return(BASECLASS::Release());
}

// FUNCTION: GAMEMD 0x0054DF70
// JumpjetLocomotionClass::Is_Piggybacking

// FUNCTION: GAMEMD 0x0054DF90
// JumpjetLocomotionClass::Fetch_Object_Size

// SYNTHETIC: GAMEMD 0x0054DFA0
// ??_GJumpjetLocomotionClass@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x0054DFF0
// JumpjetLocomotionClass::QueryInterface

// FUNCTION: GAMEMD 0x0054E000
// JumpjetLocomotionClass::AddRef

// FUNCTION: GAMEMD 0x0054E010
// JumpjetLocomotionClass::Release

// FUNCTION: GAMEMD 0x0054E020
// JumpjetLocomotionClass::QueryInterface

// FUNCTION: GAMEMD 0x0054E030
// JumpjetLocomotionClass::AddRef

// FUNCTION: GAMEMD 0x0054E040
// JumpjetLocomotionClass::Release
