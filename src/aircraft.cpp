// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#ifdef YR_UNIT_GLB
#include "game/glb/rigid.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/battle_visuals.h"
#include "game/ecs/aircraft_draw.h"
#include "game/extensions/yrpp_a_spawn.h"
#include "game/extensions/yrpp_a_loss.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/rule_views.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/phase3_rules.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/passenger_limbo.h"
#include "game/extensions/techno_policy.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/unit_spawn.h"
#include "game/extensions/core_delivery.h"
#include "game/extensions/flight_path.h"
#include "game/debug_log.h"
#include "game/extensions/carrier_deck.h"
#include "game/extensions/yrpp_a.h"
#include <unordered_map>
#include "game/extensions/observation_runtime.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/slot_runtime.h"
#include "_keyboar.h"
#include "goptions.h"
#endif
#include <math.h>
#include "aircraft.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_hijack.h"
#endif
#include "_map.h"
#include "_rtti.h"
#include "_rules.h"
#include "_tactica.h"
#include "airctype.h"
#include "anim.h"
#include "animtype.h"
#include "building.h"
#include "builtype.h"
#include "bullet.h"
#include "bullettype.h"
#include "ccrand.h"
#include "cell.h"
#include "dbgprint.h"
#include "fastmath.h"
#include "findmake.h"
#include "house.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_lifetime.h"
#include "persistence/techno_load.h"
#endif
#include "houstype.h"
#include "incdec.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "ion.h"
#include "map.h"
#include "mono.h"
#include "partsys.h"
#include "queue.h"
#include "rules.h"
#include "scenario.h"
#include "session.h"
#include "stimer.h"
#include "sun.h"
#include "swizzle.h"
#include "tactical.h"
#include "tag.h"
#include "tagtype.h"
#include "team.h"
#include "temporal.h"
#include "tracker.h"
#include "unit.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "unittype.h"
#endif
#include "geometry.h"
#include "waypoint.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "warhead.h"
#endif
#include "weapon.h"
#include "cast.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_combat.h"
#include "game/extensions/burst_guard.h"
#include <optional>
#include "game/ecs/ammunition.h"
#include "game/ecs/mission_state.h"
#include "game/extensions/yrpp_b_native.h"
#endif

#include "velocity.h"
#if defined(YR_X64_DX11)
#include "game/building_shadow.h"
#include "game/render_actor.h"
#include <optional>
#include "display/lighting_controls.h"
#endif

inline int AircraftClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

inline RTTIType AircraftClass::Fetch_RTTI(void) const
{
	return(RTTI_AIRCRAFT);
}

inline HRESULT STDMETHODCALLTYPE AircraftClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_AircraftClass;
	return(S_OK);
}

inline wchar_t const * AircraftClass::Full_Name(void) const
{
	return(Class->UIName);
}

inline DirType AircraftClass::Turret_Facing(void) const
{
	return(SecondaryFacing.Current());
}

inline ObjectTypeClass const * AircraftClass::Class_Of(void) const
{
	return(Class);
}

inline AircraftClass::AircraftClass(NoInitClass const & x) : BASECLASS(x) {}


// SYNTHETIC: GAMEMD 0x00413AC0 SYMBOL
// _$E117
// SYNTHETIC: GAMEMD 0x00413AF0 SYMBOL
// _$E120
// SYNTHETIC: GAMEMD 0x00413B10 SYMBOL
// _$E123
// SYNTHETIC: GAMEMD 0x00413B30 SYMBOL
// _$E126
// SYNTHETIC: GAMEMD 0x00413B50 SYMBOL
// _$E129
// SYNTHETIC: GAMEMD 0x00413B70 SYMBOL
// _$E132
// SYNTHETIC: GAMEMD 0x00413B90 SYMBOL
// _$E135
// SYNTHETIC: GAMEMD 0x00413BD0 SYMBOL
// _$E138
// SYNTHETIC: GAMEMD 0x00413C00 SYMBOL
// _$E141
// SYNTHETIC: GAMEMD 0x00413C30 SYMBOL
// _$E144
// SYNTHETIC: GAMEMD 0x00413C60 SYMBOL
// _$E147
// SYNTHETIC: GAMEMD 0x00413C70 SYMBOL
// _$E150
// SYNTHETIC: GAMEMD 0x00413C90 SYMBOL
// _$E153
// SYNTHETIC: GAMEMD 0x00413CB0 SYMBOL
// _$E156
const Rect RECT_NONE_2(0, 0, 0, 0);

// FUNCTION: GAMEMD 0x00413CD0
bool Counts_As_Civ_Evac(ObjectClass const * candidate)
{
	if (candidate == NULL) return(false);

	InfantryClass const * inf = (candidate->RTTI == RTTI_INFANTRY) ? (InfantryClass const *)candidate : NULL;

	if (inf == NULL) return(false);

	if (!inf->Class->IsCivilian) return(false);

	if (inf->IsTechnician) return(false);

	return(true);
}

// FUNCTION: GAMEMD 0x00413D20
AircraftClass::AircraftClass(AircraftTypeClass const * type, HouseClass * house) :
	BASECLASS(house),
	Class((AircraftTypeClass *)type),
	IsToSpendAmmo(false),
	Passenger(false),
	IsKamikaze(false),
	YR_RAW_LINK(DockNowHeadingTo)(NULL),
	unknown_bool_6D0(false),
	unknown_bool_6D1(false),
	IsLockedStraight(false),
	NumParadropsLeft(5),
	IsCarryallNotLanding(true),
	IsReturningFromAttackRun(true)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	, DirectionalExit{}, DirectionalStart{}, DirectionalRounds(0), OrbitLast{}, OrbitReturnPending(false), Intercept{}
#endif
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	Create_ID();
#endif

	if (Class != NULL) {
		Locomotion.CreateInstance(Class->Locomotor, NULL, CLSCTX_ALL);
		Locomotion->Link_To_Object(this);
	}

	Init();

	Aircraft.Add(this);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Common::Engine::RegisterNew(*this);
#else
	TargetTracker.Add_Index(Fetch_ID(), this);
#endif
}

// FUNCTION: GAMEMD 0x00413F80
void AircraftClass::Init(void)
{
	BASECLASS::Init();
	if (Class != NULL) {
		if (House != NULL && House->Class->VeteranAircraft.Is_In_List(Class)) {
			Veterancy.Set_Veteran(true);
		}
		PrimaryFacing.Set_ROT(Class->ROT);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SecondaryFacing.Set_ROT(Class->Turret_Rate());
#else
		SecondaryFacing.Set_ROT(Class->ROT);
#endif
		SecondaryFacing.Set(PrimaryFacing.Current());
		Set_Height_AGL(Class->GetFlightLevel());
		Ammo = (Class->InitialAmmo == -1) ? Class->MaxAmmo : Class->InitialAmmo;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A fresh aircraft can spawn directly on a dock without RADIO_IM_IN.
		YR::ECS::Magazine(*this).timer.Stop();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		EstimatedHealth = Strength = GameExtensions::Modules::InitialStrength(*Class);
		IsCloakable = Class->IsCloakable;
#else
		EstimatedHealth = Strength = Class->MaxStrength;
#endif
	}

	if (House != NULL) {
		House->Tracking_Add(this);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class && House) AresFactories::Promote(*this, *Class);
#endif
}

// FUNCTION: GAMEMD 0x00414080
AircraftClass::~AircraftClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Core::Removed(*this);
	const YR::Common::Engine::Removal removal(*this);
#endif
	if (GameActive && Class) {
		if (House->Can_Build(Class, false, false) == -1) {
			House->IsRecalcNeeded = true;
		}

		Kill_Cargo(NULL);

		if (Team) {
			Team->Remove(this);
			Team = NULL;
		}

		House->Tracking_Remove(this);

		AircraftClass::Limbo();
		Class = NULL;
	}

	Detach_This_From_All(this);
	Aircraft.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	removal.Unregister(Fetch_ID());
#else
	TargetTracker.Remove_Index(Fetch_ID());
#endif
	IsActive = false;
}

// FUNCTION: GAMEMD 0x00414290
HRESULT STDMETHODCALLTYPE AircraftClass::QueryInterface(struct _GUID const &guid, void **ppv)
{
	HRESULT res = BASECLASS::QueryInterface(guid, ppv);
	if (FAILED(res)) {
		if (guid == IID_IFlyControl) {
			*ppv = (IFlyControl *)(this);
		}
		res = S_OK;
		AddRef();
	}
	return(res);
}

// FUNCTION: GAMEMD 0x004142F0
ULONG STDMETHODCALLTYPE AircraftClass::AddRef(void)
{
	return(BASECLASS::AddRef());
}

// FUNCTION: GAMEMD 0x00414300
ULONG STDMETHODCALLTYPE AircraftClass::Release(void)
{
	return(BASECLASS::Release());
}

