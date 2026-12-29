// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/battle_visuals.h"
#include "game/extensions/yrpp_a_spawn.h"
#include "game/extensions/yrpp_a.h"
#include "cast.h"
#include "game/common_space.h"
#include "tracker.h"
#endif
#include "globals.h"
#include "geometry.h"
#include "rocket.h"
#include "fastmath.h"
#include "_map.h"
#include "_rules.h"
#include "aircraft.h"
#include "airctype.h"
#include "anim.h"
#include "cell.h"
#include "combat.h"
#include "foot.h"
#include "inline.h"
#include "rules.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "bullet.h"
#include "weapon.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/engine_combat.h"
#endif

// SYNTHETIC: GAMEMD 0x00661CB0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00661CE0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00661D00 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00661D20 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00661D40 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00661D60 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00661D80 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00661DC0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00661DF0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00661E20 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00661E50 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00661E60 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00661E80 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00661EA0 SYMBOL
// _$E60

// FUNCTION: GAMEMD 0x00661EC0
RocketLocomotionClass::RocketLocomotionClass(void) :
	BASECLASS(),
	MovingDestination(COORD_NONE),
	MissionState(0),
	CurrentSpeed(0.0),
	Unknown50(true),
	IsElite(false),
	CurrentPitch(0.0f),
	Unknown58(0)
{
}

// FUNCTION: GAMEMD 0x00661F30
RocketLocomotionClass::~RocketLocomotionClass(void)
{
}

// FUNCTION: GAMEMD 0x00661F50
boolean STDMETHODCALLTYPE RocketLocomotionClass::Is_Moving(void)
{
	return(MovingDestination != COORD_NONE);
}

