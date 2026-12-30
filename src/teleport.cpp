// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "geometry.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ecs/spatial.h"
#endif
#include "teleport.h"
#include "foot.h"
#include "techno.h"
#include "_map.h"
#include "_rules.h"
#include "house.h"
#include "rules.h"
#include "overtype.h"
#include "slavemgr.h"
#include "techtype.h"
#include "cell.h"
#include "map.h"
#include "globals.h"
#include "noinit.h"
#include <new.h>
#include <math.h>

// SYNTHETIC: GAMEMD 0x00717DF0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00717E20 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00717E40 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00717E60 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00717E80 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00717EA0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00717EC0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00717F00 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00717F30 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00717F60 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00717F90 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00717FA0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00717FC0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00717FE0 SYMBOL
// _$E52


// FUNCTION: GAMEMD 0x00718000
TeleportLocomotionClass::TeleportLocomotionClass(void) :
	BASECLASS(),
	DestinationCoord(COORD_NONE),
	LastCoords(COORD_NONE),
	IsMoving(false),
	Unknown35(false),
	Unknown36(false),
	State(0),
	Timer(),
	Piggybacker(NULL)
{
}

// FUNCTION: GAMEMD 0x00718080
boolean STDMETHODCALLTYPE TeleportLocomotionClass::Is_Moving(void)
{
	if (IsMoving == true) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00718090
boolean TeleportLocomotionClass::Is_Stationary(void)
{
	if (Is_Moving() == false) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x007180A0
CoordStruct STDMETHODCALLTYPE TeleportLocomotionClass::Destination(void)
{
	if (Is_Moving()) {
		return(DestinationCoord);
	}
	return(LinkedTo->PositionCoord);
}

// FUNCTION: GAMEMD 0x00718100
void STDMETHODCALLTYPE TeleportLocomotionClass::Move_To(CoordStruct to)
{
	if (!LinkedTo->IsUnderEMP() && !LinkedTo->IsParalyzed() && !LinkedTo->IsBeingWarpedOut() && !LinkedTo->IsWarpingIn()) {
		Coord dest = to;
		if (LinkedTo->UnlimboingInfantry && LinkedTo->RTTI == RTTI_INFANTRY) {
			CellClass & cell = Map[dest];
			cell.Incoming(COORD_NONE, true, true);
		}
		Pick_Arrival(dest);
		if (LastCoords != COORD_NONE) {
			IsMoving = true;
			DestinationCoord = LastCoords;
		} else {
			LinkedTo->Assign_Destination(NULL, true);
		}
	} else {
		LinkedTo->NavCom = NULL;
	}
}

// FUNCTION: GAMEMD 0x00718230
void STDMETHODCALLTYPE TeleportLocomotionClass::Stop_Moving(void)
{
	DestinationCoord = COORD_NONE;
	IsMoving = false;
	Unknown36 = false;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Can_Reserve_Arrival(FootClass const *unit)
{
	return unit && unit->IsActive && !unit->IsInLimbo && unit->Strength > 0 && !unit->IsSinking;
}
#endif

// FUNCTION: GAMEMD 0x00718260
bool TeleportLocomotionClass::Clear_Arrival(Coord to, bool flag)
{
	if (!flag) {
		ObjectClass * obj;
		if (Map[to].IsUnderBridge) {
			obj = Map[to].Cell_Bridge_Occupier();
		} else {
			obj = Map[to].Cell_Occupier();
		}
		int overlay = Map[to].Overlay;
		bool skip = false;
		while (obj != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (obj->Is_Foot() && (!obj->Techno_Type_Class()->ShiftCrushable ||
				(!Rule->ChronoInfantryCrush && LinkedTo->RTTI == RTTI_INFANTRY && obj->RTTI != RTTI_INFANTRY))) {
				int damage = LinkedTo->Techno_Type_Class()->MaxStrength;
				LinkedTo->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, false, NULL);
				return false;
			}
#endif
			if (!obj->IsIronCurtained() && obj->RTTI == RTTI_INFANTRY && LinkedTo->RTTI == RTTI_INFANTRY) {
				if (to == obj->Center_Coord()) {
					int damage = obj->Techno_Type_Class()->MaxStrength;
					obj->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, false, NULL);
				}
			} else if (!obj->IsIronCurtained() && obj->Is_Foot()) {
				int damage = obj->Techno_Type_Class()->MaxStrength;
				obj->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, false, NULL);
			} else if (obj->IsIronCurtained()) {
				int damage = LinkedTo->Techno_Type_Class()->MaxStrength;
				LinkedTo->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, false, NULL);
			} else if (!obj->Is_Foot()) {
				skip = true;
			}
			obj = obj->Next;
		}

		if (Map[to].IsUnderBridge) {
			if (!Map[to].IsBridgeTraversable) {
				skip = true;
			}
		}

		CellClass * cptr = &Map[Cell(LinkedTo->Center_Coord())];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool bridge = cptr->Is_Bridge_Here();
#else
		bool bridge = cptr->Is_Bridge_Here;
#endif
		if ((overlay != -1 && !OverlayTypes[overlay]->IsTiberium && !bridge) || skip) {
			MZoneType mzone = LinkedTo->Techno_Type_Class()->MZone;
			if (mzone == MZONE_FLYER) {
				mzone = MZONE_NORMAL;
			} else if (mzone == MZONE_DESTROYER) {
				mzone = MZONE_NORMAL;
			} else if (mzone == MZONE_AMPHIBIOUS_DESTROYER) {
				mzone = MZONE_AMPHIBIOUS;
			}
			Cell nearby = Map.Nearby_Location(Cell(to), SPEED_TRACK, Map.Get_Cell_Zone(&cptr->CellID, mzone, bridge), mzone, Map[Cell(to)].IsUnderBridge, Point2D(1, 1), false, false, false, true, Cell(0, 0));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (nearby == CELL_NONE) {
				// No alternative. Finish the search at the original position,
				// without looking up the sentinel as an actual map cell.
				LinkedTo->ChronoDestCoords = LinkedTo->PositionCoord;
				return true;
			}
#endif
			Coord offset = to - Map[to].Center_Coord();
			LinkedTo->ChronoDestCoords = offset + Map[nearby].Center_Coord();
			return(false);
		}
	} else {
		if (LastCoords != COORD_NONE) {
			LinkedTo->Clear_Occupy_Bit(LastCoords);
		} else {
			LinkedTo->Clear_Occupy_Bit(LinkedTo->PositionCoord);
		}
		LastCoords = LinkedTo->ChronoDestCoords;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Sample the selected destination once, after clearing the old
		// reservation. Keep the native layer choice separate from terrain.
		const auto& tile = Map[LastCoords];
		const YR::ECS::SpatialLayer arrival{tile.IsUnderBridge && !LinkedTo->IsOnBridge};
		LastCoords.Z = arrival.AboveTerrain(tile.Get_Height(LastCoords));
		LinkedTo->IsOnBridge = arrival.deck;
#else
		LastCoords.Z = Map.Get_Height_GL(LastCoords);
		if (Map[LastCoords].IsUnderBridge && !LinkedTo->IsOnBridge) {
			LinkedTo->IsOnBridge = true;
			LastCoords.Z += BRIDGE_LEPTON_HEIGHT;
		} else {
			LinkedTo->IsOnBridge = false;
		}
		LinkedTo->Set_Occupy_Bit(LastCoords);
#endif
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Collision damage can retire the traveller while resolving the destination.
	if (!Can_Reserve_Arrival(LinkedTo)) return true;
#endif
	if (LastCoords != COORD_NONE) {
		LinkedTo->Set_Occupy_Bit(LastCoords);
	} else {
		LinkedTo->Set_Occupy_Bit(LinkedTo->PositionCoord);
	}
	return(true);
}