// FUNCTION: GAMEMD 0x00414310
bool AircraftClass::Unlimbo(Coord const & coord, Dir256 dir)
{
	Coord ucoord = coord;
	if (!Class->MissileSpawn) {
		if (!IsALoaner && Map.In_Local_Radar(coord)) {
			ucoord.Z = Map.Get_Height_GL(coord);
		} else {
			ucoord.Z = Map.Get_Height_GL(coord) + Class->GetFlightLevel();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (IsALoaner) {
				const int agl=GameExtensions::Battle::EntryAltitude(*this,coord.X,coord.Y);
				if (agl>0) ucoord.Z+=agl-Class->GetFlightLevel();
			}
#endif
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Common::Engine::WorldChange change(*this, YR::Common::ObjectEvent::EnteredWorld);
#endif
	if (BASECLASS::Unlimbo(ucoord, dir)) {

		const int loaner = GameExtensions::TechnoPolicy::AircraftIsALoaner(Class);
		if (loaner >= 0) IsALoaner = loaner != 0;
		else if (!Class->IsSelectable || !Class->IsLandable ||
			(Get_Class_Weapon_Data(0)->Weapon != NULL && Get_Class_Weapon_Data(0)->Weapon->IsCamera)) {
			IsALoaner = true;
		}

		if (Cargo.Is_Something_Attached()) {
			Passenger = true;
		}

		SecondaryFacing.Set(dir);

		Animation.Set_Rate(1);
		Animation.Set_Stage(0);

		if (HeightAGL == Class->GetFlightLevel()) {
			Set_Speed(1);
		} else {
			Set_Speed(0);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		change.Commit();
#endif
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x004144B0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b3_air.inc"
#endif
void AircraftClass::Draw_It(Point2D const & xpoint, Rect const & cliprect) const
{
#if defined(YR_X64_DX11)
	YR::Display::RenderBodyScope body(*this);
	if (!YR::Display::ActorCurrent(this)) return;
#endif
	if (!Debug_Map && MainWindow && Scen->Special.IsFogOfWar) {
		Coord headto = (Coord)Locomotion->Head_To_Coord();
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
		headto.Z = Get_Coord().Z;
		if (Map.Is_Fogged(headto) && Map.Is_Fogged(Get_Coord()) && !House->Is_Player_Control()) {
			return;
		}
	}

	ObjectTypeClass const * type = Class;
	if (!IsClearlyVisibleTo(PlayerPtr)) {
		type = GetDisguise(true);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* motion = type ? type->Voxel.MotLib : nullptr;
#ifdef YR_UNIT_GLB
	auto* mesh = Class->IsVoxel ? YR::Glb::Find(Class) : nullptr;
	const int frames = mesh ? int(mesh->model.parts[0].frames.size()) :
#else
	const int frames =
#endif
		motion && !motion->Load_Failed() ? motion->Get_Frame_Count() : 0;
	const int clock = TotalFramesWalked;
	const auto origin = YR::ECS::AircraftDrawOrigin::Read(xpoint, Locomotion->Draw_Point(), clock, frames);
#if defined(YR_X64_DX11)
	if (!YR::Display::ActorCurrent(this)) return;
#endif
	const int frame = origin.frame;
	const auto& point = origin.body;
#else
	int frame = TotalFramesWalked % type->Voxel.MotLib->Get_Frame_Count();

	Point2D point = xpoint;
	point += Locomotion->Draw_Point();
#endif

	if (Cargo.Is_Something_Attached() && Class->IsCarryall) {
#if defined(YR_X64_DX11)
		YR::ECS::ActorPassScope payload(YR::ECS::ActorPass::Payload);
#endif
		Cargo.Attached_Object()->Draw_It(point, cliprect);
#if defined(YR_X64_DX11)
		if (!YR::Display::ActorCurrent(this)) return;
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool voxelReady = Class->Voxel.VoxLib && Class->Voxel.MotLib &&
		!Class->Voxel.MotLib->Load_Failed() && Class->Voxel.MotLib->Get_Frame_Count() > 0;
	if (frame >= 0 && Class->IsVoxel && (voxelReady
#ifdef YR_UNIT_GLB
		|| mesh
#endif
	)) {
		const auto position = YR::ECS::SpatialPosition::Read(*this);
		const auto receiver = YR::ECS::AircraftReceiver::Read(position, Map[position.point]);
		const auto shadow = receiver.Project(*TacticalMap);
		int key = frame & 0x1f;
#else
	Get_Cell();

	if (Class->IsVoxel && Class->Voxel.VoxLib != NULL) {
		Coord coord = Position;
		coord.Z = Map.Get_Height_GL(coord);

		Point2D shadow;
		TacticalMap->Coord_To_Pixel(coord, shadow);
		shadow += Locomotion->Shadow_Point();

		int key = 0;
		int height = HeightAGL;
		if (key != -1) {
			key = (key << 5) | (frame & 0x1f);
		}

		bool occupies_cell = Occupies_Cells();
		((AircraftClass &)*this).IsOccupyingCell = false;

		CellClass * cellptr = &Map[Get_Coord()];

		bool draw_on_ground = false;
		if ((IsOnBridge || height < BRIDGE_LEPTON_HEIGHT) && (!IsOnBridge || height < 0)) {
			draw_on_ground = true;
		} else {
			if (cellptr->IsUnderBridge &&
				(cellptr->IsBridgeEastWest && cellptr->Adjacent_Cell(FACING_N).IsUnderBridge ||
				!cellptr->IsBridgeEastWest && cellptr->Adjacent_Cell(FACING_W).IsUnderBridge)) {

				((AircraftClass &)*this).HeightAGL = BRIDGE_LEPTON_HEIGHT;
				shadow.Y -= TacticalMap->Z_Lepton_To_Pixel(BRIDGE_LEPTON_HEIGHT);
			} else {
				draw_on_ground = true;
			}
		}

		if (draw_on_ground) {
			((AircraftClass &)*this).HeightAGL = 0;
		}
#endif

		Matrix3D matrix;
#if defined(YR_X64_DX11)
		int poseKey=0;
		const auto pose = Get_Isometric_View_Matrix() * Matrix3D(Locomotion->Draw_Matrix(&poseKey));
		if (!YR::Display::ActorCurrent(this)) return;
		const YR::ECS::AircraftProjection projection{origin, shadow, receiver.Z(), receiver.clearance,
			YR::Display::Animated_Voxel_Key(poseKey, frame), pose};
#ifdef YR_UNIT_GLB
		if (!mesh) {
#endif
		body.BeginShadow();
		// Share the body's pitch, banking and current HVA frame. The point
		// above is already on the receiving plane, even for a dragged plane.
		const bool queryShadow = YR::Display::sunLight.shadows && !IsSinking && DrawShapeShadows &&
			!Class->NoShadow && Cloak==UNCLOAKED && !IsInTransport && !IsDisguised();
		const bool castsShadow = queryShadow && Locomotion->Is_To_Have_Shadow();
		if (queryShadow && !YR::Display::ActorCurrent(this)) return;
		const bool projected = castsShadow && Visual_Character()==VISUAL_NORMAL &&
			!IsBeingWarpedOut() && !IsWarpingIn() && !Map[receiver.ground].Is_Shrouded() &&
			YR::Display::Draw_Aircraft_Shadow(Class->Voxel, projection.origin.frame, projection.key,
				projection.matrix, cliprect, projection.shadow, projection.receiverZ, projection.clearance,
				this, Class->ShadowIndex);
		if (!YR::Display::ActorCurrent(this)) return;
		if (!projected)
#endif
		{
			matrix = Locomotion->Shadow_Matrix(&key);
#if defined(YR_X64_DX11)
			if (!YR::Display::ActorCurrent(this)) return;
#endif
			if (!IsSinking) {
				Draw_Voxel_Shadow(Class->Voxel, Class->ShadowIndex, key, &Class->ShadowVoxelIndex, cliprect, shadow, Get_Isometric_View_Matrix() * matrix, true, NULL, 0, 0);
			}
		}

#if defined(YR_X64_DX11)
		body.Resume();
#ifdef YR_UNIT_GLB
		}
#endif
		if (!YR::Display::ActorCurrent(this)) return;
#endif
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		((AircraftClass &)*this).HeightAGL = height;
		((AircraftClass &)*this).IsOccupyingCell = occupies_cell;
#endif

#if defined(YR_X64_DX11)
		// The carryall renders an off-map passenger only as attached art.
		// It must not compete with the carrier for the player's click.
		if (!IsInTransport || !IsInLimbo)
#endif
			TacticalMap->Add_To_Selectables((AircraftClass *)this, point);

		int brightness;
		if (IonStormClass::Is_Ion_Storm_Active()) {
			brightness = Scen->IonLighting.LevelLight;
		} else {
			brightness = Scen->NormalLighting.LevelLight;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Shadow providers run between the receiver sample and body light.
		// Sample the live AGL and terrain again at this boundary only.
		const YR::ECS::AircraftLight light{HeightAGL,
			GameExtensions::Battle::AirArt::AircraftLevel(brightness),
			Map[Position].Brightness + Rule->ExtraAircraftLight};
		int newbrightness = light.Native();
		if (light.altitude > 0 && GameExtensions::Battle::Enabled(YR_B_AIR_DRAW))
			newbrightness = GameExtensions::Battle::AirArt::Query(*this,nullptr,YR_B_AIR_DRAW,2,newbrightness,
				0,4096,LEVEL_LEPTON_H,0,light.level,light.base,light.altitude);
#else
		const int altitude=HeightAGL;
		brightness *= (altitude / (2 * LEVEL_LEPTON_H));
		int newbrightness = brightness + Map[coord].Brightness + Rule->ExtraAircraftLight;
#endif

#if defined(YR_X64_DX11)
		// Draw_A_VXL applies Draw_Point to an unadjusted point. This point
		// already includes it, just like the payload and selection anchor.
		if (!YR::Display::ActorCurrent(this)) return;
#ifdef YR_UNIT_GLB
		if (mesh) {
			const bool moving = mesh->hasMove && Locomotion && Locomotion->Is_Moving_Now();
			if (!YR::Display::ActorCurrent(this)) return;
			const bool casts = !IsSinking && DrawShapeShadows && !Class->NoShadow && Cloak==UNCLOAKED &&
				!IsInTransport && !IsDisguised() && Locomotion->Is_To_Have_Shadow();
			if (!YR::Display::ActorCurrent(this)) return;
			YR::Glb::RigidScope draw(this,*mesh);
			draw.action=YR::Glb::Action::At(Frame,LastFireBulletFrame,moving);
			draw.receiver=projection.shadow;
			draw.receiverZ=projection.receiverZ;
			draw.altitude=projection.clearance;
			draw.cast=casts && Visual_Character()==VISUAL_NORMAL && !IsBeingWarpedOut() &&
				!IsWarpingIn() && !Map[receiver.ground].Is_Shrouded();
			TechnoClass::Draw_Voxel(Class->Voxel,projection.origin.frame,-1,nullptr,cliprect,
				projection.origin.body,projection.matrix,newbrightness,0,SHAPE_NORMAL);
		} else
#endif
		Draw_Voxel(Class->Voxel, projection.origin.frame, projection.key, &Class->VoxelIndex, cliprect,
			projection.origin.body, projection.matrix, newbrightness, 0, SHAPE_NORMAL);
		if (!YR::Display::ActorCurrent(this)) return;
#else
		key = frame & 0x1f;
		matrix = Locomotion->Draw_Matrix(&key);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Draw_Voxel(Class->Voxel, frame, key, &Class->VoxelIndex, cliprect, point, Get_Isometric_View_Matrix() * matrix, newbrightness, 0, SHAPE_NORMAL);
#else
		Draw_A_VXL(Class->Voxel, frame, key, &Class->VoxelIndex, cliprect, point, Get_Isometric_View_Matrix() * matrix, newbrightness, SHAPE_NORMAL, 0);
#endif
#endif
	}

	BASECLASS::Draw_It(xpoint, cliprect);
}



// FUNCTION: GAMEMD 0x00414A10
void AircraftClass::Draw_Rotors(Point2D const & xy, Rect const & cliprect) const
{
}

// FUNCTION: GAMEMD 0x00414A20
bool AircraftClass::FUN_00414A20(MissionType mission) const
{
	switch (mission) {
		case MISSION_RETREAT:
		case MISSION_PARADROP_APPROACH:
		case MISSION_PARADROP_OVERFLY:
		case MISSION_SPYPLANE_APPROACH:
		case MISSION_SPYPLANE_OVERFLY:
			return(Airstrike != 0) ? true : false;

		default:
			return(true);
	}
}

// Flight decisions use the installed magazines only for an explicit
// override. Keep the actual native field intact for cargo and old rules.
static inline bool CounterAmmo(const AircraftClass& plane)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return GameExtensions::Counters::ReplacesAmmo(plane);
#else
	return false;
#endif
}
static void SpendRound(AircraftClass& plane)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (plane.Ammo<=0 || CounterAmmo(plane)) return;
#endif
	--plane.Ammo;
}
// Caller has already resolved Counter.Ammo.ReplaceNative for this decision.
static int MagazineRounds(AircraftClass& plane,bool requireFull=false)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int ready=(std::max)(1,int(plane.Class->MaxAmmo));
	// Different guns can share a magazine with different costs. Only a
	// flight decision needs the conjunction. Stop at the first usable gun.
	const int count=(std::clamp)(int(plane.Class->WeaponCount),2,int(TechnoTypeClass::MAX_WEAPONS));
	bool installed=false;
	for (int i=0;i<count;++i) {
		const auto* data=plane.Get_Class_Weapon_Data(i);
		if (!data || !data->Weapon) continue;
		installed=true;
		const auto result=GameExtensions::Counters::Run(YR_CT_CAN_FIRE,plane.House,
			data->Weapon->Name(),&plane,nullptr,-1.);
		if (requireFull) {
			if (result&YR_CT_AMMO_INCOMPLETE) return 0;
		} else if (!(result&YR_CT_AMMO_EMPTY)) return ready;
	}
	return installed && !requireFull ? 0 : ready;
#else
	return plane.Ammo;
#endif
}
static int FlightRounds(AircraftClass& plane)
{
	return CounterAmmo(plane) ? MagazineRounds(plane) : plane.Ammo;
}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool AtMagazineDock(AircraftClass& plane)
{
	// Match DockedAtAirport. The first radio slot must point to a live
	// compatible site which still accepts this plane in one of its bays.
	if (!plane.Class || !plane.Class->Dock.Count() || !plane.RadioLinkCount() || plane.In_Air()) return false;
	auto* link=plane.FUN_0065AD30(0);
	if (!link || link->Fetch_RTTI()!=RTTI_BUILDING) return false;
	auto* dock=static_cast<BuildingClass*>(link);
	return dock->IsActive && dock->Strength>0 && dock->IsDown && !dock->IsInLimbo &&
		dock->Class && plane.Class->Dock.Is_In_List(dock->Class) && dock->ContainsLink(&plane);
}
void GameExtensions::Units::UpdateMagazineDock(AircraftClass& plane)
{
	if (!plane.House || !plane.IsActive || plane.Strength<=0 || plane.IsInLimbo ||
		!Counters::NeedsAirport(plane)) return;
	Counters::Run(YR_CT_RELOAD,plane.House,plane.Class->Name(),&plane,nullptr,AtMagazineDock(plane)?1.:0.);
}
void GameExtensions::Units::ResetMagazineDock(AircraftClass& plane)
{
	if (plane.House && Counters::NeedsAirport(plane))
		Counters::Run(YR_CT_RELOAD,plane.House,plane.Class->Name(),&plane,nullptr,0.);
}
bool GameExtensions::Units::WaitingForMagazine(AircraftClass& plane)
{
	return Counters::NeedsAirport(plane) &&
		AtMagazineDock(plane) && CounterAmmo(plane) && !MagazineRounds(plane);
}
#endif
// FUNCTION: GAMEMD 0x00414A80
int AircraftClass::Do_MISSION_HUNT(void)
{
	if (!FlightRounds(*this)) {
		if (Team) Team->Remove(this);
		Enter_Idle_Mode();
	} else {
		if (TarCom == NULL) {
			if (Session.Type != GAME_NORMAL) {
				Assign_Target(Greatest_Threat(THREAT_TIBERIUM, Get_Coord(), false));
			}
			if (TarCom == NULL) {
				Assign_Target(Greatest_Threat(THREAT_NORMAL, Get_Coord(), false));
			}
			if (TarCom == NULL) {
				Enter_Idle_Mode();
				return(1);
			}
		}

		QueueMission(MISSION_ATTACK, false);
		return(1);
	}
	return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Map aircraft load before their airfields. Only defer crash handling for
// the specific plane being unlimboed by Read_INI.
static const AircraftClass* placingAircraft = nullptr;
static bool AwaitAirport(AircraftClass& plane)
{
	if (&plane == placingAircraft) return true;
	if (plane.Airstrike || plane.IsALoaner || plane.SpawnOwner || !plane.Class->IsAirportBound) return false;
	if (!GameExtensions::FlightPath::For(plane.Class).Hover()) {
		// A rearmed squad member may lose its place while the other planes
		// are landing. Reuse orbit's staggered return, without taking a slot.
		if (plane.SpawnParent<0 || plane.Team || plane.IsKamikaze || plane.IsInLimbo ||
			!plane.IsActive || plane.Strength<=0 || !plane.In_Air() || plane.HasAnyLink() ||
			plane.CurrentPath!=PATH_NONE || plane.MissionQueue!=MISSION_NONE ||
			!plane.Class->Dock.Count() || !CounterAmmo(plane)) return false;
		const auto* cfg=GameExtensions::Units::Traits(plane.Class->Name());
		const auto* policy=GameExtensions::Units::Policy();
		const auto cell=plane.Get_Cell();
		if (!cfg || !(cfg->flags&YR_ORBIT_HOLD) || !(cfg->flags&YR_ORBIT_RETURN_EMPTY) ||
			!policy || !policy->orbit || !Map.In_Radar(cell)) return false;
		plane.Assign_Target(nullptr);
		plane.Assign_Destination(&Map[cell],true);
		if (plane.CurrentMission!=MISSION_MOVE) plane.QueueMission(MISSION_MOVE,false);
		if (plane.CurrentMission!=MISSION_MOVE && plane.MissionQueue!=MISSION_MOVE) return false;
		plane.Intercept={};
		plane.OrbitLast=cell;
		plane.OrbitReturnPending=true;
		if (YR::DebugLog::enabled)
			YR::DebugLog::Write("orbit: frame=%d plane=%d waiting for airport",int(Frame),plane.Fetch_ID());
		return true;
	}
	if (!plane.Team && !plane.NavCom && Map.In_Radar(plane.Get_Cell())) {
		auto* cell=&Map[plane.Get_Cell()];
		plane.Assign_Archive_Target(cell);
		plane.Assign_Destination(cell,true);
		plane.QueueMission(MISSION_GUARD_AREA,true);
	}
	return true;
}
static bool FlightMissionTick(AircraftClass& plane)
{
	if (plane.Ammo<=0 && !CounterAmmo(plane)) {
		plane.IsToSpendAmmo=false;
		if (plane.Ammo<0 && plane.Class->MaxAmmo==-1) plane.Ammo=-1;
	}
	if (!plane.Class->IsAirportBound || plane.Airstrike || plane.IsALoaner || plane.SpawnOwner ||
		plane.IsKamikaze || plane.IsInLimbo || plane.IsSinking || plane.Strength<=0 || !plane.In_Air()) return false;
	const auto m=GameExtensions::FlightPath::For(plane.Class);
	if ((!m.extended && !m.Hover()) || GameExtensions::Core::Carrier(plane)) return false;
	if (m.extended && plane.TarCom && !plane.IsLockedStraight && !FlightRounds(plane)) plane.Assign_Target(nullptr);
	if (plane.CurrentMission==MISSION_ENTER || plane.MissionQueue==MISSION_ENTER || plane.HasAnyLink() ||
		plane.DockNowHeadingTo || !m.Hover()) return false;
	const bool waiting=plane.CurrentMission==MISSION_GUARD_AREA || plane.CurrentMission==MISSION_GUARD;
	const bool due=m.DamageDue(Frame,plane.LastFireBulletFrame,plane.Fetch_ID());
	if (!due && (!waiting || (unsigned(Frame)+unsigned(plane.Fetch_ID()))%15u)) return false;
	if (plane.Class->Dock.Count()) {
		if (auto* base=plane.TryNearestDockBuilding((TypeList<BuildingTypeClass*>*)&plane.Class->Dock,0,0)) {
			if (waiting && plane.MissionQueue==MISSION_NONE) {
				plane.Assign_Archive_Target(nullptr);
				plane.Assign_Destination(base,true);
				plane.QueueMission(MISSION_ENTER,false);
			}
			return false;
		}
	}
	if (due && Rule && Rule->C4Warhead) {
		int amount=m.damage;
		const YR::Common::Combat::Engine::Identity self(&plane);
		const auto damage=plane.Take_Damage(amount,0,Rule->C4Warhead,nullptr,true,false,nullptr);
		return damage==RESULT_DESTROYED || !self.Matches(&plane) || !plane.IsActive;
	}
	return false;
}
#endif
// FUNCTION: GAMEMD 0x00414BB0
void AircraftClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Observations && GameExtensions::PauseForObservation(*this)) return;
	bool runwayLaunch=false;
	if (GameExtensions::Units::Deck::Controlled(*this,&runwayLaunch)) {
		// The deck bypasses TechnoClass::AI. Sample only the takeoff roll,
		// never parked or taxiing aircraft displaced by the moving carrier.
		if (runwayLaunch) GameExtensions::Battle::Motion(*this);
		return;
	}
	if (CounterData) GameExtensions::Units::UpdateMagazineDock(*this);
	// Retry a dry magazine on this plane's cadence. A temporarily full
	// airport is not grounds for destroying a magazine-driven aircraft.
	if ((OrbitLast.X || OrbitLast.Y) && (CurrentMission==MISSION_ENTER || MissionQueue==MISSION_ENTER ||
		!HeightAGL || !GameExtensions::RulesActive())) {
		OrbitLast={};
		Intercept={};
		OrbitReturnPending=false;
	}
	if (CounterData && !OrbitLast.X && !OrbitLast.Y && !IsALoaner && !Airstrike && IsActive && !IsInLimbo &&
		CurrentMission!=MISSION_ENTER && MissionQueue!=MISSION_ENTER && CurrentMission!=MISSION_RETREAT &&
		Class->Dock.Count() && !HasAnyLink() && (uint32_t(Frame)+uint32_t(Fetch_ID()))%15u==0 &&
		Strength>0 && !IsKamikaze && !Deactivated && !IsUnderEMP() && In_Air() &&
		CounterAmmo(*this) && !MagazineRounds(*this)) {
		if (auto* dock=TryNearestDockBuilding((TypeList<BuildingTypeClass*>*)&Class->Dock,0,0)) {
			Assign_Target(nullptr);
			Assign_Destination(dock);
			QueueMission(MISSION_ENTER,false);
		}
	}
#endif
	switch (CurrentMission) {
		case MISSION_ATTACK:
		case MISSION_PARADROP_OVERFLY:
		case MISSION_SPYPLANE_APPROACH:
		case MISSION_SPYPLANE_OVERFLY:
			break;

		default:
			IsLockedStraight = false;
			break;
	}

	if (TemporalTargetingMe != NULL) {
		TemporalTargetingMe->AI();
	}

	if (IsBeingWarpedOut() || IsWarpingIn()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Frame % GameExtensions::Phase3Rules::SparkleDelay() == 0 && Rule->ChronoSparkle1 != NULL) {
#else
		if (Frame % 24 == 0 && Rule->ChronoSparkle1 != NULL) {
#endif
			new AnimClass(Rule->ChronoSparkle1, PositionCoord, 0, 1, (ShapeFlags_Type)0x600, 0, false);
		}
	}

	if (IsWarpingIn() || (IsBeingWarpedOut() && IsImmobilized)) {
		Locomotion->Process();
		if (!IsActive) {
			return;
		}
	}

	if ((IsWarpingIn() && TemporalTargetingMe != NULL) || IsBeingWarpedOut()) {
		if (TarCom != NULL) {
			Assign_Target(NULL);
		}
		if (NavCom != NULL) {
			Assign_Destination(NULL, true);
		}
		return;
	}

	if (TarCom != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto *slot = TarCom->In_Air() ? Get_Class_Weapon_Data(What_Weapon_Should_I_Use(TarCom)) : nullptr;
		if (TarCom->In_Air() && !(slot && slot->Weapon && slot->Weapon->Bullet && slot->Weapon->Bullet->IsAntiAircraft)) {
#else
		if (TarCom->In_Air()) {
#endif
			Assign_Target(NULL);
		} else if (TarCom->Is_Techno() && !House->CanOverpower(TarCom) && ((TechnoClass *)TarCom)->Cloak == CLOAKED && !((TechnoClass *)TarCom)->Is_Sensed_By_House(House)) {
			Assign_Target(NULL);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	bool actorLost = false;
	Foot_AI(actorLost);
	if (actorLost) return;
#else
	BASECLASS::AI();
#endif
	if (!IsActive) {
		return;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FlightMissionTick(*this)) return;
#endif

	if (IsSinking) {
		Coord coord = PositionCoord;
		Set_Coord(Coord(coord.X, coord.Y, coord.Z - 5));
		if (HeightAGL < -400) {
			RegisterDestruction(NULL);
			Delete_Me();
			return;
		}
		if ((Frame & 3) == 0) {
			int dy = Scen->RandomNumber(-170, 170);
			int dx = Scen->RandomNumber(-170, 170);
			coord = PositionCoord + Coord(dx, dy, -HeightAGL);
			new AnimClass(Rule->Wake, coord, 0, 1, (ShapeFlags_Type)0x600, 0, false);
		}
	}

	Coord trail = PositionCoord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->Trailer && Class->SpawnDelay > 0 && Frame % Class->SpawnDelay == 0) {
		if (auto* anim=new AnimClass(Class->Trailer, trail, 1, 1, (ShapeFlags_Type)0x600, 0, false))
			GameExtensions::Battle::BindOwnedAnimation(*anim,this,House);
#else
	if (Class->Trailer != NULL && Frame % Class->SpawnDelay == 0) {
		new AnimClass(Class->Trailer, trail, 1, 1, (ShapeFlags_Type)0x600, 0, false);
#endif
	}

	if (!Class->IsFlyBy && !Class->IsFlyBack) {
		if (!Map.In_Local_Radar(PositionCell) && Should_Delete_Off_Map()) {
			Delete_Me();
			return;
		}
	}

	if (!Map.In_Radar(PositionCell) && Should_Delete_Off_Map()) {
		Delete_Me();
		return;
	}

	if (NavCom == &InvalidCell) {
		Assign_Destination(NULL);
		Assign_Target(NULL);
		Enter_Idle_Mode();
	}

	if (TarCom == &InvalidCell) {
		Assign_Destination(NULL);
		Assign_Target(NULL);
		Enter_Idle_Mode();
	}

	if (Ready_To_Next_Mission()) {
		Commence();
	}

	if (IsToSpendAmmo) {
		if (CurrentMission != MISSION_ATTACK) {
			IsToSpendAmmo = false;
			SpendRound(*this);
		}
	}

	if (HealthRatio < Rule->ConditionRed && HeightAGL > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->SmokeAnim && Percent_Chance(Strength > 0 ? Class->SmokeChanceRed : Class->SmokeChanceDead))
			new AnimClass(Class->SmokeAnim, PositionCoord, 0, 1, (ShapeFlags_Type)0x600, 0, false);
#else
		if (Percent_Chance(Strength != 0 ? 10 : 80)) {
			new AnimClass(AnimTypes[AnimTypeClass::From_Name("SGRYSMK1")], PositionCoord, 0, 1, (ShapeFlags_Type)0x600, 0, false);
		}
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Cargo.Is_Something_Attached() && Class->IsCarryall) {
		// Copy only the angle. Assignment would replace the passenger's rotation speed.
		Cargo.Attached_Object()->PrimaryFacing.Set(SecondaryFacing.Current());
		Cargo.Attached_Object()->SecondaryFacing.Set(SecondaryFacing.Current());
#else
	if (Cargo.Is_Something_Attached() && Class->IsCarryall) {
		Cargo.Attached_Object()->PrimaryFacing = SecondaryFacing;
		Cargo.Attached_Object()->SecondaryFacing = SecondaryFacing;
#endif
		Cargo.Attached_Object()->PositionCoord = PositionCoord;
	}
}

// FUNCTION: GAMEMD 0x004151E0
int AircraftClass::Do_MISSION_UNLOAD(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Counters::Slots::ReleaseOne(*this)) return 15;
#endif
	enum {
		SEARCH_FOR_LZ,
		FLY_TO_LZ,
		LAND_ON_LZ,
		UNLOAD_PASSENGERS,
		TAKE_OFF
	};

	switch (Status) {
		case SEARCH_FOR_LZ:
			if (HeightAGL == 0 && (double)PitchAngle == 0 && (NavCom == NULL || (PositionCoord == NavCom->Center_Coord()))) {
				Status = UNLOAD_PASSENGERS;
			} else {
				if (NavCom == NULL && Class->IsDropship && HeightAGL > 0) {
					BuildingClass * building = TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Class->Dock, 0, 0);
					if (building != NULL) {
						Assign_Destination(building, true);
					} else {
						Assign_Destination(Good_LZ(), true);
					}
				} else if (NavCom == NULL) {
					Status = LAND_ON_LZ;
				} else if (Is_LZ_Clear(NavCom)) {
					FootClass * foot = Cargo.Attached_Object();
					if (foot != NULL && foot->Team && foot->Team->Class->Get_Origin() != CELL_NONE) {
						Assign_Destination(New_LZ(&Map[foot->Team->Class->Get_Origin()]), true);
					} else {
						Assign_Destination(New_LZ(&Map[Scen->Get_Waypoint_Cell((WAYPOINT)0x2bc)]), true);
						if (Team != NULL) {
							Team->Assign_Mission_Target(NavCom);
						}
					}
				} else {
					if (HeightAGL != Class->GetFlightLevel()) {
						Status = TAKE_OFF;
					} else {
						Status = FLY_TO_LZ;
					}
				}
			}
			break;

		case FLY_TO_LZ:
			if (!Locomotion->Is_Moving()) {
				Status = LAND_ON_LZ;
			}
			if (!Is_LZ_Clear(NavCom)) {
				Status = SEARCH_FOR_LZ;
			}
			break;

		case LAND_ON_LZ:
			if (!Locomotion->Is_Moving()) {
				Status = UNLOAD_PASSENGERS;
			}
			return(1);

		case UNLOAD_PASSENGERS:
			if (!IsTethered) {
				if (Cargo.Is_Something_Attached()) {
					if (Class->IsCarryall) {
						Mark(MARK_UP);
						Drop_Off_Cargo();
						Mark(MARK_DOWN);
					} else {
						FootClass * unit = (FootClass *)Cargo.Detach_Object();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						{ Cell cell = Get_Cell(); Map.RemoveContentAt(&cell, this); }
#else
						Map.RemoveContentAt(&PositionCell, this);
#endif

						if (Exit_Object(unit, CELL_NONE)) {
							unit->IsInTransport = false;
						}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						{ Cell cell = Get_Cell(); Map.AddContentAt(&cell, this); }
#else
						Map.AddContentAt(&PositionCell, this);
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (unit->IsInTransport) {
							Cargo.Attach(unit);
						} else {
							unit->Transporter = nullptr;
							if (Team && !unit->Team) Team->AddMember(unit, false);
						}
#else
						if (!unit->IsInTransport) {
							if (unit->Team != NULL) {
								Team->AddMember(unit, false);
							}
						}
#endif

						if (!Cargo.Is_Something_Attached()) {
							Enter_Idle_Mode();
						}
					}
				} else {
					Enter_Idle_Mode();
				}
			}
			break;

		case TAKE_OFF:
			Status = SEARCH_FOR_LZ;
			return(1);

		default:
			break;
	}
	return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Set_Heading_Exit(AircraftClass& plane)
{
	const Cell exit(plane.DirectionalExit.X,plane.DirectionalExit.Y);
	if (exit==CELL_NONE || unsigned(exit.X)>=MAP_CELL_W || unsigned(exit.Y)>=MAP_CELL_H ||
		!Map.Array[exit.X+MAP_CELL_W*exit.Y]) return false;
	plane.Assign_Destination(&Map[exit],true);
	return true;
}
#endif

// FUNCTION: GAMEMD 0x004155F0
int AircraftClass::Do_MISSION_SPYPLANE_APPROACH(void)
{
	int dist = Planar_Distance(TarCom);
	if (TarCom == NULL) {
		Assign_Destination(NULL, true);
		QueueMission(MISSION_RETREAT, false);
	} else if (NavCom == NULL) {
		Assign_Destination(TarCom, true);
	} else if (dist <= Get_Class_Weapon_Data(0)->Weapon->Range) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Battle::AirRun reveal;
		const auto mode=reveal.Prepare(*this,0,YR_B_RUN_SPY_ENTER);
		if (mode!=2) {
#endif
		vt_entry_48C(0, 0, 0, 0);
		UpdateSight(0, 0, 0, 0, Get_Class_Weapon_Data(0)->Weapon->Attack);
		Map.RevealArea3(PositionCoord, 0, LastSightRange + 3, false);
		VocClass::PlayAt(Rule->SpyPlaneCamera, PositionCoord);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		}
		if (mode==1 && !reveal.Finish(true)) return 1;
#endif
	}

	if (dist <= 0x300) {
		QueueMission(MISSION_SPYPLANE_OVERFLY, false);
		IsLockedStraight = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Set_Heading_Exit(*this)) return Rule->SpyPlaneCameraFrames;
#endif
		int edge = House->FUN_0050DAC0();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Cell cell = GameExtensions::Battle::AirEdgeCell(Class, *House, true, edge, this, CELL_NONE);
#else
		Cell cell = Map.Calculated_Cell((SourceType)edge, CELL_NONE, CELL_NONE, SPEED_WINGED, true, MZONE_NORMAL);
#endif
		if (cell != CELL_NONE) {
			Assign_Destination(&Map[cell], true);
		}
	}
	return(Rule->SpyPlaneCameraFrames);
}

// FUNCTION: GAMEMD 0x004157C0
int AircraftClass::Do_MISSION_SPYPLANE_OVERFLY(void)
{
	int dist = Planar_Distance(TarCom);
	if (dist <= Get_Primary_Weapon()->Range) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Battle::AirRun reveal;
		const auto mode=reveal.Prepare(*this,0,YR_B_RUN_SPY_EXIT);
		if (mode!=2) {
#endif
		vt_entry_48C(0, 0, 0, 0);
		UpdateSight(0, 0, 0, 0, Get_Class_Weapon_Data(0)->Weapon->Attack);
		Coord coord = PositionCoord;
		Map.RevealArea3(coord, 0, LastSightRange + 3, false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		}
		if (mode==1 && !reveal.Finish(true)) return 1;
#endif
	}

	if (NavCom == NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Set_Heading_Exit(*this)) return 3;
#endif
		int edge = House->FUN_0050DAC0();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Cell cell = GameExtensions::Battle::AirEdgeCell(Class, *House, true, edge, this, CELL_NONE);
#else
		Cell cell = Map.Calculated_Cell((SourceType)edge, CELL_NONE, CELL_NONE, SPEED_WINGED, true, MZONE_NORMAL);
#endif
		if (cell != CELL_NONE) {
			Assign_Destination(&Map[cell], true);
		}
	}
	return(3);
}

// FUNCTION: GAMEMD 0x004158E0
int AircraftClass::Do_MISSION_PARADROP_APPROACH(void)
{
	if (TarCom == NULL) {
		Assign_Destination(NULL, true);
		QueueMission(MISSION_RETREAT, false);
		return(3);
	}

	if (NavCom == NULL) {
		Assign_Destination(TarCom, true);
		return(3);
	}

	if (Planar_Distance(TarCom) <= Rule->ParadropRadius) {
		QueueMission(MISSION_PARADROP_OVERFLY, false);
		NumParadropsLeft--;
	}
	return(3);
}

// FUNCTION: GAMEMD 0x00415960
int AircraftClass::Do_MISSION_PARADROP_OVERFLY(void)
{
	IsLockedStraight = true;
	if (TarCom != NULL && Cargo.Is_Something_Attached()) {
		if (Planar_Distance(TarCom) > Rule->ParadropRadius) {
			IsLockedStraight = false;
			if (NumParadropsLeft > 0) {
				QueueMission(MISSION_PARADROP_APPROACH, false);
			} else {
				Assign_Target(NULL);
				Assign_Destination(NULL, true);
				QueueMission(MISSION_RETREAT, false);
			}
		} else if (Map.In_Local_Radar(PositionCoord)) {
			Paradrop_Cargo();
		}
	} else {
		IsLockedStraight = false;
		Assign_Target(NULL);
		Assign_Destination(NULL, true);
		QueueMission(MISSION_RETREAT, false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return GameExtensions::RuleViews::ParadropDelay(Class,Cargo.Is_Something_Attached());
#else
	return(5);
#endif
}

// FUNCTION: GAMEMD 0x00415A50
int AircraftClass::Do_MISSION_RETREAT(void)
{
	if (NavCom == NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Set_Heading_Exit(*this)) return 3;
#endif
		int edge = House->Control.Edge;
		if (edge < 0 || edge > 3) edge = House->FUN_0050DA80();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Cell cell = GameExtensions::Battle::AirEdgeCell(Class, *House, true, edge, this, CELL_NONE);
#else
		Cell cell = Map.Calculated_Cell((SourceType)edge, CELL_NONE, CELL_NONE, SPEED_WINGED, true, MZONE_NORMAL);
#endif
		if (cell != CELL_NONE) {
			Assign_Destination(&Map[cell], true);
			return(3);
		}
	} else if (NavCom == Get_Cell_Ptr()) {
		Assign_Destination(NULL, true);
	}
	return(3);
}

// FUNCTION: GAMEMD 0x00415B10
int AircraftClass::Exit_Object(TechnoClass * unit, Cell)
{
	static FacingType _toface[FACING_COUNT] = {FACING_S, FACING_SW, FACING_SE, FACING_NW, FACING_NE, FACING_N, FACING_W, FACING_E};
	Cell cell(0, 0);

	FacingType face;
	for (face = FACING_N; face < FACING_COUNT; face++) {
		FacingType dir = _toface[face];
		cell = AdjacentCell[(int)dir & 7] + PositionCell;
		if (unit->Can_Enter_Cell(&Map[cell]) == MOVE_OK) break;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (face == FACING_COUNT) return false;
#endif
	if (unit->Unlimbo(PositionCoord, DirType(_toface[face]).As_Dir256())) {
		unit->QueueMission(MISSION_MOVE, false);
		unit->Assign_Destination(&Map[cell]);
		if (Transmit_Message(RADIO_HELLO, unit) == RADIO_ROGER) {
			Transmit_Message(RADIO_UNLOAD);
		}
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00415C60
int AircraftClass::Paradrop_Cargo(void)
{
	FootClass * passenger = (FootClass *)Cargo.Detach_Object();
	if (passenger != NULL) {
		Ammo--;
		Coord drop = Center_Coord();
		DirType dir;
		if (Ammo & 1) {
			dir = PrimaryFacing.Current().Left_90();
		} else {
			dir = PrimaryFacing.Current().Right_90();
		}
		double rad = dir.As_Radian();
		drop = Coord((int)(fastmath::cos(rad) * 128.0 + drop.X), (int)((double)drop.Y - fastmath::sin(rad) * 128.0), drop.Z);
		CellClass * cell = &Map[drop];

		if (passenger->Can_Enter_Cell(cell) == MOVE_OK) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Coord sub = passenger->RTTI == RTTI_INFANTRY ? cell->Closest_Free_Spot(drop, false, false, false) : cell->Center_Coord();
#else
			Coord sub = cell->Closest_Free_Spot(drop, false, false, false);
#endif
			if (sub != COORD_NONE) {
				drop.X = sub.X;
				drop.Y = sub.Y;
				if (passenger->Paradrop(drop)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (passenger->InOpenToppedTransport) ExitedOpenTopped(passenger);
				passenger->Transporter = nullptr;
				passenger->IsInTransport = false;
				if (FUN_0065AD30(0) == passenger) {
					Transmit_Message(RADIO_UNTETHER, passenger);
					Transmit_Message(RADIO_OVER_OUT, passenger);
				}
#endif
					VocClass::PlayAt(Rule->ChuteSound, PositionCoord);
					passenger->LastAdjacencyCell = Map[drop].Center_Coord().As_Cell();
					if (Team != NULL) {
						Team->Remove(passenger, -1, false);
					}
					Arm = 0;
					NumParadropsLeft = 5;
					return(0);
				}
			}
		}
		Cargo.Attach(passenger);
		passenger->Hidden();
		Ammo++;
	}
	return(0);
}

static inline Point3D Aircraft_Coord_Offset(Coord coord, Point3D const & offset)
{
	return Point3D(offset.X + coord.X, offset.Y + coord.Y, offset.Z + coord.Z);
}

static inline void Reveal_Aircraft_Coord(Coord coord, int range, HouseClass *house, bool overbridge)
{
	Map.RevealArea2(&coord, range, house, false, false, false, true, overbridge);
}

// FUNCTION: GAMEMD 0x00415EE0
BulletClass * AircraftClass::Fire_At(AbstractClass * target, int which)
{
	if (Cargo.Is_Something_Attached()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto * data = Get_Class_Weapon_Data(which);
		if (GameExtensions::WeaponPolicy::KickOutPassengers(data ? data->Weapon : nullptr)) {
#endif
			Paradrop_Cargo();
			return 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		}
#endif
	}
	BulletClass * bullet = BASECLASS::Fire_At(target, which);
	if (bullet) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Vertical drops and parachutes already have their launch velocity.
		const bool inherit=!bullet->Parachute && !bullet->Class->Vertical;
		if (inherit && bullet->Class->ROT == 0) {
#else
		if (bullet->Class->ROT == 0) {
#endif
			bullet->Velocity.Set_Speed(Locomotion->Apparent_Speed());
			bullet->Velocity.Set_Pitch(DIR_E);
			bullet->Velocity.Set_Yaw(SecondaryFacing.Current());
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (inherit && bullet->Class->ROT == 1) {
#else
		if (bullet->Class->ROT == 1) {
#endif
			Point3D diff = target->Center_Coord() - Center_Coord();
			TVelocity3D<double> dir = TVelocity3D<double>(diff.X, diff.Y, diff.Z);
			bullet->Velocity.Set_Yaw(dir.Get_Yaw());
			bullet->Velocity.Set_Pitch(dir.Get_Pitch());
			bullet->Velocity.Set_Speed(PrimaryWeapon->MaxSpeed);
		}
		if (House->Is_Player_Control()) {
			if (Map.Is_Shrouded(PositionCoord) ||
				Map.Is_Shrouded(Aircraft_Coord_Offset(PositionCoord, Coord(2 * CELL_LEPTON_W, 2 * CELL_LEPTON_H))) ||
				Map.Is_Shrouded(Aircraft_Coord_Offset(PositionCoord, Coord(-2 * CELL_LEPTON_W, -2 * CELL_LEPTON_H))) ||
				Map.Is_Shrouded(Aircraft_Coord_Offset(PositionCoord, Coord(2 * CELL_LEPTON_W, -2 * CELL_LEPTON_H))) ||
				Map.Is_Shrouded(Aircraft_Coord_Offset(PositionCoord, Coord(2 * CELL_LEPTON_W, -2 * CELL_LEPTON_H))) ||
				Map.Is_Shrouded(target->Center_Coord())) {
				Reveal_Aircraft_Coord(PositionCoord, Rule->AttackingAircraftSightRange, House, false);
				Reveal_Aircraft_Coord(PositionCoord, Rule->AttackingAircraftSightRange, House, true);
			}
		}
	}
	if (IsKamikaze) Delete_Me();
	return bullet;
}

// FUNCTION: GAMEMD 0x004165C0
ResultType AircraftClass::Take_Damage(int & damage, int distance, WarheadTypeClass const * warhead, TechnoClass * source, bool forced, bool no_crew, HouseClass * source_house)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool select = IsSelected && House->Is_Player_Control();
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const YR::Common::Combat::Engine::Identity responseSource(
		source && GameExtensions::Battle::Enabled(YR_B_TRIGGER_PLAN) ? source : nullptr);
#endif
	ResultType res = BASECLASS::Take_Damage(damage, distance, warhead, source, forced, no_crew, source_house);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (source && !responseSource.Matches(source)) source=nullptr;
#endif

	switch (res) {
		case RESULT_DESTROYED:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A suspended aircraft payload detaches from its carrier before
			// the crash path runs, like the vehicle payload does.
			GameExtensions::Units::DetachDeadPayload(*this);
			Spawn_Survivors(source, forced, no_crew ||
			(GameExtensions::Modules::LossFor(Class,warhead).flags & YR_LOSS_NO_CREW), select);
			if (!warhead || !warhead->SuppressUnitLost) Death_Announcement(NULL);
#else
			Death_Announcement(NULL);
#endif
			if (Class->Explosion.Count() > 0) {
				new AnimClass(Class->Explosion.Pick(Scen->RandomNumber), Target_Coord());
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Death was already settled by TechnoClass::Take_Damage. Do
			// not dispatch a second impact through the crashing locomotor.
			if (GameExtensions::Modules::InterceptDeath(Class) || !Class->Crashable || !Crash(source)) {
#else
			if (!Crash(source)) {
#endif
				Delete_Me();
			}
			break;

		case RESULT_ALREADY_DESTROYED:
			res = RESULT_ALREADY_DESTROYED;
			break;

		default:
			break;
	}
	return(res);
}

// FUNCTION: GAMEMD 0x004166C0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
constexpr bool aim_ok(unsigned int current, unsigned int desired,
                      unsigned int tolerance) noexcept {
    const unsigned int a = current & 0xFFFFu;
    const unsigned int b = desired & 0xFFFFu;
    unsigned int diff = (a >= b) ? (a - b) : (b - a);
    if (diff > 32768u) diff = 65536u - diff;
    return diff <= tolerance;
}
static_assert(aim_ok(65535,0,1) && !aim_ok(65535,0,0) && !aim_ok(0,32768,32767));
#include "game/extensions/air_intercept.inc"
void OrbitAttack(AircraftClass& plane)
{
	if ((!plane.Ammo && !CounterAmmo(plane)) || plane.IsToSpendAmmo || int(plane.Arm)>0 || plane.Passenger ||
		plane.Cargo.Is_Something_Attached() || !plane.Is_Weapon_Equipped()) return;
	// Run the ordinary local area-guard threat query at most once every
	// 15 frames per aircraft, and never while rearming. Keep NavCom
	// as the orbit center. The firing path owns ROF and ammo settlement.
	if (!plane.TarCom && (unsigned(Frame)+unsigned(plane.Fetch_ID()))%15==0) {
		// FootClass passes the mask through unchanged. Resolve both native
		// weapon slots before the existing bounded area query, as UnitClass does.
		ThreatType allowed=THREAT_AREA;
		const auto* primary=plane.Get_Class_Weapon_Data(0);
		const auto* secondary=plane.Get_Class_Weapon_Data(1);
		if (primary && primary->Weapon) allowed=ThreatType(allowed|primary->Weapon->Allowed_Threats());
		if (secondary && secondary->Weapon) allowed=ThreatType(allowed|secondary->Weapon->Allowed_Threats());
		if (allowed==THREAT_AREA) return;
		auto* target=plane.Greatest_Threat(allowed,plane.PositionCoord,false);
		if (target && target->Is_Techno()) plane.Assign_Target(target);
	}
	auto* target=plane.TarCom;
	if (!target || !target->Is_Techno()) return;
	auto* victim=static_cast<TechnoClass*>(target);
	if (!victim->IsActive || victim->IsInLimbo || victim->Strength<=0 ||
		!victim->House || plane.House->Is_Ally(victim->House)) {
		plane.Assign_Target(nullptr);
		return;
	}
	const int which=plane.What_Weapon_Should_I_Use(target);
	if (which<0 || !plane.Is_Valid_Weapon_Index(which)) { plane.Assign_Target(nullptr); return; }
	const auto* data=plane.Get_Class_Weapon_Data(which);
	if (!data || !data->Weapon) { plane.Assign_Target(nullptr); return; }
	const int error=plane.TechnoClass::Can_Fire(target,which,true);
	if (error!=FIRE_OK) {
		if (error!=FIRE_REARM && error!=FIRE_FACING) plane.Assign_Target(nullptr);
		return;
	}
	if (!data->Weapon->OmniFire && !aim_ok(unsigned(plane.SecondaryFacing.Current().As_Int()),
		unsigned(plane.GetTargetDirection(target).As_Int()),unsigned(DIR_STEP_32)<<8)) return;
	if (plane.Fire_At(target,which) && plane.Ammo>0 && !CounterAmmo(plane)) plane.IsToSpendAmmo=true;
}
}
#endif
int AircraftClass::Do_MISSION_MOVE(void)
{
	if (Class->IsCarryall) {
		return(Do_MISSION_MOVE_Carryall());
	}
	return(Do_MISSION_MOVE_Normal());
}

// The cell holding the point the aircraft's navigation target sends it to.
static inline Cell Aircraft_Dest_Cell(AircraftClass * aircraft)
{
	return(aircraft->NavCom->Destination_Coord(aircraft).As_Cell());
}

// FUNCTION: GAMEMD 0x004166E0
int AircraftClass::Do_MISSION_MOVE_Normal(void)
{
	enum {
		VALIDATE_LZ,
		TAKE_OFF,
		FLY_TO_LZ,
		IDLE,
		LAND
	};
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep the original move cell as NavCom. The locomotor alone receives
	// the next vertex. Native mission status persists the vertex on save.
	constexpr int orbitStart=32;
	const bool orbiting=Status>=orbitStart && Status<orbitStart+16;
	if ((orbiting || Status==FLY_TO_LZ || Status==LAND || Status==IDLE) &&
		((NavCom && (Is_Target_Cell(NavCom) || NavCom->Is_Techno())) ||
			(orbiting && !NavCom && (OrbitLast.X || OrbitLast.Y))) && !Team && !Airstrike && !IsALoaner &&
		!SpawnOwner && !IsKamikaze && CurrentPath==PATH_NONE &&
		GameExtensions::FlightPath::OrbitControl(MissionQueue!=MISSION_NONE,DockNowHeadingTo!=nullptr,HasAnyLink())) {
		const Coord center=NavCom ? NavCom->Center_Coord() : Cell(OrbitLast.X,OrbitLast.Y).As_Coord();
		const Point2D here(PositionCoord);
		if (orbiting || here.Distance_To(Point2D(center))<=CELL_LEPTON ||
			(NavCom && NavCom->Is_Techno() && Get_Height_AGL()>=Class->GetFlightLevel())) {
			const auto* cfg=GameExtensions::Units::Traits(Class->Name());
			const auto* api=GameExtensions::Units::Policy();
			if (cfg && (cfg->flags&YR_ORBIT_HOLD) && api && api->orbit) {
				const bool automatic=(cfg->flags&YR_ORBIT_RETURN_EMPTY) && Is_Weapon_Equipped() && !FlightRounds(*this);
				const bool returning=OrbitReturnPending || automatic;
				if (returning && Class->Dock.Count() && GameExtensions::FlightPath::DockAttempt(
					OrbitReturnPending,automatic,orbiting,uint32_t(Frame),uint32_t(Fetch_ID()))) {
					if (auto* dock=TryNearestDockBuilding((TypeList<BuildingTypeClass*>*)&Class->Dock,0,0)) {
						Assign_Target(nullptr);
						Assign_Destination(dock,true);
						QueueMission(MISSION_ENTER,false);
						if (YR::DebugLog::enabled)
							YR::DebugLog::Write("orbit: frame=%d plane=%d dock-request enter=%d",int(Frame),Fetch_ID(),int(MissionQueue==MISSION_ENTER || CurrentMission==MISSION_ENTER));
						return 1;
					}
				}
				auto path=*cfg;
				path.orbit_radius=GameExtensions::FlightPath::Radius(path.orbit_radius,
					path.orbit_speed>0 ? path.orbit_speed : Class->MaxSpeed,Class->ROT);
				if (YR::DebugLog::enabled && !OrbitLast.X && !OrbitLast.Y)
					YR::DebugLog::Write("orbit: frame=%d plane=%d start",int(Frame),Fetch_ID());
				OrbitLast=center.As_Cell();
				int step=orbiting ? Status-orbitStart : GameExtensions::FlightPath::Closest(
					PositionCoord.X-center.X,PositionCoord.Y-center.Y,(cfg->flags&YR_ORBIT_REVERSE)!=0);
				if (returning) Intercept={};
				if (!returning && (cfg->flags&YR_ORBIT_INTERCEPT) && api->traits) {
					const auto* extended=api->traits(Class->Name(),sizeof(YR_UnitFlightV1));
					if (extended) {
						const auto& flight=*reinterpret_cast<const YR_UnitFlightV1*>(extended);
						if (flight.guard_radius>=.25 && flight.guard_radius<=64. &&
							flight.chase_extra>=0. && flight.chase_extra<=64. &&
							flight.pass_distance>=.25 && flight.pass_distance<=16. &&
							flight.pass_frames>=0 && flight.pass_frames<=90) {
							Status=orbitStart+step;
							if (AirGuard::Tick(*this,center,flight)) return 1;
						}
					}
				} else if (!returning && (cfg->flags&YR_ORBIT_ATTACK)) {
					OrbitAttack(*this);
					if (!IsActive || Strength<=0 || IsInLimbo || MissionQueue!=MISSION_NONE) return 1;
				}
				int dx=0,dy=0;
				const auto vertex=[&]() {
					return api->orbit(&path,step,&dx,&dy) &&
						GameExtensions::FlightPath::Vertex({center.X,center.Y},dx,dy,[](int x,int y) {
							return unsigned(x)<MAP_CELL_W*CELL_LEPTON && unsigned(y)<MAP_CELL_H*CELL_LEPTON &&
								Map.In_Radar(Coord(x,y,0).As_Cell());
						});
				};
				if (vertex()) {
					if (orbiting && Locomotion->Is_Moving() &&
						here.Distance_To(Point2D(center.X+dx,center.Y+dy))>CELL_LEPTON/2) {
						if (NavCom && NavCom->Is_Techno()) {
							Coord moving(center.X+dx,center.Y+dy,center.Z);
							if (Map.In_Radar(moving.As_Cell())) {
								moving.Z=Map.Get_Height_GL(moving)+Class->GetFlightLevel();
								Locomotion->Move_To(moving);
							}
						}
						return 1;
					}
					if (orbiting) step=(step+1)%16;
					if (vertex()) {
						Coord next(center.X+dx,center.Y+dy,center.Z);
						if (Map.In_Radar(next.As_Cell())) {
							next.Z=Map.Get_Height_GL(next)+Class->GetFlightLevel();
							Locomotion->Move_To(next);
							Status=orbitStart+step;
							return 1;
						}
					}
				}
			}
		}
	}
	if (orbiting) {
		Status=IDLE;
		if (GameExtensions::FlightPath::OrbitControl(MissionQueue!=MISSION_NONE,DockNowHeadingTo!=nullptr,HasAnyLink())) Enter_Idle_Mode();
		return 1;
	}
#endif
	switch (Status) {
		case VALIDATE_LZ:
			if (NavCom == NULL) {
				Enter_Idle_Mode();
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const auto* orbitConfig=NavCom->Is_Techno() ? GameExtensions::Units::Traits(Class->Name()) : nullptr;
				if (!orbitConfig || !(orbitConfig->flags&YR_ORBIT_ATTACK) || Team || Airstrike || IsALoaner || SpawnOwner || IsKamikaze)
#endif
				Assign_Destination(New_LZ(NavCom), true);
				Status = TAKE_OFF;
			}
			break;

		case TAKE_OFF:
			if (NavCom == NULL) {
				Enter_Idle_Mode();
				return(1);
			} else {
				Locomotion->Move_To(NavCom->Destination_Coord(this));
				Status = FLY_TO_LZ;
				return(1);
			}
			break;

		case FLY_TO_LZ:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Class->IsAirportBound && NavCom && !Team && !Airstrike && !IsALoaner && !SpawnOwner &&
				!IsKamikaze && CurrentPath==PATH_NONE && !HasAnyLink() && !DockNowHeadingTo) {
				const auto m=GameExtensions::FlightPath::For(Class);
				if (m.smooth) {
					const int radius=GameExtensions::FlightPath::TurnRadius(Class->MaxSpeed,Class->ROT);
					const auto goal=NavCom->Destination_Coord(this);
					if (Point2D(PositionCoord.X,PositionCoord.Y).Distance_To(Point2D(goal))>(std::max)(Class->SlowdownDistance/2,radius)) return 1;
					if ((!m.extended || !TryNextPlanningTokenNode()) && MissionQueue!=MISSION_GUARD_AREA)
						Enter_Idle_Mode(false,true);
					return 1;
				}
			}
#endif
			if (CurrentPath != PATH_NONE) {
				bool proceed_to_wp = false;
				if (NavCom != NULL) {
					Coord tar_coord = NavCom->Center_Coord();
					Coord here_coord = PositionCoord;
					proceed_to_wp = Coord(here_coord.X, here_coord.Y, 0).Distance_To(Coord(tar_coord.X, tar_coord.Y, 0)) < CELL_LEPTON;
				} else {
					proceed_to_wp = true;
				}
				if (proceed_to_wp) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					FootClass::Advance_Waypoint_Path();
#else
					WaypointClass * wp = PlayerPtr->Paths[CurrentPath]->Get_Waypoint(NextWaypoint);
					WaypointClass * nwp = PlayerPtr->Paths[CurrentPath]->Get_Next_Waypoint(wp);
					Execute_Waypoint_Path(nwp);
#endif
				}
			}

			if (Locomotion->Is_Moving()) {
				if (NavCom == NULL || Aircraft_Dest_Cell(this) != PositionCell) {
					if (NavCom != NULL && !Cell_Seems_Ok(Aircraft_Dest_Cell(this), true)) {
						Status = VALIDATE_LZ;
					} else {
						Status = LAND;
					}
				} else {
					Status = IDLE;
				}
			} else {
				Status = IDLE;
			}
			return(1);

		case IDLE:
			if (!Locomotion->Is_Moving()) {
				Enter_Idle_Mode();
			}
			return(1);

		case LAND:
			if (Locomotion->Is_Moving()) {
				if ((NavCom == NULL || Aircraft_Dest_Cell(this) != PositionCell)) {
					if (NavCom != NULL && !Cell_Seems_Ok(Aircraft_Dest_Cell(this), true)) {
						Status = VALIDATE_LZ;
					}
				} else {
					Status = IDLE;
				}
			} else {
				Status = IDLE;
			}
			return(1);

		default:
			break;
	}

	return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
}



// FUNCTION: GAMEMD 0x00416AF0
void AircraftClass::Drop_Off_Cargo(void)
{
	DebugString("Do_MISSION_MOVE_Carryall - LAND - Dropping off cargo\n");

	FootClass * unit = Cargo.Detach_Object();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!unit) return;
#endif

	Coord coord = PositionCoord;
	coord.Z = Map.Get_Height_GL(coord);
	if (Map[coord].IsUnderBridge) {
		coord.Z += BRIDGE_LEPTON_HEIGHT;
		unit->IsOnBridge = true;
	} else {
		unit->IsOnBridge = false;
	}

	unit->Locomotion.Release();
	unit->Locomotion = ILocomotionPtr(unit->TClass->Locomotor);
	unit->Locomotion->Link_To_Object(unit);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	TeamClass *previousTeam = unit->Team;
	const YR::Common::Engine::UnloadScope unloading(unit);
	if (!unit->Unlimbo(coord, SecondaryFacing.Current().As_Dir256())) {
		unit->IsOnBridge = false;
		Cargo.Attach(unit);
	} else {
		unit->IsInTransport = false;
		unit->Transporter = nullptr;
		unit->Assign_Destination(nullptr, true);
		unit->QueueMission(MISSION_GUARD, false);
		if (previousTeam && !unit->Team) previousTeam->AddMember(unit, false);
#else
	if (!unit->Unlimbo(coord)) {
		Cargo.Attach(unit);
	} else {
		unit->IsInTransport = false;
#endif
		unit->vt_entry_48C(0, 0, 0, 0);
		unit->UpdateSight(0, 0, 0, 0, 0);
		Map.RevealArea3(PositionCoord, unit->LastSightRange - 3, unit->LastSightRange + 3, false);
		Cell nearby = Nearby_Location();
		if (FUN_0065AD30(0) == unit) {
			Transmit_Message(RADIO_UNTETHER);
			Transmit_Message(RADIO_OVER_OUT);
		}
		if (nearby != CELL_NONE) {
			Assign_Destination(&Map[nearby]);
		} else {
			Assign_Destination(NULL);
		}
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Can_Lift(AircraftTypeClass const &carrier, UnitClass const &unit)
{
	return unit.Class->Can_Be_Lifted(carrier.CarryallSizeLimit, unit.ParasiteEatingMe != nullptr);
}
#endif

// FUNCTION: GAMEMD 0x00416D50
int AircraftClass::Do_MISSION_MOVE_Carryall(void)
{
	enum {
		VALIDATE_LZ,
		TAKE_OFF,
		FLY_TO_LZ,
		LAND
	};

	TechnoClass * target;

	switch (Status) {
		case VALIDATE_LZ:
			DebugString("Do_MISSION_MOVE_Carryall - VALIDATE_LZ\n");
			if (NavCom == NULL) {
				DebugString("Do_MISSION_MOVE_Carryall - VALIDATE_LZ - NavCom == NULL\n");
				Enter_Idle_Mode();
				break;
			}

			target = Dynamic_Cast<TechnoClass *>(NavCom);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (target && target->RTTI == RTTI_UNIT && !Cargo.Is_Something_Attached() &&
				!Can_Lift(*Class, *static_cast<UnitClass *>(target))) {
				Transmit_Message(RADIO_OVER_OUT);
				Assign_Destination(nullptr);
				Enter_Idle_Mode();
				break;
			}
#endif
			if (target != NULL &&
				!Cargo.Is_Something_Attached() &&
				House->Is_Ally(target) &&
				(!target->Is_Techno() || target->Owner_HouseClass()->Is_Ally(this))
				&& target->RTTI == RTTI_UNIT) {
				DebugString("Do_MISSION_MOVE_Carryall - VALIDATE_LZ - target != NULL\n");
				if (FUN_0065AD30(0) != target) {
					Transmit_Message(RADIO_OVER_OUT);
				}
				if (Transmit_Message(RADIO_HELLO, target) == RADIO_ROGER) {
					DebugString("Do_MISSION_MOVE_Carryall - VALIDATE_LZ - RADIO_HELLO got RADIO_ROGER\n");
					if (Transmit_Message(RADIO_WANT_RIDE) != RADIO_ROGER) {
						DebugString("Do_MISSION_MOVE_Carryall - VALIDATE_LZ - RADIO_WANT_RIDE did not get RADIO_ROGER\n");
						Transmit_Message(RADIO_OVER_OUT);
						Enter_Idle_Mode();
						break;
					} else {
						Transmit_Message(RADIO_HOLD_STILL);
					}
				} else {
					Assign_Destination(NULL);
					Enter_Idle_Mode();
					break;
				}
			}
			Assign_Destination(New_LZ(NavCom));
			if (Team != NULL) {
				Team->Assign_Mission_Target(NavCom);
			}
			Status = TAKE_OFF;
			DebugString("Do_MISSION_MOVE_Carryall - VALIDATE_LZ - Status = TAKE_OFF\n");
			break;

		case TAKE_OFF:
			if (NavCom == NULL) {
				Enter_Idle_Mode();
				return(1);
			}
			Locomotion->Move_To(NavCom->Center_Coord());
			Status = FLY_TO_LZ;
			return(1);

		case FLY_TO_LZ:
			if (NavCom != NULL && !Is_Target_Cell(NavCom) && FUN_0065AD30(0) != NavCom) {
				DebugString("Do_MISSION_MOVE_Carryall - FLY_TO_LZ - Lost contact\n");
				Status = VALIDATE_LZ;
				return(1);
			}

			if (Is_Target_Cell(NavCom) && !Is_LZ_Clear(NavCom)) {
				Status = VALIDATE_LZ;
				return(1);
			}

			if (Locomotion->Get_Status() == 1) {
				DebugString("Do_MISSION_MOVE_Carryall - FLY_TO_LZ - Begin landing\n");
				if (NavCom != NULL && NavCom->RTTI == RTTI_UNIT) {
					UnitClass *unit = ((UnitClass *)NavCom);
					if (unit->PositionCoord.As_Cell() != PositionCoord.As_Cell()) {
						Status = VALIDATE_LZ;
						DebugString("Do_MISSION_MOVE_Carryall - FLY_TO_LZ - Target moved\n");
						return(1);
					} else {
						IsCarryallNotLanding = false;
					}
				} else {
					IsCarryallNotLanding = false;
				}
			}
			if (!Locomotion->Is_Moving()) {
				DebugString("Do_MISSION_MOVE_Carryall - FLY_TO_LZ - Stopped moving\n");
				Status = LAND;
			}
			return(1);

		case LAND:
			DebugString("Do_MISSION_MOVE_Carryall - LAND\n");
			if (Cargo.Is_Something_Attached() && QueueUpToEnter != NULL) {
				IsCarryallNotLanding = true;
			} else if (Cargo.Is_Something_Attached()) {
				Mark(MARK_UP);
				Drop_Off_Cargo();
				Mark(MARK_DOWN);
				Status = VALIDATE_LZ;
			} else {
				DebugString("Do_MISSION_MOVE_Carryall - LAND - Picking up cargo\n");
				Mark(MARK_UP);
				UnitClass * unit = Map[(Coord const &)PositionCoord].Cell_Unit(Map[(Coord const &)PositionCoord].IsUnderBridge);
				if (unit != NULL && unit == FUN_0065AD30(0)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					&& Can_Lift(*Class, *unit)
#endif
				) {
					DebugString("Do_MISSION_MOVE_Carryall - LAND - Got Cell_Unit\n");
					if (Transmit_Message(RADIO_NEED_TO_MOVE) == RADIO_ROGER) {
						DebugString("Do_MISSION_MOVE_Carryall - LAND - RADIO_NEED_TO_MOVE got RADIO_ROGER\n");
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						YR::Game::PassengerLimbo::Enter(*unit);
#else
						unit->Limbo();
#endif
						unit->IsOnBridge = false;
						unit->IsInTransport = true;
						Cargo.Attach(unit);
					} else {
						Status = VALIDATE_LZ;
					}
				} else {
					Status = VALIDATE_LZ;
				}
				Transmit_Message(RADIO_OVER_OUT);
				Mark(MARK_DOWN);
				IsCarryallNotLanding = true;
				Enter_Idle_Mode();
			}
			return(1);
	}

	return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
}

// The cell holding the landing point an aircraft uses to reach the target.
static inline Cell LZ_Cell(AbstractClass * navcom, AircraftClass * aircraft)
{
	return Cell(navcom->Destination_Coord(aircraft));
}

// FUNCTION: GAMEMD 0x00417300
int AircraftClass::Do_MISSION_PATROL(void)
{
	enum {
		VALIDATE_LZ,
		TAKE_OFF,
		FLY_TO_LZ,
		IDLE,
		LAND,
	};

	IsOnPatrol = true;

	switch (Status) {
		case VALIDATE_LZ:
			if (NavCom == NULL) {
				Enter_Idle_Mode();
			} else {
				Assign_Destination(New_LZ(NavCom));
				if (Team != NULL) {
					Team->Assign_Mission_Target(NavCom);
				}
				Status = TAKE_OFF;
			}
			break;

		case TAKE_OFF:
			if (NavCom == NULL) {
				Enter_Idle_Mode();
				return(1);
			} else {
				Locomotion->Move_To(NavCom->Destination_Coord(this));
				Status = FLY_TO_LZ;
				return(1);
			}
			break;

		case FLY_TO_LZ:
			if (FlightRounds(*this) == 0) {
				BuildingClass * building = TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Class->Dock, 0, 0);
				if (building != NULL) {
					Override_Mission(MISSION_ENTER, NULL, building);
					Status = VALIDATE_LZ;
					return(1);
				}
			}

			if (FlightRounds(*this) != 0) {
				AbstractClass * found = Greatest_Threat(THREAT_AREA, PositionCoord, false);
				ObjectClass * threat = NULL;
				if (found != NULL && (found->AbstractFlags & 2)) {
					threat = (ObjectClass *)found;
				}
				if (threat != NULL) {
					Override_Mission(MISSION_ATTACK, threat, NULL);
					Status = VALIDATE_LZ;
					return(1);
				}
			}

			if (CurrentPath != PATH_NONE) {
				bool proceed_to_wp = false;
				if (NavCom != NULL) {
					Coord tar_coord = NavCom->Center_Coord();
					Coord diff = PositionCoord - (Point2D)tar_coord;
					proceed_to_wp = ((Point2D)diff).Length() < CELL_LEPTON;
				} else {
					proceed_to_wp = true;
				}
				if (proceed_to_wp) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					FootClass::Advance_Waypoint_Path();
#else
					WaypointClass * wp = PlayerPtr->Paths[CurrentPath]->Get_Waypoint(NextWaypoint);
					WaypointClass * nwp = PlayerPtr->Paths[CurrentPath]->Get_Next_Waypoint(wp);
					Execute_Waypoint_Path(nwp);
#endif
				}
			}

			if (!Locomotion->Is_Moving()) {
				Status = IDLE;
			} else {
				if (NavCom != NULL && !Cell_Seems_Ok(LZ_Cell(NavCom, this), true)) {
					Status = VALIDATE_LZ;
				} else {
					Status = LAND;
				}
			}
			return(1);

		case IDLE:
			Enter_Idle_Mode();
			return(1);

		case LAND:
			if (!Locomotion->Is_Moving()) {
				Status = IDLE;
			} else {
				if (NavCom != NULL) {
					if (!Cell_Seems_Ok(LZ_Cell(NavCom, this), true)) {
						Status = VALIDATE_LZ;
					}
				}
			}
			return(1);

		default:
			break;
	}

	return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
}

// FUNCTION: GAMEMD 0x004176F0
bool AircraftClass::Enter_Idle_Mode(bool initial, bool resume_waypoint)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Core::Carrier(*this)) return false;
	if (!initial && !TarCom && MissionQueue==MISSION_NONE && GameExtensions::Units::Deck::Return(*this)) return false;
#endif
	if (Has_Suspended_Mission()) {
		Restore_Mission();
		if (CurrentMission == MISSION_PATROL) {
			Status = 0;
			IsLockedStraight = false;
		}
		return(false);
	}

	switch (CurrentMission) {
		case MISSION_RETREAT:
		case MISSION_PARADROP_APPROACH:
		case MISSION_PARADROP_OVERFLY:
		case MISSION_SPYPLANE_APPROACH:
		case MISSION_SPYPLANE_OVERFLY:
			if (Airstrike == NULL) {
				return(false);
			}
			goto proceed;
		case 5:
		case 6:
		case 7:
		case 8:
		case 9:
		case 10:
		case 11:
		case 12:
		case 13:
		case 14:
		case 15:
		case 16:
		case 17:
		case 18:
		case 19:
		case 20:
		case 21:
		case 22:
		case 23:
		case 24:
		case 25:
		case 28:
		case 29:
			goto proceed;
	}
proceed:

	if (MissionQueue == MISSION_PARADROP_APPROACH || MissionQueue == MISSION_SPYPLANE_APPROACH) {
		Commence();
		return(false);
	}

	bool result = BASECLASS::Enter_Idle_Mode(initial, resume_waypoint);

	MissionType mission = (House->Is_Human_Player() || Team || !Is_Weapon_Equipped()) ? MISSION_GUARD : MISSION_GUARD_AREA;

	int landingalt = Landing_Altitude();
	if (In_Which_Layer() == LAYER_GROUND || Get_Height_AGL() <= landingalt || Class->MissileSpawn) {
		if (IsALoaner) {
			if (Cargo.Is_Something_Attached()) {
				if (Team != NULL) {
					mission = MISSION_GUARD;
				} else {
					mission = MISSION_UNLOAD;
				}
			} else if (Team == NULL) {
				Assign_Target(NULL);
				Assign_Destination(NULL);
				mission = MISSION_RETREAT;
			}
		} else {
			Assign_Destination(NULL);
			Assign_Target(NULL);
			if (!House->Is_Human_Player() && Team == NULL && Is_Weapon_Equipped()) {
				mission = MISSION_GUARD_AREA;
			} else {
				mission = MISSION_GUARD;
			}
		}
	} else {
		if (Cargo.Is_Something_Attached()) {
			if (IsALoaner) {
				if (Team != NULL) {
					mission = MISSION_GUARD;
				} else {
					mission = MISSION_UNLOAD;
					Assign_Destination(Good_LZ());
				}
			} else {
				Assign_Destination(Good_LZ());
				mission = MISSION_MOVE;
			}
		} else {
			if ((IsALoaner && House->Is_Human_Player()) || (!House->Is_Human_Player() && !Class->MaxAmmo)) {
				if (Team != NULL && Team->Has_Entered_Map()) {
					Team->Remove(this, -1, false);
				}
			}

			if (Get_Class_Weapon_Data(0)->Weapon != NULL) {
				if (IsALoaner) {
					if (FlightRounds(*this) == 0) {
						if (Team != NULL) {
							Team->Remove(this, -1, false);
						}
						Assign_Target(NULL);
						Assign_Destination(NULL);
						mission = MISSION_RETREAT;
					} else {
						if (Team == NULL) {
							mission = MISSION_HUNT;
						}
					}
				} else if ((FlightRounds(*this) != 0 && TarCom != NULL && Get_Mission() == MISSION_ATTACK) || MissionQueue == MISSION_ATTACK) {
					mission = MISSION_ATTACK;
				} else if (In_Air()) {
					if (NavCom == NULL || CurrentMission != MISSION_ENTER) {
						if (Class->Dock.Count() > 0 && (IsInPlayfield || Team == NULL)) {
							BuildingClass * building = TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Class->Dock, 0, 0);
							Assign_Destination(NULL);
							if (building != NULL && Transmit_Message(RADIO_HELLO, building) == RADIO_ROGER) {
								Assign_Destination(building);
								mission = MISSION_ENTER;
							} else if (Class->IsAirportBound) {
								if (CounterAmmo(*this) && !MagazineRounds(*this)) return false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								if (AwaitAirport(*this)) return false;
#endif
								Crash(NULL);
								return(false);
							} else {
								Assign_Destination(Good_LZ());
								mission = MISSION_MOVE;
							}
						}
					}
				}
			} else {
				if (Team != NULL) {
					return(false);
				}
				Assign_Destination(Good_LZ());
				mission = MISSION_MOVE;
			}
		}
	}

	if (FlightRounds(*this) == 0 && Is_Weapon_Equipped() && !HasAnyLink()) {
		BuildingClass * building = TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Class->Dock, 0, 0);
		if (building != NULL) {
			Assign_Destination(building);
			Assign_Target(NULL);
			mission = MISSION_ENTER;
		} else if (Class->IsAirportBound) {
			if (CounterAmmo(*this)) return false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (AwaitAirport(*this)) return false;
#endif
			Crash(NULL);
			return(false);
		}
	}
	if (HasAnyLink()) {
		mission = MISSION_ENTER;
	}

	QueueMission(mission, false);
	if (Ready_To_Next_Mission()) {
		Commence();
	}

	return(result);
}

// FUNCTION: GAMEMD 0x00417BD0
bool AircraftClass::Active_Click_With(ActionType action, ObjectClass * object, bool is_waypoint)
{
	action = What_Action(object, is_waypoint);

	switch (action) {
		case ACTION_TOTE:
			return(Player_Assign_Mission(MISSION_MOVE, NULL, object));

		case ACTION_NOMOVE:
			return(false);

		case ACTION_ENTER:
			return(Player_Assign_Mission(MISSION_ENTER, NULL, object));

		case ACTION_SELF:
			return(Player_Assign_Mission(MISSION_UNLOAD, NULL, NULL));

		default:
			break;
	}

	return(BASECLASS::Active_Click_With(action, object, is_waypoint));
}

// FUNCTION: GAMEMD 0x00417C80
bool AircraftClass::Active_Click_With(ActionType action, Cell const & cell, Cell const & cell2, bool is_waypoint)
{
	return(BASECLASS::Active_Click_With(action, cell, cell2, is_waypoint));
}

// FUNCTION: GAMEMD 0x00417CA0
bool AircraftClass::Player_Assign_Mission(MissionType mission, AbstractClass * target, AbstractClass * destination, AbstractClass * nearby)
{
	return(BASECLASS::Player_Assign_Mission(mission, target, destination, nearby));
}

// FUNCTION: GAMEMD 0x00417CC0
ActionType AircraftClass::What_Action(ObjectClass const * target, bool disallow_force) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (House==PlayerPtr && target && !disallow_force && !Keyboard->Down(Options.KeyForceAttack1) &&
		!Keyboard->Down(Options.KeyForceAttack2) && !Keyboard->Down(Options.KeySelect1) && !Keyboard->Down(Options.KeySelect2)) {
		if (target==this && Cargo.How_Many() && GameExtensions::Counters::Slots::Carrier(*this)) return ACTION_SELF;
		if (GameExtensions::Units::Deck::CanEnter(*this,target)) return ACTION_ENTER;
		if (GameExtensions::Counters::Slots::CanBoard(*this,target)) return ACTION_ENTER;
	}
#endif
	ActionType action = BASECLASS::What_Action(target, disallow_force);

	if (action == ACTION_TOGGLE_SELECT) {
		return(action);
	}

	if (action == ACTION_GUARD_AREA && Class->IsAirportBound) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* cfg=GameExtensions::Units::Traits(Class->Name());
		if (!cfg || !(cfg->flags&(YR_ORBIT_ATTACK|YR_ORBIT_INTERCEPT)))
#endif
			action = ACTION_NONE;
	}

	if (Class->IsCarryall && House->Is_Player_Control()) {
		if (action == ACTION_SELECT || action == ACTION_NONE) {
			if (House->Is_Ally(target)) {
				if (!target->Is_Techno() || target->Owner_HouseClass()->Is_Ally(this)) {
					if (!Cargo.Is_Something_Attached() && target->RTTI == RTTI_UNIT) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (Can_Lift(*Class, *static_cast<UnitClass const *>(target))) action = ACTION_TOTE;
#else
						action = ACTION_TOTE;
#endif
					}
				}
			}
		}
	}

	if (action == ACTION_NONE) {
		action = What_Action(target->Center_Coord().As_Cell(), false, disallow_force);
	}

	if (action == ACTION_SELF) {
		if (!Cargo.How_Many()) {
			action = ACTION_NONE;
		}
	} else if (action == ACTION_ATTACK && Get_Class_Weapon_Data(0)->Weapon == NULL) {
		action = ACTION_NONE;
	}

	if (House->Is_Player_Control() && action == ACTION_SELECT && target->RTTI == RTTI_BUILDING) {
		BuildingClass * building = (BuildingClass *)target;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->Dock.Is_In_List(building->Class)) {
#else
		if (building->Class->IsCanUnitRepair) {
#endif
			if (Class->Dock.Is_In_List(building->Class) && building->HasFreeLink(this) && !building->Cargo.Is_Something_Attached() && ((AircraftClass *)this)->Transmit_Message(RADIO_CAN_LOAD, building) == RADIO_ROGER) {
				action = ACTION_ENTER;
			} else {
				action = ACTION_NO_ENTER;
			}
		}
	}

	if (Class->IsCarryall && action == ACTION_TOTE) {
		Cell cell = target->PositionCell;
		if (cell != CELL_NONE) {
			BuildingClass * building = (BuildingClass *)Map[cell].Cell_Building();
			if (building != NULL && building->Class->IsWeaponsFactory) {
				action = ACTION_NONE;
			}
		}
	} else if (action == ACTION_NOMOVE) {
		if (target->IsDisguised() && target->GetDisguiseHouse(true) == NULL && target->GetDisguise(true)->Fetch_RTTI() == RTTI_OVERLAYTYPE) {
			action = ACTION_MOVE;
		}
	} else if (action == ACTION_ATTACK) {
		if (target->Class_Of()->IsImmune) {
			action = ACTION_NOMOVE;
		}
	}

	return(action);
}