// FUNCTION: GAMEMD 0x00661F90
boolean STDMETHODCALLTYPE RocketLocomotionClass::Is_Moving_Now(void)
{
	if (MissionState >= 3 && MissionState <= 5) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00661FB0
CoordStruct STDMETHODCALLTYPE RocketLocomotionClass::Destination(void)
{
	return(MovingDestination);
}

// FUNCTION: GAMEMD 0x00661FE0
Coord RocketLocomotionClass::Position_At(int distance)
{
	Coord pos = LinkedTo->PositionCoord;
	int flat = (int)(fastmath::cos(CurrentPitch) * (double)distance);
	Coord result = Move_Coord(pos, LinkedTo->PrimaryFacing.Current(), flat);
	result.Z = (int)(fastmath::sin(CurrentPitch) * (double)distance + pos.Z);
	return(result);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool AirImpact(const FootClass& missile,const Coord& point)
{
	if (!GameExtensions::Modules::movementActive) return false;
	const int mode=GameExtensions::Modules::Movement(*missile.TClass,YR_MOVE_TRACE_MISSILE,-1);
	if (mode<0) return false;
	if (mode && missile.NavCom) {
		const auto* target=As_Techno(missile.NavCom);
		if (target && target->IsActive && !target->IsInLimbo && target->Strength>0) return target->In_Air();
	}
	// A fixed shot or lost target may no longer have an airborne NavCom.
	// A bridge deck alone is never an air target.
	const auto* cell=YR::Common::Space::Lookup(Map,point);
	return cell && point.Z>Map.Get_Height_GL(point)+(cell->IsUnderBridge ? BRIDGE_LEPTON_HEIGHT : 0);
}
#endif

// FUNCTION: GAMEMD 0x006620F0
bool RocketLocomotionClass::Reached_Target(RocketStruct const * data)
{
	int z = Position_At(data->BodyLength).Z;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (AirImpact(*LinkedTo,MovingDestination)) {
		const int radius=MAX(1,int(CurrentSpeed)+1);
		if (LinkedTo->Distance(MovingDestination)<=radius || LinkedTo->Get_Height_AGL()<=0) {
			Detonate();
			return true;
		}
		return false;
	}
#endif
	if (z <= MovingDestination.Z) {
		Detonate();
		return(true);
	}
	CellClass * cell = LinkedTo->Get_Cell_Ptr();
	if (cell != NULL && cell->IsUnderBridge) {
		if (cell->Center_Coord().Z == MovingDestination.Z && z <= MovingDestination.Z + BRIDGE_LEPTON_HEIGHT) {
			Detonate();
			return(true);
		}
	}
	if (LinkedTo->Get_Height_AGL() <= 0) {
		Detonate();
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00662240
double RocketLocomotionClass::Pitch_To_Target(void)
{
	Coord pos = LinkedTo->PositionCoord;
	Coord diff = MovingDestination - pos;
	int dx = diff.X;
	int dy = diff.Y;
	int dz = diff.Z;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	double flat = fastmath::sqrt(double(dx)*dx + double(dy)*dy);
	if (flat==0 && dz>0 && AirImpact(*LinkedTo,MovingDestination)) return 1.5707963267948966;
#else
	double flat = fastmath::sqrt((double)(dx * dx + dy * dy));
#endif
	if (flat > 0.0) {
		double pitch = fastmath::atan((double)dz / flat);
		return(pitch);
	}
	return(-1.5707963267948966);
}

static char const * DAT_008399AC = "V3TAKOFF";
static char const * DAT_008399B0 = "V3TRAIL";

static inline int _Planar_Distance(ObjectClass const * object, Coord const & to)
{
	int distance = Point2D(object->Center_Coord()).Distance_To(Point2D(to));
	return(distance);
}

// FUNCTION: GAMEMD 0x006622C0
boolean STDMETHODCALLTYPE RocketLocomotionClass::Process(void)
{
	bool detonated = false;
	bool exploded = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A direct strength write can bypass Take_Damage. Resolve before the
	// target and takeoff branches, including zero-speed launch frames.
	if (!LinkedTo) return false;
	if (LinkedTo->Strength <= 0 && GameExtensions::Modules::InterceptDeath(static_cast<AircraftClass*>(LinkedTo)->Class)) {
		auto* rocket = LinkedTo;
		const int id = rocket->Fetch_ID();
		// Only nested synchronous impacts can revisit this branch. Walk the
		// active call chain, not the aircraft list (including A -> B -> A).
		struct Pending {
			int id;
			Pending*& head;
			Pending* previous;
			~Pending() { head=previous; }
		};
		static thread_local Pending* active=nullptr;
		for (auto* p=active;p;p=p->previous) if (p->id==id) return false;
		Pending pending{id,active,active};
		active=&pending;
		const YR::Common::Combat::Engine::Identity dying(rocket);
		AircraftTracker.Remove(rocket);
		namespace Battle=GameExtensions::Battle;
		Battle::DeathLoadout loadout;
		const bool replaced=Battle::Enabled(YR_B_DEATH_LOADOUT) &&
			Battle::UnitRule(YR_B_RULE_DIRECT_INTERCEPT,*rocket,nullptr,0,0,1)==1 &&
			Battle::DeathChoice(*rocket,nullptr,nullptr,loadout) &&
			Battle::FireReplacement(*rocket,loadout);
		if (!replaced && dying.Matches(rocket) && rocket->IsActive) rocket->FireDeathWeapon(0);
		if (dying.Matches(rocket) && TargetTracker[id]==rocket && rocket->IsActive) rocket->Delete_Me();
		return false;
	}
	// Dead missiles cannot wait for the first positive-speed frame off the map.
	if (LinkedTo->Strength <= 0 && !Map.In_Radar(LinkedTo->Get_Cell())) {
		Detonate();
		return false;
	}
#endif
	AircraftTypeClass const * type = ((AircraftClass *)LinkedTo)->Class;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto const *data = type->Rocket_Data();
#else
	RocketStruct const * data;
	if (type == Rule->V3Rocket.Type) {
		data = &Rule->V3Rocket;
	} else if (type == Rule->CMisl.Type) {
		data = &Rule->CMisl;
	} else {
		data = &Rule->DMisl;
	}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// NavCom already participates in invalidation, sync and load fixups.
	// Keep the last coordinate after losing the target.
	const int trace=GameExtensions::Modules::Movement(*type,YR_MOVE_TRACE_MISSILE,-1);
	bool trackingLiveTarget = false;
	if (trace>0 && LinkedTo->NavCom) {
		auto* live=As_Techno(LinkedTo->NavCom);
		if (live && live->IsActive && !live->IsInLimbo && live->Strength>0) {
			trackingLiveTarget = true;
			MovingDestination=live->Center_Coord();
			if (MissionState==5) LinkedTo->PrimaryFacing.Set_Desired(LinkedTo->Direction(MovingDestination));
		}
	}
#endif
	switch (MissionState) {
		case 1: {
			CurrentSpeed = 0.0;
			TechnoClass * spawner = LinkedTo->SpawnOwner;
			IsElite = spawner != NULL && spawner->Veterancy.Is_Elite();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool cruise=GameExtensions::Battle::RocketPhase(*LinkedTo,0,data->Type==Rule->CMisl.Type)!=0;
#else
			const bool cruise=data->Type==Rule->CMisl.Type;
#endif
			if (cruise) {
				if (TrailerTimer == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					type->Missile_Takeoff(LinkedTo->PositionCoord);
					TrailerTimer=GameExtensions::Battle::RocketPhase(*LinkedTo,MissionState,24);
#else
					new AnimClass(AnimTypes[AnimTypeClass::From_Name(DAT_008399AC)], LinkedTo->PositionCoord, 2, 1, ShapeFlags_Type(0x600), -10, false);
					TrailerTimer = 24;
#endif
				}
				if (Unknown50) {
					LinkedTo->Mark(MARK_UP);
					Unknown50 = false;
					Map.Submit(LinkedTo);
					LinkedTo->Mark(MARK_DOWN);
				}
			} else {
				Unknown50 = true;
			}
			if (MissionTimer.Progress() == 1.0) {
				MissionState = cruise ? 6 : 2;
				MissionTimer = data->TiltFrames;
			}
			break;
		}

		case 6: {
			TechnoClass * spawner = LinkedTo->SpawnOwner;
			IsElite = spawner != NULL && spawner->Veterancy.Is_Elite();
			if (TrailerTimer == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				type->Missile_Takeoff(LinkedTo->PositionCoord);
				TrailerTimer=GameExtensions::Battle::RocketPhase(*LinkedTo,MissionState,24);
#else
				new AnimClass(AnimTypes[AnimTypeClass::From_Name(DAT_008399AC)], LinkedTo->PositionCoord, 2, 1, ShapeFlags_Type(0x600), -10, false);
				TrailerTimer = 24;
#endif
			}
			Coord coord = LinkedTo->PositionCoord;
			if (MissionTimer.Progress() == 1.0) {
				float final = data->PitchFinal * 1.5707963267948966;
				CurrentPitch = final;
				if (LinkedTo->GetLastFlightMapCoords() == CELL_NONE) {
					VocClass::PlayAt(LinkedTo->TClass->AuxSound1, LinkedTo->PositionCoord, NULL);
					AircraftTracker.Add(LinkedTo);
				}
				TrailerTimer = 0;
				MissionState = 3;
			} else {
				coord = coord + Coord(0, 0, data->RaiseRate);
				if (Map.In_Radar(coord.As_Cell())) {
					LinkedTo->Set_Coord(coord);
				}
			}
			break;
		}

		case 2: {
			CurrentSpeed = 0.0;
			TechnoClass * spawner = LinkedTo->SpawnOwner;
			IsElite = spawner != NULL && spawner->Veterancy.Is_Elite();
			if (MissionTimer.Progress() == 1.0) {
				float final = data->PitchFinal * 1.5707963267948966;
				CurrentPitch = final;
				MissionState = 3;
				if (LinkedTo->GetLastFlightMapCoords() == CELL_NONE) {
					AircraftTracker.Add(LinkedTo);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				type->Missile_Takeoff(LinkedTo->PositionCoord);
#else
				new AnimClass(AnimTypes[AnimTypeClass::From_Name(DAT_008399AC)], LinkedTo->PositionCoord, 2, 1, ShapeFlags_Type(0x600), -10, false);
#endif
				VocClass::PlayAt(LinkedTo->TClass->AuxSound1, LinkedTo->PositionCoord, NULL);
			} else {
				float initial = data->PitchInitial * 1.5707963267948966;
				float final = data->PitchFinal * 1.5707963267948966;
				CurrentPitch = (final - initial) * MissionTimer.Progress() + initial;
			}
			break;
		}

		case 3: {
			if (!Unknown50) {
				LinkedTo->Mark(MARK_UP);
				Unknown50 = true;
				Map.Submit(LinkedTo);
				LinkedTo->Mark(MARK_DOWN);
			}
			CurrentSpeed += data->Acceleration;
			if (CurrentSpeed > static_cast<double>(LinkedTo->TClass->MaxSpeed)) {
				CurrentSpeed = LinkedTo->TClass->MaxSpeed;
			}
			int altitude = LinkedTo->Get_Height_AGL();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Boost must clear the destination even without missile tracking. As in
			// Reached_Target, only a ground-level cell aim needs the deck offset.
			const int threshold = trace > 0 && !data->LazyCurve ? data->Altitude / 4 : data->Altitude;
			if (altitude >= threshold) {
				int relative = LinkedTo->PositionCoord.Z - MovingDestination.Z;
				if (relative >= threshold) {
					const auto* cell = YR::Common::Space::Lookup(Map, MovingDestination);
					if (cell && cell->IsUnderBridge && cell->Center_Coord().Z == MovingDestination.Z)
						relative -= BRIDGE_LEPTON_HEIGHT;
				}
				altitude = MIN(altitude, relative);
				if (trace > 0 && !data->LazyCurve && altitude >= threshold)
					LinkedTo->PrimaryFacing.Set_Desired(LinkedTo->Direction(MovingDestination));
			}
#endif
			if (altitude >= data->Altitude) {
				MissionState = 4;
				int dist = _Planar_Distance(LinkedTo, MovingDestination);
				Unknown58 = dist;
			}
			break;
		}

		case 4: {
			int altitude = LinkedTo->Get_Height_AGL();
			if (altitude <= 0) {
				Detonate();
				detonated = true;
				break;
			}
			CurrentSpeed += data->Acceleration;
			if (CurrentSpeed > static_cast<double>(LinkedTo->TClass->MaxSpeed)) {
				CurrentSpeed = LinkedTo->TClass->MaxSpeed;
			}
			if (data->LazyCurve && Unknown58 != 0) {
				exploded = Reached_Target(data);
				if (exploded) {
					break;
				}
				int dist = _Planar_Distance(LinkedTo, MovingDestination);
				double ratio = (double)dist / Unknown58;
				double inverse = 1.0 - ratio;
				CurrentPitch = Pitch_To_Target() * inverse + data->PitchFinal * ratio * 1.5707963267948966;
			} else {
				if (CurrentPitch > 0.0f) {
					CurrentPitch -= data->TurnRate;
					if (CurrentPitch < 0.0f) {
						CurrentPitch = 0;
					}
				}
				Coord dest = MovingDestination;
				int height = (LinkedTo->PositionCoord - dest).Z;
				dest.Z = LinkedTo->PositionCoord.Z;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (AirImpact(*LinkedTo,MovingDestination)) height=MAX(abs(height),int(CurrentSpeed)+1);
#endif
				if (LinkedTo->Distance(dest) <= height) {
					MissionState = 5;
				}
			}
			LinkedTo->PrimaryFacing.Set_Desired(LinkedTo->Direction(MovingDestination));
			break;
		}

		case 5:
			exploded = Reached_Target(data);
			if (!exploded) {
				double target = Pitch_To_Target();
				double delta = target - CurrentPitch;
				float step = delta;
				if (step < 0.0) {
					step = -step;
				}
				if (step > data->TurnRate) {
					if (delta < 0.0) {
						CurrentPitch -= data->TurnRate;
					} else {
						float rate = data->TurnRate;
						CurrentPitch += rate;
					}
				} else {
					CurrentPitch += delta;
				}
			}
			break;

	}

	if (detonated) {
		return(false);
	}
	if (exploded) {
		return(false);
	}

	if (Is_Moving_Now()) {
		if (TrailerTimer == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (type->MissileTrailerAnim) {
				if (auto* anim=new AnimClass(type->MissileTrailerAnim, LinkedTo->PositionCoord, 0, 1, ShapeFlags_Type(0x600), 0, false))
					GameExtensions::Battle::BindInvoker(*anim,LinkedTo);
			}
			TrailerTimer = type->MissileTrailerSeparation;
#else
			new AnimClass(AnimTypes[AnimTypeClass::From_Name(DAT_008399B0)], LinkedTo->PositionCoord, 0, 1, ShapeFlags_Type(0x600), 0, false);
			TrailerTimer = 3;
#endif
		}
	}

	if (CurrentSpeed > 0.0) {
		int speed = (int)CurrentSpeed;
		Coord coord = Position_At(speed);
		if (Map.In_Radar(coord.As_Cell())) {
			LinkedTo->Set_Coord(coord);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else if ((type->MissileSpawn || type->CustomMissile) && LinkedTo->Strength > 0 &&
			!trackingLiveTarget && !Map.In_Radar(MovingDestination)) {
			// A lost target beyond the world edge leaves an unreachable aim
			// point. Retire without detonating on the last in-bounds tile.
			// A guided missile can still acquire an in-bounds aim on re-entry.
			AircraftTracker.Remove(LinkedTo);
			LinkedTo->Delete_Me();
			return false;
#endif
		}
		Cell cell = LinkedTo->Get_Cell();
		if (cell != LinkedTo->LastFlightMapCoords && LinkedTo->IsActive) {
			AircraftTracker.Update(LinkedTo, LinkedTo->LastFlightMapCoords, cell);
		}
		if (LinkedTo->Strength <= 0) {
			Detonate();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			return false;
#endif
		}
	}

	return(Is_Moving());
}

// FUNCTION: GAMEMD 0x00663030
void RocketLocomotionClass::Detonate(void)
{
	AircraftTracker.Remove(LinkedTo);
	AircraftTypeClass const * type = ((AircraftClass *)LinkedTo)->Class;
	RocketStruct const * data;
	WarheadTypeClass const * warhead;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (type->CustomMissile) {
		data = &type->Missile;
		warhead = IsElite ? type->MissileEliteWarhead : type->MissileWarhead;
	} else
#endif
	if (type == Rule->V3Rocket.Type) {
		data = &Rule->V3Rocket;
		warhead = IsElite ? Rule->V3EliteWarhead : Rule->V3Warhead;
	} else if (type == Rule->CMisl.Type) {
		data = &Rule->CMisl;
		warhead = IsElite ? Rule->CMislEliteWarhead : Rule->CMislWarhead;
	} else {
		data = &Rule->DMisl;
		warhead = IsElite ? Rule->DMislEliteWarhead : Rule->DMislWarhead;
	}
	Coord coord = Position_At(data->BodyLength);
	Cell cell = coord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (auto *weapon = type->Missile_Weapon(IsElite)) {
		if (weapon->Bullet && weapon->WarheadPtr && Map.Is_Valid(cell)) {
			if (auto *shot = Create_Bullet(weapon->Bullet, LinkedTo, LinkedTo, weapon->Attack,
					weapon->WarheadPtr, 0, weapon->IsBright)) {
				shot->Set_Weapon_Type(weapon);
				shot->PositionCoord = coord;
				shot->Limbo();
				shot->Detonate(coord);
				shot->Release();
			}
		}
		if (LinkedTo && LinkedTo->IsActive) LinkedTo->Delete_Me();
		return;
	}
	if (!warhead || !Map.Is_Valid(cell)) {
		LinkedTo->Delete_Me();
		return;
	}
#endif
	int damage = IsElite ? data->EliteDamage : data->Damage;
	Mark_Bright_Anim(new AnimClass(Combat_Anim(damage, warhead, Map[cell].Land_Type(), coord), coord, 0, 1,
		ShapeFlags_Type(0x2600), Get_Explosion_Z(coord), false), warhead);
	Combat_Lighting(coord, damage, warhead);
	Explosion_Damage(coord, damage, LinkedTo, warhead, true, NULL);
	LinkedTo->Delete_Me();
}

// FUNCTION: GAMEMD 0x006632E0
void STDMETHODCALLTYPE RocketLocomotionClass::Move_To(CoordStruct to)
{
	AircraftTypeClass const * type = ((AircraftClass *)LinkedTo)->Class;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto const *data = type->Rocket_Data();
#else
	RocketStruct const * data;
	if (type == Rule->V3Rocket.Type) {
		data = &Rule->V3Rocket;
	} else if (type == Rule->CMisl.Type) {
		data = &Rule->CMisl;
	} else {
		data = &Rule->DMisl;
	}
#endif
	if (MovingDestination == COORD_NONE) {
		if (data->PauseFrames != 0) {
			MissionState = 1;
			MissionTimer = data->PauseFrames;
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			MissionState = GameExtensions::Battle::RocketPhase(*LinkedTo,0,0) ? 6 : 2;
#else
			MissionState = 2;
#endif
			MissionTimer = data->TiltFrames;
		}
		CurrentPitch = data->PitchInitial * 1.5707963267948966;
		MovingDestination = to;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (LinkedTo->NavCom && GameExtensions::Modules::Movement(*type,YR_MOVE_TRACE_MISSILE,-1)>=0) {
			if (const auto* target=As_Techno(LinkedTo->NavCom)) MovingDestination=target->Center_Coord();
		}
#endif
	}
}

// FUNCTION: GAMEMD 0x006633C0
void STDMETHODCALLTYPE RocketLocomotionClass::Stop_Moving(void)
{
}

// FUNCTION: GAMEMD 0x006633D0
HRESULT STDMETHODCALLTYPE RocketLocomotionClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSIDs::Rocket;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x00663410
HRESULT STDMETHODCALLTYPE RocketLocomotionClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) RocketLocomotionClass(NoInitClass());
	}
	return(result);
}

// FUNCTION: GAMEMD 0x00663460
LayerType STDMETHODCALLTYPE RocketLocomotionClass::In_Which_Layer(void)
{
	return(LAYER_AIR);
}

// FUNCTION: GAMEMD 0x00663470
Matrix3DStruct STDMETHODCALLTYPE RocketLocomotionClass::Draw_Matrix(int * key)
{
	Matrix3D mtx(true);
	mtx.Rotate_Z(LinkedTo->PrimaryFacing.Current().As_Radian32());
	if (CurrentPitch != 0.0f) {
		mtx.Rotate_Y(-CurrentPitch);
		AircraftTypeClass const * type = ((AircraftClass *)LinkedTo)->Class;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto const *data = type->Rocket_Data();
#else
		RocketStruct const * data;
		if (type == Rule->V3Rocket.Type) {
			data = &Rule->V3Rocket;
		} else if (type == Rule->CMisl.Type) {
			data = &Rule->CMisl;
		} else {
			data = &Rule->DMisl;
		}
#endif
		float final = data->PitchFinal * 1.5707963267948966;
		if (key != NULL) {
			if ((float)(data->PitchInitial * 1.5707963267948966) == CurrentPitch) {
				*key |= 0x20;
			} else if (CurrentPitch == final) {
				*key |= 0x40;
			} else {
				*key = -1;
			}
		}
	}
	if (key != NULL) {
		*key |= LinkedTo->PrimaryFacing.Current().As_Dir32();
	}
	return((Matrix3DStruct &)mtx);
}

// FUNCTION: GAMEMD 0x006635B0
// RocketLocomotionClass::Fetch_Object_Size

// SYNTHETIC: GAMEMD 0x006635C0
// ??_GRocketLocomotionClass@@UAEPAXI@Z

const CLSID LocomotionClass::CLSIDs::Rocket = {0xB7B49766, 0xE576, 0x11D3, {0x9B, 0xD9, 0x00, 0x10, 0x4B, 0x97, 0x2F, 0xE8}};