// FUNCTION: GAMEMD 0x007187A0
void TeleportLocomotionClass::Check_Landing(Coord to)
{
	ObjectClass * obj = Map[to].Cell_Occupier();
	while (obj != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (obj->IsIronCurtained() || (obj->Is_Foot() && (!obj->Techno_Type_Class()->ShiftCrushable ||
				(!Rule->ChronoInfantryCrush && LinkedTo->RTTI == RTTI_INFANTRY && obj->RTTI != RTTI_INFANTRY)))) {
#else
		if (obj->IsIronCurtained()) {
#endif
			int damage = LinkedTo->Techno_Type_Class()->MaxStrength;
			LinkedTo->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, false, NULL);
		}
		obj = obj->Next;
	}

	bool bridge = false;
	if (LinkedTo->Techno_Type_Class()->Naval) {
		if (Map[to].IsUnderBridge || Map[to].Land_Type() == LAND_ROAD) {
			bridge = true;
		}
	}

	bool powered = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const MZoneType zone = LinkedTo->Techno_Type_Class()->MZone;
	if (zone == MZONE_AMPHIBIOUS || zone == MZONE_AMPHIBIOUS_CRUSHER ||
		zone == MZONE_AMPHIBIOUS_DESTROYER || zone == MZONE_WATER_BEACH) {
		powered = true;
	} else if (LinkedTo->Techno_Type_Class()->Speed == SPEED_HOVER && zone != MZONE_FLYER) {
#else
	if (LinkedTo->Techno_Type_Class()->Speed == SPEED_HOVER) {
#endif
		powered = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (LinkedTo->Techno_Type_Class()->Needs_Power_Center()) {
#else
		if (LinkedTo->Techno_Type_Class()->PoweredUnit) {
#endif
			if (!LinkedTo->House->GainedPoweredCenter(LinkedTo->Techno_Type_Class())) {
				powered = false;
			}
		}
	}

	if (Map[Cell(to)].Land_Type() == LAND_WATER && !powered && !LinkedTo->Techno_Type_Class()->Naval && LinkedTo->RTTI != RTTI_INFANTRY && !Map[to].IsUnderBridge && Map[to].Land_Type() != LAND_ROAD) {
		LinkedTo->IsSinking = true;
		LinkedTo->Stun();
		if (LinkedTo->SlaveManager != NULL) {
			LinkedTo->SlaveManager->Killed(LinkedTo->BeingManipulatedBy, LinkedTo->ChronoWarpedByHouse);
			delete LinkedTo->SlaveManager;
			LinkedTo->SlaveManager = NULL;
		}
		if (LinkedTo->BeingManipulatedBy != NULL) {
			LinkedTo->RegisterDestruction(LinkedTo->BeingManipulatedBy);
		} else if (LinkedTo->ChronoWarpedByHouse != NULL) {
			LinkedTo->Record_The_Kill(LinkedTo->ChronoWarpedByHouse);
		}
		return;
	}

	if (LinkedTo->Can_Enter_Cell(&Map[Cell(to)], FACING_NONE, -1, NULL, true) == MOVE_NO || bridge) {
		if (Map[Cell(to)].Is_Tile_With_Water() && LinkedTo->RTTI != RTTI_INFANTRY) {
			LinkedTo->IsSinking = true;
			LinkedTo->Stun();
			if (LinkedTo->SlaveManager != NULL) {
				LinkedTo->SlaveManager->Killed(LinkedTo->BeingManipulatedBy, LinkedTo->ChronoWarpedByHouse);
				delete LinkedTo->SlaveManager;
				LinkedTo->SlaveManager = NULL;
			}
		} else {
			int damage = LinkedTo->Techno_Type_Class()->MaxStrength;
			LinkedTo->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, false, NULL);
		}
	}
}

// FUNCTION: GAMEMD 0x00718B70
bool TeleportLocomotionClass::Pick_Arrival(Coord const & coord)
{
	if (LastCoords != COORD_NONE) {
		LinkedTo->Clear_Occupy_Bit(LastCoords);
	} else {
		LinkedTo->Clear_Occupy_Bit(LinkedTo->PositionCoord);
	}

	Coord crd = coord;

	if (coord != COORD_NONE) {
		bool isbridge = Map[crd].IsUnderBridge && LinkedTo->PositionCoord.Z > 3 * LEVEL_LEPTON_H + Map.Get_Height_GL(crd);

		if (LinkedTo->Fetch_RTTI() == RTTI_INFANTRY) {
			bool any_spot = false;
			if (LinkedTo->Ready_To_Next_Mission()) {
				LinkedTo->Commence();
			}
			if (LinkedTo->Get_Mission() == MISSION_CAPTURE || LinkedTo->Get_Mission() == MISSION_EATEN || LinkedTo->Get_Mission() == MISSION_ENTER || LinkedTo->Get_Mission() == MISSION_PATROL) {
				ObjectClass * unit = (ObjectClass *)LinkedTo->NavCom;
				unit = (unit != NULL && ((AbstractClass *)unit)->Fetch_RTTI() == RTTI_UNIT) ? unit : NULL;
				if (unit != NULL && unit->PositionCell == coord.As_Cell()) {
					any_spot = true;
				}
				ObjectClass * aircraft = (ObjectClass *)LinkedTo->NavCom;
				aircraft = (aircraft != NULL && ((AbstractClass *)aircraft)->Fetch_RTTI() == RTTI_AIRCRAFT) ? aircraft : NULL;
				if (aircraft != NULL && aircraft->PositionCell == coord.As_Cell()) {
					any_spot = true;
				}
				BuildingClass * building = (BuildingClass *)LinkedTo->NavCom;
				building = (building != NULL && ((AbstractClass *)building)->Fetch_RTTI() == RTTI_BUILDING) ? building : NULL;
				if (building != NULL && Map[coord].Cell_Building() == building) {
					any_spot = true;
				}
			}

			Coord old = LastCoords;
			LastCoords = Map[crd].Closest_Free_Spot(crd, any_spot, isbridge);
			if (LinkedTo->Can_Enter_Cell(&Map[LastCoords.As_Cell()])) {
				LastCoords = COORD_NONE;
			}
			Map[old].Center_Coord();

			if (LastCoords == COORD_NONE) {
				ObjectClass * obj = (ObjectClass *)LinkedTo->NavCom;
				if (obj != NULL && (obj->AbstractFlags & 2)) {
					MZoneType mzone = LinkedTo->Techno_Type_Class()->MZone;
					Cell navcell = obj->Destination_Coord().As_Cell();
					CellClass * cellptr = &Map[LinkedTo->Destination_Coord()];
					bool onbridge = LinkedTo->Is_Moving_Onto_Bridge();
					Cell nearcell = Map.Nearby_Location(navcell, LinkedTo->Techno_Type_Class()->Speed, Map.Get_Cell_Zone(&cellptr->CellID, mzone, onbridge), mzone, Map[navcell].IsUnderBridge, Point2D(1, 1), false, true);
					if (nearcell != CELL_NONE) {
						LastCoords = Map[nearcell].Closest_Free_Spot(Map[nearcell].Center_Coord(), any_spot, isbridge);
					}
				}
			}
		} else if (LinkedTo->IsImmobilized) {
			LinkedTo->Set_Occupy_Bit(LastCoords);
		} else {
			MZoneType mzone = LinkedTo->Techno_Type_Class()->MZone;
			Cell cell = coord.As_Cell();
			if (cell != CELL_NONE) {
				if (LinkedTo->Can_Enter_Cell(&Map[cell])) {
					int zone = Map.Get_Cell_Zone(&cell, mzone, isbridge);
					cell = Map.Nearby_Location(cell, LinkedTo->Techno_Type_Class()->Speed, zone, mzone, isbridge);
				}
			}
			if (cell != CELL_NONE) {
				LinkedTo->Clear_Occupy_Bit(LastCoords);
				LastCoords = Coord(Map[cell].Center_Coord().As_Cell());
				LastCoords.Z = Map.Get_Height_GL(LastCoords);
				LinkedTo->Set_Occupy_Bit(LastCoords);
			}
		}
	} else {
		LastCoords = coord;
	}

	if (LastCoords != COORD_NONE) {
		LinkedTo->Set_Occupy_Bit(LastCoords);
		return(true);
	}

	LinkedTo->Set_Occupy_Bit(LinkedTo->PositionCoord);
	return(false);
}

// FUNCTION: GAMEMD 0x007192C0
void STDMETHODCALLTYPE TeleportLocomotionClass::Do_Turn(DirStruct coord)
{
	LinkedTo->PrimaryFacing.Set_Desired(coord);
}

#include "anim.h"
#include "bullet.h"
#include "parasite.h"
#include "unit.h"
#include "unittype.h"
#include "voc.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_a.h"
#include "game/extensions/techno_ref.h"
#include "animtype.h"
#include "_weapon.h"
#include "weapon.h"
#include "bullettype.h"

static void Warp_Animation(FootClass& actor,const YR_WarpEffectV1& effect,const AnimTypeClass* fallback)
{
	const auto* type=effect.animation>=0 ? AnimTypes[effect.animation] : fallback;
	if (type) {
		auto* animation=new AnimClass(type,actor.PositionCoord);
		if (animation) animation->Owner=actor.House;
	}
}

static bool Warp_Weapon(FootClass& actor,const YR_WarpEffectV1& effect,int distance)
{
	if (effect.weapon<0) return true;
	const auto ref=GameExtensions::TechnoRefs::Make(actor);
	if (!ref.registration) return false;
	const int type=actor.Techno_Type_Class()->Fetch_Heap_ID();
	const auto* owner=actor.House;
	const Coord origin=actor.PositionCoord;
	// A self detonation may remove the actor or replace its locomotor.
	const ILocomotionPtr movement=actor.Locomotion;
	auto* weapon=Weapons[effect.weapon];
	const int damage=effect.flags&YR_WARP_DAMAGE_CELLS ? distance/256 : weapon->Attack;
	auto* shot=Create_Bullet(weapon->Bullet,&actor,&actor,damage,weapon->WarheadPtr,weapon->MaxSpeed,false);
	if (!shot) return true;
	shot->Set_Weapon_Type(weapon);
	shot->Detonate(actor.Center_Coord());
	shot->Delete_Me();
	const TechnoClass* live{};
	return GameExtensions::TechnoRefs::ResolveRef(&ref,type,live)==YR_TECHNO_OK && live==&actor &&
		actor.House==owner && actor.PositionCoord==origin && !actor.IsSinking &&
		movement.GetInterfacePtr()==actor.Locomotion.GetInterfacePtr();
}

int GameExtensions::Modules::WarpDelay(const TechnoClass& actor,int distance) noexcept
{
	const int minimum=Parameter(actor,YR_PARAM_WARP_MIN_TICKS,Rule->ChronoMinimumDelay,0,INT_MAX);
	const int threshold=Parameter(actor,YR_PARAM_WARP_MIN_DISTANCE,Rule->ChronoRangeMinimum,0,INT_MAX);
	if (distance<threshold || !Parameter(actor,YR_PARAM_WARP_TRIGGER,Rule->ChronoTrigger,0,1)) return minimum;
	const int factor=Parameter(actor,YR_PARAM_WARP_FACTOR,Rule->ChronoDistanceFactor,1,INT_MAX);
	return factor>0 ? (std::max)(minimum,distance/factor) : minimum;
}
#endif

static inline void Chrono_Out_Sound(FootClass * object)
{
	int sound = object->Techno_Type_Class()->ChronoOutSound;
	if (sound != -1 || (sound = Rule->ChronoOutSound) != -1) {
		VocClass::PlayAt(sound, object->PositionCoord);
	}
}

static inline void Chrono_In_Sound(FootClass * object)
{
	int sound = object->Techno_Type_Class()->ChronoInSound;
	if (sound != -1 || (sound = Rule->ChronoInSound) != -1) {
		VocClass::PlayAt(sound, object->PositionCoord);
	}
}

// FUNCTION: GAMEMD 0x007192F0
boolean STDMETHODCALLTYPE TeleportLocomotionClass::Process(void)
{
	if (LinkedTo->WarpingOut && State == 0 && LinkedTo->unknown_280 == 0) {
		Process_Delay();
		return(false);
	}

	if (State == 0 && LinkedTo->unknown_280 != 0) {
		State = LinkedTo->unknown_280;
		return(false);
	}

	if (!LinkedTo->IsImmobilized) {
		if (State <= 0) {
			if (Is_Moving()) {
				if (LinkedTo->PositionCoord == LastCoords || LastCoords == COORD_NONE) {
					LinkedTo->Assign_Destination(NULL, true);
					Stop_Moving();
					return(false);
				}

				LinkedTo->BecomeUntargetable();
				for (int index = Bullets.Count() - 1; index >= 0; index--) {
					if (Bullets[index]->TarCom == LinkedTo) {
						Bullets[index]->LoseTarget();
					}
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const int distance=(Coord(LinkedTo->PositionCoord)-LastCoords).Length();
				const auto effect=GameExtensions::Modules::WarpEffect(*LinkedTo,YR_WARP_OUT,distance);
				Warp_Animation(*LinkedTo,effect,Rule->WarpOut);
				if (effect.weapon>=0) {
					// Consume the request before a potentially recursive detonation.
					const auto arrival=LastCoords;
					Stop_Moving();
					if (!Warp_Weapon(*LinkedTo,effect,distance) || IsMoving || LastCoords!=arrival) return false;
				}
#else
				new AnimClass(Rule->WarpOut, LinkedTo->PositionCoord);

				int distance = (LinkedTo->Center_Coord() - LastCoords).Length();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Timer = GameExtensions::Modules::WarpDelay(*LinkedTo,distance);
#else
				Timer = 0;
				if (Rule->ChronoTrigger) {
					Timer = distance / Rule->ChronoDistanceFactor;
				}
				Timer = (Timer > Rule->ChronoMinimumDelay) ? Timer : Rule->ChronoMinimumDelay;
				if (distance < Rule->ChronoRangeMinimum) {
					Timer = Rule->ChronoMinimumDelay;
				}
#endif

				LinkedTo->WarpingOut = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (LinkedTo->Fetch_RTTI()==RTTI_UNIT &&
					(static_cast<UnitClass*>(LinkedTo)->Class->Harvester || static_cast<UnitClass*>(LinkedTo)->Class->Weeder)) {
#else
				if (LinkedTo->Fetch_RTTI() == RTTI_UNIT && ((UnitClass *)LinkedTo)->Class->Harvester) {
#endif
					Timer = 0;
					LinkedTo->WarpingOut = false;
				}

				if (LinkedTo->ParasiteEatingMe != NULL) {
					LinkedTo->ParasiteEatingMe->ParasiteImUsing->ExitUnit();
				}

				LinkedTo->Mark(MARK_UP);
				Chrono_Out_Sound(LinkedTo);

				LinkedTo->Set_Coord(LastCoords);
				Cell cellid = LastCoords.As_Cell();
				CellClass * cell = &Map[cellid];
				LinkedTo->Set_Coord(LastCoords);
				if (cell->IsUnderBridge) {
					LinkedTo->IsOnBridge = true;
				} else {
					LinkedTo->IsOnBridge = false;
				}
				LinkedTo->Set_Height_AGL(0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Boarding may put the traveller into limbo during PCP_END. Do
				// not insert it ahead of the carrier in the destination chain.
				const auto* carrier = LinkedTo->Get_Mission() == MISSION_ENTER ? LinkedTo->FUN_0065AD30(0) : nullptr;
				const bool boarding = carrier && carrier != LinkedTo && carrier->TClass->MaxPassengers > 0 &&
					carrier->Get_Cell() == cellid;
				if (!boarding)
#endif
					LinkedTo->Mark(MARK_DOWN);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// End this step before cell callbacks, so a redirected order
				// cannot be cleared by completion of the old one.
				const ILocomotionPtr keepAlive=LinkedTo->Locomotion;
				Stop_Moving();
				const Coord landed=LinkedTo->PositionCoord;
				const auto landingRef=GameExtensions::TechnoRefs::Make(*LinkedTo);
				const auto* landingOwner=LinkedTo->House;
				const auto* landingType=LinkedTo->Techno_Type_Class();
#endif
				Chrono_In_Sound(LinkedTo);
				LinkedTo->Per_Cell_Process(PCP_END);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Cell triggers or a crate can destroy or redirect the traveller.
				const auto stillHere=[&](bool allowRedirect=false) {
					const TechnoClass* live{};
					if (landingRef.registration && (GameExtensions::TechnoRefs::ResolveRef(&landingRef,-1,live)!=YR_TECHNO_OK ||
						live!=LinkedTo)) return false;
					return (allowRedirect || !IsMoving) && Can_Reserve_Arrival(LinkedTo) &&
						LinkedTo->Locomotion.GetInterfacePtr()==keepAlive.GetInterfacePtr() && LinkedTo->PositionCoord==landed &&
						LinkedTo->Techno_Type_Class()==landingType && LinkedTo->House==landingOwner;
				};
				// A refused passenger still needs its cell, even if the callback
				// has already given it a new destination from that same position.
				if (!stillHere(boarding)) return false;
				if (boarding && !LinkedTo->IsDown) LinkedTo->Mark(MARK_DOWN);
				if (IsMoving) return false;
#else
				Stop_Moving();
#endif
				cell->Goodie_Check(LinkedTo);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!stillHere()) return false;
#endif
				LinkedTo->Assign_Destination(NULL, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (stillHere()) {
					LinkedTo->unknown_280=0;
					const auto incoming=GameExtensions::Modules::WarpEffect(*LinkedTo,YR_WARP_IN,distance);
					Warp_Animation(*LinkedTo,incoming,Rule->WarpIn);
					Warp_Weapon(*LinkedTo,incoming,distance);
				}
#else
				new AnimClass(Rule->WarpOut, LinkedTo->PositionCoord);
				LinkedTo->unknown_280 = 0;
#endif
				return(false);
			}
			return(false);
		}
	} else if (State == 0) {
		LinkedTo->BeingWarpedOut = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Timer = GameExtensions::Modules::Parameter(*LinkedTo,YR_PARAM_WARP_PRE_TICKS,60,0,INT_MAX);
#else
		Timer = 60;
#endif
		State++;
		return(false);
	}

	if (State == 1) {
		Process_Delay();
		return(false);
	}

	if (State == 2) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Warp_Animation(*LinkedTo,GameExtensions::Modules::WarpEffect(*LinkedTo,YR_SHIFT_OUT),Rule->WarpOut);
#else
		new AnimClass(Rule->WarpOut, LinkedTo->PositionCoord);
#endif
		LinkedTo->Mark(MARK_UP);
		Chrono_Out_Sound(LinkedTo);
		LinkedTo->WarpingOut = true;
		LinkedTo->IsImmobilized = false;
		LinkedTo->BeingWarpedOut = false;
		LinkedTo->IsOnBridge = false;
		bool done = Clear_Arrival(LinkedTo->ChronoDestCoords, false);
		State++;
		if (done) {
			State++;
			return(false);
		}
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (State >= 3 && State <= 5 && !Can_Reserve_Arrival(LinkedTo)) {
		// Cancel an interrupted arrival without putting a dead unit back on
		// the map or assigning it an idle mission via Process_Delay.
		LinkedTo->WarpingOut = false;
		LinkedTo->ChronoWarpedByHouse = nullptr;
		LinkedTo->BeingManipulatedBy = nullptr;
		LinkedTo->unknown_280 = 0;
		IsMoving = false;
		State = 0;
		return false;
	}
#endif
	if (State == 3) {
		if (Clear_Arrival(LinkedTo->ChronoDestCoords, false)) {
			State++;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		LinkedTo->ChronoLockRemaining=GameExtensions::Modules::Parameter(*LinkedTo,YR_PARAM_WARP_CLEAR_TICKS,Rule->ChronoDelay,0,INT_MAX);
#else
		LinkedTo->ChronoLockRemaining = Rule->ChronoDelay;
#endif
		return(false);
	}

	if (State == 4) {
		Clear_Arrival(LinkedTo->ChronoDestCoords, true);
		LinkedTo->Set_Coord(LastCoords);
		LinkedTo->Set_Height_AGL(0);
		LinkedTo->Mark(MARK_DOWN);
		State++;
		return(false);
	}

	if (State == 5) {
		LinkedTo->Set_Coord(LastCoords);
		LinkedTo->Set_Height_AGL(0);
		LinkedTo->Mark(MARK_DOWN);
		Chrono_In_Sound(LinkedTo);
		if (!Map.In_Local_Radar(LinkedTo->PositionCell)) {
			LinkedTo->IsInPlayfield = false;
		}
		if (LinkedTo->unknown_280 == 0) {
			Check_Landing(LastCoords);
		}
		if (LinkedTo->IsActive) {
			LinkedTo->Per_Cell_Process(PCP_END);
			Stop_Moving();
			LinkedTo->BeingManipulatedBy = NULL;
			LinkedTo->ChronoWarpedByHouse = NULL;
			LinkedTo->Assign_Archive_Target(NULL);
			LinkedTo->Assign_Destination(NULL, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Timer=GameExtensions::Modules::Parameter(*LinkedTo,YR_PARAM_WARP_LOCK_TICKS,LinkedTo->ChronoLockRemaining,0,INT_MAX);
			Warp_Animation(*LinkedTo,GameExtensions::Modules::WarpEffect(*LinkedTo,YR_SHIFT_IN),Rule->WarpIn);
#else
			Timer = LinkedTo->ChronoLockRemaining;
			new AnimClass(Rule->WarpOut, LinkedTo->PositionCoord);
#endif
			State++;
			return(false);
		}
		return(false);
	}

	if (State == 6) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A sphere delay starts after the arrival lock. Reuse the existing
		// normal phase-in timer, which already survives save/restore.
		// Reinforcements enter via unknown_280 and own their entire delay.
		if (Timer==0 && !LinkedTo->unknown_280) {
			const int post=GameExtensions::Modules::Parameter(*LinkedTo,YR_PARAM_WARP_SPHERE_TICKS,0,0,INT_MAX);
			if (post>0) {
				LinkedTo->WarpingOut=true;
				Timer=post;
				IsMoving=false;
				State=0;
				return false;
			}
		}
#endif
		Process_Delay();
		return(false);
	}

	if (State == 7) {
		LinkedTo->WarpingOut = false;
		LinkedTo->Assign_Archive_Target(NULL);
		LinkedTo->Assign_Destination(NULL, true);
		IsMoving = false;
		LinkedTo->unknown_280 = 0;
		State = 0;
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00719BF0
void STDMETHODCALLTYPE TeleportLocomotionClass::Process_Delay(void)
{
	if (Timer == 0) {
		LinkedTo->WarpingOut = false;
		if (LinkedTo->TarCom == NULL) {
			LinkedTo->Shorten_Targeting_Timer();
			if (!LinkedTo->FUN_00709480()) {
				LinkedTo->Enter_Idle_Mode(false, true);
			}
		}
		if (State > 0) {
			State++;
		}
	}
}

// FUNCTION: GAMEMD 0x00719C60
HRESULT STDMETHODCALLTYPE TeleportLocomotionClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_TeleportLocomotion;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x00719CA0
HRESULT STDMETHODCALLTYPE TeleportLocomotionClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) TeleportLocomotionClass(NoInitClass());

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

// FUNCTION: GAMEMD 0x00719D40
HRESULT STDMETHODCALLTYPE TeleportLocomotionClass::Save(IStream * stream, BOOL cleardirty)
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

// FUNCTION: GAMEMD 0x00719E20
LayerType STDMETHODCALLTYPE TeleportLocomotionClass::In_Which_Layer(void)
{
	return(LAYER_GROUND);
}

// FUNCTION: GAMEMD 0x00719E30
HRESULT STDMETHODCALLTYPE TeleportLocomotionClass::QueryInterface(REFIID riid, LPVOID * ppvObject)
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

// FUNCTION: GAMEMD 0x00719E90
HRESULT STDMETHODCALLTYPE TeleportLocomotionClass::Begin_Piggyback(ILocomotion * pointer)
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

// FUNCTION: GAMEMD 0x00719EE0
HRESULT STDMETHODCALLTYPE TeleportLocomotionClass::End_Piggyback(ILocomotion ** pointer)
{
	if (pointer == NULL) {
		return(E_POINTER);
	}
	if (LinkedTo != NULL) {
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

// FUNCTION: GAMEMD 0x00719F30
boolean STDMETHODCALLTYPE TeleportLocomotionClass::Is_Ok_To_End(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (LinkedTo && LinkedTo->WarpingOut && Timer!=0) return false;
#endif
	if (!Is_Moving() && Piggybacker != NULL && !Unknown35 && !LinkedTo->IsImmobilized && State == 0 && !LinkedTo->IsAttackedByLocomotor) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00719F80
HRESULT STDMETHODCALLTYPE TeleportLocomotionClass::Piggyback_CLSID(GUID * classid)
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

// FUNCTION: GAMEMD 0x0071A090
void STDMETHODCALLTYPE TeleportLocomotionClass::Mark_All_Occupation_Bits(int mark)
{
	if (mark == MARK_UP) {
		LinkedTo->Clear_Occupy_Bit((Coord)Head_To_Coord());
	}
}

// FUNCTION: GAMEMD 0x0071A0E0
// TeleportLocomotionClass::AddRef

// FUNCTION: GAMEMD 0x0071A0F0
// TeleportLocomotionClass::Release

// FUNCTION: GAMEMD 0x0071A100
// TeleportLocomotionClass::Is_Piggybacking

// FUNCTION: GAMEMD 0x0071A120
// TeleportLocomotionClass::Fetch_Object_Size

// SYNTHETIC: GAMEMD 0x0071A130
// ??_GTeleportLocomotionClass@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x0071A160
// TeleportLocomotionClass::QueryInterface

// FUNCTION: GAMEMD 0x0071A170
// TeleportLocomotionClass::AddRef

// FUNCTION: GAMEMD 0x0071A180
// TeleportLocomotionClass::Release

// FUNCTION: GAMEMD 0x0071A190
// TeleportLocomotionClass::QueryInterface

// FUNCTION: GAMEMD 0x0071A1A0
// TeleportLocomotionClass::AddRef

// FUNCTION: GAMEMD 0x0071A1B0
// TeleportLocomotionClass::Release