// FUNCTION: GAMEMD 0x00417F80
ActionType AircraftClass::What_Action(Cell const & cell, bool check_fog, bool disallow_force) const
{
	if (!House->Is_Player_Control()) {
		return(ACTION_NONE);
	}

	ActionType action = BASECLASS::What_Action(cell, check_fog, disallow_force);

	if (action == ACTION_ATTACK && Get_Class_Weapon_Data(0)->Weapon == NULL) {
		action = ACTION_NONE;
	}

	return(action);
}

// FUNCTION: GAMEMD 0x00417FD0
Dir256 AircraftClass::Pose_Dir(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Dir256(GameExtensions::RuleViews::AircraftPose(*this,nullptr,true,Rule->PoseDir));
#else
	return(Rule->PoseDir);
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool GameExtensions::Modules::CurleyShuffle(const AircraftClass& aircraft) noexcept
{
	const bool native=Rule->IsCurleyShuffle;
	return Interested(YR_PARAM_CURLEY_SHUFFLE)
		? Parameter(aircraft,YR_PARAM_CURLEY_SHUFFLE,native,0,1)!=0 : native;
}
#endif

// FUNCTION: GAMEMD 0x00417FE0
int AircraftClass::Do_MISSION_ATTACK(void)
{
	const auto shuffle = [this]() {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		return GameExtensions::Modules::CurleyShuffle(*this);
#else
		return Rule->IsCurleyShuffle;
#endif
	};
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsALoaner && (DirectionalStart.X || DirectionalStart.Y)) {
		using namespace GameExtensions::FlightPath;
		const Cell exit(DirectionalExit.X,DirectionalExit.Y);
		auto finish=[&]() {
			DirectionalStart=CELL_NONE;
			DirectionalRounds=0;
			Assign_Target(nullptr);
			Set_Heading_Exit(*this);
			QueueMission(MISSION_RETREAT,false);
			return 1;
		};
		if (!TarCom || !Is_Target_Cell(TarCom) || !FlightRounds(*this) || !Map.In_Radar(TarCom->Center_Coord().As_Cell())) return finish();
		if (!NavCom && !Set_Heading_Exit(*this)) return finish();
		const int which=What_Weapon_Should_I_Use(TarCom);
		if (which<0 || !Is_Valid_Weapon_Index(which)) return finish();
		const auto* data=Get_Class_Weapon_Data(which);
		if (!data || !data->Weapon || !data->Weapon->Bullet) return finish();
		const auto* weapon=data->Weapon;
		const bool strafe=GameExtensions::Battle::OrderRule(YR_B_POLICY_STRAFE,*this,
			weapon->Bullet->ROT<=1 && !weapon->Bullet->IsInvisible,TarCom,weapon)!=0;
		const auto error=Can_Fire(TarCom,which,true);
		if (error!=FIRE_OK && !(error==FIRE_FACING && (weapon->OmniFire || (strafe && DirectionalRounds)))) {
			if (error==FIRE_REARM || error==FIRE_FACING || error==FIRE_RANGE) return 1;
			return finish();
		}
		const int burst=(std::max)(1,int(weapon->Burst));
		const int delay=(std::max)(1,int(weapon->ROF));
		const Cell previous=TarCom->Center_Coord().As_Cell();
		// One native burst per due round. A shot can remove the target or shooter.
		GameExtensions::Battle::AirRun run;
		const bool custom=strafe && run.Prepare(*this,which,YR_B_RUN_DIRECTIONAL)==1;
		bool fired=false;
		for (int i=0;i<burst && TarCom;++i) {
			if (custom ? run.Fire(*this) : Fire_At(TarCom,which)!=nullptr) fired=true;
			if (custom) { if (!fired) break; }
			else if (!IsActive || IsInLimbo || Strength<=0) return 1;
		}
		if (custom && !run.Finish(fired)) return 1;
		if (!fired) return 1;
		++DirectionalRounds;
		const bool last=custom ? run.event.data.run.ordinal==run.event.data.run.total : DirectionalRounds%(strafe ? 5 : 1)==0;
		if (last && (!custom || !(run.event.data.run.flags&YR_B_RUN_SPEND)) &&
			!CounterAmmo(*this) && Ammo>0) --Ammo;
		if (!FlightRounds(*this)) return finish();
		const auto here=PositionCoord.As_Cell();
		GameExtensions::FlightPath::Point next{};
		if (!GameExtensions::FlightPath::Next({DirectionalStart.X,DirectionalStart.Y},{exit.X,exit.Y},
			{here.X,here.Y},{previous.X,previous.Y},1,next) || !Map.In_Radar(Cell(next.x,next.y))) return finish();
		Assign_Target(&Map[Cell(next.x,next.y)]);
		return custom && last && run.delay>=0 ? run.delay : delay;
	}
	if (Status==0 && TarCom && TarCom->Is_Techno() && !Class->IsCarryall && !Team && !Airstrike &&
		!IsALoaner && !SpawnOwner && !IsKamikaze && !DockNowHeadingTo && !HasAnyLink() &&
		FlightRounds(*this)!=0 && MissionQueue==MISSION_NONE) {
		const auto* cfg=GameExtensions::Units::Traits(Class->Name());
		if (cfg && (cfg->flags&YR_ORBIT_INTERCEPT) && TarCom->Is_Foot() &&
			AirGuard::Weapon(*this,static_cast<TechnoClass*>(TarCom))>=0) {
			const Cell base=(OrbitLast.X || OrbitLast.Y) ? Cell(OrbitLast.X,OrbitLast.Y) : PositionCoord.As_Cell();
			if (Map.In_Radar(base)) {
				Intercept={};
				Intercept.manual=true;
				OrbitLast=base;
				Assign_Destination(&Map[base],true);
				QueueMission(MISSION_MOVE,false);
				return 1;
			}
		}
		if (cfg && (cfg->flags&YR_ORBIT_ATTACK) && !(cfg->flags&YR_ORBIT_INTERCEPT)) {
			Assign_Destination(TarCom,true);
			QueueMission(MISSION_MOVE,false);
			return 1;
		}
	}
#endif
	enum {
		VALIDATE_AZ,
		PICK_ATTACK_LOCATION,
		TAKE_OFF,
		FLY_TO_POSITION,
		FIRE_AT_TARGET,
		FIRE_AT_TARGET2,
		STRAFE_SHOT2,
		STRAFE_SHOT3,
		STRAFE_SHOT4,
		STRAFE_LAST_SHOT,
		RETURN_TO_BASE
	};

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	int burst;
#else
	// Every native firing point, including the second pass and all five
	// strafing shots, emits one burst. A shot can remove either participant.
	auto fireBurst = [this](bool checkShot=false) {
		auto* target = TarCom;
		if (!target) return false;
		const int which = What_Weapon_Should_I_Use(target);
		if (unsigned(which) >= TechnoTypeClass::MAX_WEAPONS || !Is_Valid_Weapon_Index(which)) return false;
		const auto* data = Get_Class_Weapon_Data(which);
		if (!data || !data->Weapon) return false;
		const int count = data->Weapon->Burst;
		const auto* gun=data->Weapon;
		const bool projectile=checkShot && gun->Bullet && !gun->Spawner && !gun->DiskLaser &&
			!(Cargo.Is_Something_Attached() && GameExtensions::WeaponPolicy::KickOutPassengers(gun));
		bool fired=!checkShot;
		const YR::Common::Combat::Engine::Identity shooter(this);
		for (int i = 0; i < count && TarCom == target; ++i) {
			// Same-frame launches can retire the bullet before Fire_At returns.
			std::optional<GameExtensions::Obs::ShotAttempt> attempt;
			if (checkShot) attempt.emplace(*this);
			const bool launched=Fire_At(target, which)!=nullptr;
			if (!shooter.Matches(this) || !IsActive || IsInLimbo || Strength <= 0) return false;
			if (attempt && (attempt->Finish(*this,launched) || !projectile)) fired=true;
		}
		return fired;
	};
	// The DLL advances its saved ordinal only on a confirmed shot. Reuse
	// the native second-shot state for any further passes.
	auto runStep=[&](int kind) -> int {
		using namespace GameExtensions::Battle;
		if (!Enabled(YR_B_AIR_RUN) || !TarCom) return -1;
		const int slot=What_Weapon_Should_I_Use(TarCom);
		AirRun run;
		if (run.Prepare(*this,slot,kind)!=1) return -1;
		const auto& step=run.event.data.run;
		// Fire only the native burst for this point. No scan over future passes.
		for (int i=0;i<(std::max)(1,step.burst);++i) if (!run.Fire(*this)) break;
		if (!run.Finish(false)) return 1;
		if (!run.launched || !TarCom || !FlightRounds(*this)) {
			Status=RETURN_TO_BASE;
			IsLockedStraight=false;
			return 1;
		}
		if (GameExtensions::Modules::Movement(*Class,YR_MOVE_ATTACK_SCATTER,1))
			Map[TarCom->Center_Coord()].Incoming(PositionCoord,true);
		if (step.ordinal==step.total) {
			Status=FLY_TO_POSITION;
			if (run.delay>=0) return run.delay;
			return int((int64_t(step.range)+4*CELL_LEPTON_W)/(std::max)(1,int(Class->MaxSpeed)));
		}
		Status=STRAFE_SHOT2;
		IsLockedStraight=true;
		if (kind!=YR_B_RUN_FIRST) Assign_Destination(TarCom,true);
		return (std::max)(1,int(step.rof));
	};
#endif

	switch (Status) {
		case VALIDATE_AZ:
			IsLockedStraight = false;
			if (TarCom == NULL) {
				Status = RETURN_TO_BASE;
			} else {
				Status = PICK_ATTACK_LOCATION;
			}
			return(1);

		case PICK_ATTACK_LOCATION:
			IsLockedStraight = false;
			if (IsToSpendAmmo) {
				IsToSpendAmmo = false;
				SpendRound(*this);
			}

			if (TarCom == NULL || FlightRounds(*this) == 0) {
				Status = RETURN_TO_BASE;
			} else {
				Assign_Destination(Good_Fire_Location(TarCom), true);
				if (NavCom != NULL) {
					Status = FLY_TO_POSITION;
				} else {
					Status = RETURN_TO_BASE;
				}
			}
			break;

		case FLY_TO_POSITION:
			if (IsToSpendAmmo) {
				IsToSpendAmmo = false;
				SpendRound(*this);
			}
			IsLockedStraight = false;

			if (TarCom != NULL && FlightRounds(*this)) {
				if (Is_Strafe()) {
					if (Planar_Distance(TarCom) < Get_Class_Weapon_Data(0)->Weapon->Range) {
						Status = FIRE_AT_TARGET;
						return(1);
					}
					Assign_Destination(TarCom, true);
				} else {
					if (Is_Fighter() || !Locomotion->Is_Moving_Now()) {
						Status = FIRE_AT_TARGET;
						return(1);
					}
				}

				if (NavCom == NULL) {
					Status = PICK_ATTACK_LOCATION;
					return(1);
				}

				int distance = Planar_Distance(NavCom);
				if (distance < 2 * CELL_LEPTON_W) {
					SecondaryFacing.Set_Desired(GetTargetDirection(TarCom));
					if (distance < 0x0010) {
						Status = FIRE_AT_TARGET;
						Assign_Destination(NULL, true);
					}
				} else {
					SecondaryFacing.Set_Desired(DirType().Direction(Fire_Coord(0, Coord(0, 0, 0)), NavCom->Center_Coord()));
					return(1);
				}
			} else {
				Status = RETURN_TO_BASE;
			}
			return(1);

		case FIRE_AT_TARGET:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!TarCom && GameExtensions::Battle::Rescan(*this,YR_B_SCAN_ATTACK_LOST)>0) return 1;
#endif
			if (TarCom == NULL || FlightRounds(*this) == 0) {
				Status = RETURN_TO_BASE;
				return(1);
			}

			if (!Is_Strafe()) {
				PrimaryFacing.Set_Desired(GetTargetDirection(TarCom));
				SecondaryFacing.Set_Desired(GetTargetDirection(TarCom));
			}

			switch (Can_Fire(TarCom, What_Weapon_Should_I_Use(TarCom), true)) {
				case FIRE_CLOAKED:
					Do_Uncloak(false);
					break;

				case FIRE_REARM:
					break;

				case FIRE_FACING:
					if (!FlightRounds(*this)) {
						Status = RETURN_TO_BASE;
					} else {
						if (IsCloseEnoughToAttack(TarCom) && !Is_Strafe()) {
							if (Is_Fighter()) {
								Status = FIRE_AT_TARGET;
							} else {
								Status = shuffle() ? PICK_ATTACK_LOCATION : FIRE_AT_TARGET;
							}
						} else {
							Status = PICK_ATTACK_LOCATION;
						}
						if (Is_Strafe()) {
							return(45);
						}
					}
					break;

				case FIRE_OK:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (GameExtensions::Battle::Enabled(YR_B_AIR_RUN) && Is_Strafe()) {
						const int delay=runStep(YR_B_RUN_FIRST);
						if (delay>=0) return delay;
					}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					{
						// Arm ammo spending only after an accepted counter-backed shot.
						const bool checkShot=GameExtensions::Counters::Active(YR_CT_SHOT);
						if (!checkShot) IsToSpendAmmo=true;
						if (!fireBurst(checkShot)) return 1;
						if (checkShot) IsToSpendAmmo=true;
					}
#else
					IsToSpendAmmo = true;
					for (burst = 0; burst < Get_Class_Weapon_Data(What_Weapon_Should_I_Use(TarCom))->Weapon->Burst; burst++) {
						Fire_At(TarCom, What_Weapon_Should_I_Use(TarCom));
					}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (TarCom && GameExtensions::Modules::Movement(*Class, YR_MOVE_ATTACK_SCATTER, 1)) Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#else
					Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#endif
					if (Is_Strafe()) {
						Status = STRAFE_SHOT2;
						IsLockedStraight = true;
						return(Get_Class_Weapon_Data(0)->Weapon->ROF);
					}
					if (Is_Fighter()) {
						Status = (FlightRounds(*this) <= 0) ? RETURN_TO_BASE : PICK_ATTACK_LOCATION;
						IsLockedStraight = true;
						return(Get_Class_Weapon_Data(0)->Weapon->ROF);
					}
					Status = FIRE_AT_TARGET2;
					break;

				default:
					if (!FlightRounds(*this)) {
						Status = RETURN_TO_BASE;
					} else {
						if (!Is_Strafe()) {
							Status = FIRE_AT_TARGET2;
						}
					}
					break;
			}
			return(1);

		case FIRE_AT_TARGET2:
			if (TarCom == NULL) {
				Status = RETURN_TO_BASE;
				return(1);
			}

			PrimaryFacing.Set_Desired(GetTargetDirection(TarCom));
			SecondaryFacing.Set_Desired(GetTargetDirection(TarCom));

			switch (Can_Fire(TarCom, What_Weapon_Should_I_Use(TarCom), true)) {
				case FIRE_CLOAKED:
					Do_Uncloak(false);
					break;

				case FIRE_REARM:
					break;

				case FIRE_FACING:
					if (!FlightRounds(*this)) {
						Status = RETURN_TO_BASE;
					} else {
						if (IsCloseEnoughToAttack(TarCom) && !Is_Strafe()) {
							Status = shuffle() ? PICK_ATTACK_LOCATION : FIRE_AT_TARGET;
						} else {
							Status = PICK_ATTACK_LOCATION;
						}
						if (Is_Strafe()) {
							return(45);
						}
					}
					break;

				case FIRE_OK:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!fireBurst()) return 1;
					if (TarCom && GameExtensions::Modules::Movement(*Class, YR_MOVE_ATTACK_SCATTER, 1)) Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#else
					Fire_At(TarCom, What_Weapon_Should_I_Use(TarCom));
					Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#endif
					if (FlightRounds(*this)) {
						Status = shuffle() ? PICK_ATTACK_LOCATION : FIRE_AT_TARGET;
					} else {
						Status = RETURN_TO_BASE;
					}
					break;

				default:
					if (!FlightRounds(*this)) {
						Status = RETURN_TO_BASE;
					} else {
						if (!IsCloseEnoughToAttack(TarCom)) {
							Status = PICK_ATTACK_LOCATION;
						} else {
							Status = shuffle() ? PICK_ATTACK_LOCATION : FIRE_AT_TARGET;
						}
					}
					break;
			}
			break;

		case STRAFE_SHOT2:
			if (TarCom == NULL) {
				Status = RETURN_TO_BASE;
				return(1);
			}

			switch (Can_Fire(TarCom, What_Weapon_Should_I_Use(TarCom), true)) {
				case FIRE_OK:
				case FIRE_FACING:
				case FIRE_CLOAKED:
					break;

				case FIRE_RANGE:
					Assign_Destination(TarCom, true);
					break;

				default:
					if (!FlightRounds(*this)) {
						Status = RETURN_TO_BASE;
						IsLockedStraight = false;
					}
					return(1);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (const int delay=runStep(YR_B_RUN_NEXT); delay>=0) return delay;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!fireBurst()) return 1;
			if (TarCom && GameExtensions::Modules::Movement(*Class, YR_MOVE_ATTACK_SCATTER, 1)) Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#else
			Fire_At(TarCom, What_Weapon_Should_I_Use(TarCom));
			Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#endif
			Assign_Destination(TarCom, true);
			Status = STRAFE_SHOT3;
			return(Get_Class_Weapon_Data(0)->Weapon->ROF);

		case STRAFE_SHOT3:
			if (TarCom == NULL) {
				Status = RETURN_TO_BASE;
				return(1);
			}

			switch (Can_Fire(TarCom, What_Weapon_Should_I_Use(TarCom), true)) {
				case FIRE_OK:
				case FIRE_FACING:
				case FIRE_CLOAKED:
					break;

				case FIRE_RANGE:
					Assign_Destination(TarCom, true);
					break;

				default:
					if (!FlightRounds(*this)) {
						Status = RETURN_TO_BASE;
						IsLockedStraight = false;
					}
					return(1);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (const int delay=runStep(YR_B_RUN_NEXT); delay>=0) return delay;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!fireBurst()) return 1;
			if (TarCom && GameExtensions::Modules::Movement(*Class, YR_MOVE_ATTACK_SCATTER, 1)) Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#else
			Fire_At(TarCom, What_Weapon_Should_I_Use(TarCom));
			Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#endif
			Assign_Destination(TarCom, true);
			Status = STRAFE_SHOT4;
			return(Get_Class_Weapon_Data(0)->Weapon->ROF);

		case STRAFE_SHOT4:
			if (TarCom == NULL) {
				Status = RETURN_TO_BASE;
				return(1);
			}

			switch (Can_Fire(TarCom, What_Weapon_Should_I_Use(TarCom), true)) {
				case FIRE_OK:
				case FIRE_FACING:
				case FIRE_CLOAKED:
					break;

				case FIRE_RANGE:
					Assign_Destination(TarCom, true);
					break;

				default:
					if (!FlightRounds(*this)) {
						Status = RETURN_TO_BASE;
						IsLockedStraight = false;
					}
					return(1);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (const int delay=runStep(YR_B_RUN_NEXT); delay>=0) return delay;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!fireBurst()) return 1;
			if (TarCom && GameExtensions::Modules::Movement(*Class, YR_MOVE_ATTACK_SCATTER, 1)) Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#else
			Fire_At(TarCom, What_Weapon_Should_I_Use(TarCom));
			Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#endif
			Assign_Destination(TarCom, true);
			Status = STRAFE_LAST_SHOT;
			return(Get_Class_Weapon_Data(0)->Weapon->ROF);

		case STRAFE_LAST_SHOT:
			if (TarCom == NULL) {
				Status = RETURN_TO_BASE;
				return(1);
			}

			switch (Can_Fire(TarCom, What_Weapon_Should_I_Use(TarCom), true)) {
				case FIRE_OK:
				case FIRE_FACING:
				case FIRE_RANGE:
				case FIRE_CLOAKED:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (const int delay=runStep(YR_B_RUN_NEXT); delay>=0) return delay;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!fireBurst()) return 1;
					if (TarCom && GameExtensions::Modules::Movement(*Class, YR_MOVE_ATTACK_SCATTER, 1)) Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#else
					Fire_At(TarCom, What_Weapon_Should_I_Use(TarCom));
					Map[TarCom->Center_Coord()].Incoming(PositionCoord, true);
