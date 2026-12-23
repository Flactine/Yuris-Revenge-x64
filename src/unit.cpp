// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/passenger_limbo.h"
#ifdef YR_PATH_BENCHMARK
#include "game/traffic_probe.h"
#endif
#include "game/building_status.h"
#include "game/extensions/techno_policy.h"
#include "game/extensions/refund.h"
#include "game/extensions/placing.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/transport_geometry.h"
#include "game/extensions/sea_coverage.h"
#include "index.h"
#include "game/extensions/observation_runtime.h"
#include "game/extensions/counter_runtime.h"
#include "game/extensions/slot_runtime.h"
#include "_keyboar.h"
#include "goptions.h"
#include "game/extensions/core_delivery.h"
#include "game/extensions/environment_runtime.h"
#include "game/extensions/weapon_runtime.h"
#endif
#include "ftimer.h"
#include "geometry.h"
#include "rect.h"
#include "unit.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "jumpjet.h"
#include "game/ares_powers.h"
#include "game/frame_cost.h"
#ifdef YR_ZEP_BENCHMARK
#include "display/vxl_benchmark.h"
namespace ZepBenchmark { void RecordShot(HouseClass const* house); }
#endif
#include "game/map_unit_rows.h"
#include <unordered_map>
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_ore.h"
#include "game/ares_hijack.h"
#include <math.h>
#include "game/ares_operator.h"
#include "bomb.h"
#endif
#include "_bench.h"
#include <cfloat>
#include "_convert.h"
#include "_map.h"
#include "_mixfile.h"
#include "_rect.h"
#include "_rtti.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "aircraft.h"
#include "airctype.h"
#include "anim.h"
#include "astar.h"
#include "bench.h"
#include "blit.h"
#include "building.h"
#include "builtype.h"
#include "bullet.h"
#include "bullettype.h"
#include "ccrand.h"
#include "cell.h"
#include "combat.h"
#include "conquer.h"
#include "draw.h"
#include "fog.h"
#include "house.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_lifetime.h"
#include "persistence/techno_load.h"
#include "game/engine_conversion.h"
#include "game/engine_relations.h"
#endif
#include "houstype.h"
#include "ilocos.h"
#include "incdec.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "ion.h"
#include "ipiggy.h"
#include "isotype.h"
#include "lightcon.h"
#include "mixfile.h"
#include "mono.h"
#include "overlay.h"
#include "overtype.h"
#include "partsys.h"
#include "revent.h"
#include "rules.h"
#include "scheme.h"
#include "session.h"
#include "ebolt.h"
#include "shapeset.h"
#include "slavemgr.h"
#include "spawnmgr.h"
#include "stringtable.h"
#include "sun.h"
#include "swizzle.h"
#include "tactical.h"
#include "tag.h"
#include "temporal.h"
#include "tagtype.h"
#include "team.h"
#include "tiberium.h"
#include "tracker.h"
#include "tube.h"
#include "stbuffer.h"
#include "unittype.h"
#include "voc.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "wpaudio/audio_prefetch.h"
#endif
#include "vox.h"
#include "warhead.h"
#include "weapon.h"
#include "parasite.h"
#include "capmgr.h"
#include "loco.h"
#include "cast.h"
namespace Unsorted { }
#include "bench.hh"
#include "color.hh"
#include "tube.hh"
#include "lightstorm.h"
#if defined(YR_X64_DX11)
#include "game/gpu_sprite_batch.h"
#include "game/unit_voxel_projection.h"
#include "game/voxel_blit.h"
#include "game/gpu_shroud.h"
#include "game/voxel_shadow.h"
#include "game/building_shadow.h"
#include "display/lighting_controls.h"
#include "display/building_shadow.h"
#include <optional>
#include "xsurface.h"

namespace YR::Display {
UnitVoxelPoseCache UnitVoxelPoses{};
ShadowPoseCache ShadowPoses{};

// Cache only transformed layer descriptors, never a unit pointer or surface.
// One generation change retires all borrowed VXL spans without a sweep.
static unsigned long long sunGeneration=1;
static bool Add_Sun_Part(UnitVoxelProjection& projection,const VoxelDataStruct& model,int frame,
	const Matrix3D& matrix,const Point2D& anchor,const Rect& atlas,int minutes,int key)
{
	struct Slot {
		unsigned long long generation{};
		const VoxelLibrary* model{};
		const MotionLibrary* motion{};
		int frame{}, minutes{};
		Matrix3D matrix;
		CachedUnitVoxelPart part{};
	};
	static thread_local std::array<Slot,512> slots;
	auto* vox=model.VoxLib;
	if (!vox || !model.MotLib) return true; // Optional turret/barrel, as in the body pass.
	// Mix upper frame bits too. XORing the low five bits of the body key
	// directly with the frame can evict the preceding rotor pose every tick.
	const auto index=(reinterpret_cast<std::uintptr_t>(vox)>>4) ^ (unsigned(key)*2654435761u>>23) ^ unsigned(frame);
	auto& slot=slots[index%slots.size()];
	if (slot.generation!=sunGeneration || slot.model!=vox || slot.motion!=model.MotLib ||
		slot.frame!=frame || slot.minutes!=minutes || std::memcmp(&matrix,&slot.matrix,sizeof(matrix))) {
		const auto ray=SunRay::Vehicle(minutes);
		const auto view=Get_Isometric_View_Matrix();
		// The draw matrices already include the isometric camera. Replace
		// its world-Z column only, retaining HVA motion, heading and pitch.
		Matrix3D flat=view;
		flat[0].Z=ray.x;
		flat[1].Z=-ray.y;
		const auto transform=flat*(Matrix3D::Orthogonal_Inverse(view)*matrix);
		if (!Begin_Voxel_Part(*vox,*model.MotLib,frame,transform)) return false;
		SurfaceRegion region;
		VoxelProjectionInput layer{};
		VoxelExtraLayers extra{};
		if (!Prepare_Unit_Voxel_Part(*vox,layer,extra,region,false)) return false;
		layer.lighting=false;
		layer.normalShades={};
		layer.palette={};
		slot.part={layer,region.Point.X,region.Point.Y,region.Bounds.X,region.Bounds.Y,
			region.Bounds.Width,region.Bounds.Height,extra};
		slot.model=vox;
		slot.motion=model.MotLib;
		slot.frame=frame;
		slot.minutes=minutes;
		slot.matrix=matrix;
		slot.generation=sunGeneration;
	}
	return projection.Add(slot.part,anchor,atlas);
}

static bool Queue_Sun_Shadow(UnitVoxelProjection& projection,Surface& surface,const Rect& clip,
	const Point2D& point,int adjust,int altitude,bool ramp=false)
{
	if (!NormalDrawer) return false;
	static constexpr auto coverage=[] {
		std::array<unsigned char,256> values{};
		values.fill(255);
		values[0]=0;
		return values;
	}();
	const Rect atlas(0,0,256,256);
	Rect source=projection.Bounds();
	if (!source.Is_Valid()) return false;
	// The projection itself stays keyed by HVA pose. Leave room for the
	// penumbra before screen clipping, without sampling the next VXL slot.
	const int radius=std::clamp(1+Tactical::Z_Lepton_To_Pixel(altitude)/32,1,3);
	source=Intersect(Rect(source.X-radius,source.Y-radius,source.Width+2*radius,source.Height+2*radius),atlas);
	Rect dest(point.X+source.X-128,point.Y+source.Y-128,source.Width,source.Height);
	if (!XSurface::Clip_Software_Copy(dest,clip,surface.Get_Rect(),source,atlas,atlas)) return true;
	const auto area=dest+clip.Top_Left();
	const auto* blitter=NormalDrawer->RLEBlitter_From_Flags(ShapeFlags_Type(SHAPE_DARKEN|SHAPE_ZGRAD));
	// On a ramp the uphill TMP pixels are nearer than the vehicle's
	// ground anchor. Only compensate those pixels, leaving the -4 bias
	// and tests against nearer objects intact.
	const auto receiver=ramp ? Ramp_Receiver(area,-adjust-4) : std::span<const unsigned char>{};
	dynamicShadowOpacity=(std::max)(1u,unsigned(sunLight.opacity*256+0.5f)) | (unsigned(radius)<<9);
	const bool queued=Queue_Voxel_Area(surface,area,area.Y+area.Height,source,projection.View(coverage.data()),
		blitter,adjust,ZGRAD_GROUND,1000,0,-1,receiver);
	dynamicShadowOpacity=0;
	return queued;
}

// The cast starts at the ground (or bridge) directly under the aircraft.
// Screen height already includes the 30 degree camera pitch. Keep altitude
// out of the pose key so hovering and climbing reuse the same VXL layers.
static void Offset_Air_Shadow(Point2D& point,int altitude)
{
	if (altitude<=0) return;
	const auto ray=SunRay::At(sunLight.ShadowMinutes());
	const float rise=Tactical::Z_Lepton_To_Pixel(altitude)/0.8660254f;
	point.X+=int(std::round(ray.x*rise));
	point.Y+=int(std::round(ray.y*rise));
}

bool Jumpjet_Caster(const UnitClass& unit)
{
	const auto& type=*unit.Class;
	if (type.JumpJet || type.BalloonHover || IsEqualCLSID(type.Locomotor,CLSID_JumpjetLocomotion))
		return true;

	// ImbueLocomotor replaces the instance's locomotor, not the type.
	// ReleaseLocomotor clears the source before the victim falls. Keep the
	// airborne cast through descent, but not on the ground or in legacy mode.
	return sunLight.shadows && (unit.IsAttackedByLocomotor || unit.IsBeingManipulated) &&
		unit.Get_Height_AGL() > 0;
}

int Jumpjet_Shadow_Point(const UnitClass& unit,Point2D& point,int& adjust)
{
	int altitude=unit.Get_Height_AGL();
	if (!unit.IsOnBridge && altitude>=BRIDGE_LEPTON_HEIGHT) {
		auto& cell=Map[unit.Get_Coord()];
		if (cell.IsUnderBridge && cell.Adjacent_Cell(cell.IsBridgeEastWest ? FACING_N : FACING_W).IsUnderBridge)
			altitude-=BRIDGE_LEPTON_HEIGHT;
	}
	const int ground=Tactical::Z_Lepton_To_Pixel(unit.Get_Height()-altitude);
	point.Y+=Tactical::Z_Lepton_To_Pixel(unit.Get_Height())-ground;
	adjust=Air_Shadow_Adjust(ground,Tactical::Z_Lepton_To_Pixel(altitude));
	Offset_Air_Shadow(point,altitude);
	return altitude;
}

bool Draw_Aircraft_Shadow(const VoxelDataStruct& model,int frame,int key,const Matrix3D& pose,
	const Rect& clip,Point2D groundPoint,int groundZ,int altitude)
{
	if (!sunLight.shadows || !LogicalSurface || LogicalSurface!=CompositeSurface ||
		!Is_Sprite_Capture_Active(LogicalSurface)) return false;
	if (sunLight.opacity<=0) return true;
	Offset_Air_Shadow(groundPoint,altitude);
	UnitVoxelProjection shade(false);
	return Add_Sun_Part(shade,model,frame,pose,{128,128},{0,0,256,256},sunLight.ShadowMinutes(),key) &&
		Queue_Sun_Shadow(shade,*LogicalSurface,clip,groundPoint,
			Air_Shadow_Adjust(Tactical::Z_Lepton_To_Pixel(groundZ),Tactical::Z_Lepton_To_Pixel(altitude)),altitude);
}

// Overflow transforms have shared ownership. Asset destructors in other
// translation units can outlive the cache during process teardown.
static bool posesLive;
static struct UnitVoxelLifetime {
	UnitVoxelLifetime() { posesLive = true; }
	~UnitVoxelLifetime() { posesLive = false; }
} poseLifetime;

void Invalidate_Unit_Voxel_Poses()
{
	if (posesLive) {
		++sunGeneration;
		UnitVoxelPoses.Invalidate();
		ShadowPoses.Reset();
	}
}

void Invalidate_Unit_Voxel_Model(const VoxelLibrary& model)
{
	if (posesLive) {
		++sunGeneration;
		UnitVoxelPoses.Invalidate_Model(model);
		ShadowPoses.Forget(model);
	}
}

void Invalidate_Voxel_Shadow_Index(const void* index)
{
	if (posesLive) {
		ShadowPoses.Forget(index);
		UnitVoxelPoses.Invalidate_Index(index);
	}
}
}
#endif




extern bool AllowVoice;

// SYNTHETIC: GAMEMD 0x00735180 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x007351B0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x007351D0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x007351F0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00735210 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00735230 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00735250 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00735290 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x007352C0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x007352F0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00735320 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00735330 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00735350 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00735370 SYMBOL
// _$E41

// SYNTHETIC: GAMEMD 0x00735390 SYMBOL
// _$E283
Rect UnitCompositeDirtyRect(RECT_NONE);

// FUNCTION: GAMEMD 0x007353C0
UnitClass::UnitClass(UnitTypeClass const * type, HouseClass * house) :
	BASECLASS(house),
	FiringSyncDelay(-1),
	Class((UnitTypeClass *)type),
	YR_RAW_LINK(FollowingMe)(NULL),
	Flagged(HOUSE_NONE),
	IsFollowing(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SeekerIndex(-1), SeekerRetry(0),
	AutoDeployCell(0), AutoDeployOwner(-1), AutoDeployDeadline(0),
	LiftRequest(-1), LiftedUnit(-1), DiveDepth(0), SurfaceDelay(0), DiveDirection(0), BoardingRider(-1), VerifiedLanding(false),
#endif
	IsDumping(false),
	IsHarvesting(false),
	TerrainPalette(false),
	VisceroidFacing(-1),
	DeathCounter(-1),
	ElectricBolt(NULL),
	Deployed(false),
	Deploying(false),
	Undeploying(false),
	NonPassengerCount(0)
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	Create_ID();
#endif
	Units.Add(this);
	SecondaryFacing.Set(PrimaryFacing.Current());

	if (Class != NULL) {
		Locomotion = ILocomotionPtr(Class->Locomotor, NULL, CLSCTX_ALL);
		Locomotion->Link_To_Object(this);
	}

	if (Class != NULL) {
		PrimaryFacing.Set_ROT(Class->ROT);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		SecondaryFacing.Set_ROT(Class->Turret_Rate());
#else
		SecondaryFacing.Set_ROT(Class->ROT);
#endif
		if (Class->InitialAmmo == -1) {
			Ammo = Class->MaxAmmo;
		} else {
			Ammo = Class->InitialAmmo;
		}
		IsCloakable = Class->IsCloakable;
		Strength = Class->MaxStrength;
		EstimatedHealth = Strength;
	}

	ReloadTimer = 0;

	if (House != NULL) {
		House->Tracking_Add(this);
	}

	Init();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Common::Engine::RegisterNew(*this);
#else
	TargetTracker.Add_Index(Fetch_ID(), this);
#endif
}

// FUNCTION: GAMEMD 0x00735780
// UnitClass::~UnitClass
UnitClass::~UnitClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Units::ForgetPayloadIndex(Fetch_ID());
	GameExtensions::Core::Removed(*this);
	GameExtensions::Placing::EndAuto(*this);
	const YR::Common::Engine::Removal removal(*this);
#endif
	if (ElectricBolt != NULL) {
		ElectricBolt->~EBolt();
		ElectricBolt = NULL;
	}

	if (GameActive && Class != NULL) {
		if (House->Can_Build(Class, false, false) == -1) {
			House->IsRecalcNeeded = true;
		}

		if (Team != NULL) {
			Team->Remove(this, -1, false);
			Team = NULL;
		}

		House->Tracking_Remove(this);

		if (!ScenarioInit) {
			while (Cargo.Is_Something_Attached()) {
				delete Cargo.Detach_Object();
			}
		}

		if (FootClass::Limbo() && Flagged != HOUSE_NONE) {
			TechnoClass * self = this;
			Houses[Flagged]->Flag_Attach(self->Get_Cell(), false);
			Flagged = HOUSE_NONE;
		}
	}

	Detach_This_From_All(this, true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	EnteredByInfType = INFANTRY_NONE;
#endif
	Units.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	removal.Unregister(Fetch_ID());
#else
	TargetTracker.Remove_Index(Fetch_ID());
#endif
	IsActive = false;
}

// FUNCTION: GAMEMD 0x007359F0
void UnitClass::Tunnel_AI(void)
{
	bool finished = Tubes[CurrentTube]->Dirs[CurrentTubeDir] == FACING_NONE;
	if (!finished) {
		int distance = Distance(LastTubeCoord);
		TubeClass * tube = Tubes[CurrentTube];
		Get_Coord();

		DirType direction = Direction(LastTubeCoord);
		int speed = (int)(static_cast<double>(Class->MaxSpeed) * 1.5);

		int height_step;
		{
			Coord exit(tube->Get_Exit());
			Coord enter(Cell(tube->Enter));
			height_step = (Map.Get_Height_GL(exit) - Map.Get_Height_GL(enter)) / tube->Get_Count();
		}

		if (distance <= speed) {
			CurrentTubeDir++;
			FacingType tube_dir = tube->Dirs[CurrentTubeDir];
			finished = tube_dir == FACING_NONE;
			PositionCoord = LastTubeCoord;

			if (!finished) {
				Coord delta = Map[Adjacent_Cell(LastTubeCoord, tube_dir)].Cell_Coord() - Map[LastTubeCoord].Cell_Coord();
				LastTubeCoord = LastTubeCoord + TPoint2D<int>(delta.X, delta.Y);
				LastTubeCoord.Z += height_step;

				DirType dir = Direction(LastTubeCoord);
				Coord new_coord = Move_Coord(PositionCoord, dir, speed - distance);
				double divisor;
				if (tube_dir % 2) {
					divisor = CELL_LEPTON_H * M_SQRT2;
				} else {
					divisor = CELL_LEPTON_H;
				}
				new_coord.Z += (speed - distance) / divisor * height_step;
				PositionCoord = new_coord;
				return;
			}
		} else {
			FacingType tube_dir = tube->Dirs[CurrentTubeDir];
			Coord new_coord = Move_Coord(Get_Coord(), direction, speed);
			double divisor;
			if (tube_dir % 2) {
				divisor = CELL_LEPTON_H * M_SQRT2;
			} else {
				divisor = CELL_LEPTON_H;
			}
			new_coord.Z += (speed) / divisor * height_step;
			PositionCoord = new_coord;
			return;
		}
	}

	if (finished) {
		CellClass * cellptr = &Map[Get_Coord()];
		ObjectClass * occupier = cellptr->Cell_Occupier();

		if (occupier != NULL) {
			DynamicVectorClass<ObjectClass *> list;
			while (occupier != NULL) {
				list.Add(occupier);
				occupier = occupier->Next;
			}
			for (int index = 0; index < list.Count(); index++) {
				ObjectClass * object = list[index];
				if (object->RTTI == RTTI_UNIT || object->RTTI == RTTI_INFANTRY) {
					if (!((FootClass *)object)->Locomotion->Is_Moving()) {
						Coord scatter_coord(0, 0, 0);
						object->Scatter(scatter_coord, true, true);
					}
				}
			}
			Set_Speed(0);
		} else {
			TubeClass * tube = Tubes[CurrentTube];
			Cell exit_cell = tube->Get_Exit();
			Coord exit_coord(exit_cell, LastTubeCoord.Z);
			PositionCoord = exit_coord;
			CurrentTube = TUBE_NONE;

			Mark(MARK_DOWN);

			if (NavCom == cellptr) {
				Scatter(Coord(0, 0, 0), true, true);
			}

			IsPlanningToLook = true;
			Per_Cell_Process(PCP_END);
			Set_Speed(1);

			TubeClass * tube_here = Map[Get_Coord()].Get_Tunnel();
			if (tube_here != NULL) {
				PrimaryFacing.Set(DirType(DirType(tube_here->EnterDir).As_Int() - DirType(FACING_135).As_Int() - 1).Snap_To_8());
			}
		}
	}
}

// FUNCTION: GAMEMD 0x007360C0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
Coord GameExtensions::Units::SlingPosition(const UnitClass& carrier)
{
	const auto opts=Sling(carrier);
	const auto dir=carrier.PrimaryFacing.Current();
	auto pos=Move_Coord(carrier.PositionCoord,dir,-opts.forward);
	pos=Move_Coord(pos,DirType(dir.As_Int()+16384),-opts.lateral);
	pos.Z-=opts.height;
	return pos;
}
GameExtensions::Units::LiftState GameExtensions::Units::LiftRules(const UnitClass& carrier)
{
	if (carrier.LiftedUnit<0 || !RulesActive()) return {};
	auto* obj=TargetTracker[carrier.LiftedUnit];
	if (!obj || obj->Fetch_ID()!=carrier.LiftedUnit || obj->Fetch_RTTI()!=RTTI_UNIT) return {};
	const auto* cargo=static_cast<const UnitClass*>(obj);
	if (cargo->Transporter!=&carrier || !cargo->Class) return {};
	const auto* base=Traits(carrier.Class->Name());
	if (!base || !(base->flags&YR_LIFT_ENABLE)) return {};
	const auto* own=Traits(cargo->Class->Name());
	const auto rate=own && own->lift_speed>=0. ? own->lift_speed : base->lift_speed;
	const auto fire=own && own->lift_fire>=0 ? own->lift_fire : base->lift_fire;
	return {fire!=0,rate>=0. && rate<=DBL_MAX ? rate : 1.};
}
static bool Can_Tote(UnitClass const& carrier, UnitClass const& unit)
{
	if (&carrier==&unit || !carrier.House || !unit.House || !carrier.Class || !unit.Class ||
		!carrier.Class->BalloonHover || !IsEqualCLSID(carrier.Class->Locomotor,CLSID_JumpjetLocomotion) ||
		!carrier.IsActive || carrier.IsInLimbo || carrier.IsDeactivated() || carrier.LiftedUnit>=0) return false;
	const auto* p=GameExtensions::Units::Traits(carrier.Class->IniName);
	if (!p || !(p->flags&YR_LIFT_ENABLE)) return false;
	const auto* api=GameExtensions::Units::Policy();
	return api && api->lift && api->lift(p,unit.Class->Size,unit.Class->Can_Be_Lifted(-1,unit.ParasiteEatingMe!=nullptr),
		carrier.House->Is_Ally(&unit) && unit.House->Is_Ally(&carrier),carrier.LiftedUnit>=0,
		!unit.IsActive || unit.IsInLimbo || unit.Strength<=0 || unit.IsInTransport || unit.IsTethered ||
		unit.IsSinking || unit.IsBeingWarpedOut() || unit.IsWarpingIn() || unit.HasAnyLink() ||
		unit.Deploying || unit.Deployed || unit.Undeploying || unit.LiftedUnit>=0,
		unit.In_Air() || unit.IsOnBridge);
}

bool UnitClass::Can_Lift_Unit(const UnitClass& unit) const
{
	return Can_Tote(*this,unit);
}
bool UnitClass::LowerForCargo() const
{
	if (!Class->BalloonHover || IsInLimbo || Strength<=0 || IsDeactivated() || IsCrashing ||
		(MissionQueue!=MISSION_NONE && MissionQueue!=CurrentMission)) return false;
	if (CurrentMission==MISSION_UNLOAD) {
		if (LiftedUnit>=0) return true;
		if (Cargo.How_Many()<=0) return false;
		const auto* cfg=GameExtensions::Units::Traits(Class->Name());
		return cfg && (cfg->flags&YR_LIFT_ENABLE) && !(cfg->flags&YR_LIFT_PARADROP);
	}
	if (LiftRequest>=0) {
		auto* entry=TargetTracker.Find_Index(LiftRequest);
		auto* target=entry ? entry->Data : nullptr;
		if (!target || target->Fetch_RTTI()!=RTTI_UNIT || target->Fetch_ID()!=LiftRequest) return false;
		const auto& unit=*static_cast<UnitClass*>(target);
		return unit.Get_Cell_Ptr()==Get_Cell_Ptr() && !unit.Locomotion->Is_Moving() && Can_Tote(*this,unit);
	}
	if (BoardingRider<0 || NavCom || !House) return false;
	auto* entry=TargetTracker.Find_Index(BoardingRider);
	auto* obj=entry ? entry->Data : nullptr;
	if (!obj || obj->Fetch_ID()!=BoardingRider || (obj->Fetch_RTTI()!=RTTI_UNIT && obj->Fetch_RTTI()!=RTTI_INFANTRY)) return false;
	auto* rider=static_cast<FootClass*>(obj);
	return rider->IsActive && !rider->IsInLimbo && rider->Strength>0 && rider->House &&
		House->Is_Ally(rider) && rider->House->Is_Ally(this) && rider->Get_Mission()==MISSION_ENTER &&
		rider->MissionQueue==MISSION_NONE && (rider->NavCom==this || rider->ArchiveTarget==this || rider->ContainsLink(this)) &&
		std::abs(PositionCell.X-rider->PositionCell.X)<=1 && std::abs(PositionCell.Y-rider->PositionCell.Y)<=1;
}

void UnitClass::Update_Lift()
{
	auto* obj=TargetTracker[LiftRequest];
	if (!obj || obj->Fetch_ID()!=LiftRequest || obj->Fetch_RTTI()!=RTTI_UNIT ||
		!Can_Tote(*this,*static_cast<UnitClass*>(obj)) ||
		(CurrentMission!=MISSION_MOVE && MissionQueue!=MISSION_MOVE && CurrentMission!=MISSION_GUARD)) {
		LiftRequest=-1;
		return;
	}
	auto& unit=*static_cast<UnitClass*>(obj);
	auto* goal=unit.Get_Cell_Ptr();
	if (Get_Cell_Ptr()!=goal) {
		if (NavCom!=goal && (Frame&3)==0) {
			Assign_Destination(goal,true);
			QueueMission(MISSION_MOVE,false);
		}
		return;
	}
	if (unit.Locomotion->Is_Moving() || Locomotion->Is_Moving_Now() || HeightAGL>16) return;
	LiftRequest=-1;
	if (!YR::Game::PassengerLimbo::Enter(unit)) return;
	unit.IsInTransport=true;
	unit.Transporter=this;
	LiftedUnit=unit.Fetch_ID();
	Cargo.Attach(&unit);
	GameExtensions::Units::ArmPayload(*this,unit);
	Assign_Destination(nullptr);
	QueueMission(MISSION_GUARD,false);
}

bool UnitClass::Drop_Lift()
{
	auto* entry=LiftedUnit>=0 ? TargetTracker.Find_Index(LiftedUnit) : nullptr;
	auto* unit=entry && entry->Data && entry->Data->Fetch_RTTI()==RTTI_UNIT ?
		static_cast<UnitClass*>(entry->Data) : nullptr;
	if (!unit || unit->Fetch_ID()!=LiftedUnit || unit->Transporter!=this) {
		LiftedUnit=-1;
		GameExtensions::Units::ForgetPayloadIndex(Fetch_ID());
		return false;
	}
	auto* tile=Get_Cell_Ptr();
	if (!tile || tile->IsUnderBridge || tile->Cell_Building() || tile->Cell_Unit(false) ||
		unit->Can_Enter_Cell(tile,FACING_NONE,-1,nullptr,true)!=MOVE_OK) return false;
	Coord pos(tile->CellID);
	pos.Z=Map.Get_Height_GL(pos);
	const int before=Cargo.How_Many();
	Cargo.Detach(unit);
	if (before==Cargo.How_Many()) return false;
	const YR::Common::Engine::UnloadScope unloading(unit);
	if (!unit->Unlimbo(pos,SecondaryFacing.Current().As_Dir256())) {
		Cargo.Attach(unit);
		return false;
	}
	LiftedUnit=-1;
	GameExtensions::Units::ForgetPayloadIndex(Fetch_ID());
	if (unit->InOpenToppedTransport) ExitedOpenTopped(unit);
	unit->IsInTransport=false;
	unit->Transporter=nullptr;
	unit->Assign_Destination(nullptr,true);
	const auto* cfg=GameExtensions::Units::Traits(Class->Name());
	auto mission=cfg && cfg->drop_mission[0] && !cfg->drop_mission[31] ?
		MissionClass::Mission_From_Name(cfg->drop_mission) : MISSION_NONE;
	unit->QueueMission(mission==MISSION_NONE ? MISSION_GUARD : mission,false);
	return true;
}

void UnitClass::Update_Dive()
{
	if (IsSinking || IsInLimbo || Strength<=0 || IsOnBridge || IsBeingWarpedOut() || IsWarpingIn()) return;
	const auto* p=GameExtensions::Units::Traits(Class->IniName);
	if (!p || !(p->flags&YR_DIVE_ENABLE) || !p->dive_depth) return;
	const auto* api=GameExtensions::Units::Policy();
	if (!api || !api->depth) return;
	const bool deploy=(p->flags&YR_DIVE_DEPLOY) && (CurrentMission==MISSION_UNLOAD || MissionQueue==MISSION_UNLOAD);
	const auto* tile=Get_Cell_Ptr();
	const bool platform=GameExtensions::Environment::UnderPlatform(*this,*tile);
	const bool water=tile->Land_Type()==LAND_WATER || platform;
	int exposure=0,hold=0;
	bool firing=false;
	if (water && TarCom && api->dive && CurrentMission==MISSION_ATTACK) {
		const int slot=What_Weapon_Should_I_Use(TarCom);
		auto* data=slot>=0 && Is_Valid_Weapon_Index(slot) ? Get_Class_Weapon_Data(slot) : nullptr;
		if (data && data->Weapon && In_Range(TarCom,slot))
			firing=api->dive(p,data->Weapon->Name(),nullptr,0,&exposure,&hold)!=0;
	}
	const int next=api->depth(p,DiveDepth,SurfaceDelay,deploy || !water || firing || Deployed);
	if (next<0 || next>32767) return;
	if (next<DiveDepth && water) {
		if (tile->IsUnderBridge || platform) {
			if (firing && !NavCom && (unsigned(Frame)+unsigned(Fetch_ID()))%15==0) {
				int x=0,y=0;
				auto clear=[](int a,int b) {
					const auto& cell=Map[Cell(a,b)];
					return !cell.IsUnderBridge && !GameExtensions::Environment::IsPlatform(cell) && !cell.Cell_Unit(false);
				};
				auto travel=[this](int a,int b) {
					const Cell spot(a,b);
					return Map.In_Radar(spot) && (Map[spot].Land_Type()==LAND_WATER ||
						GameExtensions::Environment::UnderPlatform(*this,Map[spot])) &&
						Can_Enter_Cell(&Map[spot],FACING_NONE,-1,nullptr,true)==MOVE_OK;
				};
				if (GameExtensions::Sea::FindSurface(PositionCell.X,PositionCell.Y,x,y,clear,travel))
					Assign_Destination(&Map[Cell(x,y)],true);
			}
			return;
		}
		auto* surface=tile->Cell_Unit(false);
		if (surface && surface!=this) return;
	}
	const int dir=(next>DiveDepth)-(next<DiveDepth);
	if (dir && dir!=DiveDirection) GameExtensions::Sea::Sound(*this,dir);
	DiveDirection=dir;
	if (!next && deploy && DiveDepth) SurfaceDelay=(std::max)(SurfaceDelay,p->surface_delay);
	if (!next && firing) SurfaceDelay=(std::max)(SurfaceDelay,hold);
	else if (!next && !deploy && SurfaceDelay>0) --SurfaceDelay;
	Coord pos=PositionCoord;
	const int z=Map.Get_Height_GL(pos)-next;
	if ((next || DiveDepth) && pos.Z!=z) {
		pos.Z=z;
		Set_Coord(pos);
	}
	DiveDepth=next;
}

void UnitClass::Plan_Deploy(Cell dest, unsigned duration)
{
	if (!House || !Class || (!Class->DeploysInto && (!Class->IsSimpleDeployer || Class->Max_Passengers() ||
		Deployed || Deploying || Undeploying)) || !duration || !Map.In_Radar(dest)) return;
	AutoDeployCell = dest.Y*MAP_CELL_W + dest.X + 1;
	AutoDeployOwner = House->Fetch_ID();
	AutoDeployDeadline = unsigned(Frame) + duration;
}

void UnitClass::Check_Planned_Deploy()
{
	const int cell = AutoDeployCell - 1;
	if (!House || House->Fetch_ID()!=AutoDeployOwner || !Class ||
		(!Class->DeploysInto && (!Class->IsSimpleDeployer || Class->Max_Passengers() || Deployed || Deploying || Undeploying)) ||
		!GameExtensions::RulesActive() || int(unsigned(Frame)-AutoDeployDeadline)>=0 ||
		cell<0 || cell>=Map.Array.Length() || !Map.Array[cell] ||
		(NavCom && NavCom!=Map.Array[cell]) || (MissionQueue!=MISSION_NONE && MissionQueue!=MISSION_MOVE) ||
		(CurrentMission!=MISSION_MOVE && MissionQueue!=MISSION_MOVE && CurrentMission!=MISSION_GUARD &&
		 CurrentMission!=MISSION_GUARD_AREA && CurrentMission!=MISSION_NONE)) {
		AutoDeployCell=0;
		return;
	}
	if (Get_Cell_Ptr()!=Map.Array[cell] || IsDeactivated() || IsInLimbo || IsSinking || IsBeingWarpedOut()) return;
	if (!Class->DeploysInto && (!Can_Deploy_Now() || Manual_Unload_Blocked())) return;
	AutoDeployCell=0;
	Assign_Destination(nullptr);
	QueueMission(MISSION_UNLOAD,false);
}
#endif

void UnitClass::AI(void)
{
#ifdef YR_PATH_BENCHMARK
	PathBench::Traffic::Scope phase(PathBench::Traffic::Unit);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Observations && GameExtensions::PauseForObservation(*this)) return;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (AutoDeployCell) Check_Planned_Deploy();
	if (Class && Class->IsHunterSeeker && AresPowers::SeekerAI(*this)) return;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class && (OperatorDeactivated || PowerDeactivated || Class->AnyOperator ||
		Class->Operators.Any() || Class->PoweredBy.Any())) AresOperator::Update(*this);