#endif
					Status = FLY_TO_POSITION;
					return((Get_Class_Weapon_Data(0)->Weapon->Range + 4 * CELL_LEPTON_W) / Class->MaxSpeed);

				default:
					if (!FlightRounds(*this)) {
						Status = RETURN_TO_BASE;
						IsLockedStraight = false;
					}
					break;
			}
			return(1);

		case RETURN_TO_BASE:
			IsLockedStraight = false;
			if (IsToSpendAmmo) {
				IsToSpendAmmo = false;
				if (FlightRounds(*this) > 0) {
					SpendRound(*this);
				}
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if ((OrbitLast.X || OrbitLast.Y) && !Team && !Airstrike && !IsALoaner && !SpawnOwner &&
				!IsKamikaze && MissionQueue==MISSION_NONE && !HasAnyLink() && !DockNowHeadingTo &&
				Map.In_Radar(Cell(OrbitLast.X,OrbitLast.Y))) {
				const auto* cfg=GameExtensions::Units::Traits(Class->Name());
				if (cfg && (cfg->flags&YR_ORBIT_HOLD) && !(cfg->flags&YR_ORBIT_ATTACK)) {
					Assign_Target(nullptr);
					Assign_Destination(&Map[Cell(OrbitLast.X,OrbitLast.Y)],true);
					QueueMission(MISSION_MOVE,false);
					return 1;
				}
			}
#endif
			if (!FlightRounds(*this)) {
				if (IsALoaner || House->Is_Human_Player()) {
					Assign_Target(NULL);
				}
			} else if (TarCom != NULL) {
				Status = PICK_ATTACK_LOCATION;
				return(1);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if ((!TarCom || !FlightRounds(*this)) && MissionQueue==MISSION_NONE && GameExtensions::Units::Deck::Return(*this)) return 1;
			if (!TarCom && FlightRounds(*this) && !Airstrike && !IsALoaner && !SpawnOwner &&
				MissionQueue==MISSION_NONE && GameExtensions::FlightPath::For(Class).extended) {
				if (MegaMissionIsAttackMove() && MegaDestination) {
					Assign_Destination(MegaDestination,false);
					QueueMission(MISSION_MOVE,false);
					return 1;
				}
				if (!Team && ArchiveTarget) {
					Assign_Destination(ArchiveTarget,true);
					QueueMission(MISSION_GUARD_AREA,false);
					return 1;
				}
			}
			if (SpawnOwner && !IsKamikaze && !Class->MissileSpawn) {
				Assign_Destination(SpawnOwner,true);
				QueueMission(MISSION_MOVE,false);
				return 1;
			}
#endif
			{
				IsLockedStraight = false;
				int edge = House->FUN_0050DA80();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Cell cell = GameExtensions::Battle::AirEdgeCell(Class, *House, true, edge, this, CELL_NONE);
#else
				Cell cell = Map.Calculated_Cell((SourceType)edge, CELL_NONE, CELL_NONE, SPEED_WINGED, true, MZONE_NORMAL);
#endif
				Assign_Destination(&Map[cell], true);
			}
			IsReturningFromAttackRun = false;
			if (Airstrike != NULL && FlightRounds(*this) > 0) {
				QueueMission(MISSION_RETREAT, false);
			} else {
				Enter_Idle_Mode(false, true);
			}
			IsReturningFromAttackRun = true;
			return(1);

		default:
			break;
	}

	return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
}


// FUNCTION: GAMEMD 0x00418E20
AbstractClass * AircraftClass::New_LZ(AbstractClass * oldlz) const
{
	if (oldlz != NULL && (Team == NULL || !Team->Is_Leaving_Map()) && (!Is_LZ_Clear(oldlz) || !Cell_Seems_Ok(oldlz->Destination_Coord(NULL).As_Cell(), false))) {
		Coord coord = oldlz->Center_Coord();

		if (ScenarioInit) {
			return(oldlz);
		}

		for (int radius = 0; radius < Rule->LZScanRadius / CELL_LEPTON_W; radius++) {
			FacingType modifier = Random_Pick(FACING_N, FACING_NW);
			Cell lastcell(0, 0);

			for (FacingType facing = FACING_N; facing < FACING_COUNT; facing++) {
				Cell newcell = Move_Cell(Cell(coord), DirType(Facing_Dir(FacingType(facing + modifier))).As_Int() & -(DIR_STEP_8 << 8), radius);
				if (Map.In_Local_Radar(newcell)) {
					AbstractClass * newtarget = &Map[newcell];

					if (newcell != lastcell && Is_LZ_Clear(newtarget) && Cell_Seems_Ok(newcell, false)) {
						return(newtarget);
					}
					lastcell = newcell;
				}
			}
		}
	}
	return(oldlz);
}