#endif
	if (IsDeactivated()) {
		Coord coord = PositionCoord;
		int id = Fetch_ID();
		if ((coord.As_Int() + ::Frame + id) % 30 == 0) {
			Coord spark(coord.X + Random_Pick(-100, 100), coord.Y + Random_Pick(-100, 100), coord.Z);
			new ParticleSystemClass(Rule->DefaultSparkSystem, spark, NULL, NULL, COORD_NONE, NULL);
		}
	}

	if (DrainTarget != NULL) {
		if (::Frame % 16 == 2) {
			if (Get_Cell_Ptr()->Cell_Building() != DrainTarget) {
				FUN_0070FE50();
			}
		}
	}
	if (DrainAnim != NULL && DrainTarget == NULL) {
		FUN_0070FE50();
	}

	if (TemporalTargetingMe != NULL) {
		TemporalTargetingMe->AI();
	}

	if (IsBeingWarpedOut() || IsWarpingIn()) {
		if (::Frame % 24 == 0 && Rule->ChronoSparkle1 != NULL) {
			new AnimClass(Rule->ChronoSparkle1, PositionCoord + Coord(0x78, 0x78, 0), 0, 1, ShapeFlags_Type(0x600), 0, false);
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

	if (DeathCounter != -1) {
		if (DeathCounter++ >= Class->MaxDeathCounter) {
			Explode();
			Mark(MARK_UP);
			Delete_Me();
			return;
		}
	}

	if (CurrentTube >= TUBE_FIRST) {
		Tunnel_AI();
		Update_Radar_Position();
		return;
	}

	FiringSyncDelay = MAX(-1, FiringSyncDelay - 1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (VerifiedLanding && (LiftedUnit<0 || (CurrentMission!=MISSION_UNLOAD && MissionQueue!=MISSION_UNLOAD))) VerifiedLanding=false;
	if (BoardingRider>=0 && (LiftRequest>=0 || CurrentMission==MISSION_UNLOAD || !LowerForCargo())) BoardingRider=-1;
	if (LiftRequest>=0) Update_Lift();
	if (LiftedUnit>=0) GameExtensions::Units::UpdatePayload(*this);
#endif

	if (Class->DeploysInto != NULL && Rule->BuildConst.Is_In_List(Class->DeploysInto)) {
		if (House->IsBaseBuilding && !House->Is_Human_Player() && Session.Type != GAME_NORMAL && House->ConYards.Count() == 0) {
			if (CurrentMission != MISSION_HUNT && CurrentMission != MISSION_UNLOAD) {
				QueueMission(MISSION_HUNT, false);
			}
		}
	}

	if (Ready_To_Next_Mission()) {
		Commence();
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Timer base_cost(FrameCost::UnitBase);
#endif
	BASECLASS::AI();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	base_cost.Stop();
	if (Class->Underwater) Update_Dive();
#endif

	if (Class->CanDisguise && !Class->PermaDisguise) {
		UpdateDisguise();
	}

	if (IsSinking) {
		Coord coord = PositionCoord;
		Set_Coord(coord - Coord(0, 0, 5));
		if (Get_Height_AGL() < -400) {
			RegisterDestruction(NULL);
			Delete_Me();
			return;
		}
		if ((::Frame & 3) == 0) {
			int rx = Random_Pick(-170, 170);
			int ry = Random_Pick(-170, 170);
			coord = PositionCoord + Coord(ry, rx, -Get_Height_AGL());
			new AnimClass(Rule->Wake, coord, 0, 1, ShapeFlags_Type(0x600), 0, false);
		}
	}

	if (!IsActive) {
		return;
	}

	if (Get_Mission() != MISSION_HARVEST) {
		IsHarvesting = false;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FrameCost::Timer fire_cost(FrameCost::UnitFire);
#endif
	Firing_AI();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	fire_cost.Stop();
#endif
	Rotation_AI();

	if (Edge_Of_World_AI()) {
		return;
	}

	if (Class->SmallVisceroid || Class->LargeVisceroid) {
		Visceroid_AI();
	}

	Reload();

	if (Class->MaxPassengers > 0) {
		if (!Door.Is_Door_Closed() && Get_Mission() != MISSION_UNLOAD && Transmit_Message(RADIO_TRYING_TO_LOAD) != RADIO_ROGER) {
			APC_Close_Door();
		}
	}

	if (Ready_To_Next_Mission()) {
		Commence();
	}

	if (Cloak == CLOAKED && Flagged != HOUSE_NONE) {
		Do_Shimmer();
	}

	if ((::Frame & 0xf) == 0) {
		if ((CurrentMission == MISSION_GUARD_AREA || CurrentMission == MISSION_GUARD) && !House->Is_Human_Player() && MissionQueue == MISSION_NONE) {
			if (Strength < Class->MaxStrength && (ArchiveTarget == NULL || CurrentMission == MISSION_GUARD_AREA) && !Class->Harvester && !Class->Weeder) {
				BuildingClass * repair = Find_Unit_Repair_Facility(House, this);
				if (repair != NULL) {
					if (ArchiveTarget == NULL) {
						ArchiveTarget = &Map[Get_Coord()];
					}
					QueueMission(MISSION_ENTER, false);
					Assign_Target(NULL);
					Assign_Destination(repair, true);
				}
			}
		}
	}

	if (Class->Harvester && !House->Is_Human_Player() && ::Frame - CurrentMissionStartTime > 300 && !Locomotion->Is_Moving()) {
		BuildingClass * building = Map[Get_Coord()].Cell_Building();
		if (building != NULL && building->Class->IsRefinery) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Get_Cell() == building->Docking_Coord(this).As_Cell()) {
#else
			if (Get_Cell() == building->Get_Cell() + Cell(3, 1)) {
#endif
				BuildingClass * cb = Map[Get_Coord()].Cell_Building();
				if (HasAnyLink()) {
					Transmit_Message(RADIO_OVER_OUT);
				}
				Assign_Destination(&Map[Nearby_Location(cb)], true);
				QueueMission(MISSION_MOVE, true);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00736990
void UnitClass::Rotation_AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (EMPLockRemaining) return;
#endif
	if (TarCom != NULL && !IsRotating) {
		DirType dir = GetTargetDirection(TarCom);

		if (Class->IsTurretEquipped) {
			WeaponDataStruct const * weapon = GetTurretWeapon();
			if (FUN_0070E240(weapon) && !weapon->Weapon->OmniFire) {
				if (((YRWeaponDataStruct const *)weapon)->TurretLocked) {
					SecondaryFacing.Set_Desired(PrimaryFacing.Current());
				} else {
					SecondaryFacing.Set_Desired(dir);
				}
			}
		} else {
			if (Class->Speed == SPEED_TRACK && NavCom == NULL && !Locomotion->Is_Moving() && PrimaryFacing.Current() == dir) {
				PrimaryFacing.Set_Desired(dir);
			}
		}
	}

	if (Class->TurretSpins) {
		SecondaryFacing.Set_Desired((Dir256)(SecondaryFacing.Current().As_Dir256() + DIR_STEP_32));
	} else {
		IsRotating = false;
		if (Class->IsTurretEquipped) {
			if (SecondaryFacing.Is_Rotating()) {
				if (!Class->TurretSpins) {
					IsRotating = SecondaryFacing.Is_Rotating();
				}
			} else if (TarCom == NULL) {
				bool ready = true;
				if (Frame - LastFireBulletFrame < Rule->GuardAreaTargetingDelay + 5) {
					ready = false;
				}
				if (BunkerLinkedItem != NULL) {
					ready = false;
				}
				if (!(Class->IsSimpleDeployer && Deployed) && ready) {
					WeaponDataStruct const * weapon = GetTurretWeapon();
					bool locked = FUN_0070E240(weapon) && ((YRWeaponDataStruct const *)weapon)->TurretLocked;
					if (NavCom != NULL && !locked
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						&& (Locomotion->Is_Moving_Now() || !JumpjetLocomotionClass::From(Locomotion))
#endif
					) {
						if (!IsAttackedByLocomotor) {
							SecondaryFacing.Set_Desired(GetTargetDirection(NavCom));
						}
					} else {
						SecondaryFacing.Set_Desired(PrimaryFacing.Current());
					}
				}
			}
		}
	}

	if (Class->IsTurretEquipped) {
		TurretIsRotating = SecondaryFacing.Is_Rotating();
	}
}

// FUNCTION: GAMEMD 0x00736C10
bool UnitClass::Edge_Of_World_AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (InOpenToppedTransport && Transporter) return false;
#endif
	if (Get_Mission() == MISSION_GUARD && !Map.In_Radar(Get_Coord()) && IsInPlayfield) {
		if (Team != NULL) {
			Team->IsLeaveMap = true;
		}
		Stun();
		Delete_Me();
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00736CA0
void UnitClass::Reload(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->IsManualReload) return;
#endif
	if (!Class->MobileFire && Locomotion->Is_Moving()) {
		if (ReloadTimer > 0) {
			ReloadTimer = ReloadTimer + 1;
		}
	}
	TechnoClass::Reload();
}

// FUNCTION: GAMEMD 0x00736D50
bool UnitClass::Deploy_To_Fire(void) const
{
	if (Class->DeployToFire) {
		return(true);
	}

	if (Class->DeploysInto != NULL && Class->DeploysInto->IsTickTank) {
		if (!House->Is_Human_Player() && TarCom != NULL) {
			switch (TarCom->What_Am_I()) {
				case RTTI_INFANTRY:
					return(false);

				case RTTI_UNIT:
					if (Map[Get_Coord()].Can_Build_Here()) {
						return(true);
					}
					return(false);

				case RTTI_BUILDING:
					return(false);
			}
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00736DF0
void UnitClass::Firing_AI(void)
{
	if (TarCom != NULL && Get_Class_Weapon_Data(0)->Weapon != NULL) {
		int primary = What_Weapon_Should_I_Use(TarCom);
		FireErrorType ok = Can_Fire(TarCom, primary, true);

		if ((ok == FIRE_OK || ok == FIRE_FACING) && Deploy_To_Fire()) {
			QueueMission(MISSION_UNLOAD, false);
			return;
		}

		switch (ok) {
			case FIRE_ILLEGAL:
				if (Combat_Damage(primary) < 0) {
					AbstractClass * obj = TarCom;
					if (obj != NULL && (obj->AbstractFlags & 2) && obj->Fetch_RTTI() == RTTI_UNIT) {
						if (((ObjectClass *)obj)->HealthRatio >= Rule->ConditionGreen) {
							Assign_Target(NULL);
						}
					} else {
						Assign_Target(NULL);
					}
				}
				break;

			case FIRE_OK:
				if (!Class->IsFireAnim) {
					IsFiring = false;
				}

				if (Class->LargeVisceroid || Class->SmallVisceroid) {
					Animation.Set_Stage(Visceroid_Fire_List[GetTargetDirection(TarCom).As_Dir8()]);
					Animation.Set_Rate(5);
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				GameExtensions::TechnoPolicy::FireBurstNoDelay(*this, TarCom, primary);
#else
				Fire_At(TarCom, primary);
#endif
				break;

			case FIRE_FACING:
				if (!Class->HasTurret && Class->IsTurretEquipped) {
					SecondaryFacing.Set_Desired(GetTargetDirection(TarCom));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				} else if (auto *jet = JumpjetLocomotionClass::From(Locomotion)) {
					jet->Face_Target(GetTargetDirection(TarCom));
#endif
				} else {
					if (NavCom == NULL && !Locomotion->Is_Moving()) {
							PrimaryFacing.Set_Desired(GetTargetDirection(TarCom));
						SecondaryFacing.Set_Desired(PrimaryFacing.Desired());
					}
				}
				break;

			case FIRE_CLOAKED:
				IsFiring = false;
				if (TechnoClass::In_Range(TarCom, primary)) {
					Do_Uncloak(false);
				}
				break;

			case FIRE_RANGE:
			case FIRE_MUST_DEPLOY:
				IsFiring = false;
				break;

			case FIRE_CANT:
				if (SpawnManager != NULL) {
					SpawnManager->ResetTarget();
				}
				break;
		}

		if (Class->IsGattling && (ok == FIRE_OK || ok == FIRE_REARM || ok == FIRE_FACING || ok == FIRE_ROTATING)) {
			GattlingRateUp(1);
		} else if (Techno_Type_Class()->IsGattling) {
			GattlingRateDown(1);
		}

		if (Techno_Type_Class()->IsGattling) {
			if (FUN_0070DDF0() > 0) {
				TurretAnimFrame++;
			}
		} else if (ok == FIRE_OK || ok == FIRE_REARM) {
			TurretAnimFrame++;
		}
		return;
	}

	if (Techno_Type_Class()->IsGattling) {
		GattlingRateDown(1);
	}
	if (Techno_Type_Class()->IsGattling && FUN_0070DDF0() > 0) {
		TurretAnimFrame++;
	}
}

// FUNCTION: GAMEMD 0x00737180
void UnitClass::Visceroid_AI(void)
{
	Cell cell = PositionCell;
	int stage = Animation.Fetch_Stage();

	if (stage >= 90) {
		if (stage % 5 == 4) {
			Animation.Set_Stage(TICKS_PER_SECOND * 2 * Random_Pick(0, 2));
			Animation.Set_Rate(1);
		}
		return;
	}

	if (stage % 30 == 29) {
		Animation.Set_Stage(TICKS_PER_SECOND * 2 * Random_Pick(0, 2));
	}
	Animation.Set_Rate(1);

	if (!Locomotion->Is_Moving()) {
		if (Class->SmallVisceroid) {
			FacingType facing = FACING_NW;
			for (int i = 0; i < FACING_COUNT; i++) {
				facing = FacingType(unsigned(facing + FACING_45) % FACING_COUNT);
				FacingType f2 = facing;
				Cell adjacent = ::Adjacent_Cell(cell, f2);
				CellClass * cellptr = &Map[adjacent];
				ObjectClass * occupier = cellptr->Cell_Occupier();
				if (occupier != NULL && occupier->Fetch_RTTI() == RTTI_UNIT && ((UnitClass *)occupier)->Class->SmallVisceroid) {
					UnitClass * visceroid = (UnitClass *)occupier;
					if (visceroid->NavCom == NULL && visceroid->TarCom == NULL) {
						visceroid->Assign_Destination(this);
						VisceroidFacing = -1;
					}
					return;
				}
			}
		}

		if (NavCom == NULL && TarCom == NULL) {
			FacingType dir;
			if (VisceroidFacing != -1 && Random_Pick(0, 2) != 0) {
				dir = (FacingType)VisceroidFacing;
			} else {
				dir = Random_Pick(FACING_FIRST, FacingType(FACING_COUNT - 1));
				VisceroidFacing = dir;
			}
			Cell adjacent = ::Adjacent_Cell(cell, dir);
			CellClass * cellptr = &Map[adjacent];
			if (Can_Enter_Cell(cellptr, dir, Get_Cell_Height(), &Map[cell]) == MOVE_OK) {
				Assign_Destination(cellptr);
			} else {
				VisceroidFacing = -1;
			}
		}
	}
}

static inline bool _Has_Room(int maxpass, CargoClass const & cargo, RadioClass * from)
{
	return cargo.GetTotalSize() + from->Techno_Type_Class()->Size <= maxpass;
}

// FUNCTION: GAMEMD 0x00737430
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static Dir256 Unload_Facing(RadioClass *contact)
{
	auto *dock = contact && contact->Fetch_RTTI() == RTTI_BUILDING ? static_cast<BuildingClass *>(contact) : nullptr;
	return dock && dock->Class->IsDockUnload ? static_cast<Dir256>(dock->Class->DockUnloadFacing * 8) : DIR_E;
}

static BuildingClass *Unload_Building(UnitClass *unit)
{
	auto *contact = unit->FUN_0065AD30(0);
	if (contact && contact->RTTI == RTTI_BUILDING) return static_cast<BuildingClass *>(contact);
	return Map[unit->Get_Cell() + AdjacentCell[FACING_W]].Cell_Building();
}
#endif
RadioMessageType UnitClass::Receive_Message(RadioClass * from, RadioMessageType message, RadioMessageParam & param)
{
	int maxpass;

	switch (message) {

		case RADIO_WANT_RIDE:
			if (IsBeingWarpedOut()) {
				return(RADIO_STATIC);
			}
			if (Map[Destination_Coord()].IsUnderBridge && !Is_Moving_Onto_Bridge()) {
				return(RADIO_NEGATIVE);
			}
			if (Get_Mission() == MISSION_UNLOAD) {
				return(RADIO_NEGATIVE);
			}
			if (IsTethered) {
				return(RADIO_NEGATIVE);
			}
			if (CurrentTube != TUBE_NONE) {
				return(RADIO_NEGATIVE);
			}
			return(RADIO_ROGER);

		case RADIO_HOLD_STILL:
			BASECLASS::Receive_Message(from, message, param);
			Assign_Destination(NULL, true);
			Assign_Target(NULL);
			QueueMission(MISSION_SLEEP, false);
			Clear_Navigation_List();
			if (!IsTethered || FUN_0065AD30(0) == NULL) {
				Transmit_Message(RADIO_HELLO, from);
				Transmit_Message(RADIO_TETHER);
			}
			return(RADIO_ROGER);

		case RADIO_CAN_LOAD:
			if ((Class->MaxPassengers != 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				|| GameExtensions::Counters::Slots::Carrier(*this)
#endif
				) && from != NULL && House->Is_Ally(from)) {
				if (IsBeingWarpedOut()) {
					return(RADIO_STATIC);
				}
				if (Get_Cell_Ptr()->Cell_Building()) {
					return(RADIO_STATIC);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const bool keep=GameExtensions::Units::KeepControl();
				auto* passenger=static_cast<TechnoClass*>(from);
				bool loadable = (!passenger->IsMindControlled() || keep)
					&& !((from->AbstractFlags & 4) && ((FootClass *)from)->ParasiteEatingMe != NULL)
					&& (!(passenger->CaptureManager && passenger->CaptureManager->IsControllingSomething()) ||
						(keep && MindControlledBy==passenger));
#else
				bool loadable = !((TechnoClass *)from)->IsMindControlled()
					&& !((from->AbstractFlags & 4) && ((FootClass *)from)->ParasiteEatingMe != NULL)
					&& !(((TechnoClass *)from)->CaptureManager != NULL && ((TechnoClass *)from)->CaptureManager->IsControllingSomething());
#endif
				if (!loadable) {
					return(RADIO_STATIC);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (from && GameExtensions::Counters::HasRoom(*this,from)) {
#else
				if (_Has_Room(Class->MaxPassengers, Cargo, from) && from->Techno_Type_Class()->Size <= Class->SizeLimit) {
#endif
					return(RADIO_ROGER);
				}
				return(RADIO_NEGATIVE);
			}
			return(RADIO_STATIC);

		case RADIO_BACKUP_NOW:
			BASECLASS::Receive_Message(from, message, param);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!IsRotating && PrimaryFacing.Current().As_Dir256() != Unload_Facing(from)) {
				DirType facing(Unload_Facing(from));
				Locomotion->Do_Turn((DirStruct &)facing);
#else
			if (!IsRotating && PrimaryFacing.Current() != DIR_E) {
				Locomotion->Do_Turn((DirStruct &)DirType(DIR_E));
#endif
			} else {
				if (!Locomotion->Is_Moving()) {
					TechnoClass * whom = FUN_0065AD30(0);
					if (IsTethered && whom != NULL) {
						if (whom->Fetch_RTTI() == RTTI_BUILDING && Get_Mission() == MISSION_ENTER) {
							Transmit_Message(RADIO_IM_IN, whom);
						}
					}
				}
			}
			return(RADIO_ROGER);

		case RADIO_IM_IN:
			maxpass = Class->MaxPassengers;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if ((Class->PassengersBySize ? Cargo.GetTotalSize() : Cargo.How_Many()) == maxpass) {
#else
			if (Cargo.GetTotalSize() == maxpass) {
#endif
				APC_Close_Door();
			}
			return(RADIO_ATTACH);

		case RADIO_DOCKING:
			if ((Locomotion->Is_Moving() || NavCom != NULL) && CurrentMission == MISSION_MOVE) {
				return(RADIO_NEGATIVE);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!from || !GameExtensions::Counters::HasRoom(*this,from)) return RADIO_NEGATIVE;
			if (FUN_0065AD30(0) != from && !HasAnyLink()) Transmit_Message(RADIO_HELLO, from);
#else
			if (FUN_0065AD30(0) != from) {
				if (_Has_Room(Class->MaxPassengers, Cargo, from) && from->Techno_Type_Class()->Size <= Class->SizeLimit) {
					if (!HasAnyLink()) {
						Transmit_Message(RADIO_HELLO, from);
					}
				} else {
					return(RADIO_NEGATIVE);
				}
			}
#endif

			if (NavCom == NULL) {
				Cell cell = Get_Cell();
				CellClass * cellptr = &Map[cell];
				int zone1 = Map.Get_Cell_Zone(&LastAdjacencyCell, from->Techno_Type_Class()->MZone);
				int zone2 = -1;
				if (from != NULL && (from->AbstractFlags & 4)) {
					zone2 = Map.Get_Cell_Zone(&((FootClass *)from)->LastAdjacencyCell, from->Techno_Type_Class()->MZone);
				}
				if (zone1 != zone2) {
					Assign_Destination(from, true);
					return(RADIO_DOCKING);
				}
				if (NavCom == NULL && cellptr->Land_Type() == 2) {
					Assign_Destination(from, true);
					return(RADIO_DOCKING);
				}
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			{
#else
			if (Class->MaxPassengers > 0 && _Has_Room(Class->MaxPassengers, Cargo, from)
				&& from->Techno_Type_Class()->Size <= Class->SizeLimit) {
#endif
				BASECLASS::Receive_Message(from, message, param);

				if (!Locomotion->Is_Moving() && !IsRotating && !IsTethered) {
					if (Transmit_Message(RADIO_NEED_TO_MOVE, from) == RADIO_ROGER) {
						param = (RadioMessageParam)this;
						if (Transmit_Message(RADIO_MOVE_HERE, param, from) != RADIO_ROGER) {
							Transmit_Message(RADIO_OVER_OUT, from);
						}
					}
				}
				return(RADIO_ROGER);
			}
			break;

		case RADIO_RUN_AWAY:
			if (Class->Harvester || Class->Weeder) {
				if (IsDumping) {
					IsDumping = false;
					Scatter(COORD_NONE, true);
					QueueMission(MISSION_HARVEST, false);
					if (Ready_To_Next_Mission()) {
						Commence();
					}
				}
			}
			break;

		case RADIO_OVER_OUT:
			if (Get_Mission() == MISSION_RETURN) {
				QueueMission(MISSION_GUARD, false);
			}
			BASECLASS::Receive_Message(from, message, param);
			return(RADIO_ROGER);
	}
	return(BASECLASS::Receive_Message(from, message, param));
}

// FUNCTION: GAMEMD 0x00737BA0
bool UnitClass::Unlimbo(Coord const & coord, Dir256 dir)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Common::Engine::WorldChange change(*this, YR::Common::ObjectEvent::EnteredWorld);
#endif
	if (BASECLASS::Unlimbo(coord, dir)) {
		SecondaryFacing.Set(dir);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Give disk-backed movement variants a head start before the first order.
		if (Class->MoveSound.Count()) AudioPrefetch::PrimeMove(Class->MoveSound[0]);
		if (!IsInPlayfield && IsCloakable && Can_Cloak(false)) {
#else
		if (IsCloakable && !IsInPlayfield) {
#endif
			Cloak = CLOAKED;
		}

		if (Class->SmallVisceroid || Class->LargeVisceroid) {
			Animation.Set_Stage(Random_Pick(0, 29));
			Animation.Set_Rate(1);
		} else {
			Animation.Set_Stage(0);
			Animation.Set_Rate(0);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		change.Commit();
#endif
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00737C90
ResultType UnitClass::Take_Damage(int & damage, int distance, WarheadTypeClass const * warhead, TechnoClass * source, bool forced, bool no_crew, HouseClass * source_house)
{
	bool select = (IsSelected && House->Is_Player_Control());

	if (!forced) {
		TechnoClass * contact = FUN_0065AD30(0);
		if (contact != NULL && contact->Fetch_RTTI() == RTTI_BUILDING) {
			BuildingTypeClass const * factory = ((BuildingClass *)contact)->Class;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Exit protection belongs to land factories. A shipyard also uses IsWeaponsFactory.
			if (factory->IsWeaponsFactory && !factory->Naval && Map[Get_Coord()].Cell_Building() == contact) {
#else
			if (factory->IsWeaponsFactory && Map[Get_Coord()].Cell_Building() == contact) {
#endif
				return(RESULT_NONE);
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int beforeHit=Strength;
#endif
	ResultType res = BASECLASS::Take_Damage(damage, distance, warhead, source, forced, no_crew, source_house);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (res!=RESULT_ALREADY_DESTROYED && res!=RESULT_DESTROYED && Strength!=beforeHit && Class->Underwater) {
		const auto* cfg=GameExtensions::Units::Traits(Class->IniName);
		const auto* api=GameExtensions::Units::Policy();
		if (cfg && (cfg->flags&YR_DIVE_ENABLE) && api && api->dive) {
			int visible=0,hold=0;
			api->dive(cfg,nullptr,warhead ? warhead->Name() : nullptr,beforeHit-Strength,&visible,&hold);
			if (visible>0 && Cloak==CLOAKED) Do_Uncloak(true);
			if (int(CloakDelay)<visible) CloakDelay=visible;
			if (cfg->dive_depth>0 && hold>SurfaceDelay) SurfaceDelay=hold;
		}
	}
#endif

	if (res == RESULT_ALREADY_DESTROYED) {
		return(res);
	}

	if (res == RESULT_DESTROYED) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Units::DetachDeadPayload(*this);
#endif
		if (BunkerLinkedItem != NULL) {
			As_Building(BunkerLinkedItem)->ClearBunker();
		}

		if (Class->DeathFrames > 0) {
			if (DeathCounter == -1) {
				DeathCounter = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!warhead || !warhead->SuppressUnitLost) Death_Announcement(source);
#else
				Death_Announcement(source);
#endif
			}
			Strength = 1;
			IsActive = true;
		} else if (Class->Naval && !Class->Underwater && !Class->Organic && Class->Weight >= Rule->ShipSinkingWeight && Get_Cell_Ptr()->Land_Type() == LAND_WATER && !WarpingOut) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!warhead || !warhead->SuppressUnitLost) Death_Announcement(source);
#else
			Death_Announcement(source);
#endif
			Strength = 1;
			IsActive = true;
			IsSinking = true;
			Stun();
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!warhead || !warhead->SuppressUnitLost) Death_Announcement(source);
#else
			Death_Announcement(source);
#endif
			if (HeightAGL <= 10 && IsToExplode && Map[Get_Coord()].Land_Type() == LAND_WATER) {
				new AnimClass(Rule->Wake, PositionCoord);
				new AnimClass(Rule->SplashList[Rule->SplashList.Count() - 1], PositionCoord + Coord(0, 0, 5));
			} else {
				Explode();
			}
		}

		Mark(MARK_UP);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Spawn_Survivors(source, forced, no_crew, select);
#else
		if (Class->OpenTopped) {
			MarkPassengersAsExited();
		}

		if (HeightAGL > 208) {
			Kill_Cargo(source);
		}

		if (!Class->Crashable) {
			while (Cargo.Is_Something_Attached()) {
				FootClass * object = RemoveFirstPassenger();
				if (object == NULL) break;

				bool canenter;
				MoveType mt = object->Can_Enter_Cell(&Map[Get_Coord()]);
				if (mt == MOVE_OK || mt == MOVE_MOVING_BLOCK) {
					canenter = true;
				} else {
					canenter = false;
				}
				ScenarioInit++;
				object->IsOnBridge = IsOnBridge;

				Coord coord = PositionCoord;
				coord.Z = Get_Cell_Ptr()->Center_Coord().Z;
				if (IsOnBridge) {
					coord = As_Coord();
				}

				if (!forced && !IsToExplode && canenter && object->Unlimbo(coord, PrimaryFacing.Current().As_Dir256())) {
					object->Transporter = NULL;
					if (Class->OpenTopped && House != object->House) {
						object->Assign_Target(NULL);
					}
					object->Scatter(COORD_NONE, true);
					if (!object->House->Is_Human_Player()) {
						if (Team != NULL) {
							Team->AddMember(object, false);
						} else {
							object->QueueMission(MISSION_HUNT, false);
						}
					}
					if (select) object->Select();
				} else {
					object->RegisterDestruction(source);
					object->Delete_Me();
				}
				ScenarioInit--;
			}
		}

		bool make_crew = false;
		bool make_infiltrator = false;
		InfantryClass * i = NULL;

		if (EnteredByInfType == -1) {
			if (!no_crew && Class->IsCrew && Class->MaxPassengers == 0) {
				if (Scen->RandomNumber(0, 0x7FFFFFFE) * (1.0 / 2147483646.0) < Rule->CrewEscape) {
					if (EnteredByInfType != -1) {
						make_infiltrator = true;
					} else {
						make_crew = true;
					}
				}
			}
		} else {
			make_infiltrator = true;
		}

		if (make_infiltrator) {
			i = new InfantryClass(InfantryTypes[EnteredByInfType], House);
		}

		if (make_crew) {
			InfantryTypeClass const * crew = Crew_Type();
			if (crew) {
				i = new InfantryClass(crew, House);
			}
		}

		if (i != NULL) {
			i->IsOnBridge = IsOnBridge;
			if (i->Unlimbo(PositionCoord, DIR_N)) {
				i->Strength = Scen->RandomNumber(5, i->Class->MaxStrength / 2);
				i->Scatter(COORD_NONE, true);
				if (!House->Is_Human_Player()) {
					i->QueueMission(MISSION_HUNT, false);
				} else {
					i->QueueMission(MISSION_GUARD, false);
				}
				if (select) i->Select();
				if (Tag != NULL && Tag->Is_To_Inherit()) i->Attach_Tag(Tag);
			} else {
				delete i;
			}
		}

#endif
		if (Class->CarriesCrate && (Scen->IsTruckCrate && !Class->IsTrain || Scen->IsTrainCargo && Class->IsTrain)) {
			Cell cell = Map.Nearby_Location(Get_Cell(), SPEED_TRACK, -1, MZONE_NORMAL, false, Point2D(1, 1), true);
			if (cell != CELL_NONE && Session.Options.Goodies) {
				Map.PlacePowerupCrate(cell, 20);
			}
		}

		if (Class->Crashable) {
			if (!Crash(NULL)) {
				Delete_Me();
			}
		} else if (!IsSinking) {
			Delete_Me();
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (res != RESULT_NONE && Class->Harvester && House == PlayerPtr && (!warhead || warhead->Malicious)) {
#else
		if (res != RESULT_NONE && Class->Harvester && House == PlayerPtr) {
#endif
			if (RadarEventClass::Create(RADAREVENT_HARVESTER_ATTACKED, Destination_Coord().As_Cell())) {
				VoxClass::Play("EVA_OreMinerUnderAttack", -1, -1);
			}
		}

		if (Team == NULL && source != NULL && !IsTethered && !House->Is_Ally(source) && !House->Is_Human_Player()) {
			if (Should_Crush_It(source)) {
				Assign_Destination(source);
				QueueMission(MISSION_MOVE, false);
			} else if (Class->Harvester || Class->Weeder) {
				if (Pip_Count() > 0 && Get_Health_Ratio() <= Rule->ConditionYellow) {
					BuildingClass * building = NULL;
					for (int d = 0; d < Class->Dock.Count(); d++) {
						building = FindNearestDockBuilding((BuildingTypeClass *)Class->Dock[d], 0, 0);
						if (building != NULL) {
							break;
						}
					}
					if (building != NULL && !ContainsLink(building) && Transmit_Message(RADIO_HELLO, building) == RADIO_ROGER) {
						QueueMission(MISSION_ENTER, false);
					}
				}
			}
		}
	}
	return(res);
}

static void Shake_On_Explosion(int strength)
{
	if (strength > Rule->ShakeScreen) {
		int shakes = strength / (Rule->ShakeScreen / 2) + 3;
		Shake_The_Screen(MIN(shakes, 6));
	}
}

// FUNCTION: GAMEMD 0x00738680
void UnitClass::Explode(void)
{
	if (Class->Explosion.Count() > 0) {
		AnimTypeClass const * anim = Class->Explosion.Pick(Scen->RandomNumber);

		if (Class->IsExploding || Has_Ability(ABILITY_EXPLODES)) {
			if (Class->MaxAmmo == -1 || Ammo > 0) {
				anim = Class->Explosion[Class->Explosion.Count() - 1];
			}
		}

		new AnimClass(anim, PositionCoord);

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		// The game sums the cargo power here without applying area damage.
		if (Storage.Get_Total_Amount() > 0 && Rule->IsExplosiveHarvester && !Scen->Special.IsHarvesterImmune) {
			int power = 0;
			for (int i = 0; i < Tiberiums.Count(); i++) {
				power += Storage.Get_Amount(i) * Tiberiums[i]->Power;
			}
		}

#endif
		Shake_On_Explosion(Class->MaxStrength);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Rule->IsExplosiveHarvester && !Scen->Special.IsHarvesterImmune &&
		(Rule->TiberiumExplosiveWarhead || Rule->TiberiumExplosiveAnim)) {
		// StorageClass has four independent cargo slots, including fractional bails.
		double power = 0;
		for (int slot = 0; slot < 4 && slot < Tiberiums.Count(); ++slot)
			power += trunc(double(Storage.Get_Amount(slot)) * Tiberiums[slot]->Power);
		if (power > 0) {
			const Coord pos = PositionCoord;
			if (Rule->TiberiumExplosiveWarhead) Explosion_Damage(pos, power > INT_MAX ? INT_MAX : int(power),
				this, Rule->TiberiumExplosiveWarhead, false);
			if (Rule->TiberiumExplosiveAnim)
				new AnimClass(Rule->TiberiumExplosiveAnim, pos, 0, 1, ShapeFlags_Type(0x2600), -15, false);
		}
	}
#endif

	if (Class->DestroyAnim.Count() > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AnimTypeClass const * anim = Class->DestroyAnim.Random_Pick(Scen->RandomNumber);
#else
		AnimTypeClass const * anim = Class->DestroyAnim.Pick(Scen->RandomNumber);
#endif
		new AnimClass(anim, PositionCoord);
	}
}

// FUNCTION: GAMEMD 0x00738890
bool UnitClass::Active_Click_With(ActionType action, ObjectClass * object, bool is_waypoint)
{
	ActionType what = What_Action(object, is_waypoint);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (what==ACTION_TOTE) return Player_Assign_Mission(MISSION_MOVE,nullptr,object);
#endif
	if (action != what) {
		action = what;
		switch (action) {
			case ACTION_SABOTAGE:
			case ACTION_CAPTURE:
				action = ACTION_ATTACK;
				break;

			case ACTION_ENTER:
				action = ACTION_MOVE;
				break;

			default:
				break;
		}
	}

	if (action == ACTION_HEAL || action == ACTION_GREPAIR) {
		action = ACTION_ATTACK;
	}

	if (object == this && (action == ACTION_NOMOVE || action == ACTION_ATTACK)) {
		return(false);
	}

	if (TechnoClass::Berzerk) {
		return(false);
	}

	return(BASECLASS::Active_Click_With(action, object, is_waypoint));
}

// FUNCTION: GAMEMD 0x00738910
bool UnitClass::Active_Click_With(ActionType action, Cell const & cell, Cell const & cell2, bool is_waypoint)
{
	if (Deployed && What_Action(cell, false, is_waypoint) == ACTION_NOMOVE) {
		return(false);
	}
	if (TechnoClass::Berzerk) {
		return(false);
	}
	return(BASECLASS::Active_Click_With(action, cell, cell2, is_waypoint));
}

// FUNCTION: GAMEMD 0x00738970
bool UnitClass::Enter_Idle_Mode(bool initial, bool resume_waypoint)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DriverKilled) {
		Guard();
		return true;
	}
#endif
	MissionType order;
	bool res = BASECLASS::Enter_Idle_Mode(initial, resume_waypoint);

	if (HaveMegaMission() || Get_Mission() == MISSION_WAIT) {
		return(res);
	}

	if (LocomotorTarget != NULL) {
		ReleaseLocomotor(true);
	}

	if (Get_Mission() == MISSION_MOVE && NavCom == NULL && PositionCoord == PositionCell.As_Coord()) {
		Transmit_Message(RADIO_OVER_OUT);
	}

	Handle_Navigation_List();

	if (NavCom != NULL) {
		order = MISSION_MOVE;
	} else if (Class->Harvester || Class->Weeder) {
		if (HasAnyLink() || Get_Mission() == MISSION_HARVEST || MissionQueue == MISSION_HARVEST) {
			return(res);
		}
		order = MISSION_HARVEST;
		if (!initial && House->Is_Human_Player()) {
			if (Map[Get_Coord()].Land_Type() != (Class->Harvester ? LAND_TIBERIUM : LAND_WEEDS)) {
				order = MISSION_GUARD;
			}
		}
		Assign_Target(NULL);
		Assign_Destination(NULL);
	} else if (!Is_Weapon_Equipped()) {
		if (IsALoaner && Class->Max_Passengers() > 0 && Cargo.Is_Something_Attached() && Team == NULL) {
			order = MISSION_UNLOAD;
		} else {
			if (IsDeploying) {
				return(res);
			}
			if (CurrentMission == MISSION_UNLOAD && Class->DeploysInto != NULL) {
				return(res);
			}
			if (CurrentMission == MISSION_GUARD_AREA) {
				return(res);
			}
			order = MISSION_GUARD;
			Assign_Target(NULL);
			Assign_Destination(NULL);
		}
	} else {
		if (Get_Mission() == MISSION_GUARD || Get_Mission() == MISSION_GUARD_AREA) {
			return(res);
		}
		if (Get_Mission() != MISSION_NONE && (Current_Mission_Control().IsParalyzed || Current_Mission_Control().IsZombie)) {
			return(res);
		}
		if (House->IQ < Rule->IQGuardArea && !Has_Ability(ABILITY_GUARD_AREA) && !Class->DefaultToGuardArea || Team != NULL || SlaveOwner != NULL || SlaveManager != NULL) {
			order = MISSION_GUARD;
		} else {
			order = MISSION_GUARD_AREA;
		}
	}

	if (order == MISSION_GUARD_AREA && BunkerLinkedItem != NULL) {
		order = MISSION_GUARD;
	}

	TechnoClass * contact = FUN_0065AD30(0);
	if (CurrentMission == MISSION_ENTER && contact != NULL && contact->Fetch_RTTI() == RTTI_BUILDING) {
		BuildingClass * building = (contact->Fetch_RTTI() == RTTI_BUILDING) ? (BuildingClass *)contact : NULL;
		if (building->Class->Bunker && Get_Cell_Ptr()->Cell_Building() != contact) {
			return(res);
		}
	}

	if (CurrentMission != MISSION_PATROL && CurrentMission != MISSION_GUARD_AREA && CurrentMission != MISSION_UNLOAD && CurrentMission != MISSION_EATEN) {
		QueueMission(order, false);
	}
	return(res);
}

// FUNCTION: GAMEMD 0x00738D30
bool UnitClass::Goto_Clear_Spot(void)
{
	if (!Class->DeploysInto) {
		return(true);
	}

	Mark(MARK_UP);

	if (!(Rule->BuildConst.Is_In_List(Class->DeploysInto) && Owner_HouseClass()->ShipYardConst_1F1)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto canDeploy=[this](Cell center) {
			auto* type=GameExtensions::Placing::Deployment(*this,center);
			if (!type || !Map.In_Radar(center)) return false;
			const Cell origin=type->Width()>2 || type->Height(false)>2 ? Adjacent_Cell(center,FACING_NW) : center;
			return type->Legal_Placement(origin,nullptr);
		};
		if (NavCom == NULL && canDeploy(Center_Coord().As_Cell())) {
#else
		if (NavCom == NULL && Class->DeploysInto->Legal_Placement(Adjacent_Cell(Center_Coord().As_Cell(), FACING_NW), NULL)) {
#endif
			Mark(MARK_DOWN);
			return(true);
		} else if (NavCom == NULL) {
			static Cell _offsets[] = {
				Cell(+0, -1),
				Cell(+0, -2),
				Cell(+1, -2),
				Cell(-1, -2),
				Cell(+0, -3),
				Cell(+1, -3),
				Cell(-1, -3),
				Cell(+2, -3),
				Cell(-2, -3),
				Cell(+0, -4),
				Cell(+1, -4),
				Cell(-1, -4),
				Cell(+2, -4),
				Cell(-2, -4),
				Cell(+0, +1),
				Cell(+0, +2),
				Cell(+1, +2),
				Cell(-1, +2),
				Cell(+0, +3),
				Cell(+1, +3),
				Cell(-1, +3),
				Cell(+2, +3),
				Cell(-2, +3),
				Cell(+0, +4),
				Cell(+1, +4),
				Cell(-1, +4),
				Cell(+2, +4),
				Cell(-2, +4),
				Cell(-1, +0), Cell(-2, +0), Cell(-3, +0), Cell(-4, +0),
				Cell(+1, +0), Cell(+2, +0), Cell(+3, +0), Cell(+4, +0)
			};

			for (int i = 0; i < ARRAY_SIZE(_offsets); i++) {
				Cell cell;
				cell = Get_Cell() + _offsets[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (canDeploy(cell)) {
#else
				Cell check_cell = Adjacent_Cell(cell, FACING_NW);
				if (Class->DeploysInto->Legal_Placement(check_cell, NULL)) {
#endif
					Assign_Destination(&Map[cell]);
					break;
				}
			}
		}
	} else {
		if (NavCom == NULL) {
			Cell found = Map.Nearby_Location(Get_Cell(), SPEED_FLOAT, -1, MZONE_NORMAL, false, Point2D(((BuildingTypeClass const *)House->FirstBuildableFromArray(Rule->Shipyard))->Width() + 1, ((BuildingTypeClass const *)House->FirstBuildableFromArray(Rule->Shipyard))->Height(false) + 1), false, false, false, true);

			found = Map.Nearby_Location(found, SPEED_TRACK, -1, MZONE_NORMAL, false, Point2D(((BuildingTypeClass const *)House->FirstBuildableFromArray(Rule->BuildConst))->Width() + 1, ((BuildingTypeClass const *)House->FirstBuildableFromArray(Rule->BuildConst))->Height(false) + 1), false, false, false, true);
			if (found != CELL_NONE) {
				Assign_Destination(&Map[found]);
			}
			Owner_HouseClass()->ShipYardConst_1F1 = false;
		}
	}
	Mark(MARK_DOWN);

	if (NavCom == NULL && !House->Is_Human_Player()) {
		Scatter(COORD_NONE);
	}

	return(false);
}

// SYNTHETIC: GAMEMD 0x007393B0 SYMBOL
// _$E286

// FUNCTION: GAMEMD 0x007393C0
bool UnitClass::Try_To_Deploy(void)
{
	if (Can_Deploy_Now()) {
		if (NavCom == NULL && !Locomotion->Is_Moving()) {
			if (Class->DeploysInto != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                auto* deployType=GameExtensions::Placing::Deployment(*this,PositionCell);
#else
                auto* deployType=Class->DeploysInto;
#endif
				Mark(MARK_UP);
				Locomotion->Mark_All_Occupation_Bits(MARK_UP);
				Cell cell;
				Cell ncell = PositionCell;
				if (deployType->Width() <= 2 && deployType->Height(false) <= 2) {
					cell = ncell;
				} else {
					cell = Adjacent_Cell(ncell, FACING_NW);
				}
				if (!deployType->Legal_Placement(cell, NULL)) {
					if (House->Is_Player_Control() && !Class->ResourceGatherer) {
						VoxClass::Play("EVA_CannotDeployHere", -1, -1);
					}
					if (!House->Is_Human_Player()) {
						deployType->Flush_For_Placement(cell, House);
					}
					Locomotion->Mark_All_Occupation_Bits(MARK_DOWN);
					Mark(MARK_DOWN);
					IsDeploying = false;
					QueueMission(MISSION_GUARD, false);
					return(false);
				}
				Locomotion->Mark_All_Occupation_Bits(MARK_DOWN);
				Mark(MARK_DOWN);

				Dir256 dfacing = deployType->Deploy_Facing();
				if (PrimaryFacing.Current().As_Dir256() != dfacing) {
					if (!Locomotion->Is_Moving_Now()) {
						Locomotion->Do_Turn((DirStruct &)DirType(dfacing));
					}
					Transmit_Message(RADIO_OVER_OUT);
					IsDeploying = true;
					return(true);
				}

				bool selected = IsSelected;

				Mark(MARK_UP);
				Locomotion->Mark_All_Occupation_Bits(MARK_UP);
				BuildingClass * building = new BuildingClass(deployType, House);
				if (building != NULL) {
					building->QueueMission(MISSION_CONSTRUCTION, false);
					if (building->Unlimbo(Coord(cell), DIR_N)) {

						Transmit_Message(RADIO_OVER_OUT);

						for (int i = 0; i < Technos.Count(); i++) {
							TechnoClass * techno = Technos[i];
							if (techno->TarCom != NULL && techno->TarCom->Fetch_RTTI() == RTTI_UNIT && techno->TarCom == this) {
								if (techno->IsActive && techno != this && techno != building) {
									if (building->Class->IsConstructionYard && techno->Fetch_RTTI() == RTTI_INFANTRY && ((InfantryTypeClass const *)techno->Techno_Type_Class())->IsVehicleThief) {
										techno->Assign_Target(NULL);
									} else {
										techno->Assign_Target(building);
									}
								}
							}
						}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						YR::Common::Conversion::Engine::CommitLinks({*this, *building, *Class});
#else
						building->Group = Group;
						building->Veterancy = Veterancy;
#endif

						if (!building->House->Is_Player_Control()) {
							building->IsToRebuild = true;
							building->IsToRepair = true;
						}

						if (building->Class->IsArtillary || building->Class->IsTickTank) {
							building->BarrelPitch.Set(DirType(0x4000));
						}

						building->Assign_Target(TarCom);

						building->Revealed(House);

						building->IsReadyToCommence = true;

						if (!House->Is_Human_Player() && building->Class->IsConstructionYard && Session.Type != GAME_NORMAL) {
							Cell center = building->PositionCoord.As_Cell();
							House->Set_Base_Spawn_Cell(center);
							House->Begin_Construction();
							House->Base.Nodes[0].CellID = center;
							House->Base.PlacementCenter = center;
							House->IsStarted = true;
							House->IsAITriggersOn = true;
							House->IsBaseBuilding = true;
							House->FUN_0050C920();
						}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						building->Set_Health_Ratio(HealthRatio);
#else
						building->Strength = HealthRatio * building->Class->MaxStrength;
						building->Strength = MAX(building->Strength, 1);
#endif
						building->EstimatedHealth = building->Strength;

						if (SlaveManager != NULL) {
							SlaveManager->FUN_006B0D10();
							SlaveManager->SetOwner(building);
						}

						building->QueuedVoiceSoundController = QueuedVoiceSoundController;
						building->QueuedVoiceIndex = QueuedVoiceIndex;
						building->PlayingVoiceIndex = PlayingVoiceIndex;
						QueuedVoiceSoundController.SetEvent(NULL, NULL);
						QueuedVoiceIndex = -1;
						PlayingVoiceIndex = -1;

						bool feedback = AllowVoice;
						AllowVoice = false;
						if (selected) building->Select();
						AllowVoice = feedback;

						Stun();

						if (Tag != NULL) {
							building->Attach_Tag(Tag);
							Tag->AttachCount--;
							Tag = NULL;
						}

						if (Techno_Type_Class()->DeploySound != -1) {
							VocClass::PlayAt(Techno_Type_Class()->DeploySound, Coord(Position), NULL);
						}

						Delete_Me();
						return(true);
					} else {
						delete building;
					}
				}
				Locomotion->Mark_All_Occupation_Bits(MARK_DOWN);
				Mark(MARK_DOWN);
				IsDeploying = false;
			}
		}
	} else {
		IsDeploying = false;
	}
	return(false);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Can_Convert_Here(UnitClass const &unit)
{
	auto const *to = unit.Class->Conversion.Deploy;
	if (!to || to->Speed == SPEED_NONE || to->MZone == MZONE_NONE) return true;
	auto *cell = unit.Get_Cell_Ptr();
	return cell && cell->Is_Clear_To_Move(to->Speed, true, true, -1, to->MZone,
		unit.IsOnBridge ? cell->Height + BRIDGE_CELL_HEIGHT : cell->Height, unit.IsOnBridge);
}
#endif

// FUNCTION: GAMEMD 0x00739AC0
void UnitClass::Deploy(void)
{
	if (Class->IsSimpleDeployer) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Deployed) return;
		if (Class->Conversion.Deploy && !Deploying && (WarpingOut || !Can_Convert_Here(*this))) return;
		if (Class->DeployToLand && Get_Height_AGL() > 0) {
			InAir = true;
			return;
		}
		InAir = false;
		// The attached animation's expiry callback clears DeployAnim. Waiting
		// for it also handles variable playback rates and skipped frames.
		if (Deploying && Class->Conversion.Deploy) {
			if (!DeployAnim) {
				Deploying = false;
				Deployed = true;
			}
			return;
		}
#else
		if (Get_Height_AGL() > 0 && !Techno_Type_Class()->DeployToLand) {
			return;
		}
		if (Deployed) {
			return;
		}
		if (!InAir && Get_Height_AGL() > 0) {
			InAir = true;
		}
#endif
		if (Deploying && DeployAnim != NULL) {
			if (Animation.Fetch_Stage() >= DeployAnim->Type->End + DeployAnim->Type->Start - 1) {
				Deployed = true;
				Deploying = false;
			}
		} else if (!InAir) {
			if (Class->DeployingAnim != NULL) {
				if (DeployAnim == NULL) {
					DeployAnim = new AnimClass(Class->DeployingAnim, PositionCoord, 0, 1, ShapeFlags_Type(0x600), 0, false);
					DeployAnim->Attach_To(this);
					DeployAnim->LightConvert = GetRemapColour();
				}
				Animation.Set_Stage(DeployAnim->Type->Start);
				Animation.Set_Rate(DeployAnim->Type->Rate);
				Deploying = true;
			} else {
				Deployed = true;
			}
		}
		if (Techno_Type_Class()->DeploySound != -1) {
			VocClass::PlayAt(Techno_Type_Class()->DeploySound, PositionCoord, NULL);
		}
	}
}

// FUNCTION: GAMEMD 0x00739CD0
void UnitClass::Undeploy(void)
{
	if (Deployed) {
		if (Undeploying && DeployAnim != NULL) {
			if (Animation.Fetch_Stage() >= DeployAnim->Type->End + DeployAnim->Type->Start - 2) {
				Deployed = false;
				Undeploying = false;
				if (Techno_Type_Class()->DeployToLand) {
					Assign_Destination(&Map[Nearby_Location(this)], true);
				}
			}
		} else if (Class->DeployingAnim != NULL) {
			if (DeployAnim == NULL) {
				DeployAnim = new AnimClass(Class->DeployingAnim, PositionCoord, 0, 1, ShapeFlags_Type(0x600), 0, true);
				DeployAnim->Attach_To(this);
				DeployAnim->LightConvert = GetRemapColour();
			}
			Animation.Set_Stage(DeployAnim->Type->Start);
			Animation.Set_Rate(DeployAnim->Type->Rate);
			Undeploying = true;
		} else {
			Deployed = false;
		}

		if (IsDisguised()) {
			ClearDisguise();
		}
		if (Techno_Type_Class()->UndeploySound != -1) {
			VocClass::PlayAt(Techno_Type_Class()->UndeploySound, PositionCoord, NULL);
		}
	}
}


// FUNCTION: GAMEMD 0x00739EC0
void UnitClass::Per_Cell_Process(PCPType why)
{
#ifdef YR_PATH_BENCHMARK
	PathBench::Traffic::Scope phase(PathBench::Traffic::CellStep);
#endif
	Cell cell = Get_Cell();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Environment::iceEnabled && why==PCP_END && !IsOnBridge && !IsInLimbo)
		GameExtensions::Environment::EnterIce(*this);
#endif

	if (why == PCP_END || why == PCP_ROTATION) {
		if (IsDeploying) {
			Try_To_Deploy();
			if (!IsActive) return;
		}
	}

	if (why == PCP_END) {
		TechnoClass * whom = FUN_0065AD30(0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->SmallVisceroid && Rule->LargeVisceroid && AresOre::Merge(*this)) return;
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->PoweredBy.Any()) {
			AresOperator::Update(*this);
		} else
#endif
		if (Class->PoweredUnit && !House->GainedPoweredCenter(Class) && Get_Cell_Ptr()->Cell_Building() == NULL) {
			Deactivate();
		}

		BuildingClass * building = Get_Cell_Ptr()->Cell_Building();

		if (Get_Mission() == MISSION_EATEN && building != NULL && (building == NavCom || building == TarCom)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& (!building->Class->Grinding || BuildingStatus::Can_Grind(*building, *this))
#endif
			) {
			if (building->Tag != NULL) {
				building->Tag->Spring(TEVENT_PLAYER_ENTERED, this);
			}

			if (Techno_Type_Class()->VoiceDie.Count() > 0 && House->Is_Player_Control()) {
				Coord coord = PositionCoord;
				TypeList<int> const & sounds = Techno_Type_Class()->VoiceDie;
				unsigned int rnd = NonCriticalRandomNumber();
				VocClass::PlayAt(sounds[rnd % (unsigned int)sounds.Count()], coord, NULL);
			}

			if (Techno_Type_Class()->DieSound.Count() > 0) {
				Coord coord = PositionCoord;
				TypeList<int> const & sounds = Techno_Type_Class()->DieSound;
				unsigned int rnd = NonCriticalRandomNumber();
				VocClass::PlayAt(sounds[rnd % (unsigned int)sounds.Count()], coord, NULL);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			building->House->Refund_Money(GameExtensions::GrindingRefund(*this));
			if (EnteredByInfType >= 0 && EnteredByInfType < InfantryTypes.Count()) {
				auto *thief = InfantryTypes[EnteredByInfType];
				if (thief && thief->IsVehicleThief) building->House->Refund_Money(thief->GetRefund(House, false));
			}
#else
			building->House->Refund_Money(Refund_Amount());
#endif

			while (Cargo.Is_Something_Attached()) {
				FootClass * passenger = RemoveFirstPassenger();
				if (passenger != NULL) {
					while (passenger->Cargo.Is_Something_Attached()) {
						FootClass * inner = passenger->RemoveFirstPassenger();
						if (inner != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							building->House->Refund_Money(GameExtensions::GrindingRefund(*inner));
#else
							building->House->Refund_Money(inner->Refund_Amount());
#endif
							inner->Delete_Me();
						}
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					building->House->Refund_Money(GameExtensions::GrindingRefund(*passenger));
#else
					building->House->Refund_Money(passenger->Refund_Amount());
#endif
					passenger->Delete_Me();
				}
			}

			if (ParasiteEatingMe != NULL) {
				building->House->Refund_Money(ParasiteEatingMe->Refund_Amount());
				ParasiteEatingMe->ParasiteImUsing->SuppressionTimer = 50;
				ParasiteEatingMe->ParasiteImUsing->ExitUnit();
			}

			if (Tag != NULL) {
				Tag->Spring(TEVENT_DESTROYED_ANY, this);
			}

			if (building->Class->Grinding) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				AresRequirements::Reverse(*building, *Class);
#endif
				VocClass::PlayAt(Rule->EnterGrinderSound, Center_Coord(), NULL);
				if (building->Anims[BANIM_ACTIVE_ONE] != NULL) {
					building->End_Anim(BANIM_ACTIVE_ONE);
					building->PlayNthAnim(BANIM_SPECIAL_ONE, building->Get_Health_Ratio() <= Rule->ConditionYellow, false);
				}
			}

			Delete_Me();
			return;
		}

		if (building != NULL && building->Class->UnitAbsorb && Get_Mission() == MISSION_ENTER && NavCom == building) {
			if (Transmit_Message(RADIO_CAN_LOAD, building) == RADIO_ROGER) {
				ArchiveTarget = NULL;
				IsOnBridge = false;
				MissionAccumulateTime = 0;
				sub_70DE00(0);
				SetCurrentWeaponStage(0);
				if (MindControlledBy != NULL && MindControlledBy->CaptureManager != NULL) {
					MindControlledBy->CaptureManager->FreeUnit(this);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				YR::Game::PassengerLimbo::Enter(*this);
				building->Absorb_Passenger(this);
#else
				Limbo();
				building->Cargo.Attach(this);
#endif
				Hidden();
				if (building->Class->ExtraPower > 0) {
					building->House->RecalcPower = true;
				}
				return;
			}
			Assign_Destination(NULL, true);
			QueueMission(MISSION_GUARD, false);
			Scatter(COORD_NONE, true, true);
			return;
		}

		if ((Get_Mission() == MISSION_ENTER || Get_Mission() == MISSION_PATROL) && whom != NULL && whom->RTTI == RTTI_BUILDING) {
			Coord center = Coord(Center_Coord().As_Cell());
			Coord whom_center = Coord(whom->Docking_Coord(this).As_Cell());
			if (center.As_Cell() == whom_center.As_Cell()) {
				IPersistPtr persist(Locomotion);
				CLSID clsid;
				persist->GetClassID(&clsid);
				if (clsid == CLSID_HoverLocomotion && static_cast<BuildingClass *>(whom)->Class->IsCanUnitRepair && NavCom == NULL) {
					NavCom = whom;
				}
				if (whom == NavCom) {
					FootClass::Per_Cell_Process(PCP_END);
					Transmit_Message(RADIO_IM_IN);
					Locomotion->Power_Off();
					return;
				}
			}
		}

		if (IsTethered && whom != NULL) {
			if (whom->RTTI == RTTI_BUILDING && Get_Mission() == MISSION_ENTER) {
				if (whom == Map[cell - Cell(0, 1)].Cell_Building()) {
					switch (Transmit_Message(RADIO_IM_IN, whom)) {
						case RADIO_ROGER:
							break;

						case RADIO_ATTACH:
							break;

						default:
							Scatter(COORD_NONE, true);
							break;
					}
				}
			}
		}

		TechnoClass * techno = Get_Cell_Ptr()->Cell_Building();
		if (techno == NULL) {
			techno = Get_Cell_Ptr()->Cell_Aircraft(IsOnBridge);
		}
		if (techno == NULL) {
			techno = Get_Cell_Ptr()->Cell_Unit(IsOnBridge);
		}
		if (techno == this) {
			techno = Dynamic_Cast<TechnoClass *>(techno->Next);
		}

		if (Get_Mission() == MISSION_ENTER && techno != NULL && techno != this && Get_Cell() == techno->Get_Cell() && ContainsLink(techno) && (techno->Techno_Type_Class()->MaxPassengers > 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			|| GameExtensions::Counters::Slots::Carrier(*techno)
#endif
			)) {
			if (Transmit_Message(RADIO_CAN_LOAD, techno) == RADIO_ROGER) {
				ArchiveTarget = NULL;
				IsOnBridge = false;
				MissionAccumulateTime = 0;
				sub_70DE00(0);
				SetCurrentWeaponStage(0);
				if (MindControlledBy != NULL && MindControlledBy->CaptureManager != NULL
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					&& !(techno->Fetch_RTTI()==RTTI_UNIT && GameExtensions::Units::KeepControl())
#endif
				) {
					MindControlledBy->CaptureManager->FreeUnit(this);
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				YR::Game::PassengerLimbo::Enter(*this);
#else
				Limbo();
#endif
				techno->AddPassenger(this);
				if (techno->Techno_Type_Class()->OpenTopped) {
					techno->EnteredOpenTopped(this);
				}
				Transporter = techno;
				if (Class->OpenTopped) {
					SetTargetForPassengers(NULL);
				}
				Hidden();
				return;
			}
			Assign_Destination(NULL, true);
			QueueMission(MISSION_GUARD, false);
			Scatter(COORD_NONE, true, true);
			return;
		}

		if (IsTethered && (Get_Mission() != MISSION_ENTER ||
				(Dynamic_Cast<TechnoClass *>(NavCom) != NULL && FUN_0065AD30(0) != NavCom)
				) &&
				Get_Mission() != MISSION_UNLOAD) {

			bool arrived = NavCom == NULL;
			if (NavCom != NULL && NavCom->RTTI == RTTI_CELL) {
				CellClass * cptr = static_cast<CellClass *>(NavCom);
				if (cptr->CellID == PositionCoord.As_Cell()) {
					arrived = true;
				}
			}

			if (Map[(Coord const &)PositionCoord].Cell_Building() == NULL || arrived) {
				TechnoClass * contact = FUN_0065AD30(0);
				if (arrived || contact == NULL || contact->RTTI != RTTI_BUILDING || !static_cast<BuildingClass *>(contact)->Class->IsWeaponsFactory || Map[(Coord const &)PositionCoord].Cell_Building() != contact) {
					RadioMessageType response = Transmit_Message(RADIO_UNLOADED);
					if (response == RADIO_RUN_AWAY) {
						if (NavCom != NULL && NavCom != Get_Cell_Ptr()) {
							if (NavCom != NULL && (NavCom->AbstractFlags & 1)) {
								Transmit_Message(RADIO_DOCKING, (TechnoClass *)NavCom);
							}
						} else {
							BuildingClass * building = contact == NULL ? NULL : (contact->RTTI == RTTI_BUILDING ? (BuildingClass *)contact : NULL);
							if (Class->Harvester || Class->Weeder) {
								QueueMission(MISSION_HARVEST, true);
							} else if (SlaveManager != NULL) {
								SlaveManager->FUN_006B0CC0();
							} else if (!House->Is_Human_Player() && building != NULL && building->Class->IsWeaponsFactory) {
								Cell where = House->Where_To_Go(this);
								if (where != CELL_NONE) {
									QueueMission(MISSION_MOVE, false);
									Assign_Destination(&Map[where], true);
									Commence();
									ArchiveTarget = &Map[where];
									QueueMission(MISSION_GUARD_AREA, false);
								} else {
									ArchiveTarget = NULL;
								}
							} else {
								AbstractClass * target = ArchiveTarget;
								if (target != NULL && target != NavCom) {
									Assign_Destination(target, true);
								} else {
									AbortMotion();
									Scatter(COORD_NONE, true);
								}
							}
						}

					} else {
						if (response != RADIO_NEGATIVE && (Class->Harvester || Class->Weeder)) {
							if (ArchiveTarget != NULL) {
								QueueMission(MISSION_HARVEST, false);
								Assign_Destination(ArchiveTarget, true);
								ArchiveTarget = NULL;
							} else {
								if (NavCom == NULL) {
									Scatter(COORD_NONE, true);
								}
							}
						}
					}
				}
			}

			if (Map[(Coord const &)PositionCoord].Cell_Building() != NULL && NavCom == NULL && NavQueue.Count() == 0 && RouteQueue.Count() == 0) {
				Scatter(COORD_NONE, true, true);
			}
		}

		if (Edge_Of_World_AI()) {
			return;
		}

#ifdef YR_PATH_BENCHMARK
		{
			PathBench::Traffic::Scope sight(PathBench::Traffic::Sight);
#endif
		vt_entry_48C(false, false, false, NULL);
		UpdateSight(false, false, false, NULL, 0);
#ifdef YR_PATH_BENCHMARK
		}
		{
			PathBench::Traffic::Scope shadow(PathBench::Traffic::Shadow);
#endif
		Map.RevealArea3(PositionCoord, 0, LastSightRange + 3, 0);
#ifdef YR_PATH_BENCHMARK
		}
#endif

		if (!IsDumping && Ready_To_Next_Mission()) {
			Commence();
		}

		if (Class->Harvester && Get_Mission() != MISSION_UNLOAD && CurrentMission != MISSION_ENTER && MissionQueue != MISSION_ENTER && !IsDumping) {
			TechnoClass * radio = FUN_0065AD30(0);
			if (radio != NULL && radio->What_Am_I() == RTTI_BUILDING && static_cast<BuildingClass *>(radio)->Class->IsRefinery) {
				Transmit_Message(RADIO_OVER_OUT);
			}
		}

		if (Class->Weeder && Get_Mission() != MISSION_UNLOAD && CurrentMission != MISSION_ENTER && MissionQueue != MISSION_ENTER && !IsDumping) {
			TechnoClass * radio = FUN_0065AD30(0);
			if (radio != NULL && radio->What_Am_I() == RTTI_BUILDING && static_cast<BuildingClass *>(radio)->Class->IsWeeder) {
				Transmit_Message(RADIO_OVER_OUT);
			}
		}

		if (NavCom == NULL && Path[0] == FACING_NONE) {
			if (!Class->MobileFire) {
				Arm = Rearm_Delay(true) / 4;
			}
		}

		CellClass * cellptr = &Map[(Coord const &)PositionCoord];
		LandType land = cellptr->Land_Type();
		if (!Locomotion->Is_Moving() && Can_Enter_Cell(cellptr) == MOVE_NO && (!IsOnBridge || !cellptr->IsUnderBridge) && !IsSinking) {
			if (CurrentMission != MISSION_ENTER) {
				Mark_Bright_Anim(new AnimClass(Combat_Anim(Strength, Rule->C4Warhead, land, PositionCoord), PositionCoord, 0, 1,
					ShapeFlags_Type(0x2600), Get_Explosion_Z(PositionCoord)), Rule->C4Warhead);
				int damage = Strength;
				Combat_Lighting(Center_Coord(), damage, Rule->C4Warhead, false);
				Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, false, NULL);
				return;
			}
			Scatter(COORD_NONE, true, true);
		}
	}

	CellClass * cellptr = &Map[cell];
	if ((Class->IsCrusher || Has_Ability(ABILITY_CRUSHER)) && cellptr->Overlay != OVERLAY_NONE) {
		OverlayTypeClass const * optr = OverlayTypes[cellptr->Overlay];
		if (optr->IsCrushable || (optr->IsWall && Class->MZone == MZONE_CRUSHER_ALL)) {
			VocClass::PlayAt(optr->CrushSound, Center_Coord(), NULL);
			cellptr->Reduce_Wall(-1);
			IsCrushing = false;
			RockingForwardsPerFrame += 0.02f;
		}
	}

	Overrun_Square(Get_Cell(), false);

	if (IsActive) {
		FootClass::Per_Cell_Process(why);
	}
}

// FUNCTION: GAMEMD 0x0073B0B0
bool UnitClass::Render(Rect & rect, bool forced, bool extras_only) const
{
	if (IsTethered) {
		TechnoClass * link = FUN_0065AD40(0);
		if (link->Fetch_RTTI() == RTTI_BUILDING && (link->Get_Mission() == MISSION_UNLOAD || link->MissionQueue == MISSION_UNLOAD)) {
			if (link->Door.Is_Door_Opening() || link->Door.Is_Door_Closing() || link->Door.Is_Door_Open() || link->Door.Is_Door_Closed()) {
				return(false);
			}
		}
	}
	return(BASECLASS::Render(rect, forced, false));
}

static inline bool Is_Cached(VoxelIndexClass * cache, int key)
{
	if (key != -1 && cache != NULL) {
		return((*cache)[key] != NULL);
	}
	return(false);
}

#include "voxfacing.h"

#if defined(YR_X64_DX11)
static bool Unit_Voxel_Bridge_Fudge(const UnitClass& unit)
{
	if (!unit.Class->TooBigToFitUnderBridge) return false;
	if (unit.Is_Z_Fudge_Bridge() && unit.Get_Z_Fudge_Column() == 0) return true;
	if (!unit.NavCom) return false;
	const auto* radio = unit.FUN_0065AD40(0);
	return radio && radio->Fetch_RTTI() == RTTI_BUILDING
		&& static_cast<const BuildingClass*>(radio)->Class->IsWeaponsFactory;
}
#endif

#if defined(YR_X64_DX11)
static ShapeFlags_Type Unit_Voxel_Flags(const UnitClass& unit, unsigned partFlags)
{
	unsigned flags = SHAPE_ALPHA | SHAPE_ZGRAD | partFlags;
	switch (unit.Visual_Character()) {
	case VISUAL_INDISTINCT: flags |= SHAPE_TRANSLUCENT25; break;
	case VISUAL_DARKEN:
	case VISUAL_SHADOWY: flags |= SHAPE_TRANSLUCENT50; break;
	case VISUAL_RIPPLE:
		flags |= SHAPE_PREDATOR | (unit.CloakingDevice.Fetch_Stage() == 0 ? SHAPE_TRANSLUCENT25 : SHAPE_TRANSLUCENT50);
		break;
	}
	return ShapeFlags_Type(flags);
}
#endif

// FUNCTION: GAMEMD 0x0073B140
void UnitClass::Unit_Blit_Voxel(Surface * surface, Point2D drawpoint, Rect cliprect, int brightness, WORD tint)
{
	if (Map[Center_Coord().As_Cell()].Is_Shrouded()) {
		tint = 0;
	}
#if defined(YR_X64_DX11)
	const bool fudge = Unit_Voxel_Bridge_Fudge(*this);
#else
	bool fudge = false;
	if (Class->TooBigToFitUnderBridge) {
		if (Is_Z_Fudge_Bridge() && Get_Z_Fudge_Column() == 0) {
			fudge = true;
		} else {
			TechnoClass * radio = FUN_0065AD40(0);
			if (NavCom != NULL) {
				if (radio != NULL && radio->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)radio)->Class->IsWeaponsFactory) {
					fudge = true;
				}
			}
		}
	}
#endif
	int predoffset = 0;
	unsigned flags = SHAPE_ALPHA | SHAPE_ZGRAD;
	switch (Visual_Character()) {
	case VISUAL_INDISTINCT:
		flags = SHAPE_ALPHA | SHAPE_TRANSLUCENT25 | SHAPE_ZGRAD;
		break;
	case VISUAL_DARKEN:
	case VISUAL_SHADOWY:
		flags = SHAPE_ALPHA | SHAPE_TRANSLUCENT50 | SHAPE_ZGRAD;
		break;
	case VISUAL_RIPPLE: {
		int stage = CloakingDevice.Fetch_Stage();
		if (stage == 0) {
			flags = SHAPE_ALPHA | SHAPE_TRANSLUCENT25 | SHAPE_PREDATOR | SHAPE_ZGRAD;
		} else if (stage == 1) {
			flags = SHAPE_ALPHA | SHAPE_TRANSLUCENT50 | SHAPE_PREDATOR | SHAPE_ZGRAD;
		} else {
			flags = SHAPE_ALPHA | SHAPE_TRANSLUCENT50 | SHAPE_PREDATOR | SHAPE_ZGRAD;
		}
		predoffset = Get_Predator_Offset();
		break;
	}
	}
	if (IsBeingWarpedOut() || IsWarpingIn()) {
		flags |= SHAPE_TRANSLUCENT50;
	}
	if (House->Is_Player_Control() && IsDisguised()) {
		flags = GetDisguiseFlags(flags);
	}
	ConvertClass * converter = ColorSchemes[House->Scheme]->Converter;
	Blitter const * blitter = converter->Blitter_From_Flags(ShapeFlags_Type(flags));
	Rect rect(UnitCompositeDirtyRect.X + drawpoint.X - 128,
		UnitCompositeDirtyRect.Y + drawpoint.Y - 128,
		UnitCompositeDirtyRect.Width, UnitCompositeDirtyRect.Height);
	if (fudge && UnitCompositeDirtyRect.Height > 16) {
		Rect source_rect = UnitCompositeDirtyRect;
		rect.Height = UnitCompositeDirtyRect.Height - 16;
		source_rect.Height = rect.Height;
		Bit_Blit(*surface, cliprect, rect, *LogicalSurface, LogicalSurface->Get_Rect(), source_rect, *blitter, Get_Z_Adjust() - 5, ZGRAD_GROUND, brightness, tint, predoffset);
		rect.Y += rect.Height;
		source_rect.Y += rect.Height;
		rect.Height = 16;
		source_rect.Height = 16;
		Bit_Blit(*surface, cliprect, rect, *LogicalSurface, LogicalSurface->Get_Rect(), source_rect, *blitter, Get_Z_Adjust(), ZGRAD_90DEG, brightness, tint, predoffset);
	} else {
		Bit_Blit(*surface, cliprect, rect, *LogicalSurface, LogicalSurface->Get_Rect(), UnitCompositeDirtyRect, *blitter, Get_Z_Adjust(), Get_Z_Gradient(), brightness, tint, predoffset);
	}
}

// FUNCTION: GAMEMD 0x0073B470
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void UnitClass::Unit_Draw_Voxel(Point2D xdrawpoint, Rect xcliprect, int brightness, WORD tint, UnitTypeClass * drawclass)
#else
void UnitClass::Unit_Draw_Voxel(Point2D xdrawpoint, Rect xcliprect, int brightness, WORD tint)
#endif
{
	VoxelDataStruct * voxl;
	Point2D drawpoint = xdrawpoint;
	Matrix3D main_matrix;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!drawclass->Voxel.MotLib || drawclass->Voxel.MotLib->Get_Frame_Count() <= 0) return;
#else
	UnitTypeClass * drawclass = Class;
	if (!IsClearlyVisibleTo(PlayerPtr)) {
		drawclass = (UnitTypeClass *)GetDisguise(true);
	}
	if (Deployed && Class->UnloadingClass != NULL) {
		drawclass = Class->UnloadingClass;
	}
#endif

#ifdef YR_ZEP_BENCHMARK
	// Validate the actual pose entering drawing after native AI updates.
	if (auto* sample = VxlBench::current) {
		sample->body_mask |= 1u << PrimaryFacing.Current().As_Dir32();
		sample->turret_mask |= 1u << SecondaryFacing.Current().As_Dir32();
	}
#endif
	int frame = TotalFramesWalked % drawclass->Voxel.MotLib->Get_Frame_Count();
	int turretframe = 0;
	if (frame != 0) {
		turretframe = frame;
	} else if (drawclass->AuxVoxel.MotLib != NULL) {
		turretframe = TurretAnimFrame % drawclass->AuxVoxel.MotLib->Get_Frame_Count();
	}

	Rect cliprect = xcliprect;
	int key = 0;

	Surface * old_surface = LogicalSurface;
	LogicalSurface = EightBitSurface;
	drawpoint = Point2D(128, 128);
	cliprect = LogicalSurface->Get_Rect();
	TerrainPalette = true;

	if (UseVoxelCache) {
		key = 0;
	} else {
		key = -1;
	}

	main_matrix = Locomotion->Draw_Matrix(&key);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A suspended vehicle is drawn from its carrier. Preserve the cargo's
	// heading and use the live carrier pitch/roll for body and turret parts.
	if (Transporter && Transporter->Fetch_RTTI()==RTTI_UNIT &&
		static_cast<UnitClass*>(static_cast<TechnoClass*>(Transporter))->LiftedUnit==Fetch_ID() &&
		(Transporter->AngleRotatedSideways || Transporter->AngleRotatedForwards) && GameExtensions::RulesActive()) {
		main_matrix.Rotate_X(Transporter->AngleRotatedSideways);
		main_matrix.Rotate_Y(Transporter->AngleRotatedForwards);
		key=-1;
	}
#endif

#if defined(YR_X64_DX11)
	const int poseKey=key;
#endif
	if (key != -1) {
		key = (key << 5) | (frame & 0x1f);
	}

	int shadowbits = (key >> 5) & 0x3ff;
	Rect rect = cliprect;
	UnitCompositeDirtyRect = RECT_NONE;

#if defined(YR_X64_DX11)
	// A keyed part can only use the pose captured for its original RLE entry.
	const bool useCachedParts = key != -1 && !Class->DisableVoxelCache;
	const auto visual = old_surface && old_surface == CompositeSurface
		&& YR::Display::Is_Sprite_Capture_Active(old_surface)
		&& !VoxelDrawSystem::EnableZBuffer ? Visual_Character() : VISUAL_HIDDEN;
	const bool canCapture = visual != VISUAL_HIDDEN;
	unsigned partFlags = 0;
	if (canCapture) {
		if (IsBeingWarpedOut() || IsWarpingIn()) partFlags |= SHAPE_TRANSLUCENT50;
		if (House->Is_Player_Control() && IsDisguised()) partFlags = GetDisguiseFlags(partFlags);
	}

	const bool plainShadow = Class->BalloonHover || Class->Speed == SPEED_TRACK || Class->Speed == SPEED_WHEEL;
	const auto shadow_transform = [&](int& shadowKey) {
		shadowKey = plainShadow ? shadowbits : (shadowbits << 5) | ((Locomotion->Shadow_Point().Y - 16) & 0x1f);
		return Matrix3D(Locomotion->Shadow_Matrix(&shadowKey));
	};
	const auto ground_shadow_key = [&](int shadowKey, int height) {
		if (!plainShadow) return shadowKey;
		return height <= 0 ? shadowKey | static_cast<int>(0x80000000u) : -1;
	};
	const bool jumpjet=YR::Display::sunLight.shadows && YR::Display::Jumpjet_Caster(*this);
	const bool sunCaster = YR::Display::sunLight.shadows && visual == VISUAL_NORMAL && DrawShapeShadows &&
		!drawclass->NoShadow && !Class->NoShadow && !IsSinking && !DiveDepth &&
		(jumpjet || (!HeightAGL && !In_Air())) &&
		!IsInTransport && Cloak==UNCLOAKED && !partFlags &&
		Locomotion->Is_To_Have_Shadow() && !IsDisguised() &&
		!Map[Center_Coord().As_Cell()].Is_Shrouded();
	bool canProject = canCapture;
	bool composited = false;

	struct PartDraw {
		const VoxelDataStruct* voxel;
		int frame, key;
		VoxelIndexClass* cache;
		Rect clip;
		Matrix3D matrix;
		ShapeFlags_Type flags;
		bool reserved = false;
	};
	std::array<PartDraw, YR::Display::Dx11VoxelRaster::MaxParts> parts;
	YR::Display::UnitVoxelProjection projection(Class->UseBuffer);
	const Point2D anchor = canProject ? Point2D(Locomotion->Draw_Point()) + drawpoint : drawpoint;
	unsigned partCount = 0;
	bool cachedMatrices = false;
	const int partBrightness = brightness;
	const auto draw_pending_parts = [&] {
		// Roll back the entire draw before RLE insertion can clear another
		// key. Only the failed vehicle's (at most three) parts are involved.
		for (const auto& part : std::span(parts).first(partCount)) {
			if (part.reserved) YR::Display::UnitVoxelPoses.Drop_Direct(*part.cache, part.key);
		}
		for (const auto& part : std::span(parts).first(partCount)) {
			Draw_A_VXL(*part.voxel, part.frame, part.key, part.cache, part.clip, drawpoint, part.matrix,
				partBrightness, part.flags, 0);
		}
	};
	const auto draw_part = [&](const VoxelDataStruct& voxel, int partFrame, int partKey, VoxelIndexClass* cache,
		const Rect& partClip, const Point2D& point, const Matrix3D& matrix, int light, ShapeFlags_Type flags, int partTint) {
		// Only the hull uses the locomotor key. Turrets and barrels have
		// independent facing keys, and charge stages explicitly opt out.
		if (partKey!=-1 && (&voxel==&drawclass->Voxel || &voxel==&drawclass->SpawnAltVoxel))
			partKey=YR::Display::Animated_Voxel_Key(poseKey,partFrame);
		if (canProject) {
			parts[partCount++] = {&voxel, partFrame, partKey, cache, partClip, matrix, flags};
			return;
		}
		Draw_A_VXL(voxel, partFrame, partKey, cache, partClip, point, matrix, light, flags, partTint);
	};
#define Draw_A_VXL draw_part
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* stage=drawclass==Class && Observations ? GameExtensions::ChargeModel(*this) : nullptr;
	if (stage) {
		const int stageFrame=TotalFramesWalked % stage->MotLib->Get_Frame_Count();
		// Never alias the native model's pose cache with a different mesh.
		Draw_A_VXL(*stage,stageFrame,-1,&drawclass->VoxelIndex,rect,drawpoint,Get_Isometric_View_Matrix()*main_matrix,brightness,ShapeFlags_Type(0x2800),0);
	} else if (drawclass == Class && Class->NoSpawnAlt && SpawnManager && drawclass->SpawnAltVoxel.VoxLib &&
		drawclass->SpawnAltVoxel.MotLib && SpawnManager->CountDockedSpawns() == 0) {
		const int altFrame = TotalFramesWalked % drawclass->SpawnAltVoxel.MotLib->Get_Frame_Count();
		Draw_A_VXL(drawclass->SpawnAltVoxel, altFrame, key, &drawclass->SpawnAltIndex, rect, drawpoint, Get_Isometric_View_Matrix() * main_matrix, brightness, ShapeFlags_Type(0x2800), 0);
#else
	if (Class->NoSpawnAlt && SpawnManager->CountDockedSpawns() == 0) {
		key |= 0x10000;
		Draw_A_VXL(drawclass->AuxVoxel, frame, key, &drawclass->VoxelIndex, rect, drawpoint, Get_Isometric_View_Matrix() * main_matrix, brightness, ShapeFlags_Type(0x2800), 0);
#endif
	} else {
		Draw_A_VXL(drawclass->Voxel, frame, key, &drawclass->VoxelIndex, rect, drawpoint, Get_Isometric_View_Matrix() * main_matrix, brightness, ShapeFlags_Type(0x2800), 0);
	}

	int tkey = key;
	if (key != -1) {
		tkey = (tkey & ~0x1f) | SecondaryFacing.Current().As_Dir32();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (drawclass->TurretOffset == 0) {
#else
		if (Techno_Type_Class()->TurretOffset == 0) {
#endif
			tkey &= ~0x3e0;
		}
		tkey |= (turretframe & 0xff) << 16;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// An unmapped mode (-1) has no turret. The render type may also differ
	// from Class when disguised, so use the loaded model count as the bound.
	if (Has_Turret_Weapons() && !Class->IsGattling &&
		unsigned(FUN_0070DCF0()) >= unsigned(drawclass->ChargerCount)) {
		// Preserve the hull and all subsequent compositing.
	} else
#endif
	if (!drawclass->IsTurretEquipped && (!Has_Turret_Weapons() || !FUN_0070DCE0())) {
		voxl = &drawclass->AuxVoxel2;
		if (voxl->VoxLib != NULL && voxl->MotLib != NULL) {
			main_matrix.Rotate_Y(-(BarrelPitch.Current().As_Radian32() - main_matrix.Get_Y_Rotation()));
			main_matrix.Translate(Get_Class_Weapon_Data(0)->FireFLH.X * PIXELS_PER_LEPTON, 0, Get_Class_Weapon_Data(0)->FireFLH.Z * PIXELS_PER_LEPTON);
			Draw_A_VXL(*voxl, frame, tkey, &drawclass->AuxVoxel2Index, cliprect, drawpoint, Get_Isometric_View_Matrix() * main_matrix, brightness, SHAPE_NORMAL, 0);
		}
	} else {
		int charger = 0;
		bool has_barrel;
		if (Has_Turret_Weapons() && !Class->IsGattling) {
			charger = FUN_0070DCF0();
			tkey |= charger << 24;
			has_barrel = drawclass->ChargerBarrels[charger].VoxLib != NULL && drawclass->ChargerBarrels[charger].MotLib != NULL;
		} else {
			has_barrel = drawclass->AuxVoxel2.VoxLib != NULL && drawclass->AuxVoxel2.MotLib != NULL;
		}

		bool turret_cached = Is_Cached(&drawclass->AuxVoxelIndex, tkey);
		bool barrel_cached = has_barrel ? Is_Cached(&drawclass->AuxVoxel2Index, tkey) : false;

		Matrix3D turret_matrix;
		Matrix3D barrel_matrix;
		if (turret_cached && (!has_barrel || barrel_cached)
#if defined(YR_X64_DX11)
			&& !sunCaster
#endif
		) {
#if defined(YR_X64_DX11)
			cachedMatrices = true;
#endif
			turret_matrix = main_matrix;
			barrel_matrix = main_matrix;
		} else {
			main_matrix.Translate_X(drawclass->TurretOffset * PIXELS_PER_LEPTON);
			main_matrix.Rotate_Z(SecondaryFacing.Current().As_Radian32() - PrimaryFacing.Current().As_Radian32());

			Matrix3D bmatrix = main_matrix;
			Vector3 vec2 = main_matrix.Get_Translation();
			bmatrix.Translate(-vec2);
			bmatrix.Rotate_Y(-BarrelPitch.Current().As_Radian32());
			bmatrix.Translate(vec2);

			turret_matrix = Get_Isometric_View_Matrix() * main_matrix;
			barrel_matrix = Get_Isometric_View_Matrix() * bmatrix;
		}

		if (Has_Turret_Weapons() && !Class->IsGattling) {
			bool draw_barrel;
			if (Is_Barrel_Ahead(SecondaryFacing)) {
				draw_barrel = true;
			} else {
				draw_barrel = false;
				if (has_barrel) {
					Draw_A_VXL(drawclass->ChargerBarrels[charger], 0, tkey, &drawclass->AuxVoxel2Index, cliprect, drawpoint, barrel_matrix, brightness, ShapeFlags_Type(0x2800), 0);
				}
			}

			Draw_A_VXL(drawclass->ChargerTurrets[charger], frame, tkey, &drawclass->AuxVoxelIndex, cliprect, drawpoint, turret_matrix, brightness, ShapeFlags_Type(0x2800), 0);

			if (draw_barrel && has_barrel) {
				Draw_A_VXL(drawclass->ChargerBarrels[charger], 0, tkey, &drawclass->AuxVoxel2Index, cliprect, drawpoint, barrel_matrix, brightness, ShapeFlags_Type(0x2800), 0);
			}
		} else {
			bool draw_barrel;
			if (Is_Barrel_Ahead(SecondaryFacing)) {
				draw_barrel = true;
			} else {
				draw_barrel = false;
				voxl = &drawclass->AuxVoxel2;
				if (voxl->VoxLib != NULL && voxl->MotLib != NULL) {
					Draw_A_VXL(*voxl, 0, tkey, &drawclass->AuxVoxel2Index, cliprect, drawpoint, barrel_matrix, brightness, ShapeFlags_Type(0x2800), 0);
				}
			}

			Draw_A_VXL(drawclass->AuxVoxel, turretframe, tkey, &drawclass->AuxVoxelIndex, cliprect, drawpoint, turret_matrix, brightness, ShapeFlags_Type(0x2800), 0);

			if (draw_barrel) {
				voxl = &drawclass->AuxVoxel2;
				if (voxl->VoxLib != NULL && voxl->MotLib != NULL) {
					Draw_A_VXL(*voxl, 0, tkey, &drawclass->AuxVoxel2Index, cliprect, drawpoint, barrel_matrix, brightness, ShapeFlags_Type(0x2800), 0);
				}
			}
		}
	}
#if defined(YR_X64_DX11)
#undef Draw_A_VXL
#endif

	rect = xcliprect;
	if (SinkingYOffset > 0) {
		rect = Intersect(rect, Rect(0, 0, TacticalRect.Width, SinkingYOffset - TacticalMap->TacPixelY));
#if !defined(YR_X64_DX11)
	} else if (IsSinking) {
		SinkingYOffset = TacticalMap->TacPixelY + xdrawpoint.Y + UnitCompositeDirtyRect.Y + UnitCompositeDirtyRect.Height - 128;
#endif
	}

	brightness = Apparent_Brightness(brightness);
	if (IsIronCurtained()) {
		brightness = GetEffectTintIntensity(brightness);
		BYTE red = Rule->ColorAdd[Rule->IronCurtainColor].Get_Red();
		BYTE green = Rule->ColorAdd[Rule->IronCurtainColor].Get_Green();
		BYTE blue = Rule->ColorAdd[Rule->IronCurtainColor].Get_Blue();
		switch (DSurface::Get_Primary_Color_Mode()) {
		case 2:
			tint |= (((red << 6) | green) << 5) | blue;
		case 1:
			tint |= (((green >> 1) | (red << 5)) << 6) | blue;
		default:
			tint |= (((green >> 1) | (red << 5)) << 5) | blue;
		}
	}
	if (TechnoClass::Berzerk) {
		BYTE red = Rule->ColorAdd[Rule->BerserkColor].Get_Red();
		BYTE green = Rule->ColorAdd[Rule->BerserkColor].Get_Green();
		BYTE blue = Rule->ColorAdd[Rule->BerserkColor].Get_Blue();
		switch (DSurface::Get_Primary_Color_Mode()) {
		case 2:
			tint |= (((red << 6) | green) << 5) | blue;
		case 1:
			tint |= (((green >> 1) | (red << 5)) << 6) | blue;
		default:
			tint |= (((green >> 1) | (red << 5)) << 5) | blue;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsDeactivated() || EMPLockRemaining) brightness = AresOperator::Brightness(*this, brightness);
#else
	if (IsDeactivated()) {
		brightness /= 2;
	}
#endif

#if defined(YR_X64_DX11)
	bool projected = false;
	bool sunDrawn=false;
	if (sunCaster && partCount) {
		using namespace YR::Display;
		sunDrawn=sunLight.opacity<=0;
		if (!sunDrawn) {
			UnitVoxelProjection shade(false);
			bool ready=true;
			for (const auto& part:std::span(parts).first(partCount)) {
				if (!Add_Sun_Part(shade,*part.voxel,part.frame,part.matrix,anchor,cliprect,sunLight.ShadowMinutes(),part.key)) {
					ready=false;
					break;
				}
			}
			// Ground Z is independent of the body gradient and its column /
			// cliff fudge. Match the bias used by projected SHP casters.
			Point2D cast=xdrawpoint;
			int adjust=-4-TacticalMap->Z_Lepton_To_Pixel(Get_Height());
			const int altitude=jumpjet ? Jumpjet_Shadow_Point(*this,cast,adjust) : 0;
			if (ready) sunDrawn=Queue_Sun_Shadow(shade,*old_surface,xcliprect,cast,adjust,altitude,
				!jumpjet && !IsOnBridge && Map[Get_Coord()].Ramp);
		}
	}
	// A clipped body has no scene command. Keep its input alive through the
	// independent shadow pass, including the optional first-pose remap.
	std::array<unsigned char, 512> tables;
	std::optional<YR::Display::VoxelProjectionInput> clippedBody;
	if (canProject) {
		if (useCachedParts || !cachedMatrices) {
			bool ready = true;
			bool remap = false;
			for (auto& part : std::span(parts).first(partCount)) {
				const bool keyed = useCachedParts && part.cache && part.key != -1;
				const auto* entry = keyed ? (*part.cache)[part.key] : nullptr;
				const auto* model = part.voxel->VoxLib;
				auto& poses = YR::Display::UnitVoxelPoses;
				const auto* cached = !keyed ? nullptr : entry ? poses.Find(*entry, model)
					: poses.Find_Direct(*part.cache, part.key, model);
				if (entry || cached) {
					ready = cached && projection.Add(*cached, anchor, cliprect);
				} else if (model && part.voxel->MotLib) {
					ready = projection.Add(*part.voxel, part.frame, part.matrix, anchor, cliprect);
					if (ready && keyed) {
						part.reserved = projection.Reserve_Last(*model, *part.cache, part.key, anchor);
						ready = part.reserved;
					}
					if (ready && partFlags) {
						projection.Remap_Last();
						remap = true;
					}
				}
				if (!ready) break;
			}
			auto input = projection.View(static_cast<const unsigned char*>(EightBitDrawer->Get_Translate_Table()));
			if (ready && remap) {
				// Techno_Render_Voxel_Object applies the eight-bit remap on a
				// cold part only. Resolve the mutable palette once (256 entries)
				// rather than transforming any model pixels on the CPU.
				static constexpr auto indices = [] {
					std::array<unsigned char, 256> values{};
					for (unsigned i = 0; i < values.size(); ++i) values[i] = static_cast<unsigned char>(i);
					return values;
				}();
				std::memcpy(tables.data(), input.indexTranslation.data(), 256);
				tables[256] = 0;
				EightBitDrawer->Blitter_From_Flags(ShapeFlags_Type(partFlags))->BlitForward(
					tables.data() + 256, indices.data(), 256);
				input.indexTranslation = tables;
			}
			if (ready && !input.parts.empty() && projection.Bounds().Is_Valid()) {
				const Rect dirty = projection.Bounds();
				Rect source = dirty;
				Rect dest(dirty.X + xdrawpoint.X - 128, dirty.Y + xdrawpoint.Y - 128, dirty.Width, dirty.Height);
				const bool inView = XSurface::Clip_Software_Copy(dest, rect, old_surface->Get_Rect(), source, cliprect, cliprect);
				const bool shrouded = inView && Map[Center_Coord().As_Cell()].Is_Shrouded();
				if (inView && !(shrouded && visual == VISUAL_NORMAL && !partFlags &&
					YR::Display::Fully_Shrouded(dest + rect.Top_Left()))) {
					if (shrouded) tint = 0;
					auto* converter = ColorSchemes[House->Scheme]->Converter;
					const int z = Get_Z_Adjust();
					const bool split = dirty.Height > 16 && Unit_Voxel_Bridge_Fudge(*this);
					if (split) {
						// The seam is 16 rows above the original bottom, even
						// when the clip removes part or all of either band.
						input.groundRows = std::clamp(dirty.Y + dirty.Height - 16 - source.Y, 0, source.Height);
						input.groundZAdjust = z - 5;
					}
					const auto flags = Unit_Voxel_Flags(*this, partFlags);
					const auto area = dest + rect.Top_Left();
					projected = YR::Display::Queue_Voxel_Area(*old_surface, area, area.Y + area.Height,
						source + cliprect.Top_Left(), input, converter->RLEBlitter_From_Flags(flags),
						z, split ? ZGRAD_90DEG : Get_Z_Gradient(), brightness, tint);
					if (projected) UnitCompositeDirtyRect = dirty;
				} else if (YR::Display::Is_Valid_Voxel_Projection(input)) {
					// Keep reserved keys and the unclipped sinking anchor. The body
					// contributes no pixels, but its shadow may still be visible.
					clippedBody.emplace(input);
					UnitCompositeDirtyRect = dirty;
					projected = true;
				}
			}
		}
		if (!projected && !composited) draw_pending_parts();
	}
	// A deferred part has no CPU dirty rectangle until projection or
	// fallback has resolved every component. Use its full, unclipped bottom.
	if (IsSinking && SinkingYOffset <= 0) {
		SinkingYOffset = TacticalMap->TacPixelY + xdrawpoint.Y + UnitCompositeDirtyRect.Y + UnitCompositeDirtyRect.Height - 128;
	}
	if (!projected) Unit_Blit_Voxel(old_surface, xdrawpoint, rect, brightness, tint);
#else
	Unit_Blit_Voxel(old_surface, xdrawpoint, rect, brightness, tint);
#endif

	Rect dirty = UnitCompositeDirtyRect;
	Surface * composite = LogicalSurface;
	LogicalSurface = old_surface;
	TerrainPalette = false;

	if (!IsSinking
#if defined(YR_X64_DX11)
		&& !sunDrawn
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !DiveDepth
#endif
	) {
		Point2D shadow_drawpoint = xdrawpoint;
#if defined(YR_X64_DX11)
		main_matrix = shadow_transform(key);
#else
		if (Class->BalloonHover) goto plain;
		if (Class->Speed == SPEED_TRACK) goto plain;
		if (Class->Speed == SPEED_WHEEL) {
plain:
			key = shadowbits;
		} else {
			key = shadowbits << 5;
			key |= (Locomotion->Shadow_Point().Y - 16) & 0x1f;
		}
		main_matrix = Locomotion->Shadow_Matrix(&key);
#endif

		if (drawclass->IsHunterSeeker) {
			Coord coord = PositionCoord;
			coord.Z = Map.Get_Height_GL(coord);
			TacticalMap->Coord_To_Pixel(coord, shadow_drawpoint);
			shadow_drawpoint += Locomotion->Shadow_Point();
		}

		if (IsInTransport) {
			shadow_drawpoint.Y -= 14;
		}

		int height = Get_Height_AGL();
		CellClass * cellptr = &Map[Get_Coord()];

		if (IsInTransport) {
			if (!IsOnBridge && height >= BRIDGE_LEPTON_HEIGHT) {
				if (cellptr->IsUnderBridge && (cellptr->IsBridgeEastWest && cellptr->Adjacent_Cell(FACING_N).IsUnderBridge ||
					!cellptr->IsBridgeEastWest && cellptr->Adjacent_Cell(FACING_W).IsUnderBridge)) {
					shadow_drawpoint.Y -= 60;
				}
			}
		}

		Surface * shadow_surface;
		if (In_Air()) {
			shadow_surface = NULL;
		} else {
			shadow_surface = composite;
#if defined(YR_X64_DX11)
			key = ground_shadow_key(key, height);
#else
			if (Class->BalloonHover || Class->Speed == SPEED_TRACK || Class->Speed == SPEED_WHEEL) {
				if (Get_Height_AGL() <= 0) {
					key |= 0x80000000;
				} else {
					key = -1;
				}
			}
#endif
		}

#if defined(YR_X64_DX11)
		YR::Display::UnitShadowScope contour(projected && shadow_surface, composited,
			clippedBody ? &*clippedBody : nullptr);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (stage) {
			const int layer=unsigned(drawclass->ShadowIndex)<stage->VoxLib->Get_Layer_Count() ? drawclass->ShadowIndex : 0;
			Draw_Voxel_Shadow(*stage,layer,-1,&drawclass->ShadowVoxelIndex,xcliprect,shadow_drawpoint,
				Get_Isometric_View_Matrix()*main_matrix,true,shadow_surface,Locomotion->Shadow_Point().X,
				Locomotion->Shadow_Point().Y+(Get_Height_AGL()>0));
		} else
#endif
		if (Get_Height_AGL() > 0) {
			Draw_Voxel_Shadow(drawclass->Voxel, drawclass->ShadowIndex, key, &drawclass->ShadowVoxelIndex, xcliprect, shadow_drawpoint, Get_Isometric_View_Matrix() * main_matrix, true, shadow_surface, Locomotion->Shadow_Point().X, Locomotion->Shadow_Point().Y + 1);
		} else {
			Draw_Voxel_Shadow(drawclass->Voxel, drawclass->ShadowIndex, key, &drawclass->ShadowVoxelIndex, xcliprect, shadow_drawpoint, Get_Isometric_View_Matrix() * main_matrix, true, shadow_surface, Locomotion->Shadow_Point().X, Locomotion->Shadow_Point().Y);
		}
	}

#if defined(YR_X64_DX11)
	if (!projected || composited) composite->Fill_Rect(dirty, 0);
#else
	composite->Fill_Rect(dirty, 0);
#endif
}

#include "filesystem.h"

inline bool Coord_Pixel(Coord coord, Point2D & pixel)
{
	return TacticalMap->Coord_To_Pixel(coord, pixel);
}

// FUNCTION: GAMEMD 0x0073C5F0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void UnitClass::Unit_Draw_Shape(Point2D xdrawpoint, Rect xcliprect, int brightness, int tint, UnitTypeClass * art)
#else
void UnitClass::Unit_Draw_Shape(Point2D xdrawpoint, Rect xcliprect, int brightness, int tint)
#endif
{
	VoxelDataStruct * voxl;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* shapefile = static_cast<const ShapeSet*>(art == Class ? Get_Image_Data() : art->Get_Image_Data());
	if (!shapefile || shapefile->Get_Count() <= 0) return;
	// A terrain disguise is already the final SHP. Never composite the real turret over it.
	if (!IsClearlyVisibleTo(PlayerPtr) && GetDisguise(true) && GetDisguise(true) != Class) {
		Draw_Object(shapefile, 0, xdrawpoint, xcliprect, DIR_N, 256, 0, Get_Z_Gradient(), false, brightness, 0, NULL, 0, Point2D(0, 0), SHAPE_NORMAL);
		return;
	}
#else
	UnitTypeClass * art = Class;
	ShapeSet const * shapefile = (ShapeSet const *)Get_Image_Data();
#endif
	bool barrel_above_turret = true;
	int shapenum;

	if (art->Facings == FACING_COUNT && !IsDisguised()) {
		shapenum = Facing_Add(PrimaryFacing.Current().Round_To_8(), FACING_45);
	} else {
		shapenum = 0;
	}

	if (FiringSyncDelay >= 0) {
		shapenum = art->StartFiringFrame + art->FiringFrames * shapenum + FiringSyncDelay / 2;
	} else if (!Locomotion->Is_Moving() && art->IdleRate == 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !(Class->AirRate > 0 && DeathCounter < 0 && Get_Height_AGL() > 0)
#endif
	) {
		if (DeathCounter >= 0) {
			int deathframe = DeathCounter / art->DeathFrameRate;
			int startframe = art->StartDeathFrame;
			int lastframe = art->DeathFrames - 1;
			if (deathframe >= lastframe) deathframe = lastframe;
			shapenum = startframe + deathframe;
		} else if (IsOccupyingCell) {
			if (art->StandingFrames == 0) shapenum = art->StartWalkFrame + shapenum * art->WalkFrames;
			else shapenum = art->StartStandFrame + shapenum * art->StandingFrames;
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (art->WalkFrames <= 0) shapenum = art->StartStandFrame + shapenum * art->StandingFrames;
		else
#endif
		shapenum = art->StartWalkFrame + shapenum * art->WalkFrames + TotalFramesWalked % art->WalkFrames;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (art != Class && unsigned(shapenum) >= unsigned(shapefile->Get_Count())) shapenum = 0;
#endif
	if (art->IsTurretEquipped) {

		Point2D drawpoint = xdrawpoint;
		if (IsInTransport) {
			drawpoint.Y -= 14;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto turretFrame = ((SecondaryFacing.Current().As_Dir32() + 4) % 32U) + 8 * art->WalkFrames;
		if (!art->NoShadow && DrawShapeShadows && shapenum >= 0 && shapenum < shapefile->Get_Count() / 2) {
			if (Class->JumpJet) drawpoint.Y += TacticalMap->Z_Lepton_To_Pixel(Get_Height_AGL());
#if defined(YR_X64_DX11)
			const bool flying=YR::Display::Jumpjet_Caster(*this);
			if (!(YR::Display::sunLight.shadows && !IsInTransport && (flying || !HeightAGL) && Cloak==UNCLOAKED &&
				Visual_Character()==VISUAL_NORMAL && !Map[Center_Coord().As_Cell()].Is_Shrouded() &&
				!IsBeingWarpedOut() && !IsWarpingIn() && !IsDisguised() &&
				YR::Display::Draw_Mobile_Shadow(*LogicalSurface,xcliprect,xdrawpoint,Get_Z_Adjust()-2,
					shapefile,shapenum,false,turretFrame<unsigned(shapefile->Get_Count()/2) ? int(turretFrame) : -1,
					flying ? this : nullptr)))
#endif
			Draw_Shape(*LogicalSurface, *NormalDrawer, shapefile, shapenum + shapefile->Get_Count() / 2, drawpoint, xcliprect, ShapeFlags_Type(SHAPE_DARKEN | SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA | SHAPE_ZGRAD), NULL, Get_Z_Adjust() - 2);
		}
#else
		Draw_Shape(*LogicalSurface, *NormalDrawer, shapefile, shapenum + shapefile->Get_Count() / 2, drawpoint, xcliprect, ShapeFlags_Type(SHAPE_DARKEN | SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA | SHAPE_ZGRAD), NULL, Get_Z_Adjust() - 2);
#endif

		Surface * old_surface = LogicalSurface;
		LogicalSurface = EightBitSurface;
		Point2D pt = Point2D(128,128);

		Matrix3D nmtx;
		Rect srect = LogicalSurface->Get_Rect();
		TerrainPalette = true;
		UnitCompositeDirtyRect = RECT_NONE;

		voxl = &art->AuxVoxel2;
		if (voxl->VoxLib != NULL && voxl->MotLib != NULL) {
			int key = -1;
			Matrix3D mtx = Locomotion->Draw_Matrix(&key);
			mtx.Translate_X(art->TurretOffset / 8);
			mtx.Rotate_Z(SecondaryFacing.Current().As_Radian32() - PrimaryFacing.Current().As_Radian32());

			nmtx = mtx;

			Vector3 trans = mtx.Get_Translation();
			nmtx.Translate(-trans);
			if (TurretRecoil.State) mtx.Translate_X(-TurretRecoil.TravelSoFar);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A borrowed turret does not grant its weapons to the vehicle.
			const auto* weapon = Get_Class_Weapon_Data();
			Vector3 flh = weapon ? Vector3(weapon->FireFLH.X / -8, 0, weapon->FireFLH.Z / -8) : Vector3(0, 0, 0);
			nmtx.Translate(-flh);
			FacingClass face = BarrelPitch;
			if (weapon && weapon->Weapon && weapon->Weapon->Bullet && weapon->Weapon->Bullet->IsInvisible) {
#else
			Vector3 flh = Vector3(Get_Class_Weapon_Data()->FireFLH.X / -8, 0, Get_Class_Weapon_Data()->FireFLH.Z / -8);
			nmtx.Translate(-flh);

			FacingClass face = BarrelPitch;
			BulletTypeClass const * bullet = Get_Class_Weapon_Data()->Weapon->Bullet;
			if (bullet->IsInvisible) {
#endif
				Dir256 dir256 = face.Current().As_Dir256();
				if (dir256 > DIR_E && dir256 <= DIR_S) {
					dir256 = (Dir256)((dir256 - DIR_E) / 3 + DIR_E);
				} else {
					dir256 = (Dir256)((DIR_E - dir256) / 3 + DIR_E);
				}
				face.Set(dir256);
			}

			if (BarrelRecoil.State) nmtx.Translate_X(-BarrelRecoil.TravelSoFar);
			nmtx.Rotate_Y(-face.Current().As_Radian32());
			nmtx.Translate(flh);
			nmtx.Translate(trans);
			barrel_above_turret = SecondaryFacing.Current().As_Dir4() > 0 && SecondaryFacing.Current().As_Dir4() < 3;
		}

		// Draw the main shape.
		Draw_Object(shapefile, shapenum, pt, srect, DIR_N, 256, 0, ZGRAD_GROUND, 0, brightness, 0, NULL, 0, Point2D(0, 0), ShapeFlags_Type(SHAPE_ALPHA|SHAPE_ZGRAD));

		voxl = &art->AuxVoxel2;
		if (voxl->VoxLib != NULL && voxl->MotLib != NULL && !barrel_above_turret) {
			Draw_A_VXL(art->AuxVoxel2, 0, -1, 0, srect, pt, Get_Isometric_View_Matrix() * nmtx, brightness, ShapeFlags_Type(SHAPE_ZGRAD|SHAPE_ALPHA), 0);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (turretFrame < unsigned(shapefile->Get_Count()))
#else
		Dir32 d = SecondaryFacing.Current().As_Dir32();
		const auto turretFrame = ((d + 4) % 32U) + 8 * art->WalkFrames;
#endif
			Draw_Object(shapefile, turretFrame, pt, srect, DIR_N, 256, 0, ZGRAD_GROUND, false, brightness, 0, NULL, 0, Point2D(0, 0), ShapeFlags_Type(SHAPE_NOTRANS|SHAPE_ALPHA|SHAPE_ZGRAD));

		voxl = &art->AuxVoxel2;
		if (voxl->VoxLib != NULL && voxl->MotLib != NULL && barrel_above_turret) {
			Draw_A_VXL(art->AuxVoxel2, 0, -1, 0, srect, pt, Get_Isometric_View_Matrix() * nmtx, brightness, ShapeFlags_Type(SHAPE_NOTRANS|SHAPE_ZGRAD|SHAPE_ALPHA), 0);
		}

		int apparent_brightness = Apparent_Brightness(brightness);
		Unit_Blit_Voxel(old_surface, xdrawpoint, xcliprect, apparent_brightness, tint);
		LogicalSurface->Fill_Rect(UnitCompositeDirtyRect, 0);
		LogicalSurface = old_surface;
		TerrainPalette = false;

	} else {
		if (Class->TooBigToFitUnderBridge && Is_Z_Fudge_Bridge() && Get_Z_Fudge_Column() == 0) {
			Draw_Object(shapefile, shapenum, xdrawpoint, xcliprect, DIR_N, 256, -16, ZGRAD_GROUND, false, brightness, 0, NULL, 0, Point2D(0, 0), SHAPE_NORMAL);
			return;
		}
		Draw_Object(shapefile, shapenum, xdrawpoint, xcliprect, DIR_N, 256, 0, Get_Z_Gradient(), false, brightness, 0, NULL, 0, Point2D(0, 0), SHAPE_NORMAL);
	}
}

// FUNCTION: GAMEMD 0x0073CEC0
void UnitClass::Draw_It(Point2D const & point, Rect const & cliprect) const
{
	static ShapeSet const * harvesting_shape = (ShapeSet const *)FileSystem::LoadFile("OREGATH.SHP", false);

	Point2D adjusted_point = point;
	adjusted_point.Y -= IonBlastYDrawOffset;
	Point2D raw_point = adjusted_point;
	if (IsInTransport) {
		adjusted_point.Y += 14;
	}

	Cell cell = PositionCell;

	if (Visual_Character(false, NULL) != VISUAL_HIDDEN && !Deploying && !Undeploying) {

		TacticalMap->Add_To_Selectables((ObjectClass *)this, adjusted_point);
		int height = Get_Height_AGL();
		CellClass * cptr = &Map[Get_Coord()];

		int brightness;
		if (((!IsOnBridge && height >= BRIDGE_LEPTON_HEIGHT) || (IsOnBridge && height >= 0)) &&
			(cptr->IsUnderBridge &&
				(cptr->IsBridgeEastWest && cptr->Adjacent_Cell(FACING_N).IsUnderBridge ||
				!cptr->IsBridgeEastWest && cptr->Adjacent_Cell(FACING_W).IsUnderBridge))) {
			int light;
			if (IonStormClass::Is_Ion_Storm_Active()) {
				light = Scen->IonLighting.LevelLight;
			} else if (PsyDom::Active()) {
				light = Scen->DominatorLighting.LevelLight;
			} else if (NukeFlash::IsFadingIn()) {
				light = Scen->NukeLighting.LevelLight;
			} else {
				light = Scen->NormalLighting.LevelLight;
			}
			brightness = Map[cell].Brightness + 4 * light;
		} else {
			int offset = 0;
			if (Map[cell].IsOvershadowed) {
				if (!In_Air()) {
					offset = -500;
				}
			}
			brightness = Map[cell].Brightness + offset;
		}
		brightness += Rule->ExtraUnitLight;

		if (Class->Harvester && IsHarvesting && !Locomotion->Is_Moving_Now()) {
			Point2D pixel;
			FacingType face = (FacingType)PrimaryFacing.Current().As_Dir8();
			Coord_Pixel(Move_Coord(Render_Coord(), face, 30), pixel);
			FacingType face2 = (FacingType)PrimaryFacing.Current().As_Dir8();
			int row = 7 - face2;
			if (TemporalTargetingMe == NULL) {
				if (!IsBeingWarpedOut()) {
					if (!IsWarpingIn()) {
						Draw_Shape(*LogicalSurface, *AnimDrawer, harvesting_shape, row * 15 + (Frame + TotalFramesWalked) % 15, pixel, cliprect, ShapeFlags_Type(0x2a00), NULL, Get_Z_Adjust() - 2, ZGRAD_GROUND, brightness);
					}
				}
			}
		}

		UnitTypeClass * oldclass = Class;
		if (Class->Harvester && IsDumping) {
			if (Class->UnloadingClass != NULL) {
				((UnitClass *)this)->Class = Class->UnloadingClass;
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Select art once using the cell already queried for lighting. An
		// unrevealed disguise must not leak the underlying amphibious unit.
		ObjectTypeClass *drawclass = Class;
		UnitTypeClass *water = nullptr;
		auto* disguise = !IsClearlyVisibleTo(PlayerPtr) ? GetDisguise(true) : nullptr;
		if (disguise) {
			drawclass = disguise;
		} else {
			if (Class->WaterImage) water = Class->Water_Art(cptr->Land_Type(), IsOnBridge);
			if (water) drawclass = water;
			else if (Deployed && Class->UnloadingClass && !(Observations && GameExtensions::ChargeModel(*this))) drawclass = Class->UnloadingClass;
		}

		if (LiftedUnit>=0 && !disguise && CurrentTube==TUBE_NONE) {
			auto* record=TargetTracker.Find_Index(LiftedUnit);
			auto* cargo=record && record->Data && record->Data->Fetch_RTTI()==RTTI_UNIT ?
				static_cast<UnitClass*>(record->Data) : nullptr;
			if (cargo && cargo->Transporter==this && cargo->Fetch_ID()==LiftedUnit && cargo->Class &&
				cargo->Locomotion && GameExtensions::RulesActive()) {
				const auto pos=GameExtensions::Units::SlingPosition(*this);
				Point2D a,b;
				TacticalMap->Coord_To_Pixel(PositionCoord,a);
				TacticalMap->Coord_To_Pixel(pos,b);
				const auto hook=adjusted_point+(b-a);
				// Render only the payload art. Draw_It would also register a
				// second selectable object and issue independent HUD updates.
				if (cargo->Class->IsVoxel) {
					if (cargo->Class->Voxel.VoxLib) cargo->Unit_Draw_Voxel(hook,cliprect,brightness,0,cargo->Class);
				} else cargo->Unit_Draw_Shape(hook,cliprect,brightness,0,cargo->Class);
			}
		}
		if (CurrentTube == TUBE_NONE) {
			auto* unit = const_cast<UnitClass*>(this);
			if (drawclass->Fetch_RTTI() == RTTI_UNITTYPE && drawclass->IsVoxel) {
				if (drawclass->Voxel.VoxLib)
					unit->Unit_Draw_Voxel(adjusted_point, cliprect, brightness, 0, static_cast<UnitTypeClass*>(drawclass));
			} else {
				unit->Unit_Draw_Shape(adjusted_point, cliprect, brightness, 0, water ? water : Class);
			}
		}
#else
		UnitTypeClass * drawclass = Class;
		if (!IsClearlyVisibleTo(PlayerPtr)) {
			drawclass = (UnitTypeClass *)GetDisguise(true);
		}
		if (Deployed && Class->UnloadingClass != NULL) {
			drawclass = Class->UnloadingClass;
		}

		if (CurrentTube == TUBE_NONE) {
			if (drawclass->IsVoxel) {
				if (drawclass->Voxel.VoxLib != NULL) {
					((UnitClass *)this)->Unit_Draw_Voxel(adjusted_point, cliprect, brightness, 0);
				}
			} else {
				((UnitClass *)this)->Unit_Draw_Shape(adjusted_point, cliprect, brightness, 0);
			}
		}
#endif

		((UnitClass *)this)->Class = oldclass;

		if (Flagged != HOUSE_NONE) {
			Draw_Shape(*LogicalSurface, *ColorSchemes[Houses[Flagged]->Scheme]->Converter, (ShapeSet const *)FileSystem::LoadFile("FLAGFLY.SHP", false), Frame % 14, raw_point, cliprect, ShapeFlags_Type(0xa00), NULL, 0, ZGRAD_GROUND, brightness);
		}

		BASECLASS::Draw_It(raw_point, cliprect);

		if (TargetingLaserTimer != 0) {
			Draw_Target_Laser();
		}
	}
}

// FUNCTION: GAMEMD 0x0073D450
bool UnitClass::Harvesting(void)
{
	CellClass * ptr = &Map[Get_Coord()];

	if (NavCom != NULL) {
		return(true);
	}

	if (Class->Harvester && Tiberium_Load() < 1 && ptr->Land_Type() == LAND_TIBERIUM) {
		if (Class->Weeder) {
			ptr->Reduce_Weed();
			Storage.Increase_Amount(1, 0);
			Animation.Set_Stage(0);
			Animation.Set_Rate(Rule->HarvesterLoadRate * 3);
		} else {
			TiberiumType tib = ptr->Tiberium_Type_Here();
			int reducer = (int)MIN(1.0f, Class->Capacity - Storage.Get_Total_Amount());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto take=GameExtensions::Counters::Gather(*this,int(tib));
			if (take>=0 && take<=INT_MAX) reducer=int(take);
			if (reducer<=0) return false;
#endif
			reducer = ptr->Reduce_Tiberium(reducer);
			if (reducer <= 0) {
				return(false);
			}
			Storage.Increase_Amount(reducer, tib);
			Animation.Set_Stage(0);
			Animation.Set_Rate(Rule->HarvesterLoadRate);
		}
		return(true);
	}

	Animation.Set_Stage(0);
	Animation.Set_Rate(0);
	return(false);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Mix tests the passenger branch itself, including team unload missions.
// Only the initial tick may switch an empty transport to another deploy action.
// Once unloading has started it must be able to close the door.
static bool Deploy_Uses_Passengers(const UnitClass& unit, bool executing)
{
	if (unit.Class->Max_Passengers() <= 0 && !GameExtensions::Counters::Slots::Carrier(unit)) return false;
	unsigned skip = PH_NO_MANUAL_EJECT | PH_DEPLOY_SKIP_PASSENGER_UNLOAD;
	if ((!executing || unit.Status == 0) && unit.Cargo.How_Many() <= 0)
		skip |= PH_DEPLOY_NO_PASSENGER;
	return !GameExtensions::TechnoFlag(unit.Class, skip);
}
#endif

// FUNCTION: GAMEMD 0x0073D630
int UnitClass::Do_MISSION_UNLOAD(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (LiftedUnit>=0) {
		if (Locomotion->Is_Moving_Now() || HeightAGL>16) return 1;
		const bool dropped=Drop_Lift();
		if (!dropped && LiftedUnit>=0 && VerifiedLanding) return 5;
		VerifiedLanding=false;
		QueueMission(MISSION_GUARD,false);
		return 1;
	}
	if (In_Air() && Cargo.How_Many()>0 && Class->BalloonHover) {
		const auto* cfg=GameExtensions::Units::Traits(Class->Name());
		if (cfg && (cfg->flags&YR_LIFT_ENABLE) && !(cfg->flags&YR_LIFT_PARADROP) && HeightAGL>16) return 1;
		if (cfg && (cfg->flags&YR_LIFT_PARADROP)) {
			auto* rider=Cargo.Attached_Object();
			auto* tile=Get_Cell_Ptr();
			if (!rider || !tile || rider->Can_Enter_Cell(tile)!=MOVE_OK) return 15;
			const auto drop=PositionCoord;
			rider=RemoveFirstPassenger();
			const YR::Common::Engine::UnloadScope unloading(rider);
			if (!rider->Paradrop(drop)) {
				AddPassenger(rider);
				return 15;
			}
			if (rider->InOpenToppedTransport) ExitedOpenTopped(rider);
			rider->IsInTransport=false;
			rider->Transporter=nullptr;
			rider->LastAdjacencyCell=tile->CellID;
			VocClass::PlayAt(Rule->ChuteSound,drop);
			auto mission=cfg->drop_mission[0] && !cfg->drop_mission[31] ?
				MissionClass::Mission_From_Name(cfg->drop_mission) : MISSION_NONE;
			rider->QueueMission(mission==MISSION_NONE ? MISSION_GUARD : mission,false);
			if (!Cargo.How_Many()) QueueMission(MISSION_GUARD,false);
			return 15;
		}
	}
	if (Cargo.How_Many() && GameExtensions::Counters::Slots::ReleaseOne(*this)) return 15;
	if (DiveDepth>0) {
		const auto* cfg=GameExtensions::Units::Traits(Class->IniName);
		if (cfg && (cfg->flags&YR_DIVE_DEPLOY)) return 1;
	}
#endif
	Cell cell;
	if (BunkerLinkedItem != NULL) {
		if (Get_Cell_Ptr()->Cell_Building() != NULL) Get_Cell_Ptr()->Cell_Building()->EmptyBunker();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	} else if (Deploy_Uses_Passengers(*this, true)) {
#else
	} else if (Class->Max_Passengers() > 0) {
#endif
		enum { INITIAL, MANEUVERING, OPENING_DOOR, UNLOADING, CLOSING_DOOR };
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto* last=Cargo.Attached_Object();
		const bool instant=last && !In_Air() && GameExtensions::Counters::Slots::FastTransfer(*this,*last,true);
		if (Status==INITIAL && instant) {
			NonPassengerCount=0;
			Status=UNLOADING;
		}
#else
		constexpr bool instant=false;
#endif
		switch (Status) {
		case INITIAL: {
			if (Locomotion->Is_Moving()) return(10);
			Cell current = PositionCell;
			CellClass & current_cell = Map[current];
			if (NavCom == NULL && current_cell.Land_Type() == LAND_WATER) {
				Cell destination = Map.Nearby_Location(PositionCell, SPEED_WHEEL, -1, MZONE_NORMAL, false, Point2D(1, 1), false, false, false, true, Cell(0, 0), false, false);
				Assign_Destination(&Map[destination], true);
				return(10);
			}
			int passengers = Cargo.How_Many();
			FacingType facing = Desired_Load_Dir(NULL, cell);
			if (passengers && cell != CELL_NONE) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			NonPassengerCount = Class->Gunner && passengers > 1 ? 1 : 0;
#else
				if (Has_Turret_Weapons()) {
					if (passengers == 1) NonPassengerCount = 0;
					else NonPassengerCount = 1;
				}
#endif
				Locomotion->Do_Turn((DirStruct &)DirType(facing));
				Status = MANEUVERING;
				return(1);
			}
			QueueMission(MISSION_GUARD, false);
			break;
		}
		case MANEUVERING:
			if (!IsRotating) {
				Status = UNLOADING;
				return(1);
			}
			break;
		case UNLOADING:
			if (Cargo.How_Many() > NonPassengerCount) {
				FootClass * passenger = RemoveFirstPassenger();
				if (passenger != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const YR::Common::Engine::UnloadScope unloading(passenger);
#endif
					DirType opposite = PrimaryFacing.Current().Right_180();
					int attempt = 0;
					int toface = opposite.Round_To_8();
					bool prefer_far = !instant;
					bool placed = false;
					for (; attempt < FACING_COUNT; ++attempt) {
						FacingType facing = Facing_Add(toface, attempt);
						Cell near_cell = Adjacent_Cell(PositionCell, facing);
						Cell far_cell = Adjacent_Cell(near_cell, facing);
						bool far_allowed = passenger->Can_Enter_Cell(&Map[far_cell], facing, Get_Cell_Height(), NULL, true) == MOVE_OK;
						bool near_allowed = passenger->Can_Enter_Cell(&Map[near_cell], facing, Get_Cell_Height(), NULL, true) == MOVE_OK;
						if (!near_allowed || (!far_allowed && prefer_far)) {
							if (prefer_far && attempt + 1 == FACING_COUNT) {
								attempt = 0;
								prefer_far = false;
							}
							continue;
						}
						if (Map[near_cell].IsUnderBridge) continue;
						++ScenarioInit;
						Coord position = Coord(near_cell);
						if (passenger->Fetch_RTTI() == RTTI_INFANTRY) {
							position = Map.Closest_Free_Spot(position, false);
						} else {
							near_cell = Map.Nearby_Location(near_cell, passenger->Techno_Type_Class()->Speed, -1, MZONE_NORMAL, false, Point2D(1, 1), false, false, false, true, Cell(0, 0), false, false);
							position = Coord(Map[near_cell].Center_Coord().As_Cell());
						}
						placed = passenger->Unlimbo(position, DirType(facing).As_Dir256());
						--ScenarioInit;
						if (placed) {
							if (Class->OpenTopped) ExitedOpenTopped(passenger);
							if (Class->OpenTopped && House != passenger->House) passenger->Assign_Target(NULL);
							passenger->Transporter = NULL;
							if (instant) {
								passenger->Assign_Destination(NULL,true);
								passenger->QueueMission(MISSION_GUARD,false);
							} else {
								passenger->QueueMission(MISSION_MOVE, false);
								if (prefer_far) passenger->Assign_Destination(&Map[far_cell], true);
								else passenger->Assign_Destination(&Map[near_cell], true);
							}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							if (Team) YR::Common::Relations::Engine::Join(*Team, *passenger);
#else
							if (Team != NULL) Team->AddMember(passenger, false);
#endif
						}
						break;
					}
					if (!placed) {
						Cargo.Attach(passenger);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (Techno_Type_Class()->Gunner && Cargo.How_Many() == 1) ReceiveGunner(passenger);
#else
						if (Techno_Type_Class()->Gunner) ReceiveGunner(passenger);
#endif
						passenger->Hidden();
					} else if (Techno_Type_Class()->LeaveTransportSound != -1) {
						VocClass::PlayIndexAtPos(Techno_Type_Class()->LeaveTransportSound, PositionCoord, 0);
					}
				}
				if (instant) { Status=INITIAL; return 15; }
			} else {
				Status = CLOSING_DOOR;
			}
			break;
		case CLOSING_DOOR:
			QueueMission(MISSION_GUARD, false);
			IsMissionUnloadStandby = true;
			break;
		}
		return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
	} else if (Class->DeployFire && !Class->IsSimpleDeployer) {
		Assign_Target(&Map[Get_Cell()]);
		if (Can_Fire(TarCom, 0, true) == FIRE_OK) Fire_At(TarCom, 0);
		return(Random_Pick(0, 2) + 14);
	}
	if (!Class->Harvester && !Class->Weeder) {
		if (Class->DeploysInto != NULL) {
			switch (Status) {
			case 2:
				if (!IsDeploying) {
					Enter_Idle_Mode(false, true);
					Commence();
				} else if (!Try_To_Deploy() && NavCom != NULL) {
					IsDeploying = false;
				}
				break;
			case 0:
				Transmit_Message(RADIO_OVER_OUT);
				Path[0] = FACING_NONE;
				Status = 1;
				// Initial setup falls through into the movement check.
			case 1:
				if (!Locomotion->Is_Moving()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                    // Keep the native unload mission in its initial phase. Do
                    // not unmark the vehicle or set IsDeploying while waiting:
                    // rotation callbacks could otherwise deploy it prematurely.
                    if (MissionQueue!=MISSION_NONE && MissionQueue!=MISSION_UNLOAD &&
                        GameExtensions::Placing::EndAuto(*this)) {
                        Commence();
                        return 1;
                    }
                    const int retry=GameExtensions::Placing::DeployDelay(*this);
                    if (retry>0) {
                        const auto facing=GameExtensions::Placing::Deployment(*this,PositionCell)->Deploy_Facing();
                        if (PrimaryFacing.Current().As_Dir256()!=facing && !PrimaryFacing.Is_Rotating() &&
                            !Locomotion->Is_Moving_Now()) {
                            DirType dir(facing);
                            Locomotion->Do_Turn((DirStruct&)dir);
                        }
                        return retry;
                    }
                    if (retry<0) {
                        if (House->Is_Player_Control() && !Class->ResourceGatherer)
                            VoxClass::Play("EVA_CannotDeployHere",-1,-1);
                        QueueMission(House->Is_Human_Player() || Session.Type==GAME_NORMAL ?
                            MISSION_GUARD : MISSION_HUNT,false);
                        return 1;
                    }
#endif
					Try_To_Deploy();
					if (IsActive) {
						if (IsDeploying) Status = 2;
						else if (!House->Is_Human_Player() && Session.Type != GAME_NORMAL) QueueMission(MISSION_HUNT, false);
						else QueueMission(MISSION_GUARD, false);
					}
				} else if (MissionQueue != MISSION_NONE && MissionQueue != MISSION_UNLOAD) {
					Commence();
				}
				break;
			}
		} else {
			if (Class->IsSimpleDeployer) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Teleport owns the remaining warp-in delay. Let it finish before
				// a simple deploy can replace that locomotor.
				if (Class->Conversion.Deploy && !Deployed && !Deploying && !InAir &&
					(WarpingOut || PrimaryFacing.Is_Rotating() || Locomotion->Is_Moving_Now())) return 1;
				if (!Deployed && !Deploying && !InAir) {
					if (Class->Conversion.Deploy && !Can_Convert_Here(*this)) {
						QueueMission(MISSION_GUARD, false);
						Commence();
						return 1;
					}
					if (Class->DeployToLand && !IsOnBridge &&
						(Class->Locomotor == CLSID_HoverLocomotion || Class->Locomotor == CLSID_JumpjetLocomotion)) {
						const auto land = Get_Cell_Ptr()->Land_Type();
						if (land == LAND_WATER || land == LAND_BEACH) {
							QueueMission(MISSION_GUARD, false);
							Commence();
							return 1;
						}
					}
					if (Class->DeployingAnim) {
						DirType face(static_cast<Dir256>(Class->Deploy_Direction(Rule->DeployDir)));
						if (PrimaryFacing.Current().As_Dir8() != face.As_Dir8()) {
							if (!Locomotion->Is_Moving_Now()) Locomotion->Do_Turn((DirStruct &)face);
							return 1;
						}
					}
				}
#endif
				if (Deployed) Undeploy();
				else Deploy();
				if (Deploying || Undeploying || InAir) return(1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Deployed && Class->Conversion.Deploy) Ares_Convert_Deploy(*this);
#endif
				QueueMission(MISSION_GUARD, false);
				Commence();
			}
			return(BASECLASS::Do_MISSION_UNLOAD());
		}
		return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
	}
	if (!HasAnyLink()) {
		Enter_Idle_Mode(false, true);
		IsDumping = false;
		if (Locomotion->Is_Moving()) Stop_Driver();
		if (Ready_To_Next_Mission()) Commence();
		return(1);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const Dir256 unloadFacing = Unload_Facing(FUN_0065AD30(0));
	if (PrimaryFacing.Current().As_Dir256() != unloadFacing) {
		DirType facing(unloadFacing);
		if (!IsRotating) Locomotion->Do_Turn((DirStruct &)facing);
#else
	if (PrimaryFacing.Current().As_Dir256() != DIR_E) {
		if (!IsRotating) Locomotion->Do_Turn((DirStruct &)DirType(DIR_E));
#endif
		return(5);
	}
	if (!IsDumping) {
		IsDumping = true;
		Animation.Set_Stage(0);
		Animation.Set_Rate(1);
		if (Class->Harvester) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			BuildingClass *building = Unload_Building(this);
#else
			BuildingClass * building = Map[AdjacentCell[FACING_W] + PositionCell].Cell_Building();
#endif
			if (building != NULL) building->PlayNthAnim(BANIM_PRE_PRODUCTION, building->HealthRatio <= Rule->ConditionYellow, false, 0);
		}
		Status = 3;
	} else {
		switch (Status) {
		case 4:
			if (Class->Weeder) {
				IsDumping = false;
				if (NavCom != NULL && MissionQueue != MISSION_NONE && MissionQueue != MISSION_HARVEST) {
					if (Locomotion->Is_Moving()) Stop_Driver();
					if (Ready_To_Next_Mission()) Commence();
				} else {
					QueueMission(MISSION_HARVEST, false);
					if (Ready_To_Next_Mission()) {
						if (HasAnyLink()) Transmit_Message(RADIO_OVER_OUT);
						Commence();
					}
				}
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				BuildingClass *building = Unload_Building(this);
#else
				BuildingClass * building = Map[PositionCell + AdjacentCell[FACING_W]].Cell_Building();
#endif
				bool active = false;
				if (building != NULL && building->Class->IsRefinery) active = building->Anim_Active(BANIM_PRODUCTION);
				if (active) return(1);
				IsDumping = false;
				if (NavCom != NULL && MissionQueue != MISSION_NONE && MissionQueue != MISSION_HARVEST) {
					if (Locomotion->Is_Moving()) Stop_Driver();
					if (Ready_To_Next_Mission()) Commence();
				} else {
					QueueMission(MISSION_HARVEST, false);
					if (Ready_To_Next_Mission()) {
						if (HasAnyLink()) Transmit_Message(RADIO_OVER_OUT);
						Commence();
					}
				}
			}
			break;
		case 3: {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			BuildingClass *building = Unload_Building(this);
#else
			BuildingClass * building = Map[PositionCell + AdjacentCell[FACING_W]].Cell_Building();
#endif
			if (building == NULL) {
				if (HasAnyLink()) Transmit_Message(RADIO_OVER_OUT);
				QueueMission(MISSION_HARVEST, true);
				return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
			} else {
				if (Animation.Fetch_Stage() >= Rule->HarvesterDumpRate * TICKS_PER_MINUTE) {
					building->UpdateRefinerySmokeSystems();
					if (!building->Anim_Active(BANIM_SPECIAL_ONE)) building->PlayNthAnim(BANIM_SPECIAL_ONE, building->HealthRatio <= Rule->ConditionYellow, false, 0);
					int slot = Storage.First_Used_Slot();
					HouseClass * owner = building->Owner_HouseClass();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					bool exchanged=false;
					if (!Class->Weeder && GameExtensions::Counters::Active(YR_CT_HARVEST))
						slot=GameExtensions::Counters::Unload(Storage,owner,slot,exchanged,building);
#endif
					int purifiers = GameExtensions::TechnoPolicy::OrePurifierCount(*owner, owner->NumOrePurifiers);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					purifiers = GameExtensions::Counters::VirtualPurifierCount(*owner, purifiers);
					if (!owner->IsHuman && Session.Type != GAME_NORMAL) purifiers = int((std::min)(int64_t(INT_MAX),int64_t(purifiers)+owner->AI_Rule_Value(Rule->AIVirtualPurifiers)));
#else
					if (!owner->IsHuman && Session.Type != GAME_NORMAL) purifiers += Rule->AIVirtualPurifiers[owner->Difficulty];
#endif
					float amount = slot != -1 ? Storage.Get_Amount(slot) : 0.0f;
					float bonus = (float)purifiers * Rule->PurifierBonus * amount;
					float removed;
					if (slot != -1 && (removed = Storage.Decrease_Amount(amount, slot)) > 0.0f) {
						if (Class->Weeder) {
							House->Harvested_Weed((int)removed, slot);
							Animation.Set_Stage(0);
						} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							AresIncome::Deposit(*owner, *building, removed, slot, bonus);
#else
							owner->Give_Tiberium(removed, slot);
							if (bonus > 0.0f) owner->Give_Tiberium(bonus, slot);
#endif
							Animation.Set_Stage(0);
						}
					} else {
						if (building->Class->IsRefinery) building->PlayNthAnim(BANIM_PRODUCTION, building->HealthRatio <= Rule->ConditionYellow, false, 0);
						Status = 4;
						if (building->Anim_Active(BANIM_SPECIAL_ONE)) building->End_Anim(BANIM_SPECIAL_ONE);
					}
				}
				if (NavCom != NULL && MissionQueue != MISSION_NONE && MissionQueue != MISSION_HARVEST) {
					if (building->Class->IsRefinery) building->PlayNthAnim(BANIM_PRODUCTION, building->HealthRatio <= Rule->ConditionYellow, false, 0);
					Status = 4;
					if (building->Anim_Active(BANIM_SPECIAL_ONE)) building->End_Anim(BANIM_SPECIAL_ONE);
				}
				return(1);
			}
			break;
		}
		}
	}
	return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
}

// FUNCTION: GAMEMD 0x0073E5E0
int UnitClass::Do_MISSION_HARVEST(void)
{
	enum { LOOKING, HARVESTING, FINDHOME, HEADINGHOME, GOINGTOIDLE };
	int index;

	if (Class->ResourceDestination && Class->ResourceGatherer && SlaveManager != NULL) {
		SlaveManager->FUN_006B0DB0();
		int delay = Current_Mission_Control().Normal_Delay();
		return(delay + Random_Pick(0, 2));
	}

	// A unit that harvests nothing just sits still.
	if (!Class->Harvester && !Class->Weeder) return(TICKS_PER_SECOND * 30);

	if (Class->Dock.Count() == 0 && !House->Is_Human_Player()) {
		QueueMission(MISSION_GUARD, false);
		return(1);
	}

	// With no refinery left to unload at, drop into guard mode.
	bool found = false;
	for (index = 0; index < Class->Dock.Count(); index++) {
		if (House->BQuantity.Value(Class->Dock[index]->HeapID) > 0) {
			found = true;
			break;
		}
	}
	if (!found) {
		QueueMission(MISSION_GUARD, false);
		return(1);
	}

	bool teleporter = Class->Teleporter;
	switch (Status) {
		case LOOKING:
			if (!Class->Weeder && Tiberium_Load() >= 1) {
				Status = FINDHOME;
				return(1);
			}

			{
				// Head back to the patch that was mined last.
				bool hastarget = true;
				if (ArchivedTarget != NULL) {
					Assign_Destination(ArchivedTarget, true);
					Assign_Archive_Target(NULL);
					hastarget = false;
				}
				IsHarvesting = false;
				bool ok;
				if (Class->Weeder) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					ok = Goto_Weed(Class->Harvest.Long(Rule->TiberiumLongScan / CELL_LEPTON_W));
#else
					ok = Goto_Weed(Rule->TiberiumLongScan / CELL_LEPTON_W);
#endif
				} else {
					IPersistPtr persist(Locomotion);
					CLSID clsid;
					persist->GetClassID(&clsid);
					if (clsid == CLSID_TeleportLocomotion && NavCom != NULL) {
						Assign_Destination(NULL, true);
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const int scan=Class->Harvest.Long(Rule->TiberiumLongScan / CELL_LEPTON_W);
					using GameExtensions::Counters::OreRun;
					switch (GameExtensions::Counters::LoadFromStation(*this,scan,hastarget)) {
						case OreRun::Waiting: return 1;
						case OreRun::Retry: return TICKS_PER_SECOND;
						case OreRun::Return: Status=FINDHOME; return 1;
						case OreRun::MineHere: ok=true; break;
						case OreRun::NoOre: ok=false; break;
						default: ok=Goto_Tiberium(scan,hastarget); break;
					}
#else
					ok = Goto_Tiberium(Rule->TiberiumLongScan / CELL_LEPTON_W, hastarget);
#endif
				}
				if (ok) {
					IsHarvesting = true;
					Animation.Set_Rate(2);
					Animation.Set_Stage(0);
					Status = HARVESTING;
					return(1);
				}

				// With nothing to mine and nowhere to go, give up and go idle.
				if (NavCom == NULL) {
					if (ArchivedTarget != NULL) {
						Assign_Destination(ArchivedTarget, true);
					} else {
						Status = GOINGTOIDLE;
						IsUseless = true;
						if (Class->Harvester) {
							House->IsTiberiumShort = true;
						}
						return(TICKS_PER_SECOND * 7);
					}
				} else {
					IsUseless = false;
				}
			}
			break;

		case HARVESTING:
			if (Animation.Fetch_Rate() == 0) {
				Animation.Set_Stage(0);
				Animation.Set_Rate(Rule->HarvesterLoadRate);
			}

			if (Animation.Fetch_Stage() < 9) return(1);
			if (!Harvesting()) {
				IsHarvesting = false;
				if (Class->Harvester && Tiberium_Load() == 1) {
					Status = FINDHOME;
					Cell cell;
					if (Class->Harvester) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						cell = ScanForTiberium(Class->Harvest.Short(Rule->TiberiumShortScan / CELL_LEPTON_W), false);
#else
						cell = ScanForTiberium(Rule->TiberiumShortScan / CELL_LEPTON_W, false);
#endif
					} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						cell = Search_For_Weed(Class->Harvest.Short(Rule->TiberiumShortScan / CELL_LEPTON_W));
#else
						cell = Search_For_Weed(Rule->TiberiumShortScan / CELL_LEPTON_W);
#endif
					}
					if (cell != CELL_NONE) {
						Assign_Archive_Target(&Map[cell]);
					} else {
						Assign_Archive_Target(NULL);
					}
					return(1);
				}
				bool ok;
				if (Class->Harvester) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					ok = Goto_Tiberium(Class->Harvest.Short(Rule->TiberiumShortScan / CELL_LEPTON_W), false);
#else
					ok = Goto_Tiberium(Rule->TiberiumShortScan / CELL_LEPTON_W, false);
#endif
				} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					ok = Goto_Weed(Class->Harvest.Short(Rule->TiberiumShortScan / CELL_LEPTON_W));
#else
					ok = Goto_Weed(Rule->TiberiumShortScan / CELL_LEPTON_W);
#endif
				}
				if (!ok && NavCom == NULL) {
					Assign_Archive_Target(NULL);
					Status = FINDHOME;
				} else {
					Status = HARVESTING;
					IsHarvesting = true;
				}
				return(1);
			}
			return(1);

		case FINDHOME:
			if (NavCom != NULL && teleporter && TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Class->Dock, 0, 0) != NULL) {
				AbortMotion();
			}
			if (NavCom == NULL) {
				BuildingClass * nearest = TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Class->Dock, 0, 0);
				bool close;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const int range = Class->Harvest.TooFarDistance >= 0 ? Class->Harvest.TooFarDistance :
					(teleporter ? Rule->ChronoHarvTooFarDistance : Rule->HarvesterTooFarDistance);
				close = nearest && Distance_To(nearest) <= static_cast<long long>(range) * CELL_LEPTON_W;
#else
				if (!teleporter) {
					close = nearest != NULL && Distance_To(nearest) <= Rule->HarvesterTooFarDistance * CELL_LEPTON_W;
				} else {
					close = nearest != NULL && Distance_To(nearest) <= Rule->ChronoHarvTooFarDistance * CELL_LEPTON_W;
				}
#endif

				// A refinery in range that answers takes over the docking.
				if (close && Transmit_Message(RADIO_HELLO, nearest) == RADIO_ROGER) {
					Status = HEADINGHOME;
					break;
				}
				ScenarioInit++;
				nearest = TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Class->Dock, 0, 1);
				ScenarioInit--;
				if (nearest != NULL) {
					if (Distance_To(nearest) > 3 * CELL_LEPTON_W || teleporter) {
						Cell cell(nearest->Get_Coord());
						Cell nearby = cell;
						nearby.X += nearest->Class->QueueingCell.X;
						nearby.Y += nearest->Class->QueueingCell.Y;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Approach the configured queue from our own side. Keep
						// the docking destination and radio handshake unchanged.
						if (!teleporter && Class->Harvester && !Class->Weeder &&
#ifdef YR_PATH_BENCHMARK
							!PathBench::Traffic::prior &&
#endif
							!IsOnBridge && (Class->Speed == SPEED_WHEEL || Class->Speed == SPEED_TRACK) &&
							Map.In_Local_Radar(nearby, true) && !Map[nearby].IsUnderBridge) {
							const auto q = nearest->Class->QueueingCell;
							const Cell from = Get_Cell();
							const bool alongX = abs(q.X) > abs(q.Y);
							const int offset = alongX ? from.Y - nearby.Y : from.X - nearby.X;
							if ((q.X || q.Y) && offset) {
								const int side = offset > 0 ? 1 : -1;
								const Cell candidate = nearby + (alongX ? Cell(0, side) : Cell(side, 0));
								if (Map.In_Local_Radar(candidate, true) &&
									Map[candidate].Height == Map[nearby].Height &&
									!Map[candidate].IsUnderBridge && Map[candidate].Passability == PASSABLE_LAND &&
									Map[candidate].Is_Clear_To_Move(Class->Speed, false, false) &&
									Map.Is_Same_Cell_Zone(from, candidate, Class->MZone, false, false, false))
									nearby = candidate;
							}
						}
#endif
						nearby = Map.Nearby_Location(nearby, SPEED_WHEEL);
						if (nearby != CELL_NONE) {
							Assign_Destination(&Map[nearby], true);
						} else {
							Assign_Destination(NULL, true);
						}
					}
				}
			}
			break;

		case HEADINGHOME:
			QueueMission(MISSION_ENTER, false);
			return(1);

		case GOINGTOIDLE:
			if (IsUseless) {
				if (TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Rule->RepairBay, 0, 1) != NULL) {
					QueueMission(MISSION_REPAIR, false);
				} else {
					QueueMission(MISSION_HUNT, false);
				}
			}
			BuildingClass * bptr = Map[Get_Coord()].Cell_Building();
			if (bptr != NULL) {
				if (bptr->Class->IsRefinery || bptr->Class->IsWeeder) {
					Assign_Destination(&Map[Nearby_Location(bptr)], true);
				}
			}
			QueueMission(MISSION_GUARD, false);
			break;
	}
	int delay = Current_Mission_Control().Normal_Delay();
	return(delay + Random_Pick(0, 2));
}

// FUNCTION: GAMEMD 0x0073EFC0
int UnitClass::Do_MISSION_HUNT(void)
{
	if (Class->DeploysInto != NULL && (Rule->BuildConst.Is_In_List(Class->DeploysInto) || TarCom != NULL || House->Is_Human_Player())) {
		switch (Status) {
			case 0:
				if (Goto_Clear_Spot()) {
					if (Try_To_Deploy()) {
						Status = 1;
					}
				}
				break;

			case 1:
				if (!IsDeploying) {
					Status = 0;
				}
				break;
		}
	} else {
		return(BASECLASS::Do_MISSION_HUNT());
	}
	return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
}

// FUNCTION: GAMEMD 0x0073F0A0
MoveType UnitClass::Can_Enter_Cell(CellClass const *cellptr, FacingType dir, int cell_height, CellClass const *cellptr2,
                                   bool use_locomotor_enter_check) const
{
	bool bridge = cellptr->IsUnderBridge && (cell_height == -1 || abs(cell_height - cellptr->Height) > 1);
	unsigned char flags = cellptr->Flag.Composite;
	bool vehicle = cellptr->Flag.Occupy.Vehicle;
	HousesType inftype = cellptr->InfType;
	TubeClass *tunnel = cellptr->Get_Tunnel();
	LandType movement_land=cellptr->Land_Type();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Environment::UnderPlatform(*this,*cellptr)) movement_land=LAND_WATER;
#endif

	if (Class->MovementRestrictedTo != LAND_NONE) {
		if (cellptr->Land_Type() == LAND_TUNNEL) {
			IsometricTileTypeClass *itptr = IsometricTileTypes[cellptr->ITType];
			if ((itptr->Width == 5 && itptr->Height == 3) || (itptr->Width == 4 && itptr->Height == 3)) {
				if (cellptr->SubTile != 2)
					return (MOVE_NO);
			} else if (((itptr->Width == 3 && itptr->Height == 4) || (itptr->Width == 3 && itptr->Height == 5)) &&
			           cellptr->SubTile != 6) {
				return (MOVE_NO);
			}
		}
		if (movement_land != Class->MovementRestrictedTo && movement_land != LAND_TUNNEL) {
			if (cellptr->Overlay < OVERLAY_BRIDGEHEAD21 || cellptr->Overlay > OVERLAY_BRIDGEHEAD22 ||
			    cell_height == cellptr->Height)
				return (MOVE_NO);
		}
	}
	if (dir == FACING_COUNT) {
		if (tunnel != NULL) {
			Cell exit = tunnel->Exit;
			if (exit != Cell(0, 0))
				return (MOVE_OK);
		}
		return (MOVE_NO);
	}
	if (tunnel != NULL) {
		int dist = abs(dir - tunnel->EnterDir);
		if (dist > 2 && dist < 6 && dir != FACING_NONE)
			return (MOVE_NO);
	}
	FacingType opposite = Facing_Sub(dir, FACING_180);
	TubeClass *backtunnel = cellptr->Adjacent_Cell(opposite).Get_Tunnel();
	if (backtunnel != NULL) {
		int dist = abs(opposite - backtunnel->EnterDir);
		if (dist > FACING_90 && dist < FACING_270 && dir != FACING_NONE)
			return (MOVE_NO);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->Underwater && cellptr->IsUnderBridge && !IsOnBridge && cellptr->Land_Type()==LAND_WATER) {
		const auto* dive=GameExtensions::Units::Traits(Class->Name());
		if (dive && (dive->flags&YR_DIVE_NO_BRIDGE)) return MOVE_NO;
	}
#endif
	MoveType retval = Can_Reach(cellptr, dir, cell_height, bridge, cellptr2);
	if (retval == MOVE_NO)
		return (MOVE_NO);
	if (cell_height != -1 && cellptr->IsUnderBridge && cell_height == cellptr->Height + BRIDGE_CELL_HEIGHT) {
		flags = cellptr->BridgeFlag.Composite;
		vehicle = cellptr->BridgeFlag.Occupy.Vehicle;
		inftype = cellptr->BridgeInfType;
	}
	if (!ScenarioInit && !Map.In_Local_Radar(cellptr) && !Is_Allowed_To_Leave_Map() && IsInPlayfield)
		return (MOVE_NO);
	retval = BASECLASS::Can_Enter_Cell(cellptr, dir, cell_height, cellptr2, use_locomotor_enter_check);
	if (retval == MOVE_NO)
		return (MOVE_NO);

	if (cellptr->Overlay != OVERLAY_NONE) {
		OverlayTypeClass const *optr = OverlayTypes[cellptr->Overlay];
		if (optr->IsCrate && !House->Is_Human_Player() && Session.Type == GAME_NORMAL)
			return (MOVE_NO);
		if (optr->IsWall) {
			if ((optr->IsCrushable && (Class->IsCrusher || Has_Ability(ABILITY_CRUSHER))) ||
			    (optr->IsWall && Class->MZone == MZONE_CRUSHER_ALL)) {
				if (House->Is_Ally(cellptr->Owner)) {
					if (retval < MOVE_FRIENDLY_DESTROYABLE)
						retval = MOVE_FRIENDLY_DESTROYABLE;
				}
			} else {
				if (Is_Weapon_Equipped()) {
					WarheadTypeClass const *warhead = Get_Class_Weapon_Data(0)->Weapon->WarheadPtr;
					if (warhead->IsWallDestroyer || (warhead->IsWoodDestroyer && optr->Armor == ARMOR_WOOD)) {
						if (House->Is_Ally(cellptr->Owner)) {
							if (retval < MOVE_FRIENDLY_DESTROYABLE)
								retval = MOVE_FRIENDLY_DESTROYABLE;
						} else {
							if (retval < MOVE_DESTROYABLE)
								retval = MOVE_DESTROYABLE;
						}
					} else {
						return (MOVE_NO);
					}
				} else {
					return (MOVE_NO);
				}
			}
		}
	}

	bool crushable = false;
	ObjectClass *obj = cellptr->Cell_Occupier(bridge);
	while (obj != NULL) {
		if (static_cast<ObjectClass const *>(this) != obj) {
			if (ParasiteImUsing != NULL && ParasiteImUsing->Victim != NULL) {
				if (obj->Get_Cell() == ParasiteImUsing->Victim->Get_Cell())
					return (MOVE_OK);
			}
			TechnoClass *contact = obj->Is_Techno() ? static_cast<TechnoClass *>(obj) : NULL;
			if (ContainsLink(contact) && obj->RTTI == RTTI_BUILDING &&
			    !static_cast<BuildingClass *>(obj)->FUN_00458A00(cellptr)) {
				obj = obj->Next;
				continue;
			}
			if (Class->SmallVisceroid && obj->RTTI == RTTI_UNIT && static_cast<UnitClass *>(obj)->Class->SmallVisceroid)
				return (MOVE_OK);
			if (obj->RTTI == RTTI_BUILDING) {
				BuildingClass *building = static_cast<BuildingClass *>(obj);
				if (Mission == MISSION_ENTER && obj == NavCom && building->Class->UnitAbsorb &&
				    !building->IsBeingWarpedOut())
					return (MOVE_OK);
				if (Mission == MISSION_EATEN && obj == NavCom && building->Class->Grinding &&
				    !building->IsBeingWarpedOut())
					return (MOVE_OK);
				if (building->Class->Grinding) {
					ObjectClass *occupier = Map[Cell(Center_Coord())].Cell_Occupier();
					while (occupier != NULL) {
						if (occupier == building)
							return (MOVE_OK);
						occupier = occupier->Next;
					}
				}
				if (building->Class->IsGate) {
					if (!building->Is_Gate_Open()) {
						if (building->House->Is_Ally(House)) {
							if (retval < MOVE_CLOSED_GATE)
								retval = MOVE_CLOSED_GATE;
						} else {
							if (!Is_Weapon_Equipped())
								return (MOVE_NO);
							if (retval < MOVE_DESTROYABLE)
								retval = MOVE_DESTROYABLE;
						}
					}
					obj = obj->Next;
					continue;
				}
				if ((building->Class->IsCanUnitRepair || building->Class->Bunker) &&
				    cellptr->Cell_Building() == building && !building->FUN_00458A00(cellptr)) {
					obj = obj->Next;
					continue;
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if ((building->Class->IsInvisibleInGame || building->Class->Fort.Passable) &&
					!building->Class->IsLaserFence && !building->Class->IsFirestormWall) {
#else
				if (building->Class->IsInvisibleInGame) {
#endif
					obj = obj->Next;
					continue;
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (building->Class->IsLaserFence && building->LaserFenceFrame < 8) return MOVE_NO;
#endif
				if (building->Class->IsLaserFence &&
				    (building->LaserFenceFrame == 12 || building->LaserFenceFrame == 8)) {
					obj = obj->Next;
					continue;
				}
				if (building->Class->IsFirestormWall) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (building->House->FirestormDefenseActivated && !Class->IsIgnoresFirestorm)
#else
					if (building->House->FirestormDefenseActivated)
#endif
						return (MOVE_NO);
					obj = obj->Next;
					continue;
				}
				if (building->Class->IsBibbed
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					&& building->House->Is_Ally(this)
#endif
				) {
					if (Map[Adjacent_Cell(cellptr->CellID, FACING_E)].Cell_Building() != building) {
						obj = obj->Next;
						continue;
					}
				}
			}
			if (Mission == MISSION_ENTER && obj == NavCom && obj->RTTI == RTTI_UNIT)
				return (MOVE_OK);
			if (Mission == MISSION_GUARD_AREA && ArchiveTarget == obj)
				return (MOVE_NO);
			FootClass *foot;
			if (obj->AbstractFlags & 4) {
				foot = static_cast<FootClass *>(obj);
			} else {
				foot = NULL;
			}
			bool is_moving =
			    foot != NULL && (foot->NavCom || foot->PrimaryFacing.Is_Rotating() || foot->Locomotion->Is_Moving());
			if (House->Is_Ally(obj)) {
				if (is_moving) {
					struct CollisionFacings {
						int Self;
						int Other;
					} facings;
					facings.Self = PrimaryFacing.Current().As_Dir8();
					DirType reverse = static_cast<FootClass *>(obj)->PrimaryFacing.Current().Right_180();
					facings.Other = reverse.As_Dir8();
					// The exact bearing requires atan2. Only a nearby oncoming
					// vehicle can fail this collision check.
					if (facings.Self == facings.Other &&
					    ::Distance(Center_Coord(), obj->Center_Coord()) <= 2 * CELL_LEPTON - 1 &&
					    ::Direction(PositionCoord, obj->PositionCoord).As_Dir8() == facings.Self)
						return (MOVE_NO);
					if ((foot->IsOccupyingCell && foot->RTTI != RTTI_INFANTRY) ||
					    foot->Locomotion->Will_Jump_Tracks()) {
						if (retval < MOVE_MOVING_BLOCK)
							retval = MOVE_MOVING_BLOCK;
					}
				} else {
					if (obj->RTTI == RTTI_BUILDING)
						return (MOVE_NO);
					if (retval < MOVE_TEMP)
						retval = MOVE_TEMP;
				}
			} else {
				TechnoClass const *techno = Dynamic_Cast<TechnoClass const *>((AbstractClass const *)obj);
				if (techno != NULL && techno->Cloak == CLOAKED) {
					if (retval < MOVE_CLOAK)
						retval = MOVE_CLOAK;
				} else {
					if ((Class->IsCrusher || Has_Ability(ABILITY_CRUSHER)) && obj->IsCrushable((TechnoClass *)this)) {
						if (!House->Is_Ally(obj))
							crushable = true;
					} else {
						if (Get_Class_Weapon_Data(0)->Weapon == NULL && !Class->IsTrain)
							return (MOVE_NO);
						switch (obj->Fetch_RTTI()) {
						case RTTI_TERRAIN: {
							int which = What_Weapon_Should_I_Use(obj);
							WeaponTypeClass const *weapon = Get_Class_Weapon_Data(which)->Weapon;
							if (weapon == NULL || weapon->WarheadPtr == NULL || !weapon->WarheadPtr->IsWoodDestroyer)
								return (MOVE_NO);
						}
						default:
							if (retval < MOVE_DESTROYABLE)
								retval = MOVE_DESTROYABLE;
							break;
						case RTTI_BUILDING:
							if (static_cast<BuildingClass *>(obj)->Class->IsBridgeRepairHut)
								return (MOVE_NO);
							if (retval < MOVE_DESTROYABLE)
								retval = MOVE_DESTROYABLE;
							break;
						}
					}
				}
			}
		} else {
			vehicle = false;
			flags &= ~0x20;
		}
		obj = obj->Next;
	}
	if (!bridge && Ground[movement_land].Cost[Class->Speed] == 0)
		return (MOVE_NO);
	if (retval == MOVE_OK && !crushable && (flags & 0x3F)) {
		if (vehicle) {
			retval = MOVE_MOVING_BLOCK;
		} else {
			if (inftype != HOUSE_NONE && House->Is_Ally(inftype)) {
				retval = MOVE_MOVING_BLOCK;
			} else {
				if (!Class->IsCrusher && !Has_Ability(ABILITY_CRUSHER)) {
					if (Class->IsTrain || (Get_Class_Weapon_Data(0)->Weapon != NULL &&
					                       Get_Class_Weapon_Data(0)->Weapon->Bullet->IsAntiGround)) {
						retval = MOVE_DESTROYABLE;
					} else {
						return (MOVE_NO);
					}
				}
			}
		}
	}
	if (retval == MOVE_OK && crushable && vehicle) {
		if (cellptr->Cell_Unit() == NULL || !cellptr->Cell_Unit()->IsCrushable((TechnoClass *)this))
			return (MOVE_MOVING_BLOCK);
	}
	return (retval);
}

bool __fastcall Planning_Allows_Event_Type(int action);

// FUNCTION: GAMEMD 0x0073FD50
ActionType UnitClass::What_Action(ObjectClass const * object, bool disallow_force) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (House==PlayerPtr && object && !disallow_force && !Keyboard->Down(Options.KeyForceAttack1) &&
		!Keyboard->Down(Options.KeyForceAttack2) && !Keyboard->Down(Options.KeySelect1) && !Keyboard->Down(Options.KeySelect2)) {
		if (GameExtensions::Counters::Slots::CanBoard(*this,object)) return ACTION_ENTER;
	}
#endif
	ActionType action = BASECLASS::What_Action(object, disallow_force);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if ((action==ACTION_SELECT || action==ACTION_NONE) && object && object->Fetch_RTTI()==RTTI_UNIT &&
		Can_Tote(*this,*static_cast<UnitClass const*>(object))) return ACTION_TOTE;
#endif
	if (action == ACTION_TOGGLE_SELECT) {
		return(ACTION_TOGGLE_SELECT);
	}

	if (Combat_Damage(-1) < 0 && House->Is_Player_Control() && action != ACTION_SELF) {
		if (House->Is_Ally(object)) {
			if (object->IsStrange() && object != this && object->Considered_Vehicle()) {
				if (object->Fetch_RTTI() != RTTI_AIRCRAFT ||
					Map[object->Center_Coord()].Cell_Building() == NULL) {
					if (object->HealthRatio < Rule->ConditionGreen) {
						action = ACTION_GREPAIR;
					}
				}
			} else if (object->Fetch_RTTI() != RTTI_BUILDING) {
				action = ACTION_SELECT;
			}
		} else {
			action = ACTION_NONE;
		}
	}

	if (action == ACTION_ATTACK && !Can_Player_Fire()) {
		if ((Class->IsCrusher || Has_Ability(ABILITY_CRUSHER)) &&
			object->IsCrushable((UnitClass *)this)) {
			action = ACTION_MOVE;
		} else {
			action = ACTION_SELECT;
		}
	}

	if (action == ACTION_SELF) {
		if (Planning_Allows_Event_Type(action)) {
			if (Class->DeploysInto != NULL) {
				Cell cell = Center_Coord().As_Cell();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                auto* deployType=GameExtensions::Placing::Deployment(*this,cell);
#else
                auto* deployType=Class->DeploysInto;
#endif
				if (deployType->Width() > 2 ||
					deployType->Height(false) > 2) {
					cell = Adjacent_Cell(cell, FACING_NW);
				}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                if (!deployType->IsCanPlaceAnywhere &&
                    !deployType->Legal_Placement_Except(cell, nullptr, this) &&
                    !GameExtensions::Placing::DeployPreview(*this, cell)) {
                    action = ACTION_NO_DEPLOY;
                }
#else
				((UnitClass *)this)->Mark(MARK_UP);
				Locomotion->Mark_All_Occupation_Bits(MARK_UP);
				if (!Class->DeploysInto->Legal_Placement(cell)) {
					action = ACTION_NO_DEPLOY;
				}
				Locomotion->Mark_All_Occupation_Bits(MARK_DOWN);
				((UnitClass *)this)->Mark(MARK_DOWN);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			} else if (Class->IsSimpleDeployer && !Deployed && !Can_Convert_Here(*this)) {
				action = ACTION_NO_DEPLOY;
#endif
			} else if (!Class->IsSimpleDeployer) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (BunkerLinkedItem == NULL && Deploy_Uses_Passengers(*this, false)) {
#else
				if (Class->MaxPassengers > 0 && BunkerLinkedItem == NULL) {
#endif
					if (Cargo.How_Many() == 0) {
						action = ACTION_NO_DEPLOY;
					} else if (!IsOnBridge) {
						CellClass * cell = &Map[(Coord const &)PositionCoord];
						ObjectClass * passenger = Cargo.Attached_Object();
						if (passenger != NULL &&
							Ground[cell->Land_Type()].Cost[
								passenger->Techno_Type_Class()->Speed] < 0.01 &&
							cell->Land_Type() != LAND_WATER) {
							action = ACTION_NO_DEPLOY;
						}
						if (Class->Speed != SPEED_HOVER && Get_Height_AGL() != 0) {
							action = ACTION_NO_DEPLOY;
						}
					}
				} else if (Class->DeployFire) {
					action = ACTION_SELF;
				} else if (BunkerLinkedItem == NULL) {
					action = ACTION_NONE;
				}
			}
		} else {
			action = ACTION_NO_DEPLOY;
		}
	}

	if (action == ACTION_SELF && !Can_Deploy_Now()) {
		action = ACTION_NO_DEPLOY;
	}

	TechnoClass const * techno = As_Techno(const_cast<ObjectClass *>(object));
	if (action == ACTION_SELECT && House->Is_Player_Control() &&
		techno != NULL && techno->House->Is_Ally(this) &&
		!techno->IsBeingWarpedOut()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (object->Fetch_RTTI() == RTTI_BUILDING) {
			const auto &site = *static_cast<const BuildingClass *>(object);
			if (site.Class->Grinding) return BuildingStatus::Can_Grind(site, *this) ? ACTION_EATEN : ACTION_NO_ENTER;
		}
#endif
		if (object->Fetch_RTTI() == RTTI_BUILDING &&
			((UnitClass *)this)->Transmit_Message(
				RADIO_CAN_LOAD, (RadioClass *)object) == RADIO_ROGER) {
			if (Class->MZone == MZONE_FLYER) {
				action = ACTION_NO_ENTER;
			} else if (object != NULL &&
					   ((BuildingClass const *)object)->Class->Grinding) {
				action = ACTION_EATEN;
			} else {
				action = ACTION_ENTER;
			}
		}
	}

	if (House->Is_Player_Control() && action == ACTION_SELECT &&
		object->Fetch_RTTI() == RTTI_BUILDING) {
		BuildingClass * building = (BuildingClass *)object;
		if (building->Class->IsCanUnitRepair &&
			((UnitClass *)this)->Transmit_Message(
				RADIO_CAN_LOAD, building) == RADIO_ROGER &&
			!building->HasAnyLink() &&
			!building->Cargo.Is_Something_Attached()) {
			action = ACTION_MOVE;
		}
	}

	if (House->Is_Player_Control() && action == ACTION_SELECT) {
		if (object->Fetch_RTTI() == RTTI_BUILDING) {
			BuildingClass * building = (BuildingClass *)object;
			if (building->Class->Bunker &&
				((UnitClass *)this)->Transmit_Message(
					RADIO_CAN_LOAD, building) == RADIO_ROGER &&
				!building->HasAnyLink() &&
				!building->Cargo.Is_Something_Attached()) {
				action = ACTION_MOVE;
			}
		}
	} else if (action == ACTION_ATTACK) {
		if (!Is_Weapon_Equipped()) {
			action = ACTION_ATTACK_SUPPORT;
		}
	}

	if (action != ACTION_NO_ENTER) {
		if (House->Is_Ally(object) && House->Is_Player_Control() &&
			!object->IsBeingWarpedOut() && !object->IsWarpingIn() &&
			Dynamic_Cast<TechnoClass const *>(object) != NULL &&
			action != ACTION_ATTACK && action != ACTION_GREPAIR &&
			action != ACTION_GUARD_AREA) {
			TechnoTypeClass const * type = object->Techno_Type_Class();
			if (object != this && type != NULL && (type->MaxPassengers > 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				|| GameExtensions::Counters::Slots::Carrier(*static_cast<const TechnoClass*>(object))
#endif
			)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (type->NoManualEnter) return ACTION_SELECT;
#endif
				if (object != NULL && (object->AbstractFlags & 4) &&
					((FootClass const *)object)->Locomotion->Is_Moving()) {
					action = ACTION_NO_ENTER;
				} else {
					switch (((UnitClass *)this)->Transmit_Message(
						RADIO_CAN_LOAD, (RadioClass *)object)) {
						case RADIO_ROGER:
							action = ACTION_ENTER;
							break;
						case RADIO_NEGATIVE:
							action = ACTION_NO_ENTER;
							break;
					}
				}
			}
		}
	}

	if (House->Is_Player_Control() && Class->IsSimpleDeployer && Deployed) {
		if (action == ACTION_MOVE) {
			action = ACTION_NOMOVE;
		} else if (action == ACTION_ATTACK) {
			bool inrange = false;
			if (Class->DeployFire) {
				int weapon = What_Weapon_Should_I_Use(NULL);
				inrange = In_Range((AbstractClass *)object, weapon);
			}
			if (!inrange) {
				return(ACTION_NOMOVE);
			}
		}
	}

	if (action == ACTION_NONE && House->Is_Player_Control() && Can_Player_Move()) {
		action = ACTION_NOMOVE;
	}
	if (action == ACTION_ATTACK && !Can_Attack_Now()) {
		action = ACTION_NONE;
	}
	if (action == ACTION_NOMOVE) {
		if (object->IsDisguised() && object->GetDisguiseHouse(true) == NULL &&
			object->GetDisguise(true)->Fetch_RTTI() == RTTI_OVERLAYTYPE) {
			action = ACTION_MOVE;
		}
	} else if (action == ACTION_ATTACK && object->Class_Of()->IsImmune) {
		action = ACTION_NOMOVE;
	}
	return(action);
}

// FUNCTION: GAMEMD 0x007404B0
ActionType UnitClass::What_Action(Cell const & cell, bool check_fog, bool disallow_force) const
{
	if (!House->Is_Player_Control()) {
		return(ACTION_NONE);
	}

	CellClass * cellptr = &Map[cell];

	ActionType action = BASECLASS::What_Action(cell, check_fog, disallow_force);

	if (Combat_Damage() < 0 && House->Is_Player_Control() && action == ACTION_ATTACK) {
		action = ACTION_ATTACK_SUPPORT;
	}

	OverlayType overlay = OVERLAY_NONE;
	if (check_fog && Scen->Special.IsFogOfWar && cellptr->FoggedObjects != NULL) {
		for (int i = 0; i < cellptr->FoggedObjects->Count(); i++) {
			FoggedObjectClass * fogged = (*cellptr->FoggedObjects)[i];
			if (fogged->CanDraw && fogged->RTTI == RTTI_OVERLAY) {
				overlay = fogged->Overlay;
			}
		}
	}

	Coord coord = cell;
	coord.Z = Map.Get_Height_GL(coord);
	if (Map[coord].IsUnderBridge) {
		coord.Z += BRIDGE_LEPTON_HEIGHT;
	}

	if (!Map.Is_Shrouded(coord)) {
		if (action == ACTION_MOVE) {
			LandType land = cellptr->Land_Type();
			if ((land == LAND_TIBERIUM || overlay != OVERLAY_NONE && OverlayTypes[overlay]->IsTiberium && check_fog) && Class->Harvester) {
				return(ACTION_HARVEST);
			}
			if ((land == LAND_WEEDS || overlay == OVERLAY_VEINS && cellptr->OverlayData >= OVERLAYDATA_FIRST_SOLID_VEIN && check_fog) && Class->Weeder) {
				return(ACTION_HARVEST);
			}
			if ((land == LAND_TIBERIUM || overlay != OVERLAY_NONE && OverlayTypes[overlay]->IsTiberium && check_fog) && Class->ResourceDestination && Class->ResourceGatherer) {
				return(ACTION_HARVEST);
			}
		}
	}

	if (action == ACTION_MOVE) {
		if (Map[cell].Has_Tunnel()) {
			if (Map[cell].Can_Enter_Tunnel((FootClass *)this)) {
				return(ACTION_ENTER_TUNNEL);
			}
			return(ACTION_NO_ENTER_TUNNEL);
		}
		if (Deployed || Deploying || Undeploying) {
			action = ACTION_NONE;
		}
	}

	if (House->Is_Player_Control() && Class->IsSimpleDeployer && Deployed) {
		if (action == ACTION_MOVE) {
			action = ACTION_NOMOVE;
		} else if (action == ACTION_ATTACK) {
			bool inrange = false;
			if (Class->DeployFire) {
				int weapon = What_Weapon_Should_I_Use(NULL);
				Coord coord = cell;
				inrange = In_Range(coord, weapon);
			}
			if (!inrange) {
				action = ACTION_NOMOVE;
			}
		}
	}

	if (action == ACTION_ATTACK && !Can_Attack_Now()) {
		action = ACTION_NONE;
	}

	return(action);
}

// FUNCTION: GAMEMD 0x00740810
int UnitClass::Do_MISSION_GUARD(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SlaveManager && Class->Harvest.Due(Frame, CurrentMissionStartTime, Rule->SlaveMinerKickFrameDelay) && SlaveManager->ShouldWakeUpNow()) {
#else
	if (SlaveManager != NULL && Rule->SlaveMinerKickFrameDelay + CurrentMissionStartTime < Frame && SlaveManager->ShouldWakeUpNow()) {
#endif
		SlaveManager->FUN_006B0CC0();
		return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
	}

	if (Class->Harvester || Class->Weeder) {
		if (!House->Is_Human_Player()) {
			for (int i = 0; i < Class->Dock.Count(); i++) {
				if (House->BQuantity.Value(Class->Dock[i]->HeapID) > 0) {
					if (Class->Harvester && House->IsTiberiumShort) {
						break;
					}
					QueueMission(MISSION_HARVEST, false);
					return(1);
				}
			}
		} else if (Class->Teleporter) {
			CellClass * cell = Get_Cell_Ptr();
			for (int i = 0; i < FACING_COUNT; i++) {
				BuildingClass * building = cell->Adjacent_Cell((FacingType)i).Cell_Building();
				if (building != NULL && building->Class->IsRefinery && building->House == House) {
					QueueMission(MISSION_HARVEST, false);
					return(1);
				}
			}
			if (Tiberium_Load() == 1 && Locomotion->Is_Moving()) {
				QueueMission(MISSION_HARVEST, false);
				return(1);
			}
		}
	}

	if (Class->DeploysInto != NULL && Rule->BuildConst.Is_In_List(Class->DeploysInto) && House->IsBaseBuilding && !House->Is_Human_Player()) {
		QueueMission(MISSION_UNLOAD, false);
		return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
	}

	if (Class->Weeder && IsDroppedFromTeam) {
		IsDroppedFromTeam = false;
		QueueMission(MISSION_HARVEST, false);
	}
	return(BASECLASS::Do_MISSION_GUARD());
}

// FUNCTION: GAMEMD 0x00740A90
int UnitClass::Do_MISSION_MOVE(void)
{
	IsHarvesting = false;

	if (Deployed || Deploying || Undeploying) {
		QueueMission(MISSION_GUARD, false);
		return(1);
	}

	if (!Door.Is_Door_Closed()) {
		APC_Close_Door();
	}

	return(BASECLASS::Do_MISSION_MOVE());
}

// FUNCTION: GAMEMD 0x00740B10
int UnitClass::Do_MISSION_PATROL(void)
{
	IsHarvesting = false;

	if (!Door.Is_Door_Closed()) {
		APC_Close_Door();
	}

	return(BASECLASS::Do_MISSION_PATROL());
}

// FUNCTION: GAMEMD 0x00740B60
FacingType UnitClass::Desired_Load_Dir(ObjectClass * passenger, Cell & moveto) const
{
	FacingType face = FACING_N;
	FacingType faceto;
	if (passenger != NULL) {
		faceto = (FacingType)Direction(passenger->Center_Coord()).As_Dir256();
	} else {
		faceto = (FacingType)(PrimaryFacing.Current().Right_180()).As_Dir256();
	}

	FacingType bestdir = FACING_N;
	int bestval = -1;
	for (; face < FACING_COUNT; face++) {
		int value = 0;
		Cell cellnum = Adjacent_Cell(PositionCell, face);

		if (passenger != NULL) {
			value = (passenger->Can_Enter_Cell(&Map[cellnum], face, Get_Cell_Height()) == MOVE_OK || passenger->PositionCell == cellnum) ? 128 : -128;
		} else {
			CellClass * cell = &Map[Cell(cellnum)];
			if (Ground[cell->Land_Type()].Cost[SPEED_FOOT] == 0 || cell->Flag.Occupy.Building || cell->Flag.Occupy.Vehicle || cell->Flag.Occupy.Monolith || (cell->Flag.Composite & 0x01F) == 0x01F) {
				value = -128;
			} else {
				if (cell->Cell_Techno() && !House->Is_Ally(cell->Cell_Techno())) {
					value = -128;
				} else {
					value = 128;
				}
			}
		}

		value -= (int)abs((int)(signed char)DirType(face).As_Dir256() - (int)(signed char)faceto);
		if (face == FACING_S) {
			value -= 100;
		}

		if (bestval == -1 || value > bestval) {
			bestval = value;
			bestdir = face;
		}
	}

	FacingType facing = FACING_S;
	moveto = CELL_NONE;
	if (bestval > 0) {
		moveto = Adjacent_Cell(PositionCell, bestdir);
		facing = (FacingType)Harvester_Load_List[bestdir];
	}

	if (Class->IsTrain) {
		facing = PrimaryFacing.Current().As_Dir8();
	}

	return(facing);
}

// FUNCTION: GAMEMD 0x00740DF0
bool UnitClass::Flag_Attach(HousesType house)
{
	if (house != HOUSE_NONE && Flagged == HOUSE_NONE) {
		Flagged = house;
		Mark(MARK_CHANGE);
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00740E20
bool UnitClass::Flag_Remove(void)
{
	if (Flagged != HOUSE_NONE) {
		Flagged = HOUSE_NONE;
		Mark(MARK_CHANGE);
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00740E50
int UnitClass::Pip_Count(void) const
{
	return(BASECLASS::Pip_Count());
}

// FUNCTION: GAMEMD 0x00740E60
void UnitClass::APC_Close_Door(void)
{
	Door.Close_Door(Class->DeployTime);
}

// FUNCTION: GAMEMD 0x00740E80
void UnitClass::APC_Open_Door(void)
{
	if (!Locomotion->Is_Moving() && !IsRotating) {
		Door.Open_Door(Class->DeployTime);
	}
}

// FUNCTION: GAMEMD 0x00740EE0
InfantryTypeClass const * UnitClass::Crew_Type(void) const
{
	return(BASECLASS::Crew_Type());
}

// FUNCTION: GAMEMD 0x00740EF0
int UnitClass::Do_MISSION_REPAIR(void)
{
	BuildingClass * nearest = TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Rule->RepairBay, 0, 0);

	IsHarvesting = false;

	if (nearest == NULL) {
		if (TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Rule->RepairBay, 0, 1)) {
			Enter_Idle_Mode();
		}
	} else {
		if (Transmit_Message(RADIO_HELLO, nearest) == RADIO_ROGER) {
			QueueMission(MISSION_ENTER, false);
			return(1);
		}
	}

	return(Current_Mission_Control().Normal_Delay());
}

// FUNCTION: GAMEMD 0x00740F80
DirType UnitClass::Fire_Direction(void) const
{
	if (Class->IsTurretEquipped) {
		return(SecondaryFacing.Current());
	}

	return(BASECLASS::Fire_Direction());
}

// FUNCTION: GAMEMD 0x00740FD0
FireErrorType UnitClass::Can_Fire(AbstractClass * target, int which, bool check_range) const
{
	if (DeathCounter >= 0) {
		return(FIRE_CANT);
	}

	if (SpawnManager != NULL && SpawnManager->CountLaunchingSpawns()) {
		return(FIRE_BUSY);
	}

	if (DirectRockerLinkedUnit != NULL) {
		return(FIRE_ILLEGAL);
	}

	FireErrorType fire = BASECLASS::Can_Fire(target, which, check_range);

	if (fire == FIRE_OK || fire == FIRE_FACING) {
		bool buildable = Map[(Coord const &)PositionCoord].Can_Build_Here();
		if (Class->DeployToFire && Deploy_To_Fire() && !buildable) {
			return(FIRE_MUST_DEPLOY);
		}
	}

	if (fire == FIRE_OK) {
		if (IsTethered && FUN_0065AD40(0)->Fetch_RTTI() == RTTI_BUILDING) {
			return(FIRE_CANT);
		}

		WeaponTypeClass const * weapon = Get_Class_Weapon_Data(which)->Weapon;

		if (Combat_Damage() < 0) {
			TechnoClass const * techno = Dynamic_Cast<TechnoClass const *>((AbstractClass const *)target);
			if (techno == NULL || !techno->IsStrange() || techno->HealthRatio >= Rule->ConditionGreen) {
				return(FIRE_ILLEGAL);
			}
		}

		if (!Class->MobileFire && NavCom != NULL) {
			return(FIRE_MOVING);
		}

		if (!weapon->FireWhileMoving) {
			if (!Class->BalloonHover && NavCom != NULL) {
				return(FIRE_MOVING);
			}
			if (Class->BalloonHover && Locomotion->Is_Moving_Now()) {
				return(FIRE_MOVING);
			}
		}

		if ((weapon->UseSparkParticles || weapon->UseFireParticles) && NavCom != NULL) {
			return(FIRE_MOVING);
		}

		if (TemporalImUsing != NULL && NavCom != NULL) {
			return(FIRE_MOVING);
		}

		if (!IsFiring && IsRotating && weapon->Bullet->ROT == 0) {
			return(FIRE_ROTATING);
		}

		if (!weapon->OmniFire && !Class->LargeVisceroid && !Class->SmallVisceroid) {
			DirType turret;
			if (Class->IsTurretEquipped) {
				turret = SecondaryFacing.Current();
			} else {
				turret = PrimaryFacing.Current();
			}
			DirType rot = (weapon->Bullet->ROT ? DIR_STEP_16 : DIR_STEP_32);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!Class->IsTurretEquipped) {
				const auto *policy = GameExtensions::WeaponPolicy::ForType(Class->Name());
				if (policy && policy->moving_half_arc <= 32768u &&
					policy->moving_half_arc > unsigned(rot.As_Int()) &&
					const_cast<UnitClass *>(this)->Current_Speed() > 0) {
					rot = DirType(int(policy->moving_half_arc));
				}
			}
#endif
			if (rot < (turret - GetTargetDirection(target))) {
				return(FIRE_FACING);
			}
		}

		FireErrorType locomotion_fire = Locomotion->Can_Fire();
		if (locomotion_fire != FIRE_OK) {
			return(locomotion_fire);
		}
	}
	return(fire);
}

// FUNCTION: GAMEMD 0x00741340
BulletClass * UnitClass::Fire_At(AbstractClass * target, int which)
{
	BulletClass * bullet = NULL;
	WeaponTypeClass const * weap = Get_Class_Weapon_Data(which)->Weapon;
	if (weap == NULL) return(NULL);

	bool sync = false;
	if (which == 0) {
		int burst = BurstIndex % weap->Burst;
		int frame = burst < 2 ? Class->FiringSyncFrame[burst] : -1;
		sync = FiringSyncDelay != -1 && frame != -1;
	}

	if (Can_Fire(target, which, true) == FIRE_OK) {
		bullet = BASECLASS::Fire_At(target, which);

		if (bullet != NULL) {
#ifdef YR_ZEP_BENCHMARK
			ZepBenchmark::RecordShot(House);
#endif
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
			if (Class->MaxAmmo > 0 && Ammo < Class->MaxAmmo && !Class->IsManualReload) {
				StartReloading();
			}
#endif

			if (!sync && Class->FiringFrames > 0) {
				FiringSyncDelay = 2 * Class->FiringFrames - 1;
			}

			if (bullet->Class->Scalable) {
				bullet->InitScalable();
			}

			if (Class->DisguiseWhenStill) {
				DisguiseBlinkTimer = weap->DisguiseFakeBlinkTime;
			}
		}
	}

	return(bullet);
}

// FUNCTION: GAMEMD 0x00741490
ObjectTypeClass const * UnitClass::Class_Of(void) const
{
	return(Class);
}

// FUNCTION: GAMEMD 0x007414A0
double UnitClass::Tiberium_Load(void) const
{
	if (Class->Harvester || Class->Weeder) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!Class->Weeder) {
			const double load=GameExtensions::Counters::Gather(*this,-1);
			if (load>=0) return load;
		}
#endif
		return(Storage.Get_Total_Amount() / (double)Class->Capacity);
	}
	return(0.0);
}



// FUNCTION: GAMEMD 0x007414E0
AbstractClass * UnitClass::Approach_Target(bool force)
{
	if (!House->Is_Human_Player() && TarCom != NULL && NavCom == NULL) {
		TechnoClass * target = As_Techno(TarCom);
		if ((Class->IsCrusher || Has_Ability(ABILITY_CRUSHER)) && Distance(TarCom) < Rule->CrushDistance && target != NULL && ((ObjectClass *)target)->IsCrushable(this) && (Class->IsAutoCrush || !House->Is_Human_Player())) {
			if (!force) {
				Assign_Destination(TarCom, true);
			}
			return(TarCom);
		}
	}

	if (Class->BalloonHover) {
		WeaponTypeClass const * weap = Get_Class_Weapon_Data(What_Weapon_Should_I_Use(TarCom))->Weapon;
		if (weap != NULL && weap->Bullet != NULL && weap->Bullet->Vertical) {
			if (!force) {
				Assign_Destination(TarCom, true);
			}
			return(TarCom);
		}
	}

	if (Class->OmniCrusher &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Class->OmniCrusherAggressive &&
#endif
		TarCom != NULL && (!House->IsHuman || !ShouldLoseTargetNow) && As_Object(TarCom) != NULL && As_Object(TarCom)->IsCrushable(this)) {
		if (!force) {
			Assign_Destination(TarCom, true);
		}
		return(TarCom);
	}

	return(BASECLASS::Approach_Target(false));
}

// FUNCTION: GAMEMD 0x007416A0
void UnitClass::Overrun_Square(Cell const & cell, bool threaten)
{
#ifdef YR_PATH_BENCHMARK
	PathBench::Traffic::Scope phase(PathBench::Traffic::Crush);
#endif
	CellClass * cellptr = &Map[cell];
	bool isbridge = false;

	if (cellptr->IsUnderBridge) {
		isbridge = IsOnBridge || (Map[Center_Coord().As_Cell()].Height == (cellptr->Height + BRIDGE_CELL_HEIGHT));
	}

	if (Class->IsCrusher || Has_Ability(ABILITY_CRUSHER)) {
		if (threaten) {
			if (isbridge) {
				if (cellptr->BridgeFlag.Composite & 0x1F) {
					cellptr->Incoming(COORD_NONE, true, false, true);
				}
			} else {
				if (cellptr->Flag.Composite & 0x1F) {
					cellptr->Incoming(COORD_NONE, true, false, false);
				}
			}
		} else {
			ObjectClass * object = cellptr->Cell_Occupier(isbridge);
			bool crushed = false;
			bool crushed_unit = false;
			while (object != NULL) {
				if (object->IsCrushable(this) && (!House->Is_Ally(object) || Class->IsTrain) && Relative_Distance(object->Center_Coord()) < CELL_LEPTON * 64 && !object->IsFalling) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (object->Fetch_RTTI() == RTTI_INFANTRY && static_cast<InfantryClass *>(object)->NavCom == this &&
						object->Get_Mission() == MISSION_CAPTURE && AresHijack::Enter(*static_cast<InfantryClass *>(object), *this)) {
						break;
#else
					if (object->Fetch_RTTI() == RTTI_INFANTRY && ((InfantryClass *)object)->Class->IsVehicleThief && ((InfantryClass *)object)->NavCom == this && !Class->IsTrain) {
						ObjectClass * next = object->Next;
						IsOwnedByPlayer = ((InfantryClass *)object)->IsOwnedByPlayer;
						Detach_All(false);
						Captured(((InfantryClass *)object)->House, true);
						object->Delete_Me();
						object = next;
#endif
					} else {
						ObjectClass * next = object->Next;
						crushed = true;
						if (object->Fetch_RTTI() == RTTI_UNIT) {
							crushed_unit = true;
						}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Keep the rank and warhead before the victim leaves the cell.
						int damage = 0;
						WarheadTypeClass const *warhead = nullptr;
						if (object->Is_Techno()) {
							auto const &victim = *static_cast<TechnoClass const *>(object);
							auto const *type = victim.Techno_Type_Class();
							const int rank = victim.Veterancy.Is_Elite() ? 2 : victim.Veterancy.Is_Veteran() ? 1 : 0;
							damage = type->CrushDamage[rank];
							warhead = type->CrushDamageWarhead ? type->CrushDamageWarhead : Rule->C4Warhead;
						}
#endif
						VocClass::PlayAt(object->Class_Of()->CrushSound, PositionCoord, NULL);
						object->Destroy();
						object->RegisterDestruction(this);
						object->Mark(MARK_UP);
						object->Limbo();
						object->Delete_Me();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (damage && warhead) {
							const auto result = Take_Damage(damage, 0, warhead, nullptr, false, false, nullptr);
							if (result == RESULT_DESTROYED || result == RESULT_ALREADY_DESTROYED ||
								!IsActive || IsInLimbo || Strength <= 0) return;
						}
#endif
						object = next;
					}
				} else {
					object = object->Next;
				}
			}
			if (crushed) {
				Do_Uncloak(false);
				if (crushed_unit && RockingForwardsPerFrame == 0.0f) {
					RockingForwardsPerFrame = -0.05f;
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00741970
void UnitClass::Assign_Destination(AbstractClass * target, bool immediate)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target && target->Fetch_RTTI()==RTTI_UNIT && (CurrentMission==MISSION_MOVE || MissionQueue==MISSION_MOVE) &&
		Can_Tote(*this,*static_cast<UnitClass*>(target))) {
		LiftRequest=target->Fetch_ID();
		target=static_cast<UnitClass*>(target)->Get_Cell_Ptr();
	}
	if (AutoDeployCell && target && (!Is_Target_Cell(target) ||
		As_Cell(target)->CellID.Y*MAP_CELL_W+As_Cell(target)->CellID.X+1 != AutoDeployCell)) AutoDeployCell=0;
#endif
	if (Class->BalloonHover && target == NULL && NavCom != NULL && TarCom != NULL) {
		if (NavCom == TarCom
			|| (Is_Target_Cell(NavCom) && As_Cell(NavCom)->Cell_Occupier() == TarCom)
			|| GetTargetDirection(TarCom).Is_Complete_Turn(PrimaryFacing.Current(), DirType(0x4000))) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (JumpjetLocomotionClass::From(Locomotion) && IsCloseEnoughToAttack(TarCom)) Stop_Driver();
#endif
			if (Get_Mission() != MISSION_ATTACK) {
				Set_Mission(MISSION_ATTACK);
			}
			return;
		}
	}

	if (target == NavCom && !UnlimboingInfantry) return;
	UnlimboingInfantry = false;

	if (Deployed || Deploying || Undeploying) {
		if (!Deployed || LocomotorSource == NULL) {
			AbortMotion();
			return;
		}
	}

	if (HasAnyLink() && Class->Max_Passengers() > 0 && FUN_0065AD30(0)->RTTI == RTTI_INFANTRY && target != NULL && (target->AbstractFlags & 1) && !ContainsLink((TechnoClass *)target)) {
		Transmit_Message(RADIO_OVER_OUT);
	}

	if (target != NULL && HasAnyLink() && Get_Mission() == MISSION_SLEEP && IsTethered && FUN_0065AD30(0)->RTTI == RTTI_AIRCRAFT) {
		AircraftClass * a = (AircraftClass *)FUN_0065AD30(0);
		if (a->Class->IsCarryall) {
			a->Assign_Destination(NULL);
			Transmit_Message(RADIO_UNTETHER);
			Transmit_Message(RADIO_OVER_OUT);
		}
	}

	BuildingClass * b = As_Building(target);

	if (Get_Mission() == MISSION_UNLOAD || MissionQueue == MISSION_UNLOAD) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		BuildingClass *dock = Unload_Building(this);
#else
		BuildingClass * dock = Map[Get_Cell() + AdjacentCell[FACING_W]].Cell_Building();
#endif
		if (dock != NULL && Class->Harvester && dock->Anim_Active(BANIM_SPECIAL_ONE)) {
			dock->End_Anim(BANIM_SPECIAL_ONE);
		}
	}

	if (Get_Mission() == MISSION_ENTER || MissionQueue == MISSION_ENTER) {
		if (!HasAnyLink()) {
			TechnoClass * techno = Dynamic_Cast<TechnoClass *>(target);
			if (techno != NULL && techno->RTTI == RTTI_UNIT) {
				QueueUpToEnter = As_Unit(target);
				ArchiveTarget = NULL;
				target = NULL;
			} else if (b != NULL && b->RTTI == RTTI_BUILDING && b->Class->UnitAbsorb) {
				QueueUpToEnter = b;
				ArchiveTarget = NULL;
				target = NULL;
			} else if (b != NULL && b->RTTI == RTTI_BUILDING) {
				if (b->HasAnyLink()) {
					if (!b->Class->Bunker) {
						ArchiveTarget = target;
					}
					if (b->Class->Bunker) {
						Transmit_Message(RADIO_OVER_OUT);
						target = NULL;
					}
					if (b->Class->IsCanUnitRepair) {
						if (Get_Health_Ratio() < Rule->ConditionGreen) {
							QueueUpToEnter = b;
							target = NULL;
						} else {
							Transmit_Message(RADIO_OVER_OUT);
							target = NULL;
						}
					}
				} else {
					AbstractClass * oldnav = NavCom;
					if (Transmit_Message(RADIO_DOCKING, b) != RADIO_ROGER) {
						Transmit_Message(RADIO_OVER_OUT);
						if (b->Class->IsCanUnitRepair) {
							ArchiveTarget = target;
						}
					} else {
						if (b->Class->IsDockUnload && NavCom != oldnav) {
							target = NavCom;
						}
					}
				}
			} else if (target != NULL && (target->AbstractFlags & 1)) {
				TechnoClass * whom = (TechnoClass *)target;
				if (whom->HasAnyLink()) {
					ArchiveTarget = target;
				} else {
					if (Transmit_Message(RADIO_HELLO, whom) == RADIO_ROGER) {
						if (Transmit_Message(RADIO_DOCKING) != RADIO_ROGER) {
							Transmit_Message(RADIO_OVER_OUT);
						}
					}
				}
			}
		} else {
			Path[0] = FACING_NONE;
		}
	} else {
		Path[0] = FACING_NONE;
	}

	bool useplan = false;

	if (target != NULL && Class->IsSubterranean && Locomotion->Is_Moving()) {
		IPersistPtr persist(Locomotion);
		CLSID clsid;
		persist->GetClassID(&clsid);
		if (clsid == CLSID_DriveLocomotion) {
			NavQueue.Add_Head(target);
			RouteQueue.Clear();
			CellClass * tcell = Get_Target_Cell_Ptr();
			target = tcell;
			immediate = false;
			if (tcell != NULL && tcell->IsUnderBridge && !Is_Moving_Onto_Bridge()) {
				Cell nearby = Map.Nearby_Location(tcell->CellID, SPEED_TRACK, Map.Get_Cell_Zone(&tcell->CellID, Class->MZone, false), Class->MZone, false, Point2D(1, 1), false, true, false, false);
				if (nearby != CELL_NONE) {
					target = &Map[nearby];
				}
			}
		}
	}

	bool needsswap = false;

	if (target != NULL) {
		bool surface = false;

		if (Class->IsSubterranean && immediate) {
			bool isbridge = Is_Moving_Onto_Bridge();

			Cell from = Destination_Coord().As_Cell();
			bool canburrowfrom = Map[from].Can_Burrow_Here();

			Cell to = target->Center_Coord().As_Cell();
			CellClass * tocell = &Map[to];
			bool isunderbridgeto = tocell->IsUnderBridge;
			bool canburrowto = tocell->Can_Burrow_Here();
			int height = Get_Height_AGL();

			if (isbridge && isunderbridgeto) {
				int z1 = Map.Zone_Connection_Index(from, 3, 0);
				if (z1 == Map.Zone_Connection_Index(to, 3, 0) && z1 != -1) {
					if (!Map.ZoneConnections[z1].IsPassable) {
						Cell d1 = Map.Get_Zone_Connection_Destination(from, from);
						Cell d2 = Map.Get_Zone_Connection_Destination(to, to);
						if ((d1 - d2).Length() <= 2) {
							needsswap = true;
						}
					} else {
						needsswap = true;
					}
				}
			}
			if ((isbridge || isunderbridgeto) && !needsswap) {
				useplan = true;
			}

			if (((!canburrowfrom && height >= 0) || !canburrowto) && !needsswap) {
				useplan = true;
			}
		}

		if (useplan) {
			target = Plan_Route(target);
			surface = true;
		} else if (immediate) {
			RouteQueue.Clear();
			surface = true;
		}

		if (surface) {
			if (Locomotion->Is_Surfacing()) {
				RouteQueue.Add_Head(target);
				target = &Map[Get_Coord()];
			}
		}
	} else {
		RouteQueue.Clear();
	}

	if (Class->Teleporter && !IsImmobilized && LocomotorSource == NULL && !IsAttackedByLocomotor) {
		TechnoClass * contact = FUN_0065AD30(0);
		IPersistPtr persist(Locomotion);
		CLSID clsid;
		persist->GetClassID(&clsid);
		bool swap = true;
		if (contact != NULL) {
			if (contact->RTTI == RTTI_BUILDING) {
				BuildingClass * dock = As_Building(contact);
				CellClass * cell = As_Cell(target);
				if (dock->Class->IsDockUnload && cell != NULL && cell->Cell_Unit(false) == NULL) {
					swap = false;
					if (clsid != CLSID_TeleportLocomotion) {
						IPiggybackPtr piggy(Locomotion);
						if (piggy != NULL && piggy->Is_Piggybacking() && piggy->Is_Ok_To_End()) {
							piggy->End_Piggyback(&Locomotion);
						} else {
							Locomotion->Stop_Moving();
							Set_Mission(MISSION_NONE);
							QueueMission(MISSION_ENTER, false);
							unknown_bool_6AC = true;
							UnlimboingInfantry = true;
						}
					}
				}
			}
		}
		if ((contact == NULL || swap == true) && clsid != CLSID_DriveLocomotion) {
			IPiggybackPtr piggy(Locomotion);
			if (piggy != NULL && piggy->Is_Piggybacking() && piggy->Is_Ok_To_End()) {
				piggy->End_Piggyback(&Locomotion);
			}
			ILocomotionPtr walk(CLSID_DriveLocomotion);
			walk->Link_To_Object(this);
			piggy = IPiggybackPtr(walk);
			if (piggy != NULL) {
				piggy->Begin_Piggyback(Locomotion);
				Locomotion = walk;
			}
		}
	}

	if (target != NULL && !Locomotion->Is_Moving()) {
		IPersistPtr persist(Locomotion);
		CLSID clsid;
		persist->GetClassID(&clsid);
		if (clsid == CLSID_TunnelLocomotion && Get_Height_AGL() == 0) {
			Coord tc = target->Center_Coord();
			int gl = Map.Get_Height_GL(tc);
			if (tc.Z < gl) tc.Z = gl;

			bool doswap = needsswap;
			if (!doswap) {
				bool canburrow = !Is_Moving_Onto_Bridge()
					&& !Map[target->Center_Coord()].IsUnderBridge
					&& Map[Destination_Coord()].Can_Burrow_Here()
					&& Map[target->Center_Coord()].Can_Burrow_Here();
				if (canburrow) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					Cell startCell = Get_Target_Cell();
					Cell destinationCell = target->Center_Coord().As_Cell();
					if (!AStarAttempt(&startCell, &destinationCell)) {
#else
					if (!AStarAttempt(&Get_Target_Cell(), &target->Center_Coord().As_Cell())) {
#endif
						doswap = true;
					}
				} else {
					doswap = true;
				}
			}

			if (doswap) {
				IPiggybackPtr piggy(Locomotion);
				if (piggy != NULL && piggy->Is_Piggybacking()) {
					piggy->End_Piggyback(&Locomotion);
				}
				ILocomotionPtr walk(CLSID_DriveLocomotion);
				walk->Link_To_Object(this);
				piggy = IPiggybackPtr(walk);
				if (piggy != NULL) {
					piggy->Begin_Piggyback(Locomotion);
					Locomotion = walk;
					Locomotion->Force_New_Slope(Map[Get_Coord()].Ramp);
				}
			}
		}
	}

	if (b != NULL) {
		if (b->Class->IsCanUnitRepair) {
			if (b->HasAnyLink() && b->FUN_0065AD30(0) != this) {
				ArchiveTarget = target;
			} else {
				if (Transmit_Message(RADIO_HELLO, b) == RADIO_ROGER) {
					if (Transmit_Message(RADIO_DOCKING) == RADIO_ROGER) {
						BASECLASS::Assign_Destination(target, immediate);
						Path[0] = FACING_NONE;
						return;
					}
					Transmit_Message(RADIO_OVER_OUT);
					target = NULL;
				}
			}
		}
		if (b->Class->Bunker) {
			if (!b->HasAnyLink() || b->FUN_0065AD30(0) == this) {
				if (Transmit_Message(RADIO_HELLO, b) == RADIO_ROGER) {
					if (Transmit_Message(RADIO_DOCKING) == RADIO_ROGER) {
						BASECLASS::Assign_Destination(target, immediate);
						Path[0] = FACING_NONE;
						return;
					}
					Transmit_Message(RADIO_OVER_OUT);
					target = NULL;
				}
			}
		}
	}

	BuildingClass * wf = (BuildingClass *)FUN_0065AD30(0);
	if (Is_Target_Building(wf) && wf->Class->IsWeaponsFactory && CurrentMission != MISSION_ENTER) {
		if (LocomotorSource == NULL) {
			Cell exitcell = wf->Get_Coord().As_Cell() + Cell(4, 1);
			if (target != &Map[exitcell]) {
				NavQueue.Clear();
				RouteQueue.Clear();
				if (target != NULL) {
					Queue_Navigation_List(target);
				}
				return;
			}
		} else {
			Transmit_Message(RADIO_OVER_OUT);
		}
	}

	if (b != NULL && Class->Dock.Count() > 0 && Class->Dock.Is_In_List(b->Class) && RTTI == RTTI_UNIT && (Class->Harvester || Class->Weeder) && Get_Mission() != MISSION_UNLOAD) {
		if (FUN_0065AD30(0) != b && !b->HasAnyLink() && Transmit_Message(RADIO_HELLO, b) == RADIO_ROGER && Get_Mission() != MISSION_ENTER && Get_Mission() != MISSION_HARVEST) {
			QueueMission(MISSION_ENTER, false);
			target = NULL;
		} else {
			if (Is_Target_Building(target) && FUN_0065AD30(0) != target) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Cell buildingCell = b->Get_Coord().As_Cell();
				Cell nearby = Map.Nearby_Location(buildingCell, SPEED_WHEEL, Map.Get_Cell_Zone(&buildingCell, Class->MZone, false), Class->MZone, false, Point2D(1, 1), false, true, false, false);
#else
				Cell nearby = Map.Nearby_Location(b->Get_Coord().As_Cell(), SPEED_WHEEL, Map.Get_Cell_Zone(&b->Get_Coord().As_Cell(), Class->MZone, false), Class->MZone, false, Point2D(1, 1), false, true, false, false);
#endif
				if (nearby != CELL_NONE) {
					target = &Map[nearby];
				} else {
					target = NULL;
				}
			}
		}
	}

	if (!Locomotion->Is_Powered() && !House->IonSensitivesShouldBeOffline()) {
		CellClass * cellptr = Get_Cell_Ptr();
		if (!cellptr->IsUnderBridge) {
			ObjectClass * occupier = cellptr->Cell_Occupier();
			while (occupier != NULL) {
				if (occupier != this && occupier->RTTI == RTTI_BUILDING && (((BuildingClass *)occupier)->Class->IsCanUnitRepair || ((BuildingClass *)occupier)->Class->Bunker)) {
					Locomotion->Power_On();
					break;
				}
				occupier = occupier->Next;
			}
		}
	}

	BASECLASS::Assign_Destination(target, immediate);
}


// FUNCTION: GAMEMD 0x00743190
AbstractClass * UnitClass::Greatest_Threat(ThreatType threat, Coord const & coord, bool onlyenemy) YR_THREAT_CONST
{
	if (House->Is_Human_Player() && Class->DeployToFire) {
		return(NULL);
	}
	if (!(threat & (THREAT_INFANTRY|THREAT_VEHICLES|THREAT_BUILDINGS|THREAT_TIBERIUM|THREAT_CIVILIANS|THREAT_POWER|THREAT_FACTORIES|THREAT_BASE_DEFENSE|0x8000|0x10000))) {
		if (Has_Turret_Weapons() && !Class->IsGattling) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			auto *slot = Get_Class_Weapon_Data(Get_Current_Weapon_Number());
			if (!slot || !slot->Weapon) return nullptr;
			threat = ThreatType(threat | slot->Weapon->Allowed_Threats());
#else
			threat = ThreatType(threat | Get_Class_Weapon_Data(Get_Current_Weapon_Number())->Weapon->Allowed_Threats());
#endif
		} else {
			if (Get_Class_Weapon_Data(0)->Weapon != NULL) {
				threat = ThreatType(threat | Get_Class_Weapon_Data(0)->Weapon->Allowed_Threats());
			}
			if (Get_Class_Weapon_Data(1)->Weapon != NULL) {
				threat = ThreatType(threat | Get_Class_Weapon_Data(1)->Weapon->Allowed_Threats());
			}
		}
	}

	return(BASECLASS::Greatest_Threat(threat, coord, onlyenemy));
}

// FUNCTION: GAMEMD 0x00743270
void UnitClass::Read_INI(CCINIClass & ini)
{
	UnitClass * unit;
	int inhouse;
	UnitType classid;
	char buf[128];

	ini.Reset();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int len = ini.Entry_Count(INI_NAME);
	std::vector<YR::MapUnitRow> rows(len);
#else
	DynamicVectorClass<int> followers;
	followers.Clear();

	int len = ini.Entry_Count(INI_NAME);
#endif

	for (int index = 0; index < len; index++) {
		char const * entry = ini.Get_Entry(INI_NAME, index);

		ini.Get_String(INI_NAME, entry, NULL, buf, sizeof(buf));

		inhouse = HouseClass::FindIndexByName(strtok(buf, ","));
		if (inhouse != -1) {
			classid = UnitTypeClass::From_Name(strtok(NULL, ","));
			HouseClass * inhousep = Houses[inhouse];

			if (classid != UNIT_NONE) {
				unit = new UnitClass(UnitTypes[classid], inhousep);
				if (unit != NULL) {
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
					char * name = strtok(NULL, ",");
					MissionType mission = MissionClass::Mission_From_Name(name);

					TagTypeClass * tp = TagTypeClass::From_Name(strtok(NULL, ","));
					if (tp != NULL) {
						TagClass * tt = Find_Or_Make(tp);
						if (tt != NULL) {
							unit->Attach_Tag(tt);
						}
					}

					char * token = strtok(NULL, ",");
					if (token != NULL) {
						unit->Veterancy.From_Integer(atoi(token));
					}

					token = strtok(NULL, ",");
					if (token != NULL) {
						unit->Group = atoi(token);
					}

					token = strtok(NULL, ",");
					if (token != NULL) {
						unit->IsOnBridge = atoi(token) != 0;
						if (unit->IsOnBridge) {
							coord.Z = Map.Get_Height_GL(coord) + BRIDGE_LEPTON_HEIGHT;
						}
					}

					token = strtok(NULL, ",");
					if (token != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						rows[index].follower = atoi(token);
#else
						followers.Add(atoi(token));
#endif
					}

					token = strtok(NULL, ",");
					if (token != NULL) {
						unit->IsTeamRecruitable = atoi(token) != 0;
					}

					token = strtok(NULL, ",");
					if (token != NULL) {
						unit->IsAutocreateRecruitable = atoi(token) != 0;
					}

					if (unit->Unlimbo(coord, dir)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						rows[index].unit = unit;
#endif
						unit->Strength = (int)((double)(float)strength * unit->Class->MaxStrength / 256.0);
						if (unit->Strength > unit->Class->MaxStrength - 3) unit->Strength = unit->Class->MaxStrength;
						if (unit->Strength == 0) unit->Strength = 1;
						unit->EstimatedHealth = unit->Strength;
						unit->QueueMission(mission, false);
						if (unit->Ready_To_Next_Mission()) {
							unit->Commence();
						}
					} else {
						delete unit;
					}
				}
			}
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::MapUnitRow::Link(rows);
#else
	for (int i = 0; i < Units.Count(); i++) {
		UnitClass * unit = Units[i];
		int followerid = followers[i];
		if ((UnitType)followerid != UNIT_NONE && (unsigned)followerid < (unsigned)Units.Count()) {
			UnitClass * follower = Units[followerid];
			unit->FollowingMe = follower;
			follower->IsFollowing = true;
		} else {
			unit->FollowingMe = NULL;
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x007436E0
void UnitClass::Write_INI(CCINIClass & ini)
{
	ini.Clear(INI_NAME);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Only build the reverse map when a train actually needs it. Source
	// indices include passengers and limbo objects omitted from the export.
	std::unordered_map<UnitClass *, int> rowFor;
	auto followerRow = [&](UnitClass *car) {
		if (!car) return -1;
		if (rowFor.empty()) {
			for (int i = 0; i < Units.Count(); ++i) {
				auto *unit = Units[i];
				if (unit && !unit->IsInLimbo && unit->IsActive)
					rowFor.emplace(unit, int(rowFor.size()));
			}
		}
		auto match = rowFor.find(car);
		return match == rowFor.end() ? -1 : match->second;
	};
#endif

	for (int index = 0; index < Units.Count(); index++) {
		UnitClass * unit = Units[index];
		if (unit != NULL && !unit->IsInLimbo && unit->IsActive) {
			char uname[10];
			char buf[128];

			sprintf(uname, "%d", index);
			sprintf(buf, "%s,%s,%d,%d,%d,%d,%s,%s,%d,%d,%d,%d,%d,%d",
				(char const *)unit->House->IniName,
				(char const *)unit->Class->IniName,
				(int)(unit->HealthRatio * 256),
				unit->PositionCell.X,
				unit->PositionCell.Y,
				unit->PrimaryFacing.Current().As_Dir256(),
				MissionClass::Mission_Name(unit->Get_Mission()),
				(unit->Tag != NULL && unit->Tag->Class != NULL) ? (char const *)unit->Tag->Class->IniName : "None",
				unit->Veterancy.To_Integer(),
				unit->Group,
				unit->IsOnBridge,
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				followerRow(unit->FollowingMe),
#else
				(unit->FollowingMe != NULL) ? Units.ID(unit->FollowingMe) : -1,
#endif
				unit->IsTeamRecruitable,
				unit->IsAutocreateRecruitable
				);
			ini.Put_String(INI_NAME, uname, buf);
		}
	}
}

// FUNCTION: GAMEMD 0x007438B0
int UnitClass::Credit_Load(void) const
{
	float total = Storage.Get_Total_Value();
	return((int)(House->Income_Multiplier() * total));
}

// FUNCTION: GAMEMD 0x007438F0
bool UnitClass::Should_Crush_It(TechnoClass const * it) const
{
	if (!(Class->IsCrusher || Has_Ability(ABILITY_CRUSHER)) || it == NULL || !((ObjectClass const *)it)->IsCrushable((TechnoClass *)this)) return(false);

	if ((Center_Coord() - it->Center_Coord()).Length() > Rule->CrushDistance) return(false);

	if ((House->Is_Human_Player() && !Rule->IsAutoCrush && !Class->IsAutoCrush) || House->Difficulty == DIFF_HARD) return(false);

	if (!House->Is_Human_Player() && House->IQ < Rule->IQCrush) return(false);

	if (it->IsDisguisedAs(House)) return(false);

	return(true);
}

// FUNCTION: GAMEMD 0x00743A50
void UnitClass::Scatter(Coord const & threat, bool forced, bool nokidding)
{
	if (!Can_Scatter()) return;

	IPersistPtr persist(Locomotion);
	CLSID locoid;
	persist->GetClassID(&locoid);
	if (locoid == CLSID_TeleportLocomotion) return;

	if (!Current_Mission_Control().IsScatter && !forced) return;

	if (PrimaryFacing.Is_Rotating()) return;

	if (NavCom != NULL && !nokidding) return;

	if (Deployed || Deploying || Undeploying) return;
	if (!Locomotion->Is_Powered()) return;

	if (threat == COORD_NONE) {
		Cell nearby = Map.Nearby_Location(
			Destination_Coord().As_Cell(), Class->Speed, -1,
			MZONE_NORMAL, IsOnBridge, Point2D(1,1), false, true);
		if (nearby != CELL_NONE) {
			Assign_Destination(&Map[nearby]);
		}
	} else {
		if (Current_Mission_Control().IsParalyzed) return;

		if ((Fetch_RTTI() != RTTI_UNIT || !IsDumping)
			&& (NavCom == NULL || (nokidding && !IsRotating))) {
			if (TarCom == NULL || forced || Random_Pick(1, 4) == 1) {
				FacingType toface;

				if (threat != COORD_NONE) {
					Coord here = PositionCoord;
					DirType direction;
					direction.Direction(threat, here);
					toface = Dir_Facing(direction);
					toface = Facing_Add(
						toface,
						Random_Pick(FACING_0, FACING_90)-FACING_45);
				} else {
					toface = (PrimaryFacing.Current().As_Dir8());
					toface = Facing_Add(
						toface,
						Random_Pick(FACING_0, FACING_90)-FACING_45);
				}

				Cell altcell(0, 0);
				Cell newcell(0, 0);
				Cell destcell;
				destcell = Destination_Coord();

				CellClass *cellptr = &Map[destcell];

				int z = cellptr->Height + Is_Moving_Onto_Bridge()
					? BRIDGE_CELL_HEIGHT : 0;
				Coord destcoord = Destination_Coord();
				destcoord.Z = z * LEVEL_LEPTON_H;

				FacingType face;
				for (face = FACING_N; face < FACING_COUNT; face++) {
					FacingType newface = Facing_Add(toface, face);
					Cell checkcell = destcell + AdjacentCell[newface & 7];
					CellClass *cptr = &Map[checkcell];

					if (Map.In_Local_Radar(checkcell)
						&& Can_Enter_Cell(
							cptr, newface, Get_Cell_Height()) == MOVE_OK) {
						if (altcell == CELL_NONE) altcell = checkcell;
						if (CELL_NONE == Cell(0,0)) {
							Coord checkcoord = checkcell.As_Coord();
							checkcoord.Z = destcoord.Z;
							if (checkcell == TacticalMap->Coord_To_Cell(checkcoord)
								&& !Map[checkcell].IsUnderBridge) {
								newcell = checkcell;
								break;
							}
						}
					}
				}

				Cell destination = newcell;
				if (destination == CELL_NONE) {
					destination = altcell;
				}

				if (destination != CELL_NONE) {
					QueueMission(MISSION_MOVE, false);
					Assign_Destination(&Map[destination]);
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x007440B0
bool UnitClass::Limbo(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Common::Engine::WorldChange change(*this, YR::Common::ObjectEvent::LeftWorld);
#endif
	if (BASECLASS::Limbo()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AutoDeployCell=0;
		LiftRequest=-1;
		DiveDepth=SurfaceDelay=DiveDirection=0;
		VerifiedLanding=false;
		BoardingRider=-1;
        GameExtensions::Placing::EndAuto(*this);
#endif
		if (Flagged != HOUSE_NONE) {
			Houses[Flagged]->Flag_Attach(Get_Cell(), false);
			Flagged = HOUSE_NONE;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		change.Commit();
#endif
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00744100
int UnitClass::Do_MISSION_GUARD_AREA(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SlaveManager && Class->Harvest.Due(Frame, CurrentMissionStartTime, Rule->SlaveMinerKickFrameDelay) && SlaveManager->ShouldWakeUpNow()) {
#else
	if (SlaveManager != NULL && Rule->SlaveMinerKickFrameDelay + CurrentMissionStartTime < Frame && SlaveManager->ShouldWakeUpNow()) {
#endif
		SlaveManager->FUN_006B0CC0();
		return(Current_Mission_Control().Normal_Delay() + Random_Pick(0, 2));
	}
	return(BASECLASS::Do_MISSION_GUARD_AREA());
}

// FUNCTION: GAMEMD 0x00744180
bool UnitClass::Is_Ready_To_Move(void) const
{
	if (Door.Is_Ready_To_Open()) {
		return(true);
	}

	return(false);
}

// FUNCTION: GAMEMD 0x007441B0
void UnitClass::Set_Occupy_Bit(Coord const & coord)
{
	CellClass &cell = Map[coord];
	if (Map.Get_Height_GL(coord) + BRIDGE_LEPTON_HEIGHT <= coord.Z && cell.IsUnderBridge) {
		cell.BridgeFlag.Occupy.Vehicle = true;
	} else {
		cell.Flag.Occupy.Vehicle = true;
	}
}

// FUNCTION: GAMEMD 0x00744210
void UnitClass::Clear_Occupy_Bit(Coord const & coord)
{
	CellClass &cell = Map[coord];
	if (Map.Get_Height_GL(coord) + BRIDGE_LEPTON_HEIGHT <= coord.Z) {
		cell.BridgeFlag.Occupy.Vehicle = false;
	} else {
		cell.Flag.Occupy.Vehicle = false;
	}
}

static inline bool Is_Cell_Below(Cell const & a, Cell const & b)
{
	Cell diff = a - b;
	return(diff.X == 0 && diff.Y == 1);
}

// FUNCTION: GAMEMD 0x00744270
bool UnitClass::Ready_To_Next_Mission(void) const
{
	if (CurrentMission == MISSION_STICKY || CurrentMission == MISSION_RESCUE) {
		return(false);
	}

	if (Deploying || Undeploying || IsDumping) {
		return(false);
	}

	if (MissionQueue != MISSION_ENTER) {
		if (Locomotion->Is_Moving_Now() && HeightAGL >= 0 &&
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			(Get_Mission() != MISSION_HUNT || !JumpjetLocomotionClass::From(Locomotion)) &&
#endif
			Get_Mission() != MISSION_GUARD && (Get_Mission() != MISSION_ATTACK || TarCom != NULL) && !IsMissionUnloadStandby) {

			return(false);
		}
	}

	if (!Door.Is_Door_Closed()) {
		return(false);
	}

	RadioClass * radio = FUN_0065AD40(0);
	if (radio != NULL) {
		if (radio->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)radio)->Class->IsWeaponsFactory && MissionQueue != MISSION_MOVE && MissionQueue != MISSION_ENTER) {
			return(false);
		}
	} else {
		BuildingClass * building = Map[Get_Coord()].Cell_Building();
		if (building != NULL && building->Class->IsWeaponsFactory && Is_Cell_Below(PositionCoord.As_Cell(), building->PositionCoord.As_Cell())) {
			return(false);
		}
	}

	return(true);
}

// FUNCTION: GAMEMD 0x00744470
HRESULT STDMETHODCALLTYPE UnitClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const HRESULT result = NativeSave::LoadTechnoImage(*this, stream, RTTI_UNITTYPE);
	ElectricBolt = nullptr;
	const auto failed=[&](HRESULT error) {
		GameExtensions::Units::ForgetPayloadIndex(Fetch_ID());
		LiftRequest=LiftedUnit=BoardingRider=-1;
		VerifiedLanding=false;
		return error;
	};
	if (FAILED(result)) return failed(result);
	const HRESULT following = NativeSave::RequestReference(YR_RAW_LINK(FollowingMe), RTTI_UNIT);
	if (unsigned(AutoDeployCell)>MAP_CELL_W*MAP_CELL_H) return failed(Swizzler.Fail(STG_E_INVALIDHEADER));
	if (!GameExtensions::Transport::ValidLiftReferences(Fetch_ID(),LiftRequest,LiftedUnit) ||
		unsigned(DiveDepth)>32767 || SurfaceDelay<0 || DiveDirection < -1 || DiveDirection > 1 || BoardingRider < -1) return failed(Swizzler.Fail(STG_E_INVALIDHEADER));
	if (FAILED(following)) return failed(following);
	const HRESULT registered=NativeSave::RegisterLoadedTechno(*this);
	return FAILED(registered) ? failed(registered) : registered;
#else
	TargetTracker.Remove_Index(Fetch_ID());
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		ILocomotion * locomotion = Locomotion;

		new (this) UnitClass(NoInitClass());

		Locomotion = locomotion;
		locomotion->Release();

		TargetTracker.Add_Index(Fetch_ID(), this);

		Swizzle_Pointer(&Class);
		Swizzle_Pointer(&YR_RAW_LINK(FollowingMe));

		ElectricBolt = NULL;
		result = S_OK;
	}
	return(result);
#endif
}

// FUNCTION: GAMEMD 0x00744600
HRESULT STDMETHODCALLTYPE UnitClass::Save(IStream * stream, BOOL cleardirty)
{
	if (ElectricBolt != NULL) {
		ElectricBolt->~EBolt();
		ElectricBolt = NULL;
	}
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x00744640
void UnitClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SeekerIndex >= 0 || SeekerRetry > 0) { crc(SeekerIndex); crc(SeekerRetry); }
#endif

	crc(Class->Fetch_RTTI());
	crc(Class->Fetch_ID());
	if (FollowingMe != NULL) {
		crc(FollowingMe->Fetch_ID());
	}
	crc(Flagged);
	crc(IsFollowing);
	crc(IsDumping);
	crc(IsHarvesting);
	crc(IsToScatter);
}

// FUNCTION: GAMEMD 0x007446E0
void UnitClass::Detach(AbstractClass const * target, bool all)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target && target->Fetch_ID()==LiftRequest) LiftRequest=-1;
	if (target && target->Fetch_ID()==BoardingRider) BoardingRider=-1;
	if (target && target->Fetch_ID()==LiftedUnit) {
		LiftedUnit=-1; VerifiedLanding=false;
		GameExtensions::Units::ForgetPayloadIndex(Fetch_ID());
	}
	const int seats = Cargo.How_Many();
#endif
	BASECLASS::Detach(target, all);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Detach_All runs before the infantry death handler. The removed tail
	// was the gunner even when it borrowed an empty controller slot.
	if (seats > Cargo.How_Many() && Class && Class->Gunner && target && target->Is_Foot()) {
		auto *rider = static_cast<FootClass *>(const_cast<AbstractClass *>(target));
		if (!rider->Next) RemoveGunner(rider);
	}
#endif
	if (FollowingMe == target) {
		FollowingMe = NULL;
	}
	if (Class == target) {
		Class = NULL;
	}
}

// FUNCTION: GAMEMD 0x00744720
void UnitClass::RegisterDestruction(TechnoClass * source)
{
	if (Tag != NULL) {
		if (EnteredByInfType == INFANTRY_NONE || !Tag->Is_To_Inherit()) {
			if (source != NULL) {
				Tag->Spring(TEVENT_DESTROYED, this);
			}
			if (Tag != NULL) {
				Tag->Spring(TEVENT_DESTROYED_ANY, this);
			}
			if (Tag != NULL) {
				Tag->Spring(TEVENT_DESTROYED_ANY_X, this);
			}
		}
	}
	BASECLASS::RegisterDestruction(source);
}

// FUNCTION: GAMEMD 0x007447A0
int UnitClass::Do_MISSION_ATTACK(void)
{
	return(BASECLASS::Do_MISSION_ATTACK());
}

// FUNCTION: GAMEMD 0x007447B0
AbstractClass * UnitClass::Plan_Route(AbstractClass * dest)
{
	RouteQueue.Clear();

	bool onbridge = Is_Moving_Onto_Bridge();

	Cell from = Destination_Coord().As_Cell();

	bool canburrowfrom = Map[from].Can_Burrow_Here() || Get_Height_AGL() < 0;

	Cell to = dest->Center_Coord().As_Cell();

	CellClass * toptr = &Map[to];
	bool isunderbridgeto = toptr->IsUnderBridge;
	bool canburrowto = toptr->Can_Burrow_Here();

	if (onbridge) {
		if (isunderbridgeto) {
			Cell frombridge = Map.Get_Zone_Connection_Destination(from, to);
			Cell tobridge = Map.Get_Zone_Connection_Destination(to, to);

			if (AStarAttempt(&frombridge, &tobridge)) {
				Cell fromspot = Map.Nearby_Location(frombridge, SPEED_TRACK, Map.Get_Cell_Zone(&frombridge), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);
				Cell tospot = Map.Nearby_Location(tobridge, SPEED_TRACK, Map.Get_Cell_Zone(&frombridge), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);

				if (fromspot != CELL_NONE && tospot != CELL_NONE) {
					RouteQueue.Add(&Map[fromspot]);
					RouteQueue.Add(&Map[tospot]);

				} else if (Map.Is_Same_Cell_Zone(from, to, MZONE_NORMAL, true, true, false)) {
					if (frombridge != from) {
						RouteQueue.Add(&Map[frombridge]);
					}
					RouteQueue.Add(&Map[tobridge]);

				} else if (fromspot != CELL_NONE) {
					tospot = Map.Nearby_Location(to, SPEED_TRACK, -1, MZONE_NORMAL, true, Point2D(1, 1), false, false, true);
					if (tospot != CELL_NONE && fromspot != tospot) {
						RouteQueue.Add(&Map[fromspot]);
						dest = &Map[tospot];
					} else {
						Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from, MZONE_NORMAL, true), MZONE_NORMAL, true, Point2D(1, 1), false, true, false);
						if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
							return(NULL);
						}
						dest = &Map[fallback];
					}

				} else {
					Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from, MZONE_NORMAL, true), MZONE_NORMAL, true, Point2D(1, 1), false, true, false);
					if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
						return(NULL);
					}
					dest = &Map[fallback];
				}

			} else {
				if (frombridge != from) {
					RouteQueue.Add(&Map[frombridge]);
				}
				RouteQueue.Add(&Map[tobridge]);
			}

		} else if (canburrowto) {
			Cell frombridge = Map.Get_Zone_Connection_Destination(from, to);

			if (AStarAttempt(&frombridge, &to)) {
				Cell fromspot = Map.Nearby_Location(frombridge, SPEED_TRACK, Map.Get_Cell_Zone(&frombridge), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);

				if (fromspot != CELL_NONE) {
					RouteQueue.Add(&Map[fromspot]);

				} else if (Map.Is_Same_Cell_Zone(from, to, MZONE_NORMAL, true, false, false)) {
					if (frombridge != from) {
						RouteQueue.Add(&Map[frombridge]);
					}

				} else {
					Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from, MZONE_NORMAL, true), MZONE_NORMAL, true, Point2D(1, 1), false, true, false);
					if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
						return(NULL);
					}
					dest = &Map[fallback];
				}

			} else if (frombridge != from) {
				RouteQueue.Add(&Map[frombridge]);
			}

		} else {
			Cell frombridge = Map.Get_Zone_Connection_Destination(from, to);

			if (AStarAttempt(&frombridge, &to)) {
				Cell fromspot = Map.Nearby_Location(frombridge, SPEED_TRACK, Map.Get_Cell_Zone(&frombridge), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);
				Cell tospot = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&to), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);

				if (fromspot != CELL_NONE && tospot != CELL_NONE) {
					RouteQueue.Add(&Map[fromspot]);
					RouteQueue.Add(&Map[tospot]);

				} else if (Map.Is_Same_Cell_Zone(from, to, MZONE_NORMAL, true, false, false)) {
					if (frombridge != from) {
						RouteQueue.Add(&Map[frombridge]);
					}

				} else if (fromspot != CELL_NONE) {
					tospot = Map.Nearby_Location(to, SPEED_TRACK, -1, MZONE_NORMAL, true, Point2D(1, 1), false, true, true);
					if (tospot != CELL_NONE && tospot != fromspot) {
						RouteQueue.Add(&Map[fromspot]);
						dest = &Map[tospot];
					} else {
						Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from, MZONE_NORMAL, true), MZONE_NORMAL, true, Point2D(1, 1), false, true, false);
						if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
							return(NULL);
						}
						dest = &Map[fallback];
					}

				} else {
					Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from, MZONE_NORMAL, true), MZONE_NORMAL, true, Point2D(1, 1), false, true, false);
					if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
						return(NULL);
					}
					dest = &Map[fallback];
				}

			} else if (frombridge != from) {
				RouteQueue.Add(&Map[frombridge]);
			}
		}

	} else if (canburrowfrom) {
		if (isunderbridgeto) {
			Cell tobridge = Map.Get_Zone_Connection_Destination(to, to);

			if (AStarAttempt(&from, &tobridge)) {
				Cell tospot = Map.Nearby_Location(tobridge, SPEED_TRACK, Map.Get_Cell_Zone(&tobridge), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);

				if (tospot != CELL_NONE) {
					RouteQueue.Add(&Map[tospot]);

				} else if (Map.Is_Same_Cell_Zone(from, to, MZONE_NORMAL, false, true, false)) {
					if (tobridge != from) {
						RouteQueue.Add(&Map[tobridge]);
					}

				} else {
					tospot = Map.Nearby_Location(to, SPEED_TRACK, -1, MZONE_NORMAL, false, Point2D(1, 1), false, false, true);
					if (tospot != CELL_NONE) {
						dest = &Map[tospot];
					} else {
						Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from), MZONE_NORMAL, false, Point2D(1, 1), false, true, false);
						if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
							return(NULL);
						}
						dest = &Map[fallback];
					}
				}

			} else if (tobridge != from) {
				RouteQueue.Add(&Map[tobridge]);
			}

		} else if (!canburrowto && AStarAttempt(&from, &to)) {
			Cell tospot = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&to), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);

			if (tospot != CELL_NONE) {
				RouteQueue.Add(&Map[tospot]);

			} else if (!Map.Is_Same_Cell_Zone(from, to, MZONE_NORMAL, true, true, false)) {
				tospot = Map.Nearby_Location(to, SPEED_TRACK, -1, MZONE_NORMAL, false, Point2D(1, 1), false, false, true);
				if (tospot != CELL_NONE) {
					dest = &Map[tospot];
				} else {
					Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from), MZONE_NORMAL, false, Point2D(1, 1), false, false, false);
					if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
						return(NULL);
					}
					dest = &Map[fallback];
				}
			}
		}

	} else if (isunderbridgeto) {
		Cell tobridge = Map.Get_Zone_Connection_Destination(to, to);

		if (AStarAttempt(&from, &tobridge)) {
			Cell fromspot = Map.Nearby_Location(from, SPEED_TRACK, Map.Get_Cell_Zone(&from), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);
			Cell tospot = Map.Nearby_Location(tobridge, SPEED_TRACK, Map.Get_Cell_Zone(&tobridge), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);

			if (fromspot != CELL_NONE && tospot != CELL_NONE) {
				RouteQueue.Add(&Map[fromspot]);
				RouteQueue.Add(&Map[tospot]);

			} else if (Map.Is_Same_Cell_Zone(from, to, MZONE_NORMAL, false, true, false)) {
				if (tobridge != from) {
					RouteQueue.Add(&Map[tobridge]);
				}

			} else if (fromspot != CELL_NONE) {
				tospot = Map.Nearby_Location(to, SPEED_TRACK, -1, MZONE_NORMAL, false, Point2D(1, 1), false, false, true);
				if (tospot != CELL_NONE && fromspot != tospot) {
					RouteQueue.Add(&Map[fromspot]);
					dest = &Map[tospot];
				} else {
					Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from), MZONE_NORMAL, false, Point2D(1, 1), false, false, false);
					if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
						return(NULL);
					}
					dest = &Map[fallback];
				}

			} else {
				Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from), MZONE_NORMAL, false, Point2D(1, 1), false, false, false);
				if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
					return(NULL);
				}
				dest = &Map[fallback];
			}

		} else if (tobridge != from) {
			RouteQueue.Add(&Map[tobridge]);
		}

	} else if (canburrowto) {
		if (AStarAttempt(&from, &to)) {
			Cell fromspot = Map.Nearby_Location(from, SPEED_TRACK, Map.Get_Cell_Zone(&from), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);

			if (fromspot != CELL_NONE) {
				RouteQueue.Add(&Map[fromspot]);

			} else if (!Map.Is_Same_Cell_Zone(from, to, MZONE_NORMAL, false, false, false)) {
				Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from), MZONE_NORMAL, false, Point2D(1, 1), false, false, false);
				if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
					return(NULL);
				}
				dest = &Map[fallback];
			}
		}

	} else {
		if (AStarAttempt(&from, &to)) {
			Cell fromspot = Map.Nearby_Location(from, SPEED_TRACK, Map.Get_Cell_Zone(&from), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);
			Cell tospot = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&to), MZONE_NORMAL, false, Point2D(1, 1), false, true, true);

			if (fromspot != CELL_NONE && tospot != CELL_NONE) {
				RouteQueue.Add(&Map[fromspot]);
				RouteQueue.Add(&Map[tospot]);

			} else if (!Map.Is_Same_Cell_Zone(from, to, MZONE_NORMAL, true, true, false)) {
				if (fromspot != CELL_NONE) {
					tospot = Map.Nearby_Location(to, SPEED_TRACK, -1, MZONE_NORMAL, false, Point2D(1, 1), false, false, true);
					if (tospot != CELL_NONE && fromspot != tospot) {
						RouteQueue.Add(&Map[fromspot]);
						dest = &Map[tospot];
					} else {
						Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from), MZONE_NORMAL, false, Point2D(1, 1), false, false, false);
						if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
							return(NULL);
						}
						dest = &Map[fallback];
					}
				} else {
					Cell fallback = Map.Nearby_Location(to, SPEED_TRACK, Map.Get_Cell_Zone(&from), MZONE_NORMAL, false, Point2D(1, 1), false, false, false);
					if (fallback == CELL_NONE || Get_Height_AGL() < 0) {
						return(NULL);
					}
					dest = &Map[fallback];
				}
			}
		}
	}

	RouteQueue.Add(dest);
	AbstractClass * next = RouteQueue[0];
	RouteQueue.Delete_Index(0);
	return(next);
}