// FUNCTION: GAMEMD 0x004190B0
RadioMessageType AircraftClass::Receive_Message(RadioClass * from, RadioMessageType message, RadioMessageParam & param)
{
	AbstractClass * target;

	switch (CurrentMission) {
		case MISSION_RETREAT:
		case MISSION_PARADROP_APPROACH:
		case MISSION_PARADROP_OVERFLY:
		case MISSION_SPYPLANE_APPROACH:
		case MISSION_SPYPLANE_OVERFLY:
			if (Airstrike == NULL) {
				return(RADIO_STATIC);
			}
			goto proceed;
		case 5:
		case 6:
		case 7:
		case 8:
		case 9:
		case 10:
		case 11:
		case 12:
		case 13:
		case 14:
		case 15:
		case 16:
		case 17:
		case 18:
		case 19:
		case 20:
		case 21:
		case 22:
		case 23:
		case 24:
		case 25:
		case 28:
		case 29:
			goto proceed;
	}
proceed:

	switch (message) {
		case RADIO_RELOAD:
			if (CounterAmmo(*this)) return MagazineRounds(*this,true) ? RADIO_ROGER : RADIO_NEGATIVE;
			if (Ammo >= (Class->MaxAmmo / 2) && TarCom != NULL) {
				return(RADIO_ROGER);
			}
			return(BASECLASS::Receive_Message(from, message, param));

		case RADIO_PREPARED:
			if (TarCom != NULL) {
				return(RADIO_NEGATIVE);
			}
			if (CounterAmmo(*this)) return MagazineRounds(*this,true) ? RADIO_ROGER : RADIO_NEGATIVE;
			return((Ammo != Class->MaxAmmo) ? RADIO_NEGATIVE : RADIO_ROGER);

		case RADIO_ALL_DONE:
			if (CounterAmmo(*this)) return MagazineRounds(*this,true) ? RADIO_ROGER : RADIO_NEGATIVE;
			return((Ammo != Class->MaxAmmo) ? RADIO_NEGATIVE : RADIO_ROGER);

		case RADIO_RUN_AWAY:
			QueueMission(MISSION_MOVE, false);
			Assign_Destination(Good_LZ());
			Transmit_Message(RADIO_OVER_OUT);
			break;

		case RADIO_MOVE_HERE:
			BASECLASS::Receive_Message(from, message, param);
			target = (AbstractClass *)param;
			if (target != NULL && target->Fetch_RTTI() == RTTI_BUILDING) {
				if (Transmit_Message(RADIO_CAN_LOAD, Dynamic_Cast<TechnoClass *>(target)) != RADIO_ROGER) {
					return(RADIO_NEGATIVE);
				}
				QueueMission(MISSION_ENTER, false);
				Assign_Destination(target);
			} else {
				QueueMission(MISSION_MOVE, false);
				Assign_Destination(target);
			}
			Commence();
			return(RADIO_ROGER);

		case RADIO_NEED_TO_MOVE:
			BASECLASS::Receive_Message(from, message, param);
			if (!Locomotion->Is_Moving() || NavCom == NULL) {
				return(RADIO_ROGER);
			}
			if (Class->IsAirportBound && NavCom->Fetch_RTTI() == RTTI_CELL && NavCom == Get_Cell_Ptr()) {
				return(RADIO_ROGER);
			}
			return(RADIO_NEGATIVE);

		case RADIO_IM_IN:
			if (Cargo.How_Many() == Class->Max_Passengers()) {
				Door.Close_Door(Class->DeployTime);
			}
			if (Counts_As_Civ_Evac(from)) {
				Assign_Target(NULL);
				Assign_Destination(NULL);
				QueueMission(MISSION_RETREAT, false);
			}
			return(RADIO_ATTACH);

		case RADIO_DOCKING:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (from && GameExtensions::Counters::HasRoom(*this,from)) {
#else
			if (Class->Max_Passengers() > 0 && Cargo.How_Many() < Class->Max_Passengers()) {
#endif
				BASECLASS::Receive_Message(from, message, param);

				if (!Locomotion->Is_Moving()) {
					Door.Open_Door(Class->DeployTime);

					if (Transmit_Message(RADIO_NEED_TO_MOVE, from) == RADIO_ROGER) {
						param = (RadioMessageParam)this;
						if (Transmit_Message(RADIO_MOVE_HERE, param, from) != RADIO_ROGER) {
							Transmit_Message(RADIO_OVER_OUT, from);
							return(RADIO_ROGER);
						}
						FUN_0065AD30(0)->Unselect();
					}
				}
				return(RADIO_ROGER);
			}
			break;

		case RADIO_CAN_LOAD:
			if (Class->Max_Passengers() == 0 || from == NULL || !House->Is_Ally(from)) {
				return(RADIO_STATIC);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			return GameExtensions::Counters::HasRoom(*this,from) ? RADIO_ROGER : RADIO_NEGATIVE;
#else
			return((Cargo.How_Many() < Class->Max_Passengers()) ? RADIO_ROGER : RADIO_NEGATIVE);
#endif

		case RADIO_UNLOADED:
			if (Class->IsCarryall && Get_Mission() == MISSION_MOVE && IsTethered) {
				if ((Cargo.Is_Something_Attached() && Cargo.Attached_Object() == from) || NavCom == from) {
					return(RADIO_NEGATIVE);
				}
			}
			break;

		default:
			break;
	}

	return(BASECLASS::Receive_Message(from, message, param));
}

// FUNCTION: GAMEMD 0x004195A0
FacingType AircraftClass::Desired_Load_Dir(ObjectClass * object, Cell & moveto) const
{
	static FacingType _toface[FACING_COUNT] = {FACING_S, FACING_SW, FACING_SE, FACING_W, FACING_E, FACING_NW, FACING_NE, FACING_N};

	moveto = CELL_NONE;

	Cell center = Center_Coord().As_Cell();
	for (int face = FACING_N; face < FACING_COUNT; face++) {
		moveto = AdjacentCell[(int)_toface[face] & 7] + center;
		if (Map.In_Radar(moveto) && (object->Center_Coord().As_Cell() == moveto || Map[moveto].Is_Clear_To_Move(SPEED_FOOT, false, false))) {
			return(FACING_N);
		}
	}
	return(FACING_N);
}

// FUNCTION: GAMEMD 0x004196B0
MoveType AircraftClass::Can_Enter_Cell(CellClass const * cell, FacingType, int cell_height, CellClass const *, bool) const
{
	if (Team && Team->Is_Leaving_Map() && !Map.In_Local_Radar(cell)) return(MOVE_OK);

	ObjectClass const * occupier = cell->Cell_Occupier();

	if (occupier == NULL ||
		!occupier->Is_Techno() ||
		((TechnoClass *)occupier)->House->Is_Ally(House) ||
		(((TechnoClass *)occupier)->Cloak != CLOAKED &&
			(ScenarioInit == 0 && (occupier->RTTI != RTTI_BUILDING || !((BuildingClass*)occupier)->Class->IsInvisible)) )
		) {

		if (!cell->Is_Clear_To_Move(SPEED_WINGED, false, false)) return(MOVE_NO);
	}

	if (Session.Type == GAME_NORMAL && IsOwnedByPlayer && !IsALoaner && Map.Is_Shrouded(cell->Center_Coord())) {
		return(MOVE_NO);
	}

	return(MOVE_OK);
}

// FUNCTION: GAMEMD 0x004197C0
AbstractClass * AircraftClass::Good_Fire_Location(AbstractClass * target) const
{
	if (target != NULL) {
		if (((AircraftClass *)this)->Is_Strafe()) {
			return(target);
		}

		int range = Weapon_Range(0);
		Coord tcoord = target->Center_Coord();
		Cell bestcell = CELL_NONE;
		Cell best2cell = CELL_NONE;
		int bestval = -1;
		int best2val = -1;

		Coord altcoord = COORD_NONE;
		if (target->AbstractFlags & 4) {
			AbstractClass * alttarg = ((FootClass *)target)->NavCom;
			if (alttarg != NULL) {
				altcoord = alttarg->Center_Coord();
			}
		}

		for (int r = range-CELL_LEPTON; r > CELL_LEPTON; r -= CELL_LEPTON) {
			for (int face = 0; face < DIR_MAX; face += DIR_STEP_16) {
				Coord newcoord = Move_Coord(tcoord, (Dir256)face, r);
				Cell newcell = newcoord.As_Cell();

				if (Map.In_Local_Radar(newcell) && (Session.Type != GAME_NORMAL || IsALoaner || Map[newcell].IsVisible) && Cell_Seems_Ok(newcell, true)) {
					int dist;
					if (altcoord != COORD_NONE) {
						dist = Point2D(newcoord).Distance_To(Point2D(altcoord));
					} else {
						dist = Point2D(Center_Coord()).Distance_To(Point2D(newcoord));
					}
					if (bestval == -1 || dist < bestval) {
						best2val = bestval;
						best2cell = bestcell;
						bestval = dist;
						bestcell = newcell;
					}
				}
			}
			if (bestval != -1) break;
		}

		if (best2val == -1) {
			best2cell = bestcell;
		}

		if (bestval != -1) {
			if (Percent_Chance(50)) {
				return(&Map[bestcell]);
			} else {
				return(&Map[best2cell]);
			}
		}
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x00419B00
bool AircraftClass::Cell_Seems_Ok(Cell const & cell, bool strict) const
{
	if (!Map.In_Local_Radar(cell)) {
		return(true);
	}

	if (Class->Spawned) {
		TechnoClass * techno = Map[cell].Cell_Techno();
		if (techno != NULL) {
			if (techno->SpawnManager != NULL || techno->Techno_Type_Class()->Spawned) {
				return(true);
			}
		}
	}

	if (Class->IsAirportBound) {
		return(true);
	}

	bool is_toting = (Class->IsCarryall && NavCom != NULL && NavCom->Fetch_RTTI() == RTTI_UNIT);

	AbstractClass * astarget = &Map[cell];
	for (int index = 0; index < Feet.Count(); index++) {
		AircraftClass * air = (AircraftClass *)Feet[index];
		if (air && (!is_toting || NavCom != air) && (strict || air != this) && !air->IsInLimbo && air->IsDown) {
			if (air->PositionCell == cell || air->NavCom == astarget) {
				return(false);
			}
		}
	}
	return(true);
}

// The object as a building, or NULL when it is not one.
// FUNCTION: GAMEMD 0x00419C80
int AircraftClass::Do_MISSION_ENTER(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Units::Deck::Enter(*this,NavCom)) return 1;
	if (GameExtensions::Counters::Slots::Board(*this,NavCom)) return 1;
#endif
	enum {
		INITIAL,
		TAKEOFF,
		ALTITUDE,
		STACK,
		DOWNWIND,
		CROSSWIND,
		TRAVEL,
		LANDING
	};

	if (Get_Height_AGL() == 0 && Class->IsAirportBound && NavCom != NULL && NavCom != Get_Cell_Ptr()->Cell_Building()) {
		DockNowHeadingTo = As_Building(NavCom);
		Transmit_Message(RADIO_OVER_OUT);
		QueueMission(MISSION_MOVE, true);
		return(1);
	}

	if (Get_Height_AGL() > 0 && DockNowHeadingTo != NavCom && NavCom != NULL && NavCom->Fetch_RTTI() == RTTI_BUILDING) {
		DockNowHeadingTo = As_Building(NavCom);
	}

	if (NavCom == NULL && In_Which_Layer() != LAYER_GROUND) {
		if (Transmit_Message(RADIO_DOCKING) != RADIO_ROGER && !Move_To_Object_Nearby()) {
			Enter_Idle_Mode();
			return(1);
		}
	}

	switch (Status) {
		case INITIAL:
			Status = TRAVEL;
			IsCarryallNotLanding = true;
			break;

		case TAKEOFF:
		case ALTITUDE:
		case STACK:
		case DOWNWIND:
		case CROSSWIND:
			IsCarryallNotLanding = true;
			break;

		case TRAVEL:
			if (Class->IsAirportBound && Get_Height_AGL() != 0) {
				Transmit_Message(RADIO_DOCKING);
			}
			if (!HasAnyLink()) {
				if (!Move_To_Object_Nearby()) {
					if (Locomotion->Get_Status() == 1) {
						Status = LANDING;
						IsCarryallNotLanding = true;
					}
					if (MissionQueue == MISSION_NONE) {
						Assign_Destination(NULL);
						Enter_Idle_Mode();
						IsCarryallNotLanding = true;
						break;
					} else {
						IsCarryallNotLanding = true;
					}
				}
				IsCarryallNotLanding = true;
				break;
			} else {
				if (Locomotion->Get_Status() == 1 || (Class->IsAirportBound && Get_Height_AGL() == 0)) {
					Status = LANDING;
					IsCarryallNotLanding = false;
				}
				return(3);
			}
			break;

		case LANDING:
			if (Locomotion->Get_Status() == 1) {
				AbstractClass * target = NavCom;
				if (target != NULL) {
					Coord nav = (target->Fetch_RTTI() == RTTI_BUILDING) ? ((ObjectClass *)target)->Docking_Coord(this) : NavCom->Center_Coord();
					Coord pos = PositionCoord;
					int x = nav.X - pos.X;
					int y = nav.Y - pos.Y;
					x = x > 0 ? min(5, x) : max(-5, x);
					y = y > 0 ? min(5, y) : max(-5, y);
					pos += Coord(x, y, 0);
					PositionCoord = pos;
				}
				IsCarryallNotLanding = true;
			} else {
				IsCarryallNotLanding = true;
				switch (Transmit_Message(RADIO_IM_IN)) {
					case RADIO_ROGER:
						if (Class->IsCarryall && Cargo.Is_Something_Attached()) {
							TechnoClass * contact = FUN_0065AD30(0);
							TechnoClass * cargo = Cargo.Detach_Object();
							Transmit_Message(RADIO_OVER_OUT);
							if (cargo->Transmit_Message(RADIO_HELLO, contact) == RADIO_ROGER) {
								Cargo.Attach((FootClass *)cargo);
								Mark(MARK_UP);
								Drop_Off_Cargo();
								Mark(MARK_DOWN);
							} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								Cargo.Attach(static_cast<FootClass *>(cargo));
#endif
								Assign_Destination(Good_LZ());
							}
							QueueMission(MISSION_MOVE, false);
						} else {
							QueueMission(MISSION_GUARD, false);
						}
						break;

					case RADIO_ATTACH: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Limbo itself releases radio contact.
						if (auto* carrier = FUN_0065AD30(0)) {
							if (YR::Game::PassengerLimbo::Enter(*this)) carrier->Cargo.Attach(this);
						}
#else
						Limbo();
						FUN_0065AD30(0)->Cargo.Attach(this);
#endif
						break;
					}

					default:
						Enter_Idle_Mode();
				}
			}
			break;

		default:
			break;
	}
	return(1);
}



// FUNCTION: GAMEMD 0x0041A160
AbstractClass * AircraftClass::Good_LZ(void) const
{
	Cell bestcell = Cell(0, 0);
	int bestdist = -1;
	int index;

	if (Class->Dock.Count() > 0) {
		int count = House->Buildings.Count();
		for (index = 0; index < count; index++) {
			BuildingClass * building = House->Buildings[index];

			if (building && !building->IsInLimbo) {
				int dist = Distance(building->Center_Coord());
				if (building->Class == Class->Dock[0]) {
					dist /= 4;
				}
				if (bestdist == -1 || dist < bestdist) {
					Cell cell = building->Get_Cell();
					cell = Map.Nearby_Location(cell, SPEED_FOOT, Map.Get_Cell_Zone(&cell), MZONE_NORMAL, false, Point2D(3, 3));
					if (cell != CELL_NONE) {
						bestdist = dist;
						bestcell = cell;
					}
				}
			}
		}
	}

	if (bestdist != -1) {
		if (bestdist < CELL_LEPTON) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Cell origin = Get_Cell();
			Cell cell = Map.Nearby_Location(origin, SPEED_FOOT, Map.Get_Cell_Zone(&origin));
#else
			Cell cell = Map.Nearby_Location(Get_Cell(), SPEED_FOOT, Map.Get_Cell_Zone(&Get_Cell()));
#endif
			return(&Map[cell]);
		}
		return(&Map[bestcell]);
	}

	if (bestdist == -1) {
		for (index = 0; index < Objects.Count(); index++) {
			TechnoClass * techno = Dynamic_Cast<TechnoClass *>(Objects[index]);
			if (techno && !techno->IsInLimbo && techno->House == House && techno != (AircraftClass *)this) {
				int dist = Distance_To(techno);
				if (bestdist == -1 || dist < bestdist) {
					Cell cell = techno->Get_Cell();
					cell = Map.Nearby_Location(cell, SPEED_FOOT, Map.Get_Cell_Zone(&cell));
					if (cell != CELL_NONE) {
						bestdist = dist;
						bestcell = cell;
					}
				}
			}
		}
	}

	if (bestdist != -1) {
		return(&Map[bestcell]);
	}

	return(&Map[(Coord const &)PositionCoord]);
}

// FUNCTION: GAMEMD 0x0041A570
DirType AircraftClass::Fire_Direction(void) const
{
	return(SecondaryFacing.Current());
}

// FUNCTION: GAMEMD 0x0041A590
void AircraftClass::Scatter(Coord const & , bool, bool )
{
	if (!Current_Mission_Control().IsScatter) return;

	Enter_Idle_Mode();
}

bool DAT_00889ECC;
bool DAT_00889ECD;

// FUNCTION: GAMEMD 0x0041A5C0
int AircraftClass::Do_MISSION_GUARD(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Get_Height_AGL()>0 && !Team && !Airstrike && !IsALoaner && !SpawnOwner && !IsKamikaze &&
		!Class->IsCarryall && MissionQueue==MISSION_NONE && !HasAnyLink() && !DockNowHeadingTo && Map.In_Radar(PositionCoord.As_Cell())) {
		const auto* cfg=GameExtensions::Units::Traits(Class->Name());
		if (cfg && (cfg->flags&YR_ORBIT_INTERCEPT)) {
			Assign_Target(nullptr);
			Assign_Destination(&Map[PositionCoord.As_Cell()],true);
			QueueMission(MISSION_MOVE,false);
			return 1;
		}
	}
#endif
	if (Get_Height_AGL() == Class->GetFlightLevel()) {
		if (Team) {
			if (NavCom != NULL) {
				IsCarryallNotLanding = true;
				QueueMission(MISSION_MOVE, false);
			}
			return(Current_Mission_Control().Normal_Delay());
		}

		if (Get_Class_Weapon_Data(0)->Weapon == NULL) {
			Assign_Destination(&Map[(Coord const &)PositionCoord]);
			QueueMission(MISSION_MOVE, false);
			return(1);
		}
		if (Team == NULL) {
			IsCarryallNotLanding = true;
			Enter_Idle_Mode();
		}
		return(1);
	}

	bool rearm;
	if (DAT_00889ECC) {
		rearm = (FlightRounds(*this) == 0 && Is_Weapon_Equipped());
	} else if (DAT_00889ECD) {
		rearm = (Is_Weapon_Equipped() && FlightRounds(*this) < Class->MaxAmmo / 2);
	} else {
		rearm = (Is_Weapon_Equipped() && FlightRounds(*this) < Class->MaxAmmo);
	}

	if (rearm && !HasAnyLink()) {
		BuildingClass * building = TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Class->Dock, 0, 0);
		if (building != NULL) {
			QueueMission(MISSION_ENTER, false);
			Assign_Destination(building);
			Assign_Target(NULL);
			return(1);
		}
	}

	if (FlightRounds(*this) != -1 && FlightRounds(*this) < (Class->MaxAmmo / 2) && HasAnyLink()) {
		if (FUN_0065AD30(0)->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)FUN_0065AD30(0))->Class->IsCanUnitReload) {
			return(1);
		}
	}

	if (TarCom != NULL) {
		QueueMission(MISSION_ATTACK, false);
		return(1);
	}

	if (!Is_Weapon_Equipped()) {
		return(TICKS_PER_SECOND*3);
	}

	if (Get_Height_AGL() == 0 && !HasAnyLink()) {
		return(TICKS_PER_SECOND*3);
	}

	if (!House->Is_Human_Player()) {
		AbstractClass * target = House->Find_Juicy_Target(PositionCoord);

		if (target != NULL) {
			Assign_Target(target);
			QueueMission(MISSION_ATTACK, false);
		}
	}

	if (House->Is_Human_Player() && !In_Air()) {
		return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
	}

	return(BASECLASS::Do_MISSION_GUARD());
}

// FUNCTION: GAMEMD 0x0041A940
int AircraftClass::Do_MISSION_GUARD_AREA(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->IsAirportBound && !HasAnyLink() && !DockNowHeadingTo && !Airstrike && !IsALoaner &&
		!Team && !SpawnOwner && !TarCom && NavCom && NavCom==ArchiveTarget &&
		GameExtensions::FlightPath::For(Class).Hover()) return 1;
	if (NavCom && (NavCom->Is_Techno() || Is_Target_Cell(NavCom)) && !Team && !Airstrike &&
		!IsALoaner && !SpawnOwner && !IsKamikaze && MissionQueue==MISSION_NONE && !HasAnyLink() && !DockNowHeadingTo) {
		const auto* cfg=GameExtensions::Units::Traits(Class->Name());
		if (cfg && (cfg->flags&(YR_ORBIT_ATTACK|YR_ORBIT_INTERCEPT))) {
			Assign_Target(nullptr);
			QueueMission(MISSION_MOVE,false);
			return 1;
		}
	}
#endif
	if (Get_Height_AGL() == Class->GetFlightLevel()) {
		if (Team == NULL) Enter_Idle_Mode();
		return(1);
	}
	if (FlightRounds(*this) == 0 && Is_Weapon_Equipped() && !HasAnyLink()) {
		Enter_Idle_Mode();
	}
	if (TarCom != NULL) {
		QueueMission(MISSION_ATTACK, false);
		return(1);
	}
	return(BASECLASS::Do_MISSION_GUARD_AREA());
}

// FUNCTION: GAMEMD 0x0041A9E0
FireErrorType AircraftClass::Can_Fire(AbstractClass * target, int which, bool check_range) const
{
	FireErrorType fire = BASECLASS::Can_Fire(target, which, check_range);
	if (fire != FIRE_OK) {
		return(fire);
	}

	if (Passenger && !Cargo.Is_Something_Attached()) {
		return(FIRE_AMMO);
	}

	DirType dir = SecondaryFacing.Current();
	if (!((AircraftClass *)this)->Is_Fighter()) {
		dir -= GetTargetDirection(target);
		if (DIR_STEP_32 < dir) {
			return(FIRE_FACING);
		}
	}

	return(FIRE_OK);
}

// FUNCTION: GAMEMD 0x0041AA80
void AircraftClass::Assign_Destination(AbstractClass * dest, bool immediate)
{
	auto remember=[&](AbstractClass* target) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::FlightPath::For(Class).extended) return;
#endif
		Assign_Archive_Target(target);
	};
	if (dest != NULL) {
		if (
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			dest != SpawnOwner && !(Class->MissileSpawn && GameExtensions::Modules::Movement(*Class, YR_MOVE_TRACE_MISSILE, -1)>=0) &&
#endif
			dest->In_Air()) {
			dest = NULL;
		} else {
			if (dest->What_Am_I() == RTTI_BUILDING && (Get_Mission() == MISSION_ENTER || MissionQueue == MISSION_ENTER)) {
				BuildingClass * destination = (BuildingClass *)dest;

				if (!HasAnyLink()) {
					if (!destination->HasFreeLink(this)) {
						remember(dest);

						if (destination->Class->IsHelipad) {
							dest = TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Class->Dock, 0, 0);

							Assign_Destination(NULL);

							MissionType mission = MISSION_MOVE;
							if (dest != NULL && Transmit_Message(RADIO_CAN_LOAD, (TechnoClass *)dest) == RADIO_ROGER) {
								Transmit_Message(RADIO_HELLO, (TechnoClass *)dest);
								mission = MISSION_ENTER;
							} else {
								dest = Good_LZ();
							}
							QueueMission(mission, false);
							if (Ready_To_Next_Mission()) {
								Commence();
							}
						}

						if (destination->Class->IsCanUnitRepair) {
							QueueUpToEnter = destination;
							dest = NULL;
						}
					} else {
						if (Transmit_Message(RADIO_DOCKING, (TechnoClass *)dest) != RADIO_ROGER) {
							Transmit_Message(RADIO_OVER_OUT);
							if (((BuildingClass *)dest)->Class->IsCanUnitRepair || ((BuildingClass *)dest)->Class->IsCanUnitReload) {
								remember(dest);
								dest = NULL;
							}
						}

						if (destination->Class->IsCanUnitRepair || destination->Class->IsCanUnitReload) {
							if (NavCom != NULL) {
								remember(NavCom);
							}
						} else {
							remember(dest);
						}
					}
				} else {
					TechnoClass * building = Dynamic_Cast<TechnoClass *>(dest);
					if (building != NULL) {
						if (!building->HasFreeLink(this)) {
							remember(dest);
						} else if (!building->ContainsLink(this)) {
							if (Transmit_Message(RADIO_DOCKING) == RADIO_ROGER) {
								return;
							}
							Transmit_Message(RADIO_OVER_OUT);
							if (((BuildingClass *)dest)->Class->IsCanUnitRepair || ((BuildingClass *)dest)->Class->IsCanUnitReload) {
								remember(dest);
								dest = NULL;
							}
						}
					}
				}
			}

			CellClass * cellptr = Get_Cell_Ptr();
			if (!cellptr->IsUnderBridge) {
				BuildingClass * occupier = (BuildingClass *)cellptr->Cell_Occupier();

				while (occupier != NULL) {
					if (occupier != (BuildingClass *)this && occupier->Fetch_RTTI() == RTTI_BUILDING) {
						break;
					}
					occupier = (BuildingClass *)occupier->Next;
				}

				if (occupier != NULL && (occupier->Class->IsCanUnitRepair || occupier->Class->IsCanUnitReload)) {
					if (!Locomotion->Is_Powered() && !House->IonSensitivesShouldBeOffline()) {
						Locomotion->Power_On();
					}

					if (FUN_0065AD30(0) == (TechnoClass *)occupier && dest != FUN_0065AD30(0)) {
						Transmit_Message(RADIO_OVER_OUT);
					}
				}
			}
		}
	}

	BASECLASS::Assign_Destination(dest, immediate);
}

// FUNCTION: GAMEMD 0x0041ADC0
LayerType AircraftClass::In_Which_Layer(void) const
{
	return(Locomotion->In_Which_Layer());
}

// FUNCTION: GAMEMD 0x0041ADF0
void AircraftClass::Look(bool incremental, bool dont_map)
{
	Coord coord;
	int sight_range = Class->SightRange;
	if (Get_Height_AGL() == 0) {
		sight_range = 1;
	}

	if (sight_range) {
		coord = PositionCoord;
		Map.RevealArea2(&coord, sight_range, House, incremental, dont_map, false, true, false);
		coord = PositionCoord;
		Map.RevealArea2(&coord, sight_range, House, incremental, dont_map, false, true, true);
	} else {
		if (Scen->Special.IsFogOfWar) {
			sight_range = Rule->AircraftFogReveal;
			coord = PositionCoord;
			Map.RevealArea2(&coord, sight_range, House, false, false, true, Get_Height_AGL() < (Rule->FlightLevel / 2), false);
			coord = PositionCoord;
			Map.RevealArea2(&coord, sight_range, House, false, false, true, Get_Height_AGL() < (Rule->FlightLevel / 2), true);
		}
	}
}

// FUNCTION: GAMEMD 0x0041AF80
void AircraftClass::Write_INI(CCINIClass & ini)
{
	ini.Clear(INI_NAME);

	for (int index = 0; index < Aircraft.Count(); index++) {
		AircraftClass * air = Aircraft[index];
		if (air != NULL && !air->IsInLimbo && air->IsActive) {
			char uname[10];
			char buf[128];

			sprintf(uname, "%d", index);
			sprintf(buf, "%s,%s,%d,%d,%d,%d,%s,%s,%d,%d,%d,%d",
				(char const *)air->House->IniName,
				(char const *)air->Class->IniName,
				(int)(air->HealthRatio * 256),
				air->PositionCell.X,
				air->PositionCell.Y,
				air->PrimaryFacing.Current().As_Dir256(),
				MissionClass::Mission_Name(air->Get_Mission()),
				(air->Tag != NULL) ? (char const *)air->Tag->Class->IniName : "None",
				air->Veterancy.To_Integer(),
				air->Group,
				air->IsTeamRecruitable,
				air->IsAutocreateRecruitable
				);
			ini.Put_String(INI_NAME, uname, buf);
		}
	}
}