// FUNCTION: GAMEMD 0x00746000
bool UnitClass::AStarAttempt(Cell const * from, Cell const * to)
{
	if (Get_Height_AGL() >= 0 && Map.Is_Same_Cell_Zone(*from, *to, MZONE_NORMAL, false, false, false)) {
		if (*from == *to) {
			return(false);
		}
		int distance = MAX(abs(to->X - from->X), abs(to->Y - from->Y));
		if (distance == 1) {
			return(false);
		}
		if (distance < 12 && Map.In_Local_Radar(*from, true) && Map.In_Local_Radar(*to, true)) {
			return(Search.Test_Cell_Walk(*from, *to, this, false, Map[*to].IsUnderBridge, MZONE_NORMAL) > 15);
		}
	}
	return(true);
}


extern BulletClass * __fastcall Create_Bullet(BulletTypeClass const * type, AbstractClass * target, TechnoClass * payback, int strength, WarheadTypeClass const * warhead, int max_speed, bool bright);
// FUNCTION: GAMEMD 0x00746100
bool UnitClass::INoticeSink_Unknown(DWORD unknown, DWORD unknown2)
{
	if ((Class->BalloonHover || Class->JumpJet) && unknown == 0x117b && HasAnyLink()) {
		Transmit_Message((RadioMessageType)8);
		if (ArchiveTarget != NULL && ArchiveTarget != NavCom) {
			Assign_Destination(ArchiveTarget, true);
			return(true);
		}
		AbortMotion();
		Scatter(COORD_NONE, true, false);
		return(true);
	}
	if (Class->Crashable && unknown == 0x117c) {
		Set_Height_AGL(0);
		if (!Class->BalloonHover) {
			Explode();
		} else {
			FireDeathWeapon(0);
		}
		Delete_Me();
		return(true);
	}
	if (IsAttackedByLocomotor) {
		int strength = Rule->CurrentStrengthDamage ? Strength : Class->MaxStrength;
		int damage = (int)(strength * Rule->FallingDamageMultiplier);
		if (damage < 0) damage = 0;

		TechnoClass * payback = this;
		if (BeingManipulatedBy != NULL) {
			payback = BeingManipulatedBy;
		}

		BulletClass * bullet = Create_Bullet(Rule->DeathWeapon->Bullet, this, payback, damage, Rule->CrushWarhead, 0, true);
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

// FUNCTION: GAMEMD 0x007463A0
// UnitClass::Captured
bool UnitClass::Captured(HouseClass * newowner, bool announce)
{
	if (newowner != House) {
		UnitClass * follower = FollowingMe;
		IsFollowing = false;
		if (follower != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			YR::Common::Engine::CaptureDependent(*follower, newowner, true, [this, follower] {
				FollowingMe = follower;
				follower->IsFollowing = true;
			});
#else
			follower->Captured(newowner, true);
			FollowingMe = follower;
			follower->IsFollowing = true;
#endif
		}
		return(BASECLASS::Captured(newowner, true));
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00746400
bool UnitClass::IsStrange(void) const
{
	return(!Class->NonVehicle);
}

// FUNCTION: GAMEMD 0x00746420
void UnitClass::ReceiveGunner(FootClass * gunner)
{
	TemporalClass * temporal = gunner->TemporalImUsing;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep a native controller in the gunner's vacated slot. Its Owner
	// remains the vehicle, so the passenger cannot fire it from inside.
	if (temporal && temporal->Owner != gunner) return;
	if (TemporalImUsing && TemporalImUsing->Target) TemporalImUsing->LetGo();
	if (temporal && temporal->Target) temporal->LetGo();
	gunner->TemporalImUsing = TemporalImUsing;
	TemporalImUsing = temporal;
#endif
	if (temporal != NULL) {
		int rearming = 0;
		if (gunner->Arm != 0) {
			rearming = 1;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		temporal->Owner = this;
		Set_Current_Weapon(gunner->Techno_Type_Class()->IFVMode);
		if (rearming && GetTurretWeapon() && GetTurretWeapon()->Weapon) {
			BurstIndex++;
			Arm = Rearm_Delay(CurrentWeaponNumber);
#else
		TemporalImUsing = temporal;
		temporal->Owner = this;
		gunner->TemporalImUsing = NULL;
		Set_Current_Weapon(7);
		if (rearming) {
			BurstIndex++;
			Arm = Rearm_Delay(7);
#endif
		}
	}
	Set_Current_Weapon(gunner->Techno_Type_Class()->IFVMode);
}

// FUNCTION: GAMEMD 0x007464E0
void UnitClass::RemoveGunner(FootClass * gunner)
{
	if (gunner != NULL) {
		TemporalClass * temporal = TemporalImUsing;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (gunner->Transporter == this && gunner->Next) return;
		auto *original = gunner->TemporalImUsing;
		if (original && original->Owner != this) return;
		if (temporal && temporal->Target) temporal->LetGo();
		TemporalImUsing = original;
		gunner->TemporalImUsing = temporal;
#endif
		if (temporal != NULL) {
			int rearming = 0;
			if (Arm != 0) {
				rearming = 1;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			temporal->Owner = gunner;
#else
			gunner->TemporalImUsing = temporal;
			TemporalImUsing->Owner = gunner;
			TemporalImUsing = NULL;
			if (gunner->TemporalImUsing != NULL && gunner->TemporalImUsing->Target != NULL) {
				gunner->TemporalImUsing->LetGo();
			}
#endif
			if (rearming) {
				gunner->BurstIndex++;
				gunner->Arm = gunner->Rearm_Delay(0);
			}
		}
	}
	Set_Current_Weapon(0);
}

// FUNCTION: GAMEMD 0x007465B0
ObjectTypeClass * UnitClass::GetDisguise(bool against_allies) const
{
	if (House->Is_Ally(PlayerPtr) && !against_allies) {
		return(Class);
	}
	return(Disguise);
}

// FUNCTION: GAMEMD 0x007465F0
HouseClass * UnitClass::GetDisguiseHouse(bool against_allies) const
{
	if (House->Is_Ally(PlayerPtr) && !against_allies) {
		return(House);
	}
	return(DisguisedAsHouse);
}

// FUNCTION: GAMEMD 0x00746630
void UnitClass::Disguise_As_Type(ObjectTypeClass * type)
{
	if (type != NULL) {
		Disguise = type;
		DisguisedAsHouse = NULL;
		Disguised = true;
		DisguiseCreationFrame = ::Frame;
		Plot_On_Radar();
	}
}

#pragma warning(push)
#pragma warning(disable: 4716)
// FUNCTION: GAMEMD 0x00746670
unsigned UnitClass::DisguiseAs(AbstractClass * target)
{
	if (target != NULL) {
		ObjectClass * object = (ObjectClass *)target;
		switch (target->Fetch_RTTI()) {
			case RTTI_TERRAIN:
				Disguise = (ObjectTypeClass *)object->Class_Of();
				DisguisedAsHouse = NULL;
				return(TechnoClass::DisguiseAs(target));

			case RTTI_CELL:
				if (CanDisguiseAs(target)) {
					Disguise = OverlayTypes[((CellClass *)target)->Overlay];
					DisguisedAsHouse = NULL;
					return(TechnoClass::DisguiseAs(target));
				}
				break;

			case RTTI_UNIT:
				if (object->IsDisguised()) {
					Disguise = object->GetDisguise(true);
					DisguisedAsHouse = object->GetDisguiseHouse(true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					return TechnoClass::DisguiseAs(target);
#else
					TechnoClass::DisguiseAs(target);
#endif
				}
				break;
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return 0;
#endif
}
#pragma warning(pop)

// FUNCTION: GAMEMD 0x00746720
void UnitClass::ClearDisguise(void)
{
	Disguised = false;
	Plot_On_Radar();
	Disguise = NULL;
	DisguisedAsHouse = NULL;
}

// FUNCTION: GAMEMD 0x00746750
bool UnitClass::IsDisguisedAs(HouseClass * house) const
{
	if (IsDisguised()) {
		CellClass * cell = &Map[Center_Coord().As_Cell()];
		if (!House->Is_Ally(house) && !cell->Is_Disguise_Sensed(house->HeapID)) {
			HouseClass * disguiser = DisguisedAsHouse;
			if (disguiser == house || disguiser == NULL || house->Is_Ally(disguiser)) {
				return(true);
			}
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x00746810
inline void UnitClass::Init(void)
{
	TechnoClass::Init();
	if (Class != NULL) {
		if (House != NULL && House->Class->VeteranUnits.Is_In_List(Class)) {
			Veterancy.Set_Veteran(true);
		}
		if (House != NULL && House->WarFactoryInfiltrated && !Class->Naval && Class->IsTrainable) {
			Veterancy.Set_Veteran(true);
		}
		if (Class->Gunner) {
			Set_Current_Weapon(0);
		}
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class && House) AresFactories::Promote(*this, *Class);
#endif
}

// FUNCTION: GAMEMD 0x007468C0
void UnitClass::UpdateDisguise(void)
{
	bool still = false;
	if (!IsDisguised()) {
		if (!Locomotion->Is_Moving() && Class->DisguiseWhenStill && FUN_0065AD30(0) == NULL) {
			still = true;
		}
	}

	if (Locomotion->Is_Moving()) {
		goto clear;
	}

	if (Frame % 8 != 0) {
		Cell cell = Get_Cell();
		bool bridge = Get_Cell_Ptr()->Is_Tile_Bridge();
		for (int face = FACING_FIRST; face < FACING_COUNT; face++) {
			CellClass * adjacent = &Map[::Adjacent_Cell(cell, FacingType(face))];
			InfantryClass * infantry = adjacent->Cell_Infantry(bridge);
			if (infantry != NULL && !House->Is_Ally(infantry)) {
				InfantryBlinkTimer = Rule->InfantryBlinkDisguiseTime;
				goto clear;
			}
		}
	}

	if (still) {
		if (InfantryBlinkTimer.Value() == 0) {
			int index = Random_Pick(0, Rule->DefaultMirageDisguises.Count() - 1);
			index = MIN(index, Rule->DefaultMirageDisguises.Count() - 1);
			Disguise_As_Type((ObjectTypeClass *)Rule->DefaultMirageDisguises[index]);
		}
	}

update:
	if (MindControlRingAnim != NULL) {
		MindControlRingAnim->Invisible = IsDisguised() && !House->Is_Player_Control();
	}
	return;

clear:
	ClearDisguise();
	goto update;
}

// FUNCTION: GAMEMD 0x00746B20
wchar_t const * UnitClass::Full_Name(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Session.MultiplayerObserver && IsDisguisedAs(PlayerPtr)) {
#else
	if (IsDisguisedAs(PlayerPtr)) {
#endif
		if (GetDisguise(true) != NULL) {
			if (GetDisguiseHouse(true) == NULL) {
				return(NULL);
			}
			return(GetDisguise(true)->UIName);
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Class->Gunner && Class->GunnerModes && unsigned(CurrentWeaponNumber) < unsigned(Class->WeaponCount)) {
		const char *label = Class->GunnerModes[CurrentWeaponNumber].Label;
		if (*label) return StringTable::LoadString(label, nullptr, __FILE__, __LINE__);
	}
#endif
	if (Has_Turret_Weapons() && FUN_0070DC50()) {
		wchar_t const * tip = NULL;
		FootClass * passenger = Cargo.Attached_Object();
		if (passenger != NULL && passenger->Fetch_RTTI() == RTTI_INFANTRY) {
			bool own_name = false;
			if (((InfantryClass *)passenger)->Class->UseOwnName) {
				own_name = true;
			}
			int kind = FUN_0070DCF0();
			if (kind == 0) {
				tip = StringTable::LoadString("Tip:Rocket", NULL, "D:\\ra2mdpost\\Unit.CPP", 0x2c90);
			} else if (kind == 1 && !own_name) {
				tip = StringTable::LoadString("Tip:MachineGun", NULL, "D:\\ra2mdpost\\Unit.CPP", 0x2c94);
			} else if (kind == 2) {
				tip = StringTable::LoadString("Tip:Repair", NULL, "D:\\ra2mdpost\\Unit.CPP", 0x2c98);
			} else if (kind == 3 || own_name) {
				tip = passenger->Class_Of()->UIName;
			}
		}
		if (tip == NULL) {
			tip = StringTable::LoadString("Tip:Rocket", NULL, "D:\\ra2mdpost\\Unit.CPP", 0x2cbe);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		_snwprintf_s((wchar_t *)ToolTipText, _countof(ToolTipText), _TRUNCATE, L"%ls %ls", tip, Class->UIName);
#else
		swprintf((wchar_t *)ToolTipText, L"%s %s", tip, Class->UIName);
#endif
		return(ToolTipText);
	}

	return(Class->UIName);
}

// FUNCTION: GAMEMD 0x00746C90
bool UnitClass::IsUnderEMP(void) const
{
	return((DeathCounter != -1 || TechnoClass::IsUnderEMP()) ? 1 : 0);
}

// FUNCTION: GAMEMD 0x00746CB0
bool UnitClass::CanUseWaypoint(void) const
{
	return(TechnoClass::CanUseWaypoint());
}

// FUNCTION: GAMEMD 0x00746CC0
bool UnitClass::CanAttackOnTheMove(void) const
{
	return(TechnoClass::CanAttackOnTheMove());
}

// FUNCTION: GAMEMD 0x00746CD0
int UnitClass::What_Weapon_Should_I_Use(AbstractClass * target) const
{
	if (Deployed && Class->DeployFire) {
		return(Class->DeployFireWeapon);
	}
	return(TechnoClass::What_Weapon_Should_I_Use(target));
}

// FUNCTION: GAMEMD 0x00746D00
bool UnitClass::FUN_00746D00(void) const
{
	return(Class->DeployFire);
}

// FUNCTION: GAMEMD 0x00746D10
bool UnitClass::FUN_00746D10(void) const
{
	if (!Class->IsSimpleDeployer) {
		return(false);
	}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	if (Get_Height_AGL() > 0 && !((UnitTypeClass const *)Techno_Type_Class())->DeployToLand) {
		return(false);
	}
#endif
	return(true);
}

// FUNCTION: GAMEMD 0x00746D60
void UnitClass::Destroy(void)
{
	Explode();
	TechnoClass::Destroy();
}

// FUNCTION: GAMEMD 0x00746D80
bool UnitClass::FUN_00746D80(void) const
{
	return(Deployed);
}

// FUNCTION: GAMEMD 0x00746D90
bool UnitClass::FUN_00746D90(void) const
{
	return(Deployed || Deploying);
}

// FUNCTION: GAMEMD 0x00746DB0
bool UnitClass::FUN_00746DB0(void) const
{
	return(Deploying || Undeploying);
}

// FUNCTION: GAMEMD 0x00746DD0
int UnitClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x00746DE0
HRESULT STDMETHODCALLTYPE UnitClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_UnitClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x00746E20
RTTIType UnitClass::Fetch_RTTI(void) const
{
	return(RTTI_UNIT);
}

// FUNCTION: GAMEMD 0x00746E30
DirType UnitClass::Turret_Facing(void) const
{
	if (Class->IsTurretEquipped) {
		return(SecondaryFacing.Current());
	}

	return(PrimaryFacing.Current());
}

// SYNTHETIC: GAMEMD 0x00746E80
// ??_GUnitClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x00746EA0
// ?Is_Archive_Same@?$IndexClass@HPAUEntry@StaticBufferClass@@@@ABE_NABH@Z
char const * const UnitClass::INI_NAME = "Units";

int UnitClass::Harvester_Load_List[FACING_COUNT] = {4, 5, 6, 7, 0, 1, 2, 3};

int UnitClass::Visceroid_Fire_List[FACING_COUNT] = { 100, 105, 110, 115, 120, 125, 90, 95 };