// FUNCTION: GAMEMD 0x0041B110
void AircraftClass::Read_INI(CCINIClass & ini)
{
	AircraftClass * air;
	int inhouse;
	AircraftType classid;
	char buf[128];

	ini.Reset();

	int counter = ini.Entry_Count(INI_NAME);

	for (int index = 0; index < counter; index++) {
		char const * entry = ini.Get_Entry(INI_NAME, index);

		ini.Get_String(INI_NAME, entry, NULL, buf, sizeof(buf));

		inhouse = HouseClass::FindIndexByName(strtok(buf, ","));
		if (inhouse != -1) {
			classid = AircraftTypeClass::From_Name(strtok(NULL, ","));

			if (classid != AIRCRAFT_NONE) {
				HouseClass * inhousep = Houses[inhouse];

				air = new AircraftClass(AircraftTypes[classid], inhousep);
				if (air) {
					int strength = atoi(strtok(NULL, ","));

					Cell cell;
					if (NewINIFormat >= 4) {
						unsigned short x = atoi(strtok(NULL, ","));
						unsigned short y = atoi(strtok(NULL, ","));
						cell = Cell(x, y);
					} else {
						int c = atoi(strtok(NULL, ","));
						cell = Cell(c);
					}

					Coord coord = cell.As_Coord();

					Dir256 dir = (Dir256)atoi(strtok(NULL, ","));

					MissionType mission = MissionClass::Mission_From_Name(strtok(NULL, ","));

					TagTypeClass * tp = TagTypeClass::From_Name(strtok(NULL, ","));
					if (tp != NULL) {
						TagClass * tt = Find_Or_Make(tp);
						if (tt != NULL) {
							air->Attach_Tag(tt);
						}
					}

					char * token = strtok(NULL, ",");
					if (token != NULL) {
						air->Veterancy.From_Integer(atoi(token));
					}

					token = strtok(NULL, ",");
					if (token != NULL) {
						air->Group = atoi(token);
					}

					token = strtok(NULL, ",");
					if (token != NULL) {
						air->IsTeamRecruitable = atoi(token) != 0;
					}

					token = strtok(NULL, ",");
					if (token != NULL) {
						air->IsAutocreateRecruitable = atoi(token) != 0;
					}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const auto* previousAircraft = placingAircraft;
					placingAircraft = air;
					const bool placed = air->Unlimbo(coord, dir);
					placingAircraft = previousAircraft;
					if (placed) {
#else
					if (air->Unlimbo(coord, dir)) {
#endif
						air->Strength = (int)((double)(float)strength * air->Class->MaxStrength / 256.0);
						if (air->Strength > air->Class->MaxStrength - 3) air->Strength = air->Class->MaxStrength;
						if (air->Strength == 0) air->Strength = 1;
						air->EstimatedHealth = air->Strength;
						air->QueueMission(mission, false);
						air->Commence();
					} else {
						delete air;
					}
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x0041B430
HRESULT STDMETHODCALLTYPE AircraftClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const HRESULT result = NativeSave::LoadTechnoImage(*this, stream, RTTI_AIRCRAFTTYPE);
	if (FAILED(result)) return result;
	if (!Intercept.Valid()) return STG_E_INVALIDHEADER;
	const HRESULT dock = NativeSave::RequestReference(YR_RAW_LINK(DockNowHeadingTo), RTTI_BUILDING);
	return FAILED(dock) ? dock : NativeSave::RegisterLoadedTechno(*this);
#else
	TargetTracker.Remove_Index(Fetch_ID());
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		ILocomotion * locomotion = Locomotion;

		new (this) AircraftClass(NoInitClass());

		Locomotion = locomotion;
		locomotion->Release();

		TargetTracker.Add_Index(Fetch_ID(), this);

		Swizzle_Pointer(&Class);
		Swizzle_Pointer(&YR_RAW_LINK(DockNowHeadingTo));

		result = S_OK;
	}
	return(result);
#endif
}

// FUNCTION: GAMEMD 0x0041B5C0
HRESULT STDMETHODCALLTYPE AircraftClass::Save(IStream * stream, int cleardirty)
{
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x0041B5E0
bool AircraftClass::Ready_To_Next_Mission(void) const
{
	if (CurrentMission != MISSION_STICKY && CurrentMission != MISSION_RESCUE && (!IsLockedStraight || CurrentMission == MISSION_SPYPLANE_APPROACH)) {
		if (IsCarryallNotLanding) {
			return(true);
		}
		return(false);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0041B610
void AircraftClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(Passenger);
	crc(unknown_bool_6D0);
	crc(unknown_bool_6D1);
	crc((int)NumParadropsLeft);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Intercept.Sampled || Intercept.manual || Intercept.InPass()) {
		crc(int(Intercept.Phase)); crc(int(Intercept.Sampled)); crc(int(Intercept.manual)); crc(Intercept.LegFrames);
		auto point=[&](GameExtensions::Intercept::Point p) { crc(p.X); crc(p.Y); crc(p.Z); };
		point(Intercept.Previous);
		if (Intercept.InPass()) {
			point(Intercept.LegStart); point(Intercept.Exit); point(Intercept.TurnOut); point(Intercept.TurnIn);
		}
	}
	if (OrbitLast.X || OrbitLast.Y) { crc(int(OrbitLast.X)); crc(int(OrbitLast.Y)); crc(int(OrbitReturnPending)); }
	if (DirectionalExit.X || DirectionalExit.Y) {
		crc(int(DirectionalExit.X)); crc(int(DirectionalExit.Y));
		crc(int(DirectionalStart.X)); crc(int(DirectionalStart.Y)); crc(DirectionalRounds);
	}
#endif
}

// FUNCTION: GAMEMD 0x0041B660
void AircraftClass::Detach(AbstractClass const * target, bool all)
{
	BASECLASS::Detach(target, all);
	if (DockNowHeadingTo == target) {
		DockNowHeadingTo = NULL;
	}
	if (Class == target) {
		Class = NULL;
	}
}

// FUNCTION: GAMEMD 0x0041B6A0
LONG STDMETHODCALLTYPE AircraftClass::Landing_Altitude(void)
{
	if (Class->IsCarryall && !Cargo.Is_Something_Attached() && HasAnyLink()) {
		TechnoClass * tptr = FUN_0065AD40(0);
		if (Get_Mission() == MISSION_ENTER) {
			if (tptr != NULL && tptr->Fetch_RTTI() == RTTI_BUILDING) {
				BuildingClass * bptr = (BuildingClass *)tptr;
				if (bptr->Class->IsCanUnitRepair || bptr->Class->IsHelipad) {
					return(0);
				}
			}
		}
	}

	if ((HasAnyLink() && Class->IsCarryall) || (Cargo.Is_Something_Attached() && Class->IsCarryall)) {
		return(100);
	}

	return(0);
}

// FUNCTION: GAMEMD 0x0041B760
LONG STDMETHODCALLTYPE AircraftClass::Landing_Direction(void)
{
	if (HasAnyLink()) {
		TechnoClass * tptr = FUN_0065AD40(0);
		return(tptr->PrimaryFacing.Current().As_Dir8());
	}
	if (Cargo.Is_Something_Attached()) {
		return(SecondaryFacing.Current().As_Dir8());
	}
	return(Rule->PoseDir);
}

// FUNCTION: GAMEMD 0x0041B7D0
BOOL STDMETHODCALLTYPE AircraftClass::Is_Loaded(void)
{
	return(Cargo.Is_Something_Attached());
}

// FUNCTION: GAMEMD 0x0041B7F0
LONG STDMETHODCALLTYPE AircraftClass::Is_Strafe(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Battle::Enabled(YR_B_ORDER_POLICY)) {
		const int slot=TarCom ? What_Weapon_Should_I_Use(TarCom) : 0;
		const auto* info=unsigned(slot)<TechnoTypeClass::MAX_WEAPONS && Is_Valid_Weapon_Index(slot) ? Get_Class_Weapon_Data(slot) : nullptr;
		const auto* w=info ? info->Weapon : nullptr;
		const auto* base=Get_Class_Weapon_Data(0);
		const auto* bullet=base && base->Weapon ? base->Weapon->Bullet : nullptr;
		if (w && w->Bullet && bullet) return GameExtensions::Battle::OrderRule(YR_B_POLICY_STRAFE,*this,
			bullet->ROT<=1 && !bullet->IsInvisible,TarCom,w);
	}
#endif
	const WeaponDataStruct * data = Get_Class_Weapon_Data(0);
	if (data == NULL) {
		return(false);
	}
	WeaponTypeClass *weapon = data->Weapon;
	if (!weapon || !weapon->Bullet) {
		return(false);
	}
	if (weapon->Bullet->ROT > 1) {
		return(false);
	}
	if (weapon->Bullet->IsInvisible) {
		return(false);
	}
	return(true);
}

// FUNCTION: GAMEMD 0x0041B840
LONG STDMETHODCALLTYPE AircraftClass::Is_Fighter(void)
{
	return(Class->IsFighter != 0);
}

// FUNCTION: GAMEMD 0x0041B860
LONG STDMETHODCALLTYPE AircraftClass::Is_Locked(void)
{
	return(IsLockedStraight);
}

// FUNCTION: GAMEMD 0x0041B870
bool AircraftClass::Commence(void)
{
	if (CurrentMission != MISSION_SPYPLANE_APPROACH) {
		IsLockedStraight = false;
	}
	return(BASECLASS::Commence());
}

// FUNCTION: GAMEMD 0x0041B890
bool AircraftClass::Should_Delete_Off_Map(void)
{
	if ((TarCom == NULL || CurrentMission == MISSION_SPYPLANE_OVERFLY) && IsInPlayfield &&
		Get_Mission() != MISSION_PARADROP_APPROACH && Get_Mission() != MISSION_PARADROP_OVERFLY) {
		if ((Team == NULL && IsALoaner) || (Team != NULL && Team->Is_Leaving_Map())) {
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0041B900
void AircraftClass::Reduce_Ammunition(void)
{
}

// FUNCTION: GAMEMD 0x0041B910
bool AircraftClass::IsStrange(void) const
{
	return(On_Ground());
}

// FUNCTION: GAMEMD 0x0041B920
bool AircraftClass::In_Air(void) const
{
	if (
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Class->CustomMissile ||
#endif
		Class == Rule->V3Rocket.Type || Class == Rule->DMisl.Type) {
		return(Locomotion->Is_Moving_Now() != 0);
	}
	return(BASECLASS::In_Air());
}

// FUNCTION: GAMEMD 0x0041B980
bool AircraftClass::On_Ground(void) const
{
	if (
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Class->CustomMissile ||
#endif
		Class == Rule->V3Rocket.Type || Class == Rule->DMisl.Type) {
		return(Locomotion->Is_Moving_Now() == 0);
	}
	return(BASECLASS::On_Ground());
}

// FUNCTION: GAMEMD 0x0041B9E0
bool AircraftClass::IsNotWarpingIn(void) const
{
	return(IsReturningFromAttackRun);
}

// FUNCTION: GAMEMD 0x0041B9F0
void AircraftClass::Set_Mission(MissionType mission)
{
	switch (CurrentMission) {
		case MISSION_RETREAT:
		case MISSION_PARADROP_APPROACH:
		case MISSION_PARADROP_OVERFLY:
		case MISSION_SPYPLANE_APPROACH:
		case MISSION_SPYPLANE_OVERFLY:
			if (Airstrike == 0) {
				switch (mission) {
					case MISSION_RETREAT:
					case MISSION_PARADROP_APPROACH:
					case MISSION_PARADROP_OVERFLY:
					case MISSION_SPYPLANE_APPROACH:
					case MISSION_SPYPLANE_OVERFLY:
						break;

					default:
						return;
				}
			}
			break;
	}
	BASECLASS::Set_Mission(mission);
}

// FUNCTION: GAMEMD 0x0041BA90
void AircraftClass::QueueMission(MissionType mission, bool start)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!YR::ECS::MissionPolicy::Aircraft(CurrentMission,mission,Airstrike!=0)) return;
#else
	switch (CurrentMission) {
		case MISSION_RETREAT:
		case MISSION_PARADROP_APPROACH:
		case MISSION_PARADROP_OVERFLY:
		case MISSION_SPYPLANE_APPROACH:
		case MISSION_SPYPLANE_OVERFLY:
			if (Airstrike == 0) {
				switch (mission) {
					case MISSION_RETREAT:
					case MISSION_PARADROP_APPROACH:
					case MISSION_PARADROP_OVERFLY:
					case MISSION_SPYPLANE_APPROACH:
					case MISSION_SPYPLANE_OVERFLY:
						break;

					default:
						return;
				}
			}
			break;
	}
#endif
	BASECLASS::QueueMission(mission, start);
}

// FUNCTION: GAMEMD 0x0041BB30
void AircraftClass::Override_Mission(MissionType mission, AbstractClass * tarcom, AbstractClass * navcom)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!YR::ECS::MissionPolicy::Aircraft(CurrentMission,mission,Airstrike!=0)) return;
#else
	switch (CurrentMission) {
		case MISSION_RETREAT:
		case MISSION_PARADROP_APPROACH:
		case MISSION_PARADROP_OVERFLY:
		case MISSION_SPYPLANE_APPROACH:
		case MISSION_SPYPLANE_OVERFLY:
			if (Airstrike == 0) {
				switch (mission) {
					case MISSION_RETREAT:
					case MISSION_PARADROP_APPROACH:
					case MISSION_PARADROP_OVERFLY:
					case MISSION_SPYPLANE_APPROACH:
					case MISSION_SPYPLANE_OVERFLY:
						break;

					default:
						return;
				}
			}
			break;
	}
#endif
	BASECLASS::Override_Mission(mission, tarcom, navcom);
}

// FUNCTION: GAMEMD 0x0041BBD0
BuildingClass * AircraftClass::TryNearestDockBuilding(TypeList<BuildingTypeClass *> * list, unsigned unk2, unsigned unk3) const
{
	if (Class->IsAirportBound && DockNowHeadingTo != NULL) {
		if (((AircraftClass *)this)->Transmit_Message(RADIO_CAN_LOAD, DockNowHeadingTo) != RADIO_ROGER) {
			((AircraftClass *)this)->DockNowHeadingTo = NULL;
		} else {
			return(DockNowHeadingTo);
		}
	}
	return(((AircraftClass *)this)->DockNowHeadingTo = BASECLASS::TryNearestDockBuilding(list, 0, unk3));
}

extern BulletClass * __fastcall Create_Bullet(BulletTypeClass const * type, AbstractClass * target, TechnoClass * payback, int strength, WarheadTypeClass const * warhead, int max_speed, bool bright);

// FUNCTION: GAMEMD 0x0041BC30
bool AircraftClass::INoticeSink_Unknown(DWORD unknown, DWORD unknown2)
{
	if (IsAttackedByLocomotor) {
		int strength = Rule->CurrentStrengthDamage ? Strength : Class->MaxStrength;
		int damage = (int)(strength * Rule->FallingDamageMultiplier);
		if (damage < 0) damage = 0;

		TechnoClass * payback = this;
		if (BeingManipulatedBy != NULL) {
			payback = BeingManipulatedBy;
		}

		BulletClass * bullet = Create_Bullet(Rule->DeathWeapon->Bullet, this, payback, damage, Rule->C4Warhead, 0, true);
		Coord coord = Center_Coord();
		coord.Z -= Get_Height_AGL();
		if (bullet != NULL) {
			bullet->Limbo();
			bullet->Detonate(coord);
			bullet->Release();
		}

		if (BeingManipulatedBy != NULL) {
			RegisterDestruction(BeingManipulatedBy);
		} else if (ChronoWarpedByHouse != NULL) {
			Record_The_Kill(ChronoWarpedByHouse);
		}

		coord = Center_Coord();
		bullet = Create_Bullet(Rule->DeathWeapon->Bullet, this, payback, damage, Rule->C4Warhead, 0, true);
		if (bullet != NULL) {
			bullet->Limbo();
			bullet->Detonate(coord);
			bullet->Release();
		}

		Delete_Me();
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x0041BDD0
// ObjectClass::Target_Coord

// FUNCTION: GAMEMD 0x0041BE00
// ObjectClass::Render_Coord

// FUNCTION: GAMEMD 0x0041BE30
// ObjectClass::Exit_Coord

// FUNCTION: GAMEMD 0x0041BE60
// ObjectClass::GetDisguise

// FUNCTION: GAMEMD 0x0041BE70
// ObjectClass::GetDisguiseHouse

// FUNCTION: GAMEMD 0x0041BE80
// ObjectClass::Draw_Radial_Indicator

// FUNCTION: GAMEMD 0x0041BE90
// ObjectClass::Assign_Mission

// FUNCTION: GAMEMD 0x0041BEA0
// ObjectClass::Get_Cell

// FUNCTION: GAMEMD 0x0041BEE0
// TechnoClass::Is_Move_Override

// FUNCTION: GAMEMD 0x0041BEF0
// TechnoClass::Is_Ready_To_Move

// FUNCTION: GAMEMD 0x0041BF00
// TechnoClass::Anti_Air

// FUNCTION: GAMEMD 0x0041BF10
// TechnoClass::Anti_Armor

// FUNCTION: GAMEMD 0x0041BF20
// TechnoClass::Anti_Infantry

// FUNCTION: GAMEMD 0x0041BF30
// TechnoClass::Is_Renovator

// FUNCTION: GAMEMD 0x0041BF40
// TechnoClass::IsIronCurtained

// FUNCTION: GAMEMD 0x0041BF80
// TechnoClass::CanCheer

// FUNCTION: GAMEMD 0x0041BF90
// TechnoClass::Cheer

// FUNCTION: GAMEMD 0x0041BFA0
// TechnoClass::Is_Turret_Equipped

// FUNCTION: GAMEMD 0x0041BFB0
// TechnoClass::CanOccupyFire

// FUNCTION: GAMEMD 0x0041BFC0
// TechnoClass::GetOccupyRangeBonus

// FUNCTION: GAMEMD 0x0041BFD0
// TechnoClass::GetOccupantCount

// FUNCTION: GAMEMD 0x0041BFE0
// TechnoClass::Rocking_AI

// FUNCTION: GAMEMD 0x0041BFF0
// TechnoClass::vt_entry_434

// FUNCTION: GAMEMD 0x0041C000
// TechnoClass::UpdateRefinerySmokeSystems

// FUNCTION: GAMEMD 0x0041C010
// TechnoClass::IsDisguised

// FUNCTION: GAMEMD 0x0041C020
// TechnoClass::IsDisguisedAs

// FUNCTION: GAMEMD 0x0041C030
// TechnoClass::ClearDisguise

// FUNCTION: GAMEMD 0x0041C040
// TechnoClass::Random_Animate

// FUNCTION: GAMEMD 0x0041C050
// FootClass::Is_In_Team

// FUNCTION: GAMEMD 0x0041C060
// FootClass::Deploy_To_Fire

// FUNCTION: GAMEMD 0x0041C070
// FootClass::Occupies_Cells

// FUNCTION: GAMEMD 0x0041C080
// FootClass::JumpJet_To_Walk

// TEMPLATE: GAMEMD 0x0041C090
// ?Draw_Object@FootClass@@UBEXPBVShapeSet@@HABVPoint2D@@ABV?$TRect@H@@W4Dir256@@HHW4ZGradientType@@_NHG0HV3@W4ShapeFlags_Type@@@Z

// FUNCTION: GAMEMD 0x0041C0F0
// FootClass::Berzerk

// FUNCTION: GAMEMD 0x0041C100
// FootClass::Start_Fear

// FUNCTION: GAMEMD 0x0041C110
// FootClass::Stop_Fear

// FUNCTION: GAMEMD 0x0041C120
// FootClass::Do_Idle

// FUNCTION: GAMEMD 0x0041C130
// FootClass::Overrun_Square

// FUNCTION: GAMEMD 0x0041C140
// FootClass::Fixup_Path

// FUNCTION: GAMEMD 0x0041C150
// FootClass::GetLastFlightMapCoords

// FUNCTION: GAMEMD 0x0041C160
// FootClass::SetLastFlightMapCoords

// FUNCTION: GAMEMD 0x0041C170
// AircraftClass::Fetch_Object_Size

// FUNCTION: GAMEMD 0x0041C180
// AircraftClass::Fetch_RTTI

// FUNCTION: GAMEMD 0x0041C190
// AircraftClass::GetClassID

// FUNCTION: GAMEMD 0x0041C1D0
// AircraftClass::Full_Name

// FUNCTION: GAMEMD 0x0041C1E0
// AircraftClass::Turret_Facing

// FUNCTION: GAMEMD 0x0041C200
// AircraftClass::Class_Of

// SYNTHETIC: GAMEMD 0x0041C210
// ??_GAircraftClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0041C230
// ??0?$TPoint3D@H@@QAE@HHH@Z

// TEMPLATE: GAMEMD 0x0041C250
// ?CreateInstance@?$_com_ptr_t@V?$_com_IIID@UILocomotion@@$1?_GUID_070f3290_9841_11d1_b709_00a024ddafd1@@3U__s_GUID@@A@@@@QAEJABU_GUID@@PAUIUnknown@@K@Z

// TEMPLATE: GAMEMD 0x0041C2E0
// ?Get_Pitch@?$TVelocity3D@N@@QBE?AVDirType@@XZ

// TEMPLATE: GAMEMD 0x0041C350
// ?Horizontal_Speed@?$TVelocity3D@N@@QBENXZ

// TEMPLATE: GAMEMD 0x0041C380
// ?Length@?$TPoint3D@H@@QBEHXZ

// TEMPLATE: GAMEMD 0x0041C3C0
// ?Speed@?$TVelocity3D@N@@QBENXZ

// TEMPLATE: GAMEMD 0x0041C3F0
// ?Nonzero_Check@?$TVelocity3D@N@@QAEXXZ

// TEMPLATE: GAMEMD 0x0041C430
// ?Speed@?$TVelocity2D@N@@QBENXZ

// TEMPLATE: GAMEMD 0x0041C460
// ?Nonzero_Check@?$TVelocity2D@N@@QAEXXZ

// SYNTHETIC: GAMEMD 0x0041C490
// ??_EWaypointClass@@QAEPAXI@Z

// TEMPLATE: GAMEMD 0x0041C500
// ?Increase_Table_Size@?$IndexClass@HPAVAbstractClass@@@@AAE_NH@Z

// TEMPLATE: GAMEMD 0x0041C590
// ?Search_For_Node@?$IndexClass@HPAVAbstractClass@@@@ABEPBUNodeElement@1@ABH@Z

// TEMPLATE: GAMEMD 0x0041C610
// ?search_compfunc@?$IndexClass@HPAVAbstractClass@@@@CAHPBX0@Z

// FUNCTION: GAMEMD 0x0041C640
// AircraftClass::QueryInterface

// FUNCTION: GAMEMD 0x0041C650
// AircraftClass::AddRef

// FUNCTION: GAMEMD 0x0041C660
// AircraftClass::Release

// FUNCTION: GAMEMD 0x0041C670
// AircraftClass::QueryInterface

// FUNCTION: GAMEMD 0x0041C680
// AircraftClass::AddRef

// FUNCTION: GAMEMD 0x0041C690
// AircraftClass::Release

char const * const AircraftClass::INI_NAME = "Aircraft";
