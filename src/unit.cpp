// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_a_loss.h"
#include "game/extensions/unit_hull.h"
#include "game/extensions/airport.h"
#include "game/vehicle_shape.h"
#include "game/common_space.h"
#include "game/observer_visibility.h"
#include "game/extensions/advanced_drive.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/shields.h"
#include "game/extensions/site.h"
#include "game/extensions/yrpp_b2_economy.inc"
#include "game/extensions/yrpp_b2_weeds.inc"
#include "game/extensions/yrpp_b2_rally.inc"
#include "game/extensions/yrpp_b_commands.h"
#include "game/extensions/yrpp_a_part_shadow.h"
#include "game/extensions/attach_shp.h"
#include "bsurface.h"
#include <optional>
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/rule_views.h"
#include "game/extensions/construction_cover.h"
#include "game/production_admission.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/phase3_rules.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/passenger_limbo.h"
#include "game/debug_log.h"
#ifdef YR_PATH_BENCHMARK
#include "game/traffic_probe.h"
#endif
#include "game/building_status.h"
#include "game/bridge_lighting.h"
#include "game/extensions/techno_policy.h"
#include "game/extensions/refund.h"
#include "game/extensions/yrpp_b2_settled.inc"
#include "game/extensions/placing.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/deployment_clock.h"
#include "event.h"
bool __fastcall Planning_Active(void);
#include "game/extensions/transport_geometry.h"
#include "game/extensions/unit_spawn.h"
#include "game/extensions/sea_coverage.h"
#include "game/extensions/sea_traffic.h"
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
#include "game/ecs/capture_exit.h"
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
#include "crush_policy.h"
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "display/unit_projection.h"
#endif
#if defined(YR_X64_DX11)
#include "game/extensions/visible_art.h"
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_combat.h"
#include "game/ecs/ammunition.h"
#include "game/ecs/detection.h"
#include "game/ecs/projectile_launch.h"
#include "game/ecs/weapon_range.h"
#include "game/ecs/unit_draw.h"
#include "game/ecs/vehicle_draw.h"
#include "game/ecs/vehicle_shape.h"
#endif
namespace Unsorted { }
#include "bench.hh"
#include "color.hh"
#include "tube.hh"
#include "lightstorm.h"
#if defined(YR_X64_DX11)
#include "game/gpu_sprite_batch.h"
#include "game/unit_voxel_projection.h"
#include "game/draw_projection.h"
#include "game/render_actor.h"
#include "game/vehicle_projection.h"
#include "display/water_settings.h"
#include "game/voxel_blit.h"
#include "game/gpu_shroud.h"
#include "game/voxel_shadow.h"
#include "game/building_shadow.h"
#include "display/lighting_controls.h"
#include "display/building_shadow.h"
#include <optional>
#include "xsurface.h"
#include "game/extensions/yrpp_b3_death.inc"
#include "game/extensions/yrpp_b3_mount.inc"
#include "game/extensions/yrpp_b3_rig.inc"
#include "game/spawn.h"
#include "_xmouse.h"
#if defined(YR_X64_DX11)
#include "game/battlefield_camera.h"
#endif
#include "game/extensions/yrpp_b3_delay.inc"
#include "game/extensions/yrpp_b3_air.inc"

namespace YR::Display {
UnitVoxelPoseCache UnitVoxelPoses{};
ShadowPoseCache ShadowPoses{};

// Cache only transformed layer descriptors, never a unit pointer or surface.
// One generation change retires all borrowed VXL spans without a sweep.
static unsigned long long sunGeneration=1;
static bool Add_Sun_Part(UnitVoxelProjection& projection,const VoxelDataStruct& model,int frame,
	const Matrix3D& matrix,const Point2D& anchor,const Rect& atlas,int minutes,int key,
	std::span<const VoxelLayerPose> selection)
{
	struct Slot {
		unsigned long long generation{};
		const VoxelLibrary* model{};
		const MotionLibrary* motion{};
		int frame{}, minutes{};
		unsigned count{};
		std::array<VoxelLayerPose,VoxelExtraLayers::Max+1> selection;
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
		slot.frame!=frame || slot.minutes!=minutes || std::memcmp(&matrix,&slot.matrix,sizeof(matrix)) ||
		slot.count!=selection.size() || !std::equal(selection.begin(),selection.end(),slot.selection.begin())) {
		const auto ray=SunRay::Vehicle(minutes);
		const auto view=Get_Isometric_View_Matrix();
		// The draw matrices already include the isometric camera. Replace
		// its world-Z column only, retaining HVA motion, heading and pitch.
		Matrix3D flat=view;
		flat[0].Z=ray.x;
		flat[1].Z=-ray.y;
		const auto transform=flat*(Matrix3D::Orthogonal_Inverse(view)*matrix);
		if (!Begin_Voxel_Part(*vox,*model.MotLib,frame,transform,selection)) return false;
		if (!VoxelRenderDataCount) return true;
		SurfaceRegion region;
		VoxelProjectionInput layer{};
		VoxelExtraLayers extra{};
		if (!Prepare_Unit_Voxel_Part(*vox,layer,extra,region,false,unsigned(selection.size()))) return false;
		layer.lighting=false;
		layer.normalShades={};
		layer.palette={};
		slot.part={layer,region.Point.X,region.Point.Y,region.Bounds.X,region.Bounds.Y,
			region.Bounds.Width,region.Bounds.Height,extra};
		slot.model=vox;
		slot.motion=model.MotLib;
		slot.frame=frame;
		slot.minutes=minutes;
		slot.count=unsigned(selection.size());
		std::copy(selection.begin(),selection.end(),slot.selection.begin());
		slot.matrix=matrix;
		slot.generation=sunGeneration;
	}
	return projection.Add(slot.part,anchor,atlas);
}

// Resolve the same decisions as Techno_Draw_Voxel_Shadow before projecting.
// One combined cast preserves max coverage where the rotor crosses the hull.
static bool Add_Sun_Model(UnitVoxelProjection& projection,const TechnoClass* actor,int part,int layer,
	const VoxelDataStruct& model,int frame,int key,const Matrix3D& pose,Point2D anchor,const Rect& atlas)
{
	using namespace GameExtensions::Battle;
	if (!model.VoxLib || !model.MotLib) return true;
	if (model.VoxLib->Load_Failed() || model.MotLib->Load_Failed()) return false;
	const int layers=(std::min)(int(model.VoxLib->Get_Layer_Count()),int(model.MotLib->Get_Layer_Count()));
	const int frames=int(model.MotLib->Get_Frame_Count());
	if (layers<=0 || frames<=0) return false;
	int scale=1000;
	std::array<VoxelLayerPose,VoxelExtraLayers::Max+1> samples;
	unsigned count=0;
	if (actor && !part) {
		if (Enabled(YR_B_SHADOW)) {
			const auto opt=GameExtensions::Battle::Picture(YR_B_SHADOW,actor,layer,NORMAL_LIGHT);
			if (!ActorCurrent(actor)) return true;
			if (!opt.visible) return true;
			if (unsigned(opt.frame)<unsigned(layers) && opt.frame!=layer) {
				layer=opt.frame;
				samples[count++]={unsigned(layer),frame};
			}
			anchor.X+=opt.dx;
			anchor.Y+=opt.dy;
			scale=opt.scale;
		}
		if (Enabled(YR_B_SHADOW_LAYERS)) {
			ShadowSelection selected;
			const int n=selected.Read(actor,layer,layers,frames);
			if (!ActorCurrent(actor)) return true;
			if (n<0) return true; // An explicitly empty set suppresses the legacy cast too.
			if (unsigned(n)>samples.size()) return false;
			// Read validates unique indices and frames. Never retain extension storage.
			if (n>0) {
				count=unsigned(n);
				for (unsigned i=0;i<count;++i)
					samples[i]={unsigned(selected.layers[i]),selected.frames[i]<0 ? frame : selected.frames[i]};
			}
		}
	} else if (actor && part && PartShadow(actor,part,layers,frames,layer,frame,&scale)) {
		samples[count++]={unsigned(layer),frame};
	}
	Matrix3D matrix=pose;
	if (scale!=1000) matrix.Scale(float(scale)*.001f);
	return Add_Sun_Part(projection,model,frame,matrix,anchor,atlas,sunLight.ShadowMinutes(),key,
		std::span(samples).first(count));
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
	dynamicShadowOpacity=(std::max)(1u,unsigned(sunLight.ShadowOpacity()*256+0.5f)) | (unsigned(radius)<<9);
	const bool queued=Queue_Voxel_Area(surface,area,area.Y+area.Height,source,projection.View(coverage.data()),
		blitter,adjust,ZGRAD_GROUND,1000,0,-1,{.receiver = receiver});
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
	const Rect& clip,Point2D groundPoint,int groundZ,int altitude,const TechnoClass* actor,int defaultLayer)
{
	if (!sunLight.shadows || !LogicalSurface || LogicalSurface!=CompositeSurface ||
		!Is_Sprite_Capture_Active(LogicalSurface)) return false;
	if (sunLight.opacity<=0) return true;
	Offset_Air_Shadow(groundPoint,altitude);
	UnitVoxelProjection shade(false);
	if (!Add_Sun_Model(shade,actor,0,defaultLayer,model,frame,key,pose,{128,128},{0,0,256,256})) return false;
	return !shade.Bounds().Is_Valid() || Queue_Sun_Shadow(shade,*LogicalSurface,clip,groundPoint,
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
	YR_RAW_LINK(AutoDeployCell)(0), AutoDeployOwner(-1), AutoDeployDeadline(0), DeployFireTimer(0), DeployMs(0), DeploySample(0),
	LiftRequest(-1), LiftedUnit(-1), DiveDepth(0), SurfaceDelay(0), DiveDirection(0), BoardingRider(-1),
	DriveX(0), DriveY(0), DriveZ(0), DriveSeen(-1), DriveDistance(0), DriveAltitude(0),
	DriveHurt(-1), DriveTick(-1), DriveLift(0), DriveBoost(0), DriveSpin(0),
	ReverseOrder(0), DriveBack(0), DriveShift(0), DriveBrake(0), DriveHeading(8), DriveUnpowered(0), VerifiedLanding(false),
	DeploySiteOnly(0), RetainMoveTarget(0),
#endif
	IsDumping(false),
	IsHarvesting(false),
	TerrainPalette(false),
	VisceroidFacing(-1),
	DeathCounter(-1),
	ElectricBolt(NULL),
	Deployed(false),
	Deploying(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	DeployAmmoApplied(false),
#endif
	Undeploying(false),
	NonPassengerCount(0)
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	Create_ID();
#else
    IdleTimer.Stop();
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		EstimatedHealth = Strength = GameExtensions::Modules::InitialStrength(*Class);
#else
		Strength = Class->MaxStrength;
		EstimatedHealth = Strength;
#endif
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
	GameExtensions::Sea::ForgetRoute(*this);
	GameExtensions::Hull::Remove(*this);
	GameExtensions::Units::ForgetPayloadIndex(Fetch_ID());
	GameExtensions::Core::Removed(*this);
	GameExtensions::Placing::EndAuto(*this);
	const YR::Common::Engine::Removal removal(*this);
#endif
	if (ElectricBolt != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ElectricBolt->ClearOwner();
#else
		ElectricBolt->~EBolt();
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (ShieldAnimation) GameExtensions::Shield::Release(*this);
#endif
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
GameExtensions::Units::LiftState GameExtensions::Units::LiftRules(const UnitClass& carrier)
{
	if (carrier.LiftedUnit<0 || !LiftRulesActive()) return {};
	auto* obj=TargetTracker[carrier.LiftedUnit];
	if (!obj || obj->Fetch_ID()!=carrier.LiftedUnit ||
		(obj->Fetch_RTTI()!=RTTI_UNIT && obj->Fetch_RTTI()!=RTTI_AIRCRAFT)) return {};
	auto* cargo=static_cast<FootClass*>(obj);
	if (cargo->Transporter!=&carrier || !cargo->Techno_Type_Class()) return {};
	const auto* base=LiftTraits(carrier.Class->Name());
	if (!base || !(base->flags&YR_LIFT_ENABLE)) return {};
	const auto* own=LiftTraits(cargo->Techno_Type_Class()->Name());
	const auto rate=own && own->lift_speed>=0. ? own->lift_speed : base->lift_speed;
	const auto fire=own && own->lift_fire>=0 ? own->lift_fire : base->lift_fire;
	return {fire!=0,rate>=0. && rate<=DBL_MAX ? rate : 1.};
}
static bool Can_Tote(UnitClass const& carrier, UnitClass const& unit)
{
	if (&carrier==&unit || !carrier.House || !unit.House || !carrier.Class || !unit.Class ||
		!carrier.Class->BalloonHover || !IsEqualCLSID(carrier.Class->Locomotor,CLSID_JumpjetLocomotion) ||
		!carrier.IsActive || carrier.IsInLimbo || carrier.IsDeactivated() || carrier.LiftedUnit>=0) return false;
	// Old Kaleidoscope CanLift: allowed unless Carryall.Allowed=no, one-way
	// (carrier-side) ally, bridge-deck targets liftable, and rejects iron
	// curtain, immobilized and locomotor-attacked targets. The native carryall
	// (aircraft.cpp) keeps UnitTypeClass::Can_Be_Lifted's organic rules.
	const auto* p=GameExtensions::Units::LiftTraits(carrier.Class->IniName);
	if (!p || !(p->flags&YR_LIFT_ENABLE)) return false;
	const auto* api=GameExtensions::Units::Policy();
	return api && api->lift && api->lift(p,unit.Class->Size,
		unit.Class->CarryallAllowed!=0 && !unit.ParasiteEatingMe,
		carrier.House->Is_Ally(&unit),carrier.LiftedUnit>=0,
		!unit.IsActive || unit.IsInLimbo || unit.Strength<=0 || unit.IsInTransport || unit.IsTethered ||
		unit.IsSinking || unit.IsBeingWarpedOut() || unit.IsWarpingIn() || unit.HasAnyLink() ||
		unit.Deploying || unit.Deployed || unit.Undeploying || unit.LiftedUnit>=0 ||
		unit.IsIronCurtained() || unit.IsImmobilized || unit.IsAttackedByLocomotor,
		unit.In_Air() && !unit.IsOnBridge);
}
static bool Can_Tote(UnitClass const& carrier, AircraftClass const& unit)
{
	if (!carrier.House || !unit.House || !carrier.Class || !unit.Class ||
		!carrier.Class->BalloonHover || !IsEqualCLSID(carrier.Class->Locomotor,CLSID_JumpjetLocomotion) ||
		!carrier.IsActive || carrier.IsInLimbo || carrier.IsDeactivated() || carrier.LiftedUnit>=0) return false;
	const auto* p=GameExtensions::Units::LiftTraits(carrier.Class->IniName);
	if (!p || !(p->flags&YR_LIFT_ENABLE)) return false;
	const auto* api=GameExtensions::Units::Policy();
	// Landed aircraft sling as external payload (old Carryall.cpp accepted
	// them alongside vehicles); flying aircraft stay ineligible. Dock links
	// release with the limbo, so they do not block the grab.
	return api && api->lift && api->lift(p,unit.Class->Size,
		unit.Class->CarryallAllowed!=0 && !unit.ParasiteEatingMe,
		carrier.House->Is_Ally(&unit),carrier.LiftedUnit>=0,
		!unit.IsActive || unit.IsInLimbo || unit.Strength<=0 || unit.IsInTransport || unit.IsTethered ||
		unit.IsSinking || unit.IsBeingWarpedOut() || unit.IsWarpingIn() ||
		unit.IsIronCurtained() || unit.IsImmobilized || unit.IsAttackedByLocomotor,
		unit.In_Air());
}
static bool Can_Tote(UnitClass const& carrier, FootClass const& unit)
{
	if (unit.Fetch_RTTI()==RTTI_UNIT) return Can_Tote(carrier,static_cast<UnitClass const&>(unit));
	if (unit.Fetch_RTTI()==RTTI_AIRCRAFT) return Can_Tote(carrier,static_cast<AircraftClass const&>(unit));
	return false;
}

bool UnitClass::Can_Lift_Unit(const UnitClass& unit) const
{
	return Can_Tote(*this,unit);
}
bool UnitClass::Can_Lift_Unit(const AircraftClass& unit) const
{
	return Can_Tote(*this,unit);
}

// Called only for a pickup in the same cell. Match the original pickup
// radius even if a vehicle has stopped away from the cell centre.
static bool At_Lift_Point(const UnitClass& carrier, const FootClass& target)
{
	const int dx=carrier.PositionCoord.X-target.PositionCoord.X;
	const int dy=carrier.PositionCoord.Y-target.PositionCoord.Y;
	return dx*dx+dy*dy<=16*16;
}

// A hovering jumpjet is not marked IsOnBridge. Measure from the surface
// at the hook, just as Movement_AI does when it lowers the carrier.
// A released sling load commonly occupies the cell directly below the cabin.
// Check the centre then the eight exits starting behind the carrier, just as
// for a ground unload. Never detach the rider until a valid exit exists.
static const CellClass* Cabin_Drop_Point(const UnitClass& carrier, FootClass& rider, Coord& drop)
{
	const auto origin=carrier.PositionCoord.As_Cell();
	const int rear=carrier.PrimaryFacing.Current().Right_180().Round_To_8();
	const bool oldBridge=rider.IsOnBridge;
	for (int i=-1; i<FACING_COUNT; ++i) {
		const auto cell=i<0 ? origin : Adjacent_Cell(origin,Facing_Add(rear,i));
		const auto* tile=YR::Common::Space::Lookup(Map,cell);
		if (!tile || !Map.In_Radar(cell) || (tile->IsUnderBridge && !tile->IsBridgeTraversable)) continue;
		rider.IsOnBridge=tile->IsUnderBridge;
		if (rider.Can_Enter_Cell(tile,FACING_NONE,-1,nullptr,true)!=MOVE_OK) continue;
		drop=tile->Center_Coord();
		if (rider.Fetch_RTTI()==RTTI_INFANTRY) {
			drop=tile->Closest_Free_Spot(drop,false,rider.IsOnBridge,false);
			if (drop==COORD_NONE) continue;
		}
		const int floor=tile->Get_Height(drop)+(rider.IsOnBridge ? BRIDGE_LEPTON_HEIGHT : 0);
		drop.Z=(std::max)(carrier.PositionCoord.Z,floor+200);
		return tile;
	}
	rider.IsOnBridge=oldBridge;
	return nullptr;
}

static bool At_Sling_Height(const UnitClass& carrier, const CellClass& tile, bool deck)
{
	const int surface=tile.Get_Height(carrier.PositionCoord)+(deck ? BRIDGE_LEPTON_HEIGHT : 0);
	return std::abs(carrier.PositionCoord.Z-surface)<=JumpjetLocomotionClass::CargoClearance;
}

bool GameExtensions::Units::HoverBoarding(const FootClass& host)
{
	// Balloon hover keeps Is_Moving() set to hold altitude, and can retain
	// the last destination cell after arrival. Neither implies forward travel.
	if (host.Fetch_RTTI()!=RTTI_UNIT || !host.TClass || !host.TClass->BalloonHover ||
		!host.Locomotion || !host.IsActive || host.IsInLimbo || host.Strength<=0) return false;
	const auto& unit=static_cast<const UnitClass&>(host);
	if (unit.IsCrashing || unit.IsDeactivated() || unit.LiftRequest>=0 ||
		unit.CurrentMission==MISSION_UNLOAD || (unit.MissionQueue!=MISSION_NONE && unit.MissionQueue!=unit.CurrentMission) ||
		(unit.NavCom && unit.NavCom!=unit.Get_Cell_Ptr())) return false;
	const auto* jet=JumpjetLocomotionClass::From(unit.Locomotion);
	if (!jet || !jet->Is_Hovering()) return false;
	const auto* cfg=LiftTraits(unit.TClass->Name());
	return cfg && (cfg->flags&YR_LIFT_ENABLE);
}

bool UnitClass::LowerForCargo() const
{
	if (!Class->BalloonHover || IsInLimbo || Strength<=0 || IsDeactivated() || IsCrashing ||
		(MissionQueue!=MISSION_NONE && MissionQueue!=CurrentMission)) return false;
	if (CurrentMission==MISSION_UNLOAD) {
		if (LiftedUnit>=0) return true;
		if (Cargo.How_Many()<=0) return false;
		const auto* cfg=GameExtensions::Units::LiftTraits(Class->Name());
		return cfg && (cfg->flags&YR_LIFT_ENABLE) && !(cfg->flags&YR_LIFT_PARADROP);
	}
	if (LiftRequest>=0) {
		if (Movement_Blocked(true)) return false;
		auto* entry=TargetTracker.Find_Index(LiftRequest);
		auto* target=entry ? entry->Data : nullptr;
		if (!target || (target->Fetch_RTTI()!=RTTI_UNIT && target->Fetch_RTTI()!=RTTI_AIRCRAFT) ||
			target->Fetch_ID()!=LiftRequest) return false;
		auto& unit=*static_cast<FootClass*>(target);
		const auto* goal=unit.Get_Cell_Ptr();
		return goal && goal==Get_Cell_Ptr() && Locomotion && !Locomotion->Is_Moving_Now() &&
			At_Lift_Point(*this,unit) && unit.Locomotion && !unit.Locomotion->Is_Moving() &&
			Can_Tote(*this,unit);
	}
	if (BoardingRider<0 || !House || (NavCom && !GameExtensions::Units::HoverBoarding(*this))) return false;
	auto* entry=TargetTracker.Find_Index(BoardingRider);
	auto* obj=entry ? entry->Data : nullptr;
	if (!obj || obj->Fetch_ID()!=BoardingRider || (obj->Fetch_RTTI()!=RTTI_UNIT && obj->Fetch_RTTI()!=RTTI_INFANTRY)) return false;
	auto* rider=static_cast<FootClass*>(obj);
	return rider->IsActive && !rider->IsInLimbo && rider->Strength>0 && rider->House &&
		House->Is_Ally(rider) && rider->House->Is_Ally(this) &&
		(rider->MissionQueue==MISSION_ENTER || (rider->CurrentMission==MISSION_ENTER && rider->MissionQueue==MISSION_NONE)) && (rider->NavCom==this || rider->ArchiveTarget==this || rider->ContainsLink(this)) &&
		std::abs(PositionCell.X-rider->PositionCell.X)<=1 && std::abs(PositionCell.Y-rider->PositionCell.Y)<=1;
}

void UnitClass::Update_Lift()
{
	// A replacement order takes precedence even before Commence(). The
	// target or either locomotor can disappear while approaching the cell.
	auto* entry=LiftRequest>=0 ? TargetTracker.Find_Index(LiftRequest) : nullptr;
	auto* obj=entry ? entry->Data : nullptr;
	if (!obj || obj->Fetch_ID()!=LiftRequest ||
		(obj->Fetch_RTTI()!=RTTI_UNIT && obj->Fetch_RTTI()!=RTTI_AIRCRAFT) ||
		IsCrashing || IsAttackedByLocomotor || Strength<=0 ||
		!Locomotion || !static_cast<FootClass*>(obj)->Locomotion ||
		!Can_Tote(*this,*static_cast<FootClass*>(obj)) ||
		(MissionQueue!=MISSION_NONE ? MissionQueue!=MISSION_MOVE :
			CurrentMission!=MISSION_MOVE && CurrentMission!=MISSION_GUARD)) {
		LiftRequest=-1;
		return;
	}
	auto& unit=*static_cast<FootClass*>(obj);
	auto* goal=unit.Get_Cell_Ptr();
	if (!goal) { LiftRequest=-1; return; }
	if (Movement_Blocked(true)) return;
	// The cell order may have survived a stopped locomotor. Re-issue
	// the approach only while this request is still the active move.
	if (NavCom==goal && !Locomotion->Is_Moving())
		Locomotion->Move_To(unit.PositionCoord);
	if (Get_Cell_Ptr()!=goal) {
		if (NavCom!=goal && (Frame&3)==0) {
			Assign_Destination(goal,true);
			QueueMission(MISSION_MOVE,false);
		}
		return;
	}
	if (unit.Locomotion->Is_Moving()) return;
	if (!At_Lift_Point(*this,unit)) {
		// NavCom is a cell. Turning it back into a cell order would lose
		// the target's sub-cell position, including a stop during approach.
		const Coord heading=Locomotion->Destination();
		if (heading.X!=unit.PositionCoord.X || heading.Y!=unit.PositionCoord.Y)
			Locomotion->Move_To(unit.PositionCoord);
		return;
	}
	if (Locomotion->Is_Moving_Now() || !At_Sling_Height(*this,*goal,unit.IsOnBridge)) return;
	auto* jet=JumpjetLocomotionClass::From(Locomotion);
	LiftRequest=-1;
	if (!jet) return;
	// Stop_Moving searches for a landing cell and can destroy the carrier
	// when there is none. End only the navigation order and keep hovering.
	AbortMotion();
	jet->Hover_In_Place();
	if (!YR::Game::PassengerLimbo::Enter(unit)) return;
	unit.IsInTransport=true;
	unit.Transporter=this;
	LiftedUnit=unit.Fetch_ID();
	Cargo.Attach(&unit);
	GameExtensions::Units::ArmPayload(*this,unit);
	QueueMission(MISSION_GUARD,false);
	if (YR::DebugLog::enabled)
		YR::DebugLog::Write("carryall: frame=%d carrier=%d attached=%d",int(Frame),Fetch_ID(),LiftedUnit);
	if (Class->EnterTransportSound!=-1)
		VocClass::PlayIndexAtPos(Class->EnterTransportSound,PositionCoord,0);
}

bool UnitClass::Drop_Lift()
{
	auto* entry=LiftedUnit>=0 ? TargetTracker.Find_Index(LiftedUnit) : nullptr;
	auto* unit=entry && entry->Data && (entry->Data->Fetch_RTTI()==RTTI_UNIT || entry->Data->Fetch_RTTI()==RTTI_AIRCRAFT) ?
		static_cast<FootClass*>(entry->Data) : nullptr;
	if (!unit || unit->Fetch_ID()!=LiftedUnit || unit->Transporter!=this) {
		LiftedUnit=-1;
		GameExtensions::Units::ForgetPayloadIndex(Fetch_ID());
		return false;
	}
	auto* tile=Get_Cell_Ptr();
	// Use the same transactional splice for sling and seat unloading. A cell
	// spanned by a bridge drops the payload onto the deck (old
	// GetCoordsWithBridge landing), anything else onto the ground.
	const int payload=LiftedUnit;
	if (!tile || !Cargo.TryUnload(*this,*unit,*tile,tile->IsUnderBridge)) return false;
	if (YR::DebugLog::enabled)
		YR::DebugLog::Write("carryall: frame=%d carrier=%d released=%d",int(Frame),Fetch_ID(),payload);
	if (Class->LeaveTransportSound!=-1)
		VocClass::PlayIndexAtPos(Class->LeaveTransportSound,PositionCoord,0);
	return true;
}

void UnitClass::Update_Dive()
{
	if (IsSinking || IsInLimbo || Strength<=0 || IsOnBridge || IsBeingWarpedOut() || IsWarpingIn()) return;
	const auto* p=GameExtensions::Units::Traits(Class->IniName);
	if (!p || !(p->flags&YR_DIVE_ENABLE)) return;
	const bool unified=GameExtensions::Sea::Unified(*this);
	if (!p->dive_depth && !unified) return;
	if (p->dive_depth && !GameExtensions::Sea::ShipControlsDepth(*this)) {
		// The carrier, falling logic or replacement locomotor owns Z. Never
		// snap it to sea level or leave underwater route reservations behind.
		if (DiveDepth) {
			GameExtensions::Sea::ForgetRoute(*this);
			if (!IsFalling && !Transporter && IsDown && HeightAGL<=0) {
				if (auto* tile=Get_Cell_Ptr()) GameExtensions::Sea::ChangeLayer(*this,*tile,false);
			}
			DiveDepth=0;
		}
		DiveDirection=0;
		return;
	}
	const auto* api=GameExtensions::Units::Policy();
	if (!api || !api->depth) return;
	const bool deploy=(p->flags&YR_DIVE_DEPLOY) && (CurrentMission==MISSION_UNLOAD || MissionQueue==MISSION_UNLOAD) &&
		(!unified || Class->IsSimpleDeployer || !Class->DeployFire);
	auto* tile=Get_Cell_Ptr();
	if (!tile) return;
	const bool platform=GameExtensions::Environment::UnderPlatform(*this,*tile);
	const bool water=tile->Land_Type()==LAND_WATER || platform ||
		(unified && !p->dive_depth && tile->Land_Type()==LAND_BEACH);
	int exposure=0,hold=0;
	bool firing=false;
	if (water && unified && MissionQueue==MISSION_NONE && !IsUnderEMP() && !IsDeactivated()) {
		if (CurrentMission==MISSION_UNLOAD && Class->DeployFire && !Class->IsSimpleDeployer) {
			int slot;
			const auto* gun=Deploy_Fire_Weapon(slot);
			if (gun && (!gun->FireOnce || !DeployFireTimer.Value()))
				firing=GameExtensions::Sea::PrepareShot(*this,tile,slot);
		} else if (TarCom && (CurrentMission==MISSION_ATTACK || CurrentMission==MISSION_GUARD ||
			CurrentMission==MISSION_GUARD_AREA || CurrentMission==MISSION_HUNT || CurrentMission==MISSION_MOVE)) {
			firing=GameExtensions::Sea::PrepareShot(*this,TarCom,What_Weapon_Should_I_Use(TarCom));
		}
	} else if (!unified && water && TarCom && api->dive && CurrentMission==MISSION_ATTACK) {
		const int slot=What_Weapon_Should_I_Use(TarCom);
		auto* data=slot>=0 && Is_Valid_Weapon_Index(slot) ? Get_Class_Weapon_Data(slot) : nullptr;
		if (data && data->Weapon && In_Range(TarCom,slot))
			firing=api->dive(p,data->Weapon->Name(),nullptr,0,&exposure,&hold)!=0;
	}
	const bool stayUp=(p->flags&YR_DIVE_DEPLOY) && Class->IsSimpleDeployer && Deployed;
	if (!p->dive_depth) {
		// A logical diver owns no Z or route. One tick while preparing a shot
		// is enough even when the weapon explicitly requests a zero hold.
		if (firing || deploy || stayUp) SurfaceDelay=(std::max)(1,SurfaceDelay);
		else if (SurfaceDelay>0) --SurfaceDelay;
		return;
	}
	const int next=api->depth(p,DiveDepth,SurfaceDelay,deploy || !water || firing || stayUp);
	if (next<0 || next>32767 || (next>p->dive_depth && next>=DiveDepth)) return;
	if (!DiveDepth && next && GameExtensions::Sea::LowerBlocked(*this,*tile)) return;
	if (next<DiveDepth && water) {
		if (tile->IsUnderBridge || platform) {
			if ((firing || (unified && (deploy || SurfaceDelay>0))) && !NavCom &&
				(unsigned(Frame)+unsigned(Fetch_ID()))%15==0) {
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
		if (GameExtensions::Sea::SurfaceBlocked(*this,*tile) || GameExtensions::Sea::RouteBlocked(*this)) return;
	}
	const int dir=(next>DiveDepth)-(next<DiveDepth);
	if (dir && dir!=DiveDirection) GameExtensions::Sea::Sound(*this,dir);
	DiveDirection=dir;
	if (!next && deploy && DiveDepth) SurfaceDelay=(std::max)(SurfaceDelay,p->surface_delay);
	if (unified) {
		// The arrival step grants the whole stay. Preparing/cancelling a shot
		// never grants the full duration. Only a successful launch refreshes it.
		if (!DiveDepth && !next && !deploy && !stayUp && !firing && SurfaceDelay>0) --SurfaceDelay;
	} else if (!next && firing) SurfaceDelay=(std::max)(SurfaceDelay,hold);
	else if (!next && !deploy && SurfaceDelay>0) --SurfaceDelay;
	Coord pos=PositionCoord;
	const int z=Map.Get_Height_GL(pos)-next;
	const bool movingDepth=next || DiveDepth;
	if ((!next)!=(!DiveDepth)) GameExtensions::Sea::ChangeLayer(*this,*tile,next!=0);
	DiveDepth=next;
	if (movingDepth && pos.Z!=z) {
		pos.Z=z;
		Set_Coord(pos);
	}
}

void UnitClass::Plan_Deploy(Cell dest, unsigned duration, bool siteOnly, bool playerWaypoint)
{
	if (!House || !Class || (siteOnly && !Class->DeploysInto) || !duration ||
		!GameExtensions::Units::CanPlanDeployment(*this) || !Map.In_Radar(dest)) return;
	DeploySiteOnly=siteOnly;
	AutoDeployCell = dest.Y*MAP_CELL_W + dest.X + 1;
	AutoDeployOwner = House->Fetch_ID();
	AutoDeployDeadline = unsigned(Frame) + duration;
	GameExtensions::Units::StartWaypointClock(*this,siteOnly || playerWaypoint ? duration : 0);
}

void UnitClass::Check_Planned_Deploy()
{
	const int cell = AutoDeployCell - 1;
	if (!House || House->Fetch_ID()!=AutoDeployOwner || !Class ||
		!GameExtensions::Units::CanPlanDeployment(*this) ||
		(!GameExtensions::RulesActive() && (DeploySiteOnly || !GameExtensions::Modules::Active())) ||
		GameExtensions::Units::ExpiredWaypoint(*this,int(unsigned(Frame)-AutoDeployDeadline)>=0) ||
		cell<0 || cell>=Map.Array.Length() || !Map.Array[cell]) {
		DeploySiteOnly=0;
		AutoDeployCell=0;
		return;
	}
	if (DeploySiteOnly) {
		// The selected MCV keeps its existing route. A full outbound queue
		// leaves the marker live, so the next AI tick can try the same order.
		if (!Class->DeploysInto || House!=PlayerPtr || !GameExtensions::Units::WaypointDuration()) {
			DeploySiteOnly=0;
			AutoDeployCell=0;
			return;
		}
		if (Planning_Active() || Get_Cell_Ptr()!=Map.Array[cell] || IsDeactivated() ||
			IsInLimbo || IsSinking || IsBeingWarpedOut()) return;
		if (ClickedEvent(EventClass::DEPLOY)) {
			DeploySiteOnly=0;
			AutoDeployCell=0;
		}
		return;
	}
	if ((NavCom && NavCom!=Map.Array[cell]) || (MissionQueue!=MISSION_NONE && MissionQueue!=MISSION_MOVE) ||
		(CurrentMission!=MISSION_MOVE && MissionQueue!=MISSION_MOVE && CurrentMission!=MISSION_GUARD &&
		 CurrentMission!=MISSION_GUARD_AREA && CurrentMission!=MISSION_NONE)) {
		AutoDeployCell=0;
		return;
	}
	if (Get_Cell_Ptr()!=Map.Array[cell] || IsDeactivated() || IsInLimbo || IsSinking || IsBeingWarpedOut()) return;
	if (!Class->DeploysInto && (!Can_Deploy_Now() || Manual_Unload_Blocked())) return;
	AutoDeployCell=0;
	Assign_Destination(nullptr);
	if (!Class->DeploysInto && Class->Max_Passengers()>0) Assign_Target(nullptr);
	QueueMission(MISSION_UNLOAD,false);
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool UnitClass::Keep_Move_Target()
{
	if (!TarCom || !Class || IsInLimbo) return false;
	const auto* view=GameExtensions::RuleViews::Type(Class);
	if (!view || !(view->movement_rules.present&8u) || !view->movement_rules.keep_target_on_move ||
		!IsCloseEnoughToAttack(TarCom)) return false;
	RetainMoveTarget=1;
	return true;
}

void UnitClass::Update_Move_Target()
{
	if (!TarCom) { RetainMoveTarget=0; return; }
	const auto* view=GameExtensions::RuleViews::Type(Class);
	if (view && (view->movement_rules.present&8u) && view->movement_rules.keep_target_on_move) {
		if (CurrentMission==MISSION_GUARD) {
			if (!view->noMorePursuit && MissionQueue!=MISSION_MOVE) {
				RetainMoveTarget=0;
				QueueMission(MISSION_ATTACK,false);
				return;
			}
		} else if (CurrentMission!=MISSION_MOVE) return;
		const int which=view->keepWeapon<0 ? What_Weapon_Should_I_Use(TarCom) : view->keepWeapon;
		if (unsigned(which)<TechnoTypeClass::MAX_WEAPONS && which<(Class->WeaponCount>0 ? Class->WeaponCount : 2)) {
			const auto* slot=Get_Class_Weapon_Data(which);
			if (slot && slot->Weapon && (view->keepDistance ? In_Move_Range(TarCom,which,view->keepDistance)
				: In_Range(TarCom,which))) return;
		}
	}
	RetainMoveTarget=0;
	Assign_Target(nullptr);
}
#endif

void UnitClass::AI(void)
{
#ifdef YR_PATH_BENCHMARK
	PathBench::Traffic::Scope phase(PathBench::Traffic::Unit);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Hull::Place(*this);
	if (Observations && GameExtensions::PauseForObservation(*this)) return;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (RetainMoveTarget) Update_Move_Target();
	if (GameExtensions::RuleViews::AutoAmmoDeploy()) GameExtensions::RuleViews::CheckDeployAmmo(*this);
	if (AutoDeployCell) {
		if (House && House->Expansion.vehicle==Fetch_ID() && House->Expansion.step<0 &&
			House->Expansion.team!=int(Team!=nullptr)) {
			const bool ours=!DeploySiteOnly && AutoDeployOwner==House->Fetch_ID() &&
				AutoDeployCell==House->Expansion.preferred;
			House->Expansion={};
			if (ours) AutoDeployCell=0;
			else Check_Planned_Deploy();
		} else Check_Planned_Deploy();
	}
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (::Frame % GameExtensions::Phase3Rules::SparkleDelay() == 0 && Rule->ChronoSparkle1 != NULL) {
#else
		if (::Frame % 24 == 0 && Rule->ChronoSparkle1 != NULL) {
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!Team && House && !House->Is_Human_Player() && House->ConYards.Count())
			ProductionAdmission::PlanExpansion(*this,false);
#endif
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
	bool actorLost = false;
	Foot_AI(actorLost);
	base_cost.Stop();
	if (actorLost || !IsActive) return;
	if (Class->Underwater) Update_Dive();
#else
	BASECLASS::AI();
#endif

	if (Class->CanDisguise && !Class->PermaDisguise) {
		UpdateDisguise();
	}

	if (IsSinking) {
		Coord coord = PositionCoord;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Set_Coord(coord - Coord(0, 0, GameExtensions::Modules::Movement(*Class, YR_MOVE_SINK_SPEED, 5)));
#else
		Set_Coord(coord - Coord(0, 0, 5));
#endif
		if (Get_Height_AGL() < -400) {
			RegisterDestruction(NULL);
			Delete_Me();
			return;
		}
		if ((::Frame & 3) == 0) {
			int rx = Random_Pick(-170, 170);
			int ry = Random_Pick(-170, 170);
			coord = PositionCoord + Coord(ry, rx, -Get_Height_AGL());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (auto* wake=GameExtensions::Battle::Wake(*this,YR_B_SINKING,Rule->Wake))
				new AnimClass(wake, coord, 0, 1, ShapeFlags_Type(0x600), 0, false);
#else
			new AnimClass(Rule->Wake, coord, 0, 1, ShapeFlags_Type(0x600), 0, false);
#endif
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!(IsInLimbo && Transporter && Transporter->Is_Foot())) Reload();
#else
	Reload();
#endif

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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Local cursor coordinates are deliberately unavailable in a network match
// and in either direction of the replay pipeline.
static bool IdleCursorDirection(UnitClass& unit) {
    if (!unit.IsSelected || !unit.House || !unit.House->Is_Player_Control() ||
        (Session.Type!=GAME_NORMAL && Session.Type!=GAME_SKIRMISH) || !MouseCursor || !TacticalMap) return false;
    const auto* launch=YR::Spawn::Current();
    if (launch && (launch->LiveNetwork() || launch->recordReplay || *launch->replayFile)) return false;
    using namespace GameExtensions::Battle;
    auto e=Rig::Context(unit,false,unit.CurrentWeaponNumber,nullptr);
    if (!Rig::Read(e,24,0,1)) return false;
    Rig::StopIdle(unit);
    auto pixel=MouseCursor->Get_Mouse_Point();
#if defined(YR_X64_DX11)
    if (!YR::Display::Battlefield_Contains(pixel.X,pixel.Y)) return true;
    if (YR::Display::Battlefield_Active()) YR::Display::Battlefield_To_Render(pixel.X,pixel.Y);
#endif
    if (!TacticalRect.Is_Point_Within(pixel)) return true;
    auto cursor=TacticalMap->Pixel_To_Coord(pixel);
    if (cursor==COORD_NONE) return true;
    const int offset=int(unit.Get_Coord().Z*(CELL_LEPTON/(2.*LEVEL_LEPTON_H)));
    const Cell cell=Coord(cursor.X+offset,cursor.Y+offset,0).As_Cell();
    if (Map.In_Radar(cell)) Rig::Aim(unit,nullptr,unit.GetTargetDirection(&Map[cell]),1);
    return true;
}
#endif
// FUNCTION: GAMEMD 0x00736990
void UnitClass::Rotation_AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (EMPLockRemaining) return;
    if (Class->IsTurretEquipped && !Class->TurretSpins && !TarCom && IsActive && !IsInLimbo &&
        GameExtensions::Battle::Enabled(YR_B_ROTATION) &&
        Frame-LastFireBulletFrame>=Rule->GuardAreaTargetingDelay+5) {
        const auto* weapon=GetTurretWeapon();
        const bool locked=FUN_0070E240(weapon) && static_cast<const YRWeaponDataStruct*>(weapon)->TurretLocked;
        if (!locked) {
            const auto* jet=Class->JumpJet ? JumpjetLocomotionClass::From(Locomotion):nullptr;
            const bool hover=jet && jet->Is_Hovering();
            const bool guard=CurrentMission==MISSION_GUARD && !NavCom;
            const bool fixed=BunkerLinkedItem || !Class->MaxSpeed || (Class->IsSimpleDeployer && Deployed);
            if (IdleCursorDirection(*this) || ((guard || hover) && GameExtensions::Battle::Rig::Idle(*this,fixed))) {
                IsRotating=TurretIsRotating=SecondaryFacing.Is_Rotating();
                return;
            }
        }
    }
    GameExtensions::Battle::Rig::StopIdle(*this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A newly acquired target preempts an idle turret's return to the hull facing.
	if (TarCom != NULL) {
#else
	if (TarCom != NULL && !IsRotating) {
#endif
		DirType dir = GetTargetDirection(TarCom);

		if (Class->IsTurretEquipped) {
			WeaponDataStruct const * weapon = GetTurretWeapon();
			if (FUN_0070E240(weapon) && (!weapon->Weapon->OmniFire
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				|| (GameExtensions::Modules::omniActive && !Class->TurretSpins &&
					(GameExtensions::Modules::OmniAim(*Class,*weapon->Weapon) & YR_OMNI_TURRET))
#endif
			)) {
				if (((YRWeaponDataStruct const *)weapon)->TurretLocked) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                    GameExtensions::Battle::Rig::Aim(*this,TarCom,PrimaryFacing.Current(),19);
#else
					SecondaryFacing.Set_Desired(PrimaryFacing.Current());
#endif
				} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                    GameExtensions::Battle::Rig::Aim(*this,TarCom,dir,1,
                        !NavCom && !IsAttackedByLocomotor && Locomotion && !Locomotion->Is_Moving());
#else
					SecondaryFacing.Set_Desired(dir);
#endif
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
						&& !GameExtensions::AdvancedDrive::Reversed(*this)
						&& (Locomotion->Is_Moving_Now() || !JumpjetLocomotionClass::From(Locomotion))
#endif
					) {
						if (!IsAttackedByLocomotor) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                            GameExtensions::Battle::Rig::Aim(*this,NavCom,GetTargetDirection(NavCom),18);
#else
							SecondaryFacing.Set_Desired(GetTargetDirection(NavCom));
#endif
						}
					} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                        if (locked || GameExtensions::Battle::Mount::Choice(*this,false,2,1,0,1))
                            GameExtensions::Battle::Rig::Aim(*this,nullptr,PrimaryFacing.Current(),19);
#else
						SecondaryFacing.Set_Desired(PrimaryFacing.Current());
#endif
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
	const YR::ECS::Magazine magazine(*this);
	if (!Class->MobileFire && magazine.WaitForReload([&] { return Locomotion->Is_Moving(); })) return;
	YR::ECS::ReloadMagazine(*this,*Class);
#else
	if (!Class->MobileFire && Locomotion->Is_Moving()) {
		if (ReloadTimer > 0) {
			ReloadTimer = ReloadTimer + 1;
		}
	}
	TechnoClass::Reload();
#endif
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool UnitClass::Can_Deploy_For_Fire(Cell center) const
{
	auto* form = GameExtensions::Placing::Deployment(*this, center);
	if (!form) return true;
	if (!Map.In_Radar(center)) return false;
	if (form->Width() > 2 || form->Height(false) > 2) center = Adjacent_Cell(center, FACING_NW);
	return form->IsCanPlaceAnywhere || form->Legal_Placement_Except(center, House, this);
}
#endif

// FUNCTION: GAMEMD 0x00736DF0
void UnitClass::Firing_AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The unload mission owns its self-cell weapon and its firing cadence.
	if (CurrentMission == MISSION_UNLOAD && Class->DeployFire && !Class->IsSimpleDeployer &&
		Is_Target_Cell(TarCom) && As_Cell(TarCom)->CellID == PositionCell) return;
#endif
	if (TarCom != NULL && Get_Class_Weapon_Data(0)->Weapon != NULL) {
		int primary = What_Weapon_Should_I_Use(TarCom);
		FireErrorType ok = Can_Fire(TarCom, primary, true);

		if ((ok == FIRE_OK || ok == FIRE_FACING) && Deploy_To_Fire()) {
			QueueMission(MISSION_UNLOAD, false);
			return;
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (ok==FIRE_REARM && !Class->IsTurretEquipped && !Class->TurretSpins && !NavCom && !IsWarpingIn() &&
			GameExtensions::Battle::Enabled(YR_B_ROTATION) && Locomotion && !Locomotion->Is_Moving_Now() &&
			GameExtensions::Battle::Mount::Choice(*this,false,3,0,0,1,primary)) {
			const auto toward=GetTargetDirection(TarCom);
			if (auto* jet=JumpjetLocomotionClass::From(Locomotion)) jet->Face_Target(toward);
			else PrimaryFacing.Set_Desired(toward);
		}
		// Aim after the native fire decision. Aiming never queues a move or retries a shot.
		if (GameExtensions::Modules::omniActive && (ok == FIRE_OK || ok == FIRE_REARM) &&
			!Class->TurretSpins && (!Class->IsTurretEquipped || Class->HasTurret) && !IsWarpingIn() &&
			!(CurrentMission == MISSION_UNLOAD && (Class->DeployFire ||
				(Class->DeployFireWeapon == -1 ? 1 : Class->DeployFireWeapon) == primary))) {
			auto const* slot = Get_Class_Weapon_Data(primary);
			if (slot && slot->Weapon && slot->Weapon->OmniFire) {
				const unsigned flags = GameExtensions::Modules::OmniAim(*Class,*slot->Weapon);
				if ((flags & (ok == FIRE_OK ? YR_OMNI_BODY : YR_OMNI_REARM)) &&
					Locomotion && !Locomotion->Is_Moving_Now()) {
					const auto dir = GetTargetDirection(TarCom);
					if (auto* jet = JumpjetLocomotionClass::From(Locomotion)) jet->Face_Target(dir);
					else PrimaryFacing.Set_Desired(dir);
				}
			}
		}
#endif
		switch (ok) {
			case FIRE_ILLEGAL:
				if (Combat_Damage(primary) < 0) {
					AbstractClass * obj = TarCom;
					if (obj != NULL && (obj->AbstractFlags & 2) && obj->Fetch_RTTI() == RTTI_UNIT) {
						if (((ObjectClass *)obj)->HealthRatio >= Rule->ConditionGreen
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							&& !GameExtensions::Shield::CanRepair(*this,*static_cast<TechnoClass*>(obj),primary)
#endif
						) {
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
				{
					// Voxel units have no SHP firing sequence. Use the common shot
					// path so ChargeBody completes before DelayedFire starts. An
					// early gate here would restart the delay on every prepare tick.
					if (Class->IsVoxel) {
						GameExtensions::TechnoPolicy::FireBurstNoDelay(*this, TarCom, primary);
						break;
					}
					if (GameExtensions::Battle::PreFire::Gate(*this,TarCom,primary,1)) return;
					const GameExtensions::Battle::PreFire::Launch checked(*this,primary);
					if (!GameExtensions::Battle::VehicleSequence(*this,primary))
						GameExtensions::TechnoPolicy::FireBurstNoDelay(*this, TarCom, primary);
				}
#else
				Fire_At(TarCom, primary);
#endif
				break;

			case FIRE_FACING:
				if (!Class->HasTurret && Class->IsTurretEquipped) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                    SecondaryFacing.Set_Desired(GameExtensions::Battle::Rig::Direction(*this,TarCom,GetTargetDirection(TarCom),1,1));
#else
					SecondaryFacing.Set_Desired(GetTargetDirection(TarCom));
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (from == this || (IsOnBridge && from && from->IsOnBridge)) return RADIO_NEGATIVE;
#endif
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
			if (GameExtensions::Units::CabinLoad(*this,Class->PassengersBySize) == maxpass) {
#else
			if (Cargo.GetTotalSize() == maxpass) {
#endif
				APC_Close_Door();
			}
			return(RADIO_ATTACH);

		case RADIO_DOCKING:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Hold the position above the boarding point. The passenger
			// approaches on foot and requests descent in MISSION_ENTER.
			if (GameExtensions::Units::HoverBoarding(*this)) {
				if (!from || from==this || !from->Is_Foot() || !House || !House->Is_Ally(from) ||
					!GameExtensions::Counters::HasRoom(*this,from)) return RADIO_NEGATIVE;
				return RADIO_ROGER;
			}
#endif
			if ((Locomotion->Is_Moving() || NavCom != NULL) && CurrentMission == MISSION_MOVE) {
				return(RADIO_NEGATIVE);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!from || from == this || (IsOnBridge && from->IsOnBridge) ||
				!GameExtensions::Counters::HasRoom(*this,from)) return RADIO_NEGATIVE;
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (NavCom == NULL && (IsOnBridge || (cellptr->Land_Type() == LAND_WATER &&
					!GameExtensions::RuleViews::AmphibiousEnter(Class)))) {
#else
				if (NavCom == NULL && cellptr->Land_Type() == 2) {
#endif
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static bool Can_Sink_Here(const UnitClass& unit)
{
	if (unit.IsOnBridge) return false;
	const bool raised = unit.Get_Height_AGL() > 0;
	if (!raised && !unit.IsAttackedByLocomotor) return true;
	// Natural hover height is not a lift. A warhead may have replaced the type's locomotor.
	IPersistPtr motion(unit.Locomotion);
	CLSID id;
	if (motion && SUCCEEDED(motion->GetClassID(&id)) && id == CLSID_HoverLocomotion)
		return !unit.IsAttackedByLocomotor;
	return !raised;
}
#endif

// FUNCTION: GAMEMD 0x00737C90
ResultType UnitClass::Take_Damage(int & damage, int distance, WarheadTypeClass const * warhead, TechnoClass * source, bool forced, bool no_crew, HouseClass * source_house)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// DeathFrames temporarily restores one hit point for the animation.
	if (DeathCounter>=0) return RESULT_ALREADY_DESTROYED;
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const YR::Common::Combat::Engine::Identity responseSource(
		source && GameExtensions::Battle::Enabled(YR_B_TRIGGER_PLAN) ? source : nullptr);
#endif
	ResultType res = BASECLASS::Take_Damage(damage, distance, warhead, source, forced, no_crew, source_house);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (source && !responseSource.Matches(source)) source=nullptr;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (res!=RESULT_ALREADY_DESTROYED && res!=RESULT_DESTROYED && Strength<beforeHit && Strength>0)
		GameExtensions::AdvancedDrive::Damaged(*this);
	if (res!=RESULT_ALREADY_DESTROYED && res!=RESULT_DESTROYED && Strength!=beforeHit && Class->Underwater) {
		if (GameExtensions::Sea::Unified(*this)) {
			if (Strength>0 && !forced && warhead) {
				const auto sea=GameExtensions::Sea::Impact(warhead);
				if (sea.rise) GameExtensions::Sea::Hold(*this,sea.frames);
			}
		} else {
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
	}
#endif

	if (res == RESULT_ALREADY_DESTROYED) {
		return(res);
	}

	if (res == RESULT_DESTROYED) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A destroyed crashable unit must follow its own crash path, not a magnetic drop.
		if (Class->Crashable && IsAttackedByLocomotor) IsAttackedByLocomotor = false;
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
		} else if (
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::Modules::Movement(*Class, YR_MOVE_SINKABLE, Class->Naval && !Class->Underwater && !Class->Organic && Class->Weight >= Rule->ShipSinkingWeight) &&
#else
			Class->Naval && !Class->Underwater && !Class->Organic && Class->Weight >= Rule->ShipSinkingWeight &&
#endif
			Get_Cell_Ptr()->Land_Type() == LAND_WATER && !WarpingOut
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& Can_Sink_Here(*this)
#endif
		) {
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (auto* wake=GameExtensions::Battle::Wake(*this,YR_B_SINKING,Rule->Wake))
					new AnimClass(wake, PositionCoord);
#else
				new AnimClass(Rule->Wake, PositionCoord);
#endif
				new AnimClass(Rule->SplashList[Rule->SplashList.Count() - 1], PositionCoord + Coord(0, 0, 5));
			} else {
				Explode();
			}
		}

		Mark(MARK_UP);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Spawn_Survivors(source, forced, no_crew ||
			(GameExtensions::Modules::LossFor(Class,warhead).flags & YR_LOSS_NO_CREW), select);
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
		if (res != RESULT_NONE && Class->Harvester && House == PlayerPtr && (!warhead || warhead->Malicious) &&
			GameExtensions::Battle::Provokes(YR_B_RESPONSE_ALERT,*this,source,warhead)) {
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static void ExplosiveCargo(UnitClass& unit)
{
	if (Rule->IsExplosiveHarvester && !Scen->Special.IsHarvesterImmune &&
		(Rule->TiberiumExplosiveWarhead || Rule->TiberiumExplosiveAnim)) {
		// StorageClass has four independent cargo slots, including fractional bails.
		double power = 0;
		for (int slot = 0; slot < 4 && slot < Tiberiums.Count(); ++slot)
			power += trunc(double(unit.Storage.Get_Amount(slot)) * Tiberiums[slot]->Power);
		if (power > 0) {
			const Coord pos = unit.PositionCoord;
			if (Rule->TiberiumExplosiveWarhead) Explosion_Damage(pos, power > INT_MAX ? INT_MAX : int(power),
				&unit, Rule->TiberiumExplosiveWarhead, false);
			if (Rule->TiberiumExplosiveAnim)
				new AnimClass(Rule->TiberiumExplosiveAnim, pos, 0, 1, ShapeFlags_Type(0x2600), -15, false);
		}
	}
}
#endif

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
	ExplosiveCargo(*this);
#endif

	if (Class->DestroyAnim.Count() > 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Battle::DeathArt::Destroy(*this);
#else
		AnimTypeClass const * anim = Class->DestroyAnim.Pick(Scen->RandomNumber);
		new AnimClass(anim, PositionCoord);
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            order = GameExtensions::Battle::InitialGuard(*this) ? MISSION_GUARD_AREA : MISSION_GUARD;
#else
			order = MISSION_GUARD_AREA;
#endif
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Construction owns the mission until opening. A tracked
						// suspended target survives saves and clears on detach or stop.
						if (Class->DeployToFire && TarCom) building->SuspendedTarCom = TarCom;
						else
#endif
							building->Assign_Target(TarCom);

						building->Revealed(House);

						building->IsReadyToCommence = true;

						if (!House->Is_Human_Player() && building->Class->IsConstructionYard && Session.Type != GAME_NORMAL
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							&& !ProductionAdmission::StartExpansion(*building)
							&& (House->ConYards.Count()<=1 || !GameExtensions::Battle::Rally::Keep(House,building))
#endif
						) {
							Cell center = building->PositionCoord.As_Cell();
							House->Set_Base_Spawn_Cell(center);
							House->Begin_Construction();
							House->Base.Nodes[0].CellID = center;
							House->Base.PlacementCenter = center;
							House->IsStarted = true;
							House->IsAITriggersOn = true;
							House->IsBaseBuilding = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							const auto* scenario=GameExtensions::Phase3Rules::Scenario();
							if (!scenario || !(scenario->present&YR_SCENARIO_GATHER_MCV) || scenario->gather_mcv!=0)
#endif
								House->FUN_0050C920();
						}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						House->Bias_Base_Spawn();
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
bool GameExtensions::RuleViews::DeploymentAllowed(const UnitClass& u,bool land)
{
	if (!u.Class || u.BunkerLinkedItem) return true;
	const auto* v=Type(u.Class);
	if (v && !v->ammoDeploy.unlocked(u.Ammo)) return false;
	if (!u.Class->IsSimpleDeployer || u.Deployed) return true;
	if (!land && !u.IsOnBridge && (!v || (!v->blockBuildings && !v->checkPath))) return true;
	auto* cell=u.Get_Cell_Ptr();
	// Bridge geometry can outlive traversal during a break. Never let the
	// path test silently select the ground below a missing deck.
	if (!cell || (u.IsOnBridge && (!cell->IsUnderBridge || !cell->IsBridgeTraversable)) ||
		(v && v->blockBuildings && cell->Cell_Building())) return false;
	if (!land && (!v || !v->checkPath)) return true;
	const auto terrain=cell->Land_Type();
	if (v && v->customLand) {
		if (unsigned(terrain)>=LAND_COUNT || (v->blockedLand & (1u<<terrain))) return false;
	} else if (u.Class->DeployToLand && !u.IsOnBridge &&
		(u.Class->Locomotor==CLSID_HoverLocomotion || u.Class->Locomotor==CLSID_JumpjetLocomotion) &&
		(terrain==LAND_WATER || terrain==LAND_BEACH)) return false;
	if (!v || !v->checkPath) return true;
	const auto* type=u.Class->Conversion.Deploy ? u.Class->Conversion.Deploy : u.Class;
	return type->Speed==SPEED_NONE || type->MZone==MZONE_NONE ||
		cell->Is_Clear_To_Move(type->Speed,true,true,-1,type->MZone,
			u.IsOnBridge ? cell->Height+BRIDGE_CELL_HEIGHT : cell->Height,u.IsOnBridge);
}

void GameExtensions::RuleViews::CheckDeployAmmo(UnitClass& u)
{
	if (!u.Class || u.Class->MaxAmmo<=0 || u.IsInLimbo || u.BunkerLinkedItem ||
		(!u.Class->IsSimpleDeployer && !u.Class->DeploysInto && !u.Class->DeployFire &&
		 u.Class->MaxPassengers<1 && !u.Cargo.How_Many())) return;
	const auto* view=Type(u.Class);
	if (!view || !view->ammoDeploy.automatic()) return;
	const bool ready=view->ammoDeploy.ready(u.Ammo);
	const bool unloading=u.MissionQueue==MISSION_UNLOAD || u.CurrentMission==MISSION_UNLOAD;
	if (ready==unloading) return;
	const int intent=GameExtensions::Battle::UnitRule(YR_B_RULE_DEPLOY_INTENT,u,nullptr,
		ready ? 1 : 2,0,2,u.Ammo,unloading);
	// Only a hold can suppress a transition. Opposite intent falls back to the legal direction.
	if (!intent) return;
	if (ready) u.QueueMission(MISSION_UNLOAD,true);
	if (!ready && u.MissionQueue!=MISSION_GUARD) {
		u.QueueMission(MISSION_GUARD,true);
		if (u.Class->IsSimpleDeployer && u.InAir) {
			u.InAir=false;
			if (auto* jet=JumpjetLocomotionClass::From(u.Locomotion)) jet->Cancel_Deploy_Landing();
		}
	}
}

void GameExtensions::RuleViews::ApplyDeploymentAmmo(UnitClass& u,int before,int delta)
{
    const int capacity=u.Class->MaxAmmo;
    const int64_t sum=int64_t(before<0 ? capacity : before)+(before<0 ? 0 : int64_t(delta));
    const int after=capacity<0 ? -1 : int((std::clamp)(sum,int64_t(0),int64_t(capacity)));
    u.DeployAmmoApplied=true;
    u.Ammo=after;
    if (after==before) return;
    if (capacity>=0) u.StartReloading();
    u.Mark(MARK_CHANGE);
}
static void DeploymentAmmo(UnitClass& u)
{
    if (u.DeployAmmoApplied) return;
    // Conversion is fallible. Apply against the actual resulting capacity in
    // Ares_Convert_Deploy, after it has either committed or retained this type.
    if (u.Deployed && u.Class->Conversion.Deploy) return;
    const auto* view=GameExtensions::RuleViews::Type(u.Class);
    GameExtensions::RuleViews::ApplyDeploymentAmmo(u,u.Ammo,view ? view->ammoDeploy.delta : 0);
}

static bool Can_Convert_Here(UnitClass const &unit)
{
	auto const *to = unit.Class->Conversion.Deploy;
	if (!to) return true;
	if (!Ares_Can_Convert_Deploy(unit)) return false;
	if (to->Speed == SPEED_NONE || to->MZone == MZONE_NONE) return true;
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
		if (!Deploying) DeployAmmoApplied=false;
		if (!Deploying && !GameExtensions::RuleViews::DeploymentAllowed(*this,true)) return;
		if (Class->Conversion.Deploy && (WarpingOut || (!Deploying && !Can_Convert_Here(*this)))) return;
		if (Class->DeployToLand && Get_Height_AGL() > 0) {
			InAir = true;
			return;
		}
		InAir = false;
		// The attached animation's expiry callback clears DeployAnim. Waiting
		// for it also handles variable playback rates and skipped frames.
		if (Deploying && !DeployAnim) {
			// A link or the cell can change before the last animation frame.
			// Leave the vehicle mobile and do not charge deployment ammo then.
			if (Class->Conversion.Deploy && !Can_Convert_Here(*this)) {
				Deploying = false;
				return;
			}
			Deploying=false;Deployed=true;
			DeploymentAmmo(*this);
			if (Class->DeploySound!=-1) VocClass::PlayAt(Class->DeploySound,PositionCoord,NULL);
			return;
		}
		if (Deploying && Class->Conversion.Deploy) return;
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int playback=GameExtensions::Battle::DeathArt::Playback(*this,false);
		const auto* deployingAnimation=GameExtensions::Battle::DeathArt::DeploymentAnimation(*this);
		if (playback && Deploying) {
			if (DeployAnim && Animation.Fetch_Stage()<GameExtensions::Battle::DeathArt::DurationFrames(*DeployAnim)) return;
			Deployed=true;
			Deploying=false;
		} else
#endif
		if (Deploying && DeployAnim != NULL) {
			if (Animation.Fetch_Stage() >= DeployAnim->Type->End + DeployAnim->Type->Start - 1) {
				Deployed = true;
				Deploying = false;
			}
		} else if (!InAir) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (deployingAnimation != NULL) {
#else
			if (Class->DeployingAnim != NULL) {
#endif
				if (DeployAnim == NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					DeployAnim = new AnimClass(deployingAnimation, PositionCoord, 0, 1, ShapeFlags_Type(0x600), 0, playback==2);
					if (!DeployAnim || DeployAnim->IsInLimbo) {
						if (DeployAnim) DeployAnim->Release();
						DeployAnim=nullptr;
						return;
					}
#else
					DeployAnim = new AnimClass(Class->DeployingAnim, PositionCoord, 0, 1, ShapeFlags_Type(0x600), 0, false);
#endif
					DeployAnim->Attach_To(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const auto* art=GameExtensions::RuleViews::Type(Class);
					if (art && art->deploy_art) {
						DeployAnim->FUN_00424CA0(House);
						DeployAnim->AnimationInvoker=this;
					}
					if (!art || art->deploy_unit_drawer) DeployAnim->LightConvert = GetRemapColour();
#else
					DeployAnim->LightConvert = GetRemapColour();
#endif
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				Animation.Set_Stage(playback ? 0 : DeployAnim->Type->Start);
				Animation.Set_Rate(playback ? DeployAnim->Animation.Fetch_Rate() : DeployAnim->Type->Rate);
#else
				Animation.Set_Stage(DeployAnim->Type->Start);
				Animation.Set_Rate(DeployAnim->Type->Rate);
#endif
				Deploying = true;
			} else {
				Deployed = true;
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!Deployed) return;
		DeploymentAmmo(*this);
#endif
		if (Techno_Type_Class()->DeploySound != -1) {
			VocClass::PlayAt(Techno_Type_Class()->DeploySound, PositionCoord, NULL);
		}
	}
}

// FUNCTION: GAMEMD 0x00739CD0
void UnitClass::Undeploy(void)
{
	if (Deployed) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!Undeploying) DeployAmmoApplied=false;
		if (Undeploying && !DeployAnim) {
			Deployed=false;Undeploying=false;
			DeploymentAmmo(*this);
			if (IsDisguised()) ClearDisguise();
			if (Class->UndeploySound!=-1) VocClass::PlayAt(Class->UndeploySound,PositionCoord,NULL);
			if (Class->DeployToLand) Assign_Destination(&Map[Nearby_Location(this)],true);
			return;
		}
		const int playback=GameExtensions::Battle::DeathArt::Playback(*this,true);
		const auto* deployingAnimation=GameExtensions::Battle::DeathArt::DeploymentAnimation(*this);
		if (playback && Undeploying) {
			if (DeployAnim && Animation.Fetch_Stage()<GameExtensions::Battle::DeathArt::DurationFrames(*DeployAnim)) return;
			Deployed=false;
			Undeploying=false;
			if (Techno_Type_Class()->DeployToLand) Assign_Destination(&Map[Nearby_Location(this)],true);
		} else
#endif
		if (Undeploying && DeployAnim != NULL) {
			if (Animation.Fetch_Stage() >= DeployAnim->Type->End + DeployAnim->Type->Start - 2) {
				Deployed = false;
				Undeploying = false;
				if (Techno_Type_Class()->DeployToLand) {
					Assign_Destination(&Map[Nearby_Location(this)], true);
				}
			}
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		else if (deployingAnimation != NULL) {
#else
		else if (Class->DeployingAnim != NULL) {
#endif
			if (DeployAnim == NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				DeployAnim = new AnimClass(deployingAnimation, PositionCoord, 0, 1, ShapeFlags_Type(0x600), 0, playback!=1);
				if (!DeployAnim || DeployAnim->IsInLimbo) {
					if (DeployAnim) DeployAnim->Release();
					DeployAnim=nullptr;
					return;
				}
#else
				DeployAnim = new AnimClass(Class->DeployingAnim, PositionCoord, 0, 1, ShapeFlags_Type(0x600), 0, true);
#endif
				DeployAnim->Attach_To(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const auto* art=GameExtensions::RuleViews::Type(Class);
				if (art && art->deploy_art) {
					DeployAnim->FUN_00424CA0(House);
					DeployAnim->AnimationInvoker=this;
				}
				if (!art || art->deploy_unit_drawer) DeployAnim->LightConvert = GetRemapColour();
#else
				DeployAnim->LightConvert = GetRemapColour();
#endif
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Animation.Set_Stage(playback ? 0 : DeployAnim->Type->Start);
			Animation.Set_Rate(playback ? DeployAnim->Animation.Fetch_Rate() : DeployAnim->Type->Rate);
#else
			Animation.Set_Stage(DeployAnim->Type->Start);
			Animation.Set_Rate(DeployAnim->Type->Rate);
#endif
			Undeploying = true;
		} else {
			Deployed = false;
		}

		if (IsDisguised()) {
			ClearDisguise();
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Deployed) return;
		DeploymentAmmo(*this);
#endif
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool deathAudio=GameExtensions::Battle::Settled::Death(*building,*this);
#else
			const bool deathAudio=true;
#endif
			if (deathAudio && Techno_Type_Class()->VoiceDie.Count() > 0 && House->Is_Player_Control()) {
				Coord coord = PositionCoord;
				TypeList<int> const & sounds = Techno_Type_Class()->VoiceDie;
				unsigned int rnd = NonCriticalRandomNumber();
				VocClass::PlayAt(sounds[rnd % (unsigned int)sounds.Count()], coord, NULL);
			}

			if (deathAudio && Techno_Type_Class()->DieSound.Count() > 0) {
				Coord coord = PositionCoord;
				TypeList<int> const & sounds = Techno_Type_Class()->DieSound;
				unsigned int rnd = NonCriticalRandomNumber();
				VocClass::PlayAt(sounds[rnd % (unsigned int)sounds.Count()], coord, NULL);
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool receipt=building->Class->Grinding && GameExtensions::Battle::Enabled(YR_B_SETTLED);
			const bool result=building->Class->Grinding && GameExtensions::Battle::Enabled(YR_B_GRIND_RESULT);
			YR_BEventV1 grind;
			if (result) {
				grind=GameExtensions::Battle::Native(YR_B_GRIND_RESULT,-1,building->House,building,this);
				grind.type_index=building->Class->Fetch_Heap_ID();
			}
			auto* const recipient=building->House;
			const int balanceBefore=(receipt || result) ? recipient->Credits : 0;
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (receipt && building->House==recipient)
				GameExtensions::Battle::Settled::Change(YR_B_SETTLED_GRIND,recipient->Credits,
					balanceBefore,-1,recipient,*building,this);
			if (result) grind.data.grind_result.credits=building->House==recipient ?
				GameExtensions::Battle::Settled::Delta(recipient->Credits,balanceBefore) : -1;
#endif
			if (Tag != NULL) {
				Tag->Spring(TEVENT_DESTROYED_ANY, this);
			}

			if (building->Class->Grinding) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				AresRequirements::Reverse(*building, *Class);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const int enterSound = building->Class->EnterGrinderSound;
				const int sound=GameExtensions::Battle::Settled::Audio(2,
					enterSound >= 0 ? enterSound : Rule->EnterGrinderSound,
					VocArray.Count(),building->House,building,this);
				if (sound>=0) VocClass::PlayAt(sound,Center_Coord(),0);
#else
				VocClass::PlayAt(Rule->EnterGrinderSound, Center_Coord(), NULL);
#endif
				if (building->Anims[BANIM_ACTIVE_ONE] != NULL) {
					building->End_Anim(BANIM_ACTIVE_ONE);
					building->PlayNthAnim(BANIM_SPECIAL_ONE, building->Get_Health_Ratio() <= Rule->ConditionYellow, false);
				}
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (result && !GameExtensions::Battle::FinishGrind(grind)) return;
#endif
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
				if (!building->Class->Tunnel.ID) {
					const int sound = building->Class->EnterBioReactorSound;
					VocClass::PlayAt(sound >= 0 ? sound : Rule->EnterBioReactorSound, Center_Coord(), 0);
				}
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool onDeck = IsOnBridge && cellptr->IsUnderBridge;
		if (!IsSinking && !Locomotion->Is_Moving() &&
			(onDeck ? (unsigned(Class->Speed) < SPEED_COUNT && Ground[LAND_ROAD].Cost[Class->Speed] == 0)
				: Can_Enter_Cell(cellptr) == MOVE_NO)) {
#else
		if (!Locomotion->Is_Moving() && Can_Enter_Cell(cellptr) == MOVE_NO && (!IsOnBridge || !cellptr->IsUnderBridge) && !IsSinking) {
#endif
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
	if (cellptr->Overlay != OVERLAY_NONE) {
		OverlayTypeClass const * optr = OverlayTypes[cellptr->Overlay];
		if (CrushPolicy::Overlay(*this,*Class,*optr,false)) {
			VocClass::PlayAt(optr->CrushSound, Center_Coord(), NULL);
			cellptr->Reduce_Wall(-1);
			IsCrushing = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (const auto* rule=GameExtensions::Modules::CrushFor(*Class)) {
				if (rule->flags&YR_CRUSH_OVERLAY) RockingForwardsPerFrame+=GameExtensions::AdvancedDrive::SignedTilt(*this,rule->extra);
			} else
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			RockingForwardsPerFrame += GameExtensions::AdvancedDrive::SignedTilt(*this,0.02f);
#else
			RockingForwardsPerFrame += 0.02f;
#endif
		}
	}

	Overrun_Square(Get_Cell(), false);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsActive) GameExtensions::Hull::Overrun(*this);
#endif

	if (IsActive) {
		FootClass::Per_Cell_Process(why);
	}
}

// FUNCTION: GAMEMD 0x0073B0B0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static Rect AE_SHP_Bounds(const UnitClass& unit,Rect native)
{
	const double factor=GameExtensions::PhobosSHPBoundsScale(unit);
	if (factor==1.) return native;
	const auto* image=static_cast<const ShapeSet*>(unit.Get_Image_Data());
	if (!image) return native;
	const double scale=GameExtensions::Battle::Picture(YR_B_SHP,&unit,0,1000,factor).scale*.001;
	if (scale<=1.) return native;
	const double w=std::ceil(image->Get_Width()*scale),h=std::ceil(image->Get_Height()*scale);
	if (w<=0 || h<=0 || w>65535 || h>65535) return native;
	Point2D point;
	TacticalMap->Coord_To_Pixel(unit.Render_Coord(),point);
	const Rect scaled(point.X-int(w)/2,point.Y-int(h)/2,int(w),int(h));
	return native.Width<=0 || native.Height<=0 ? scaled : Union(native,scaled);
}
Rect UnitClass::Get_Visual_Rect(void) const
{
	return AE_SHP_Bounds(*this,ObjectClass::Get_Visual_Rect());
}
Rect UnitClass::Get_Render_Rect(void)
{
	return AE_SHP_Bounds(*this,ObjectClass::Get_Render_Rect());
}
#endif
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
static bool Unit_Art_Bridge_Fudge(const UnitClass& unit)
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
static ShapeFlags_Type Unit_Art_Flags(const UnitClass& unit, unsigned partFlags)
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

#ifdef YR_UNIT_GLB
#include "game/glb/draw.inc"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
inline bool Vehicle_Draw_Current(const UnitClass* unit)
{
#if defined(YR_X64_DX11)
	return YR::Display::ActorCurrent(unit);
#else
	return true;
#endif
}
#if defined(YR_X64_DX11)
// Both the mixed SHP/VXL path and a native voxel fallback borrow this
// indexed canvas. A callback can retire the unit before the final blit.
// Release the palette before drawing its shadow, but keep its silhouette
// until the last contour consumer has returned.
class VehicleCanvas {
	UnitClass* unit;
	Surface* const scratch = EightBitSurface;
	const bool palette;
	Rect occupied = RECT_NONE;
	const std::uint64_t world = YR::ECS::WorldLifetime();

public:
	Surface* const previous = LogicalSurface;
	bool projected = false, composited = false;

	explicit VehicleCanvas(UnitClass& actor) : unit(&actor), palette(actor.TerrainPalette)
	{
		LogicalSurface = scratch;
		unit->TerrainPalette = true;
		UnitCompositeDirtyRect = RECT_NONE;
	}

	bool CurrentWorld() const noexcept { return world == YR::ECS::WorldLifetime(); }

	void Restore()
	{
		if (!unit) return;
		occupied = UnitCompositeDirtyRect;
		if (LogicalSurface == scratch) LogicalSurface = previous;
		if (YR::Display::RenderActorScope::SameRegistration(unit)) unit->TerrainPalette = palette;
		unit = nullptr;
	}

	~VehicleCanvas()
	{
		Restore();
		if ((!projected || composited) && occupied.Is_Valid() && EightBitSurface == scratch &&
			CurrentWorld()) scratch->Fill_Rect(occupied, 0);
	}
	VehicleCanvas(const VehicleCanvas&) = delete;
};

// Avoid clobbering a replacement type installed by a draw callback.
class UnloadingArt {
	UnitClass* const actor;
	UnitTypeClass* const original;
	UnitTypeClass* replacement;
public:
	explicit UnloadingArt(UnitClass& unit) : actor(&unit), original(unit.Class),
		replacement(original->Harvester && unit.IsDumping ? original->UnloadingClass : nullptr)
	{
		if (replacement) unit.Class = replacement;
	}
	void Restore()
	{
		if (replacement && YR::Display::RenderActorScope::SameRegistration(actor) &&
			actor->Class == replacement) actor->Class = original;
		replacement = nullptr;
	}
	~UnloadingArt() { Restore(); }
	UnloadingArt(const UnloadingArt&) = delete;
};
#endif
} // namespace
#endif

// FUNCTION: GAMEMD 0x0073B140
void UnitClass::Unit_Blit_Voxel(Surface * surface, Point2D drawpoint, Rect cliprect, int brightness, WORD tint)
{
	if (Map[Center_Coord().As_Cell()].Is_Shrouded()) {
		tint = 0;
	}
#if defined(YR_X64_DX11)
	const bool fudge = Unit_Art_Bridge_Fudge(*this);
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool blink = GameExtensions::Modules::BlinkVisible(*this);
	if (!Vehicle_Draw_Current(this)) return;
	if (blink) {
#else
	if (House->Is_Player_Control() && IsDisguised()) {
#endif
		flags = GetDisguiseFlags(flags);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ConvertClass * converter = (Class->Palette || IsDisguised()) ? GetRemapColour() : ColorSchemes[House->Scheme]->Converter;
	if (!Vehicle_Draw_Current(this)) return;
#else
	ConvertClass * converter = ColorSchemes[House->Scheme]->Converter;
#endif
	Blitter const * blitter = converter->Blitter_From_Flags(ShapeFlags_Type(flags));
	Surface* compositeSource=LogicalSurface;
	Rect compositeRect=UnitCompositeDirtyRect;
	int compositeCenterX=128,compositeCenterY=128;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	std::optional<BSurface> scaledComposite;
	// SHP turrets share the native 256x256 indexed compositor. Scale its final
	// occupied block instead of enlarging individual parts inside that canvas.
	// Sampling visits only output pixels, reads original rows by stride and
	// reuses the existing scratch; the view itself owns no pixel allocation.
	if (TerrainPalette && !Class->IsVoxel && compositeRect.Width>0 && compositeRect.Height>0) {
		const double factor=GameExtensions::PhobosSHPScale(*this);
		if (!Vehicle_Draw_Current(this)) return;
		if (factor!=1.) {
			const auto nativeRect=compositeRect;
			const auto sourceBounds=LogicalSurface->Get_Rect();
			// The dirty union can exceed the source after other optional art
			// modifiers; never lock outside the actual compositor allocation.
			compositeRect=Intersect(compositeRect,sourceBounds);
			if (compositeRect.Width>0 && compositeRect.Height>0) {
				GameExtensions::Battle::ScaleScope scope;
				scope.set(LogicalSurface,GameExtensions::Battle::Picture(YR_B_SHP,this,0,brightness,factor).scale,true);
				if (!Vehicle_Draw_Current(this)) return;
				const void* pixels=LogicalSurface->Lock(compositeRect.Top_Left());
				const auto* original=pixels;
				int width=LogicalSurface->Get_Width(),height=LogicalSurface->Get_Height();
				if (GameExtensions::Battle::ScaleScope::active(LogicalSurface))
					GameExtensions::Battle::ScaleScope::sample(false,pixels,compositeRect,width,height,LogicalSurface->Stride());
				LogicalSurface->Unlock();
				if (pixels && pixels!=original) {
					scaledComposite.emplace(compositeRect.Width,compositeRect.Height,1,const_cast<void*>(pixels));
					compositeSource=&*scaledComposite;
					compositeCenterX=width/2;compositeCenterY=height/2;
				} else compositeRect=nativeRect;
			} else compositeRect=nativeRect;
		}
	}
#endif
	Rect rect(compositeRect.X+drawpoint.X-compositeCenterX,
		compositeRect.Y+drawpoint.Y-compositeCenterY,compositeRect.Width,compositeRect.Height);
	Rect sourceDirty=compositeSource==LogicalSurface ? compositeRect : Rect(0,0,compositeRect.Width,compositeRect.Height);
#if defined(YR_X64_DX11)
	if (auto* pass=GameExtensions::Battle::Marker::ArtPass::active; pass && pass->actor==this)
		pass->include(rect.X,rect.Width,Class->IsVoxel);
#endif
	if (fudge && compositeRect.Height > 16) {
		Rect source_rect=sourceDirty;
		rect.Height=compositeRect.Height-16;
		source_rect.Height = rect.Height;
		Bit_Blit(*surface,cliprect,rect,*compositeSource,compositeSource->Get_Rect(),source_rect,*blitter,Get_Z_Adjust()-5,ZGRAD_GROUND,brightness,tint,predoffset);
		rect.Y += rect.Height;
		source_rect.Y += rect.Height;
		rect.Height = 16;
		source_rect.Height = 16;
		Bit_Blit(*surface,cliprect,rect,*compositeSource,compositeSource->Get_Rect(),source_rect,*blitter,Get_Z_Adjust(),ZGRAD_90DEG,brightness,tint,predoffset);
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto gradient = YR::Display::HullGradient(*this);
#else
		const auto gradient = Get_Z_Gradient();
#endif
		Bit_Blit(*surface,cliprect,rect,*compositeSource,compositeSource->Get_Rect(),sourceDirty,*blitter,Get_Z_Adjust(),gradient,brightness,tint,predoffset);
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool multiTurret = Has_Turret_Weapons() && !Class->IsGattling;
	// The disguise or deployment art may not have the carrier's full
	// model set. Validate both arrays before even asking for a model.
	const bool paired = multiTurret && drawclass->ChargerTurrets && drawclass->ChargerBarrels;
	const int mode = paired ? GameExtensions::Battle::Mount::Model(*this, *drawclass, FUN_0070DCF0()) : -1;
	if (paired && !Vehicle_Draw_Current(this)) return;
	const bool hasMode = mode >= 0 && mode < drawclass->ChargerCount;
	const auto* motion = multiTurret ? (hasMode ? drawclass->ChargerTurrets[mode].MotLib : nullptr) :
		drawclass->AuxVoxel.MotLib;
	const int frames=motion ? motion->Get_Frame_Count() : 0;
	const int original=multiTurret || frame!=0 ? frame : frames>0 ? TurretAnimFrame%frames : 0;
	const int turretframe=frames>0 ? GameExtensions::Battle::TurretFrame(*this,drawclass->Fetch_Heap_ID(),
		frame,TurretAnimFrame,frames,original) : 0;
	if (frames > 0 && !Vehicle_Draw_Current(this)) return;
#else
	int turretframe = 0;
	if (frame != 0) {
		turretframe = frame;
	} else if (drawclass->AuxVoxel.MotLib != NULL) {
		turretframe = TurretAnimFrame % drawclass->AuxVoxel.MotLib->Get_Frame_Count();
	}
#endif

	Rect cliprect = xcliprect;
	int key = 0;

#if defined(YR_X64_DX11)
	VehicleCanvas canvas(*this);
	auto* old_surface = canvas.previous;
	auto& projected = canvas.projected;
	auto& composited = canvas.composited;
#else
	Surface * old_surface = LogicalSurface;
	LogicalSurface = EightBitSurface;
	TerrainPalette = true;
#endif
	drawpoint = Point2D(128, 128);
	cliprect = LogicalSurface->Get_Rect();

	if (UseVoxelCache) {
		key = 0;
	} else {
		key = -1;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool pictureOverride=GameExtensions::Battle::Enabled(YR_B_VOXEL);
	const VoxelDataStruct *shadowTurret=nullptr, *shadowBarrel=nullptr;
	int shadowTurretFrame=turretframe;
#endif
	main_matrix = Locomotion->Draw_Matrix(&key);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Vehicle_Draw_Current(this)) return;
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int poseKey = key;
#endif
#if defined(YR_X64_DX11)
	// The drive locomotor blends its previous and current slope across
	// cell boundaries. Inspect the hull before turret/barrel transforms.
	const bool tiltedHull=main_matrix[2].X!=0 || main_matrix[2].Y!=0;
#endif
	if (key != -1) {
		key = (key << 5) | (frame & 0x1f);
	}

	int shadowbits = (key >> 5) & 0x3ff;
	Rect rect = cliprect;
#if !defined(YR_X64_DX11)
	UnitCompositeDirtyRect = RECT_NONE;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int rigLayout=drawclass==Class && !multiTurret && drawclass->AuxVoxel.VoxLib && frames>0 ?
		GameExtensions::Battle::Rig::Picture(*this) : 0;
	if (!Vehicle_Draw_Current(this)) return;
#endif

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
		const bool blink = GameExtensions::Modules::BlinkVisible(*this);
		if (!Vehicle_Draw_Current(this)) return;
		if (blink) partFlags = GetDisguiseFlags(partFlags);
	}

	const bool jumpjet=YR::Display::sunLight.shadows && YR::Display::Jumpjet_Caster(*this);
	const bool queryShadow = YR::Display::sunLight.shadows && visual == VISUAL_NORMAL && DrawShapeShadows &&
		!drawclass->NoShadow && !Class->NoShadow && !IsSinking && !DiveDepth &&
		!(GameExtensions::Sea::unified && GameExtensions::Sea::Submerged(*this)) &&
		(jumpjet || (!HeightAGL && !In_Air())) && !IsInTransport && Cloak==UNCLOAKED && !partFlags;
	const bool castsShadow = queryShadow && Locomotion->Is_To_Have_Shadow();
	if (queryShadow && !Vehicle_Draw_Current(this)) return;
	const bool sunCaster = castsShadow && !IsDisguised() && !Map[Center_Coord().As_Cell()].Is_Shrouded();
	// Resolve subscribed pictures once. A pass-through provider must not
	// disable the entire vehicle projection, its sun cast or reflection.
	const bool canProject = canCapture && !rigLayout;
	// Only plain opaque hulls use the paired pass. Cloak, warp and
	// per-part remaps keep the existing visible-pixel contact path.
	const bool reflectHull = canProject && visual == VISUAL_NORMAL && !partFlags &&
		YR::Display::waterProfile.contact == YR::Display::WaterProfile::Contact::Hull &&
		YR::Display::waterCamera.enabled && YR::Display::waterCamera.reflection > 0 &&
		!IsSinking && !DiveDepth && (Class->Naval || drawclass->Naval);
	YR::Display::VehicleProjection vehicle(Class->UseBuffer);
	auto& parts = vehicle.parts;
	auto& projection = vehicle.projection;
	auto& partCount = vehicle.count;
	const Point2D anchor = canProject ? Point2D(Locomotion->Draw_Point()) + drawpoint : drawpoint;
	if (!Vehicle_Draw_Current(this)) return;
	bool cachedMatrices = false;
	const auto draw_pending_parts = [&] {
		// Replay exactly the sampled drawing origin, HVA and provider
		// decisions. Do not query the locomotor again on a CPU retry.
		vehicle.Rollback();
		for (auto& part : std::span(parts).first(partCount)) {
			auto& pic = part.picture;
			std::optional<YR::Display::UnitVoxelPictureScope> replay;
			if (pictureOverride) replay.emplace(this, pic, true);
			TechnoClass::Draw_Voxel(*pic.model, pic.frame, pic.key, part.cache, part.clip, pic.point,
				pic.matrix, pic.brightness, 0, part.flags);
			if (!YR::Display::ActorCurrent(this)) break;
		}
	};
	const auto draw_part = [&](const VoxelDataStruct& voxel, int partFrame, int partKey, VoxelIndexClass* cache,
		const Rect& partClip, const Point2D& point, const Matrix3D& matrix, int light, ShapeFlags_Type flags, int partTint) {
		// Only the hull uses the locomotor key. Turrets and barrels have
		// independent facing keys, and charge stages explicitly opt out.
		if (partKey!=-1 && (&voxel==&drawclass->Voxel || &voxel==&drawclass->SpawnAltVoxel))
			partKey=YR::Display::Animated_Voxel_Key(poseKey,partFrame);
		if (canProject) {
			auto& part=parts[partCount];
			if (pictureOverride) {
				YR::Display::UnitVoxelPictureScope capture(this,part.picture,false);
				TechnoClass::Draw_Voxel(voxel,partFrame,partKey,cache,partClip,anchor,matrix,light,partTint,flags);
				if (!part.picture.model || !Vehicle_Draw_Current(this)) return;
			} else {
				part.picture={&voxel,partFrame,partKey,light,anchor,matrix};
			}
			part.cache=cache;
			part.clip=partClip;
			// Shadow scaling is a separate decision. Do not apply body scale twice.
			part.shadowMatrix=matrix;
			part.flags=flags;
			++partCount;
			return;
		}
		Draw_A_VXL(voxel, partFrame, partKey, cache, partClip, point, matrix, light, flags, partTint);
	};
#define Draw_A_VXL draw_part
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* stage=drawclass==Class && Observations ? GameExtensions::ChargeModel(*this) : nullptr;
	if (!Vehicle_Draw_Current(this)) return;
	const bool spawnAlt=!stage && drawclass==Class && Class->NoSpawnAlt && SpawnManager &&
		drawclass->SpawnAltVoxel.VoxLib && drawclass->SpawnAltVoxel.MotLib &&
		drawclass->SpawnAltVoxel.MotLib->Get_Frame_Count()>0 && SpawnManager->CountDockedSpawns()==0;
	if (stage) {
		const int stageFrame=TotalFramesWalked % stage->MotLib->Get_Frame_Count();
		// Never alias the native model's pose cache with a different mesh.
		Draw_A_VXL(*stage,stageFrame,-1,&drawclass->VoxelIndex,rect,drawpoint,Get_Isometric_View_Matrix()*main_matrix,brightness,ShapeFlags_Type(0x2800),0);
	} else if (spawnAlt) {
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

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	int tkey = key;
	if (key != -1) {
		tkey = (tkey & ~0x1f) | SecondaryFacing.Current().As_Dir32();
		if (Techno_Type_Class()->TurretOffset == 0) tkey &= ~0x3e0;
		tkey |= (turretframe & 0xff) << 16;
	}
#else
	if (!Vehicle_Draw_Current(this)) return;
	// An unmapped mode (-1) has no turret. The render type may also differ
	// from Class when disguised, so use the loaded model count as the bound.
	if (multiTurret && !hasMode) {
		// Preserve the hull and all subsequent compositing.
	} else
#endif
	if (!drawclass->IsTurretEquipped && (!Has_Turret_Weapons() || !FUN_0070DCE0())) {
		voxl = &drawclass->AuxVoxel2;
		if (voxl->VoxLib != NULL && voxl->MotLib != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// This unmounted barrel follows the weapon FLH and hull pitch,
			// not a turret. Neither fits a static mounted-barrel cache key.
			const auto* weapon = Get_Class_Weapon_Data(0);
			if (!Vehicle_Draw_Current(this)) return;
			main_matrix.Rotate_Y(-(BarrelPitch.Current().As_Radian32() - main_matrix.Get_Y_Rotation()));
			if (weapon) main_matrix.Translate(weapon->FireFLH.X * PIXELS_PER_LEPTON, 0, weapon->FireFLH.Z * PIXELS_PER_LEPTON);
			if (BarrelRecoil.State) main_matrix.Translate_X(-BarrelRecoil.TravelSoFar);
			Draw_A_VXL(*voxl, frame, -1, &drawclass->AuxVoxel2Index, cliprect, drawpoint, Get_Isometric_View_Matrix() * main_matrix, brightness, SHAPE_NORMAL, 0);
#else
			main_matrix.Rotate_Y(-(BarrelPitch.Current().As_Radian32() - main_matrix.Get_Y_Rotation()));
			main_matrix.Translate(Get_Class_Weapon_Data(0)->FireFLH.X * PIXELS_PER_LEPTON, 0, Get_Class_Weapon_Data(0)->FireFLH.Z * PIXELS_PER_LEPTON);
			Draw_A_VXL(*voxl, frame, tkey, &drawclass->AuxVoxel2Index, cliprect, drawpoint, Get_Isometric_View_Matrix() * main_matrix, brightness, SHAPE_NORMAL, 0);
#endif
		}
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int charger = multiTurret ? mode : 0;
		auto& turret = multiTurret ? drawclass->ChargerTurrets[charger] : drawclass->AuxVoxel;
		auto& barrel = multiTurret ? drawclass->ChargerBarrels[charger] : drawclass->AuxVoxel2;
		const bool has_barrel = barrel.VoxLib && barrel.MotLib;
		if (GameExtensions::Battle::Enabled(YR_B_PART_SHADOW)) {
			shadowTurret = &turret;
			if (has_barrel) shadowBarrel = &barrel;
		}
		if (rigLayout) {
			Matrix3D pivot=main_matrix;
			GameExtensions::Battle::Pivot(pivot,*this,drawclass->TurretOffset,PIXELS_PER_LEPTON,3);
			if (!Vehicle_Draw_Current(this)) return;
			const bool ahead=GameExtensions::Battle::Mount::Choice(*this,true,1,Is_Barrel_Ahead(SecondaryFacing),0,1,charger)!=0;
			if (!Vehicle_Draw_Current(this)) return;
			GameExtensions::Battle::Rig::Draw(*this,rigLayout,has_barrel,ahead,pivot,PIXELS_PER_LEPTON,
				[&](bool tube,const Matrix3D& pose) {
					Draw_A_VXL(tube ? barrel : turret,tube ? 0 : turretframe,-1,
						tube ? &drawclass->AuxVoxel2Index : &drawclass->AuxVoxelIndex,cliprect,drawpoint,
						Get_Isometric_View_Matrix()*pose,brightness,ShapeFlags_Type(0x2800),0);
				}, [this] { return Vehicle_Draw_Current(this); });
		} else {
			const bool customPivot = GameExtensions::Battle::Enabled(YR_B_PIVOT);
			auto mount = YR::ECS::VehicleMount::Read(*this);
			const int tkey = mount.TurretKey(poseKey, drawclass->TurretOffset != 0, turretframe, charger, customPivot);
			const int barrelKey = mount.BarrelKey(tkey);
#else
			int charger = 0;
			bool has_barrel;
			if (Has_Turret_Weapons() && !Class->IsGattling) {
				charger = FUN_0070DCF0();
				tkey |= charger << 24;
				has_barrel = drawclass->ChargerBarrels[charger].VoxLib != NULL && drawclass->ChargerBarrels[charger].MotLib != NULL;
			} else {
				has_barrel = drawclass->AuxVoxel2.VoxLib != NULL && drawclass->AuxVoxel2.MotLib != NULL;
			}
			const int barrelKey = tkey;
#endif
			const bool turret_cached = Is_Cached(&drawclass->AuxVoxelIndex, tkey);
			const bool barrel_cached = has_barrel && Is_Cached(&drawclass->AuxVoxel2Index, barrelKey);

			Matrix3D turret_matrix;
			Matrix3D barrel_matrix;
			if (turret_cached && (!has_barrel || barrel_cached)
#if defined(YR_X64_DX11)
				&& !sunCaster && !pictureOverride && !reflectHull
#endif
			) {
#if defined(YR_X64_DX11)
				cachedMatrices = true;
#endif
				turret_matrix = main_matrix;
				barrel_matrix = main_matrix;
			} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				GameExtensions::Battle::Pivot(main_matrix,*this,drawclass->TurretOffset,PIXELS_PER_LEPTON,3);
				if (customPivot) {
					if (!Vehicle_Draw_Current(this)) return;
					mount = YR::ECS::VehicleMount::Read(*this);
				}
				Matrix3D bmatrix;
				mount.Apply(main_matrix, bmatrix);
#else
				main_matrix.Translate_X(drawclass->TurretOffset * PIXELS_PER_LEPTON);
				main_matrix.Rotate_Z(SecondaryFacing.Current().As_Radian32() - PrimaryFacing.Current().As_Radian32());

				Matrix3D bmatrix = main_matrix;
				Vector3 vec2 = main_matrix.Get_Translation();
				bmatrix.Translate(-vec2);
				bmatrix.Rotate_Y(-BarrelPitch.Current().As_Radian32());
				bmatrix.Translate(vec2);

#endif
				turret_matrix = Get_Isometric_View_Matrix() * main_matrix;
				barrel_matrix = Get_Isometric_View_Matrix() * bmatrix;
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool nativeAhead = Is_Barrel_Ahead(SecondaryFacing);
			const bool ahead = drawclass == Class
				? GameExtensions::Battle::Mount::Choice(*this,true,1,nativeAhead,0,1,charger) != 0 : nativeAhead;
			if (!Vehicle_Draw_Current(this)) return;
			const auto drawBarrel = [&] {
				Draw_A_VXL(barrel, 0, barrelKey, &drawclass->AuxVoxel2Index, cliprect, drawpoint,
					barrel_matrix, brightness, ShapeFlags_Type(0x2800), 0);
			};
			if (has_barrel && !ahead) {
				drawBarrel();
				if (!Vehicle_Draw_Current(this)) return;
			}
			Draw_A_VXL(turret, turretframe, tkey, &drawclass->AuxVoxelIndex, cliprect, drawpoint,
				turret_matrix, brightness, ShapeFlags_Type(0x2800), 0);
			if (has_barrel && ahead && Vehicle_Draw_Current(this)) drawBarrel();
		}
#else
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

			Draw_A_VXL(drawclass->ChargerTurrets[charger], frame, tkey,
				&drawclass->AuxVoxelIndex, cliprect, drawpoint, turret_matrix, brightness, ShapeFlags_Type(0x2800), 0);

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
#endif
	}
#if defined(YR_X64_DX11)
#undef Draw_A_VXL
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Vehicle_Draw_Current(this)) return;
#endif
#if defined(YR_X64_DX11)
	const YR::ECS::VehiclePlacement placement{{xcliprect, xdrawpoint, TacticalRect.Width,
		TacticalMap->TacPixelY, SinkingYOffset, IsSinking, false}};
	rect = placement.view.Clip(false);
#else
	rect = xcliprect;
	if (SinkingYOffset > 0) {
		rect = Intersect(rect, Rect(0, 0, TacticalRect.Width, SinkingYOffset - TacticalMap->TacPixelY));
	} else if (IsSinking) {
		SinkingYOffset = TacticalMap->TacPixelY + xdrawpoint.Y + UnitCompositeDirtyRect.Y + UnitCompositeDirtyRect.Height - 128;
	}
#endif

	brightness = Apparent_Brightness(brightness);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Targeting_Airstrike()) {
		tint |= YR::View::AirstrikeTint(*this);
		if (!IsIronCurtained()) brightness = GetAirstrikeTintIntensity(brightness);
	}
#endif
	if (IsIronCurtained()) {
		brightness = GetEffectTintIntensity(brightness);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		tint |= YR::View::ProtectionTint(*this);
#else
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
#endif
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
	if (GameExtensions::Battle::Enabled(YR_B_TINT)) {
		tint=GameExtensions::Battle::Tint(*this,tint);
		if (!Vehicle_Draw_Current(this)) return;
	}
	if (GameExtensions::Battle::Enabled(YR_B_COLORIZE)) {
		GameExtensions::Battle::Colorize(*this,YR_B_COLOR_VEHICLE,Map[Center_Coord().As_Cell()].Is_Shrouded(),brightness,tint);
		if (!Vehicle_Draw_Current(this)) return;
	}
	bool sunDrawn=sunCaster && canProject && pictureOverride && !partCount;
	if (sunCaster && partCount) {
		YR::ECS::ActorPassScope shadow(YR::ECS::ActorPass::Shadow);
		using namespace YR::Display;
		sunDrawn=sunLight.opacity<=0;
		if (!sunDrawn) {
			UnitVoxelProjection shade(false);
			bool ready=true;
			for (const auto& part:std::span(parts).first(partCount)) {
				const auto& pic=part.picture;
				const int kind=part.cache==&drawclass->AuxVoxelIndex ? 1 : part.cache==&drawclass->AuxVoxel2Index ? 2 : 0;
				ready = Add_Sun_Model(shade,this,kind,kind ? 0 : drawclass->ShadowIndex,*pic.model,pic.frame,pic.key,
					part.shadowMatrix,anchor,cliprect);
				if (!Vehicle_Draw_Current(this)) return;
				if (!ready) break;
			}
			// Ground Z is independent of the body gradient and its column /
			// cliff fudge. Match the bias used by projected SHP casters.
			Point2D cast=xdrawpoint;
			int adjust=-4-TacticalMap->Z_Lepton_To_Pixel(Get_Height());
			const int altitude=jumpjet ? Jumpjet_Shadow_Point(*this,cast,adjust) : 0;
			if (ready) sunDrawn=!shade.Bounds().Is_Valid() || Queue_Sun_Shadow(shade,*old_surface,xcliprect,cast,adjust,altitude,
				!jumpjet && !IsOnBridge && (tiltedHull || Map[Get_Coord()].Ramp));
		}
	}
	// A clipped body has no scene command. Keep its input alive through the
	// independent shadow pass, including the optional first-pose remap.
	std::optional<YR::Display::VoxelProjectionInput> clippedBody;
	if (canProject) {
		if (useCachedParts || !cachedMatrices) {
			YR::Display::VoxelProjectionInput input{};
			const bool ready = vehicle.Prepare(input, useCachedParts, partFlags, cliprect, *EightBitDrawer);
			// A fully collapsed pose has no dirty bounds and needs no CPU retry.
			if (ready && partCount && input.parts.empty()) projected = true;
			if (ready && !input.parts.empty() && projection.Bounds().Is_Valid()) {
				const Rect dirty = projection.Bounds();
				Rect source = dirty;
				Rect dest = placement.Destination(dirty);
				const bool inView = XSurface::Clip_Software_Copy(dest, rect, old_surface->Get_Rect(), source, cliprect, cliprect);
				const bool shrouded = inView && Map[Center_Coord().As_Cell()].Is_Shrouded();
				if (inView && !(shrouded && visual == VISUAL_NORMAL && !partFlags &&
					YR::Display::Fully_Shrouded(dest + rect.Top_Left()))) {
					if (shrouded) tint = 0;
					auto* converter = (Class->Palette || IsDisguised()) ? GetRemapColour() : ColorSchemes[House->Scheme]->Converter;
					if (!Vehicle_Draw_Current(this)) {
						// The type owns the cache, so a retired instance must
						// also release its reservations in this same world.
						if (canvas.CurrentWorld()) vehicle.Rollback();
						return;
					}
					const int z = Get_Z_Adjust();
					const bool split = dirty.Height > 16 && Unit_Art_Bridge_Fudge(*this);
					YR::Display::VoxelSurfaceContact contact;
					if (split) {
						// The seam is 16 rows above the original bottom, even
						// when the clip removes part or all of either band.
						contact.groundRows = placement.GroundRows(dirty, source);
						contact.groundZAdjust = z - 5;
					}
					const auto flags = Unit_Art_Flags(*this, partFlags);
					const auto area = dest + rect.Top_Left();
					const auto* blitter = converter->RLEBlitter_From_Flags(flags);
					const auto gradient = split ? ZGRAD_90DEG : YR::Display::HullGradient(*this);
					projected = YR::Display::Queue_Voxel_Area(*old_surface, area, area.Y + area.Height,
						source + cliprect.Top_Left(), input, blitter, z, gradient, brightness, tint, -1, contact);
					if (projected) UnitCompositeDirtyRect = dirty;
					if (projected && reflectHull && !shrouded) {
						// Clip independently: a mast below the waterline can reach
						// beyond the original sprite. Keep the hull's dirty bounds.
						YR::Display::UnitVoxelProjection image(Class->UseBuffer);
						if (vehicle.Reflect(image, cliprect)) {
							Rect from = image.Bounds();
							Rect to = placement.Destination(from);
							if (XSurface::Clip_Software_Copy(to, rect, old_surface->Get_Rect(), from, cliprect, cliprect)) {
								const auto mirror = image.View(input.indexTranslation.data());
								const auto target = to + rect.Top_Left();
								YR::Display::Queue_Voxel_Area(*old_surface, target, target.Y + target.Height,
									from + cliprect.Top_Left(), mirror, blitter, z, gradient, brightness, tint,
									-1, {}, true);
							}
						}
					}
				} else if (YR::Display::Is_Valid_Voxel_Projection(input)) {
					// Keep reserved keys and the unclipped sinking anchor. The body
					// contributes no pixels, but its shadow may still be visible.
					clippedBody.emplace(input);
					UnitCompositeDirtyRect = dirty;
					projected = true;
				}
			}
		}
		if (!projected && !composited) {
			draw_pending_parts();
			if (!Vehicle_Draw_Current(this)) return;
		}
	}
	// A deferred part has no CPU dirty rectangle until projection or
	// fallback has resolved every component. Use its full, unclipped bottom.
	if (IsSinking && SinkingYOffset <= 0 && UnitCompositeDirtyRect.Is_Valid()) {
		SinkingYOffset = placement.Waterline(UnitCompositeDirtyRect);
	}
	if (!projected && UnitCompositeDirtyRect.Is_Valid()) Unit_Blit_Voxel(old_surface, xdrawpoint, rect, brightness, tint);
#else
	Unit_Blit_Voxel(old_surface, xdrawpoint, rect, brightness, tint);
#endif

#if defined(YR_X64_DX11)
	Surface* composite = LogicalSurface;
	canvas.Restore();
	if (!Vehicle_Draw_Current(this)) return;
#else
	Rect dirty = UnitCompositeDirtyRect;
	Surface * composite = LogicalSurface;
	LogicalSurface = old_surface;
	TerrainPalette = false;
#endif

	if (!IsSinking
#if defined(YR_X64_DX11)
		&& !sunDrawn
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& !DiveDepth && !(GameExtensions::Sea::unified && GameExtensions::Sea::Submerged(*this))
#endif
	) {
#if defined(YR_X64_DX11)
		YR::ECS::ActorPassScope shadow(YR::ECS::ActorPass::Shadow);
#endif
		Point2D shadow_drawpoint = xdrawpoint;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A lifted hovercraft no longer uses its bobbing locomotor. Reuse
		// the projected offset for the hull, turret and barrel.
		const auto shadowOffset = Locomotion->Shadow_Point();
		if (!Vehicle_Draw_Current(this)) return;
		const bool plainShadow = IsAttackedByLocomotor || Class->BalloonHover ||
			Class->Speed == SPEED_TRACK || Class->Speed == SPEED_WHEEL;
		key = plainShadow ? shadowbits : (shadowbits << 5) | ((shadowOffset.Y - 16) & 0x1f);
		main_matrix = Locomotion->Shadow_Matrix(&key);
		if (!Vehicle_Draw_Current(this)) return;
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			shadow_drawpoint += shadowOffset;
#else
			shadow_drawpoint += Locomotion->Shadow_Point();
#endif
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool carried = IsInTransport;
		shadow_drawpoint.Y -= YR::ECS::UnitDrawOrigin::TransportOffset(carried);
		const int height = Get_Height_AGL();
		if (carried && !IsOnBridge && height >= BRIDGE_LEPTON_HEIGHT &&
			YR::ECS::UnitDrawLight::OverSpan({false}, height, Map[Get_Coord()])) {
			shadow_drawpoint.Y -= 60;
		}
#else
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
#endif

		Surface * shadow_surface;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IsAttackedByLocomotor && height > 0) {
			// The normal two-level In_Air threshold would still clip the
			// initial lift against the old ground silhouette.
			shadow_surface = nullptr;
			key = -1;
		} else
#endif
		if (In_Air()) {
			shadow_surface = NULL;
		} else {
			shadow_surface = composite;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (plainShadow) key = height <= 0 ? key | static_cast<int>(0x80000000u) : -1;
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
		if (stage || spawnAlt) {
			const auto& hull=stage ? *stage : drawclass->SpawnAltVoxel;
			const int layer=unsigned(drawclass->ShadowIndex)<hull.VoxLib->Get_Layer_Count() ? drawclass->ShadowIndex : 0;
			Draw_Voxel_Shadow(hull,layer,-1,&drawclass->ShadowVoxelIndex,xcliprect,shadow_drawpoint,
				Get_Isometric_View_Matrix()*main_matrix,true,shadow_surface,shadowOffset.X,shadowOffset.Y+(height>0));
		} else {
			Draw_Voxel_Shadow(drawclass->Voxel,drawclass->ShadowIndex,key,&drawclass->ShadowVoxelIndex,
				xcliprect,shadow_drawpoint,Get_Isometric_View_Matrix()*main_matrix,true,shadow_surface,
				shadowOffset.X,shadowOffset.Y+(height>0));
		}
#else
		if (Get_Height_AGL() > 0) {
			Draw_Voxel_Shadow(drawclass->Voxel, drawclass->ShadowIndex, key, &drawclass->ShadowVoxelIndex, xcliprect, shadow_drawpoint, Get_Isometric_View_Matrix() * main_matrix, true, shadow_surface, Locomotion->Shadow_Point().X, Locomotion->Shadow_Point().Y + 1);
		} else {
			Draw_Voxel_Shadow(drawclass->Voxel, drawclass->ShadowIndex, key, &drawclass->ShadowVoxelIndex, xcliprect, shadow_drawpoint, Get_Isometric_View_Matrix() * main_matrix, true, shadow_surface, Locomotion->Shadow_Point().X, Locomotion->Shadow_Point().Y);
		}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (shadowTurret && Vehicle_Draw_Current(this) && IsClearlyVisibleTo(PlayerPtr)) {
			auto drawShadow=[&](const VoxelDataStruct* v,int part,int f,const Matrix3D& transform) {
				if (!v || !v->VoxLib || !v->MotLib) return;
				GameExtensions::PartShadowScope scope(part,f);
				Draw_Voxel_Shadow(*v,0,-1,nullptr,xcliprect,shadow_drawpoint,
					Get_Isometric_View_Matrix()*transform,false,shadow_surface,
					shadowOffset.X,shadowOffset.Y+(height>0));
			};
			Matrix3D pivot=main_matrix;
			GameExtensions::Battle::Pivot(pivot,*this,drawclass->TurretOffset,PIXELS_PER_LEPTON,4);
			if (!Vehicle_Draw_Current(this)) return;
			Matrix3D barrel;
			YR::ECS::VehicleMount::Read(*this).Apply(pivot, barrel);
			drawShadow(shadowTurret,1,shadowTurretFrame,pivot);
			if (shadowBarrel && Vehicle_Draw_Current(this)) drawShadow(shadowBarrel,2,0,barrel);
		}
#endif
	}

#if !defined(YR_X64_DX11)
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
	auto* disguise = !IsClearlyVisibleTo(PlayerPtr) ? GetDisguise(true) : nullptr;
	if (disguise && disguise->Fetch_RTTI() == RTTI_UNITTYPE) art = static_cast<UnitTypeClass*>(disguise);
	const auto* shapefile = static_cast<const ShapeSet*>(disguise ? disguise->Get_Image_Data() :
		(art == Class ? Get_Image_Data() : art->Get_Image_Data()));
	if (!shapefile || shapefile->Get_Count() <= 0) return;
	const double aeSHPScale=GameExtensions::PhobosSHPScale(*this);
	if (!Vehicle_Draw_Current(this)) return;
	const bool aeSHPGeometry=aeSHPScale!=1.;
	// A terrain disguise is already the final SHP. Never composite the real turret over it.
	if (disguise && disguise->Fetch_RTTI() != RTTI_UNITTYPE) {
		Draw_Object(shapefile, 0, xdrawpoint, xcliprect, DIR_N, 256, 0, Get_Z_Gradient(), false, brightness, 0, NULL, 0, Point2D(0, 0), SHAPE_NORMAL);
		return;
	}
#else
	UnitTypeClass * art = Class;
	ShapeSet const * shapefile = (ShapeSet const *)Get_Image_Data();
#endif
	bool barrel_above_turret = true;
	int shapenum;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	shapenum = YR::VehicleShape::BodyFacing(PrimaryFacing.Current().As_Int(), art->Facings);
	// Only a real firing sequence skips the locomotor and height callbacks.
	const int delay = FiringSyncDelay;
	bool cycling = false;
	if (!YR::ECS::VehicleShapeFrame::Firing(*art, delay)) {
		const bool moving = Locomotion->Is_Moving() != 0;
		if (!Vehicle_Draw_Current(this)) return;
		cycling = moving || art->IdleRate != 0;
		if (!cycling && Class->AirRate > 0 && DeathCounter < 0) {
			cycling = Get_Height_AGL() > 0;
			if (!Vehicle_Draw_Current(this)) return;
		}
	}
	const auto bodyFrame = YR::ECS::VehicleShapeFrame::Read(*art, shapenum, delay,
		cycling, DeathCounter, TotalFramesWalked);
	shapenum = art == Class ? bodyFrame.Number() : bodyFrame.ForReplacement(shapefile->Get_Count());
#else
	if (art->Facings == FACING_COUNT && !IsDisguised()) {
		shapenum = Facing_Add(PrimaryFacing.Current().Round_To_8(), FACING_45);
	} else {
		shapenum = 0;
	}

	if (FiringSyncDelay >= 0) {
		shapenum = art->StartFiringFrame + art->FiringFrames * shapenum + FiringSyncDelay / 2;
	} else if (!Locomotion->Is_Moving() && art->IdleRate == 0) {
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
		shapenum = art->StartWalkFrame + shapenum * art->WalkFrames + TotalFramesWalked % art->WalkFrames;
	}
#endif
	if (art->IsTurretEquipped) {

		Point2D drawpoint = xdrawpoint;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		drawpoint.Y -= YR::ECS::UnitDrawOrigin::TransportOffset(IsInTransport);
		const unsigned facing=YR::ECS::UnitDrawFacing::ShapeFacing(SecondaryFacing.Current());
		const auto* turret=GameExtensions::Battle::TurretImage(*this,*art,int(facing));
		if (!Vehicle_Draw_Current(this)) return;
		const auto turretFrame = facing + unsigned(art->Facings) * unsigned(art->WalkFrames);
		if (!art->NoShadow && DrawShapeShadows && shapenum >= 0 && shapenum < shapefile->Get_Count() / 2 &&
			!(GameExtensions::Sea::unified && GameExtensions::Sea::Submerged(*this))) {
#if defined(YR_X64_DX11)
			YR::ECS::ActorPassScope shadow(YR::ECS::ActorPass::Shadow);
#endif
			if (Class->JumpJet) drawpoint.Y += TacticalMap->Z_Lepton_To_Pixel(Get_Height_AGL());
			GameExtensions::Battle::ShapePart part(2);
			GameExtensions::Battle::ScaleScope scale;
			const bool composite=TerrainPalette && aeSHPGeometry;
			if (!composite && (aeSHPGeometry || GameExtensions::Battle::Enabled(YR_B_SHP))) {
				const auto opt=GameExtensions::Battle::Picture(YR_B_SHP,this,shapenum+shapefile->Get_Count()/2,brightness,aeSHPScale);
				if (!Vehicle_Draw_Current(this)) return;
				scale.set(shapefile,opt.scale,aeSHPGeometry);
			}
#if defined(YR_X64_DX11)
			const bool flying=YR::Display::Jumpjet_Caster(*this);
			if (!(!aeSHPGeometry && !turret && YR::Display::sunLight.shadows && !IsInTransport && (flying || !HeightAGL) && Cloak==UNCLOAKED &&
				Visual_Character()==VISUAL_NORMAL && !Map[Center_Coord().As_Cell()].Is_Shrouded() &&
				!IsBeingWarpedOut() && !IsWarpingIn() && !IsDisguised() &&
				YR::Display::Draw_Mobile_Shadow(*LogicalSurface,xcliprect,xdrawpoint,Get_Z_Adjust()-2,
					shapefile,shapenum,false,turretFrame<unsigned(shapefile->Get_Count()/2) ? int(turretFrame) : -1,
					flying ? this : nullptr)))
#endif
			{
				const auto flags=ShapeFlags_Type(SHAPE_DARKEN | SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA | SHAPE_ZGRAD);
				Draw_Shape(*LogicalSurface,*NormalDrawer,shapefile,shapenum+shapefile->Get_Count()/2,drawpoint,xcliprect,flags,NULL,Get_Z_Adjust()-2);
				if (turret) {
					GameExtensions::Battle::ScaleScope turretScale;
					if (!composite && (aeSHPGeometry || GameExtensions::Battle::Enabled(YR_B_SHP))) {
						const auto opt=GameExtensions::Battle::Picture(YR_B_SHP,this,int(facing)+32,brightness,aeSHPScale);
						if (!Vehicle_Draw_Current(this)) return;
						turretScale.set(turret,opt.scale,aeSHPGeometry);
					}
					Draw_Shape(*LogicalSurface,*NormalDrawer,turret,int(facing)+32,drawpoint,xcliprect,flags,NULL,Get_Z_Adjust()-2);
				}
			}
		}
#else
		if (IsInTransport) {
			drawpoint.Y -= 14;
		}
		Draw_Shape(*LogicalSurface, *NormalDrawer, shapefile, shapenum + shapefile->Get_Count() / 2, drawpoint, xcliprect, ShapeFlags_Type(SHAPE_DARKEN | SHAPE_CENTER | SHAPE_WIN_REL | SHAPE_ALPHA | SHAPE_ZGRAD), NULL, Get_Z_Adjust() - 2);
#endif

#if defined(YR_X64_DX11)
		VehicleCanvas canvas(*this);
		auto* old_surface = canvas.previous;
#else
		Surface * old_surface = LogicalSurface;
		LogicalSurface = EightBitSurface;
		TerrainPalette = true;
		UnitCompositeDirtyRect = RECT_NONE;
#endif
		Point2D pt = Point2D(128,128);
		Matrix3D nmtx;
		Rect srect = LogicalSurface->Get_Rect();

		voxl = &art->AuxVoxel2;
		if (voxl->VoxLib != NULL && voxl->MotLib != NULL) {
			int key = -1;
			Matrix3D mtx = Locomotion->Draw_Matrix(&key);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!Vehicle_Draw_Current(this)) return;
			GameExtensions::Battle::Pivot(mtx,*this,art->TurretOffset,.125f,5);
			if (!Vehicle_Draw_Current(this)) return;
			mtx.Rotate_Z(YR::ECS::UnitDrawFacing::Read(*this).RelativeYaw());
#else
			mtx.Translate_X(art->TurretOffset / 8);
			mtx.Rotate_Z(SecondaryFacing.Current().As_Radian32() - PrimaryFacing.Current().As_Radian32());
#endif

			nmtx = mtx;

			Vector3 trans = mtx.Get_Translation();
			nmtx.Translate(-trans);
			if (TurretRecoil.State) mtx.Translate_X(-TurretRecoil.TravelSoFar);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A borrowed turret does not grant its weapons to the vehicle.
			const auto* weapon = Get_Class_Weapon_Data();
			if (!Vehicle_Draw_Current(this)) return;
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A payload weapon provider may have run since the pivot sample.
			barrel_above_turret = YR::ECS::UnitDrawFacing::BarrelAbove(SecondaryFacing.Current());
#else
			barrel_above_turret = SecondaryFacing.Current().As_Dir4() > 0 && SecondaryFacing.Current().As_Dir4() < 3;
#endif
		}

		// Draw the main shape.
		Draw_Object(shapefile, shapenum, pt, srect, DIR_N, 256, 0, ZGRAD_GROUND, 0, brightness, 0, NULL, 0, Point2D(0, 0), ShapeFlags_Type(SHAPE_ALPHA|SHAPE_ZGRAD));
#if defined(YR_X64_DX11)
		if (!Vehicle_Draw_Current(this)) return;
#endif

		voxl = &art->AuxVoxel2;
		if (voxl->VoxLib != NULL && voxl->MotLib != NULL && !barrel_above_turret) {
			Draw_A_VXL(art->AuxVoxel2, 0, -1, 0, srect, pt, Get_Isometric_View_Matrix() * nmtx, brightness, ShapeFlags_Type(SHAPE_ZGRAD|SHAPE_ALPHA), 0);
#if defined(YR_X64_DX11)
			if (!Vehicle_Draw_Current(this)) return;
#endif
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* turretArt=turret ? turret : shapefile;
		const auto drawnTurretFrame=turret ? facing : turretFrame;
		if (drawnTurretFrame < unsigned(turretArt->Get_Count())) {
			Point2D turretPoint = pt;
			if ((!voxl->VoxLib || !voxl->MotLib) && Class && TacticalMap && GameExtensions::Battle::Enabled(YR_B_PIVOT)) {
				// Use the actor's local axes. Voxel scale and the viewer's art do not enter SHP placement.
				auto e = GameExtensions::Battle::Native(YR_B_PIVOT,0,House,this);
				if (e.actor.registration && e.actor.generation) {
					e.instance = Fetch_ID();
					e.kind = 3;
					e.type_index = Class->Fetch_Heap_ID();
					e.position = {Class->TurretOffset,0,0};
					const auto r = GameExtensions::Battle::Decide(e);
					if (!Vehicle_Draw_Current(this)) return;
					const float x = r.value == 1 ? float(r.vx) : 0.f;
					const float y = r.value == 1 ? float(r.vy) : 0.f;
					const float z = r.value == 1 ? float(r.vz) : 0.f;
					if ((x || y || z) && x >= -32768.f && x <= 32767.f) {
						Matrix3D local;
						local.Make_Identity();
						local.Rotate_Z(PrimaryFacing.Current().As_Radian32());
						local.Translate(x,y,z);
						const auto v = local.Get_Translation();
						const auto delta = TacticalMap->Coord_To_Pixel_Absolute(Coord(int(v.X),int(-v.Y),int(v.Z)));
						if (delta.X >= -4096 && delta.X <= 4096 && delta.Y >= -4096 && delta.Y <= 4096)
							turretPoint += delta;
					}
				}
			}
			GameExtensions::Battle::ShapePart part(1);
#else
		Dir32 d = SecondaryFacing.Current().As_Dir32();
		const auto drawnTurretFrame = ((d + 4) % 32U) + 8 * art->WalkFrames;
		const auto* turretArt=shapefile;
		auto& turretPoint = pt;
#endif
			Draw_Object(turretArt, drawnTurretFrame, turretPoint, srect, DIR_N, 256, 0, ZGRAD_GROUND, false, brightness, 0, NULL, 0, Point2D(0, 0), ShapeFlags_Type(SHAPE_NOTRANS|SHAPE_ALPHA|SHAPE_ZGRAD));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!Vehicle_Draw_Current(this)) return;
		}
#endif

		voxl = &art->AuxVoxel2;
		if (voxl->VoxLib != NULL && voxl->MotLib != NULL && barrel_above_turret) {
			Draw_A_VXL(art->AuxVoxel2, 0, -1, 0, srect, pt, Get_Isometric_View_Matrix() * nmtx, brightness, ShapeFlags_Type(SHAPE_NOTRANS|SHAPE_ZGRAD|SHAPE_ALPHA), 0);
#if defined(YR_X64_DX11)
			if (!Vehicle_Draw_Current(this)) return;
#endif
		}

		int apparent_brightness = Apparent_Brightness(brightness);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Apply RGB once, when the indexed body and turret are combined.
		WORD compositeTint=WORD(tint);
		if (IsIronCurtained() || Targeting_Airstrike()) apparent_brightness=GetEffectTintIntensity(apparent_brightness);
		if (IsIronCurtained()) compositeTint |= YR::View::ProtectionTint(*this);
		if (Targeting_Airstrike()) compositeTint |= YR::View::AirstrikeTint(*this);
		if (TechnoClass::Berzerk) compositeTint |= YR::View::ColorAddTint(Rule->BerserkColor);
		if (GameExtensions::Battle::Enabled(YR_B_TINT)) {
			compositeTint=GameExtensions::Battle::Tint(*this,compositeTint);
			if (!Vehicle_Draw_Current(this)) return;
		}
		if (GameExtensions::Battle::Enabled(YR_B_COLORIZE)) {
			GameExtensions::Battle::Colorize(*this,YR_B_COLOR_TURRET,Map[Center_Coord().As_Cell()].Is_Shrouded(),
				apparent_brightness,compositeTint);
			if (!Vehicle_Draw_Current(this)) return;
		}
		Unit_Blit_Voxel(old_surface,xdrawpoint,xcliprect,apparent_brightness,compositeTint);
#else
		Unit_Blit_Voxel(old_surface, xdrawpoint, xcliprect, apparent_brightness, tint);
#endif
#if !defined(YR_X64_DX11)
		LogicalSurface->Fill_Rect(UnitCompositeDirtyRect, 0);
		LogicalSurface = old_surface;
		TerrainPalette = false;
#endif

	} else {
		if (Class->TooBigToFitUnderBridge && Is_Z_Fudge_Bridge() && Get_Z_Fudge_Column() == 0) {
			Draw_Object(shapefile, shapenum, xdrawpoint, xcliprect, DIR_N, 256, -16, ZGRAD_GROUND, false, brightness, 0, NULL, 0, Point2D(0, 0), SHAPE_NORMAL);
			return;
		}
		Draw_Object(shapefile, shapenum, xdrawpoint, xcliprect, DIR_N, 256, 0, Get_Z_Gradient(), false, brightness, 0, NULL, 0, Point2D(0, 0), SHAPE_NORMAL);
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b3_air.inc"
namespace GameExtensions::Battle::AirArt {
int AircraftLevel(int nativeLevel)
{
	if (PsyDom::Active()) return Scen->DominatorLighting.LevelLight;
	if (NukeFlash::IsFadingIn()) return Scen->NukeLighting.LevelLight;
	return nativeLevel;
}
int JumpjetLight(const FootClass& unit,int nativeBrightness,int height,int extra,bool deploying)
{
	if (height<0 || !Enabled(YR_B_AIR_DRAW)) return nativeBrightness;
	auto& cell=Map[unit.Get_Cell()];
	// Match Mix's BridgeHead / BridgeDir and north/west adjacency. Flight
	// above the deck is scaled separately from the four fixed deck levels.
	const bool bridge=(cell.IsUnderBridge || cell.IsBridgeEastWest || cell.Adjacent_Cell(FACING_N).IsUnderBridge) &&
		(!cell.IsUnderBridge || cell.Adjacent_Cell(FACING_W).IsUnderBridge);
	// Avoid querying the COM locomotor for ordinary ground units. The
	// actual locomotor, not the INI type, controls airborne and deploy art.
	if (!deploying && !height && !bridge && !cell.IsOvershadowed) return nativeBrightness;
	if (!JumpjetLocomotionClass::From(unit.Locomotion) || !unit.IsClearlyVisibleTo(PlayerPtr)) return nativeBrightness;
	const int level=IonStormClass::Is_Ion_Storm_Active() ? Scen->IonLighting.LevelLight :
		AircraftLevel(Scen->NormalLighting.LevelLight);
	const int result=Query(unit,nullptr,YR_B_AIR_DRAW,2,deploying ? -1 : nativeBrightness,
		0,4096,LEVEL_LEPTON_H,bridge ? 4 : 0,level,cell.Brightness+extra,height);
	// The deploying animation applies flashing and status brightness once,
	// whether or not the provider supplies a replacement altitude light.
	return result<0 ? nativeBrightness : result;
}
}
#endif

static int UnitDrawLevelLight()
{
	if (IonStormClass::Is_Ion_Storm_Active()) return Scen->IonLighting.LevelLight;
	if (PsyDom::Active()) return Scen->DominatorLighting.LevelLight;
	if (NukeFlash::IsFadingIn()) return Scen->NukeLighting.LevelLight;
	return Scen->NormalLighting.LevelLight;
}

// FUNCTION: GAMEMD 0x0073CEC0
void UnitClass::Draw_It(Point2D const & point, Rect const & cliprect) const
{
#if defined(YR_X64_DX11)
	YR::Display::RenderBodyScope body(*this);
	if (!YR::Display::ActorCurrent(this)) return;
#endif
	static ShapeSet const * harvesting_shape = (ShapeSet const *)FileSystem::LoadFile("OREGATH.SHP", false);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto origin = YR::ECS::UnitDrawOrigin::Read(point, IonBlastYDrawOffset, IsInTransport);
	const auto& raw_point = origin.raw;
	const auto& adjusted_point = origin.body;
#else
	Point2D adjusted_point = point;
	adjusted_point.Y -= IonBlastYDrawOffset;
	Point2D raw_point = adjusted_point;
	constexpr int carryallOffsetY = 14;
	if (IsInTransport) {
		adjusted_point.Y += carryallOffsetY;
	}
#endif

	Cell cell = PositionCell;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* deployArt=GameExtensions::RuleViews::Type(Class);
	const bool showDeploying=(!Deploying && !Undeploying) ||
		(deployArt && deployArt->deploy_keep_visible) || (Deploying && !DeployAnim);
	if (Visual_Character(false, NULL) != VISUAL_HIDDEN && showDeploying) {
#else
	if (Visual_Character(false, NULL) != VISUAL_HIDDEN && !Deploying && !Undeploying) {
#endif

#if defined(YR_X64_DX11)
		// The carryall renders an off-map passenger only as attached art.
		// It must not compete with the carrier for the player's click.
		if (!IsInTransport || !IsInLimbo)
#endif
			TacticalMap->Add_To_Selectables((ObjectClass *)this, adjusted_point);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int height = Get_Height_AGL();
		const auto position = YR::ECS::SpatialPosition::Read(*this);
		auto* cptr = &Map[position.point];
		const auto light = YR::ECS::UnitDrawLight::Read(position.layer, height, *cptr,
			Map[cell], UnitDrawLevelLight, [this] { return In_Air(); });
		const int extra = Rule->ExtraUnitLight;
		const int brightness = GameExtensions::Battle::AirArt::JumpjetLight(*this, light.Brightness(extra), height, extra);
		if (!Vehicle_Draw_Current(this)) return;
#else
		int height = Get_Height_AGL();
		CellClass * cptr = &Map[Get_Coord()];

		int brightness;
		if (((!IsOnBridge && height >= BRIDGE_LEPTON_HEIGHT) || (IsOnBridge && height >= 0)) &&
			(cptr->IsUnderBridge &&
				(cptr->IsBridgeEastWest && cptr->Adjacent_Cell(FACING_N).IsUnderBridge ||
				!cptr->IsBridgeEastWest && cptr->Adjacent_Cell(FACING_W).IsUnderBridge))) {
			brightness = Map[cell].Brightness + 4 * UnitDrawLevelLight();
		} else {
			int offset = 0;
			if (Map[cell].IsOvershadowed) {
				if (!In_Air()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const auto& shadow = Map[cell];
					const bool bridge = shadow.IsUnderBridge || shadow.BridgeDeckCell;
					if (!bridge || !IsOnBridge)
						offset = YR::Display::Ground_Shadow_Offset(shadow.Brightness, bridge);
#else
					offset = -500;
#endif
				}
			}
			brightness = Map[cell].Brightness + offset;
		}
		brightness += Rule->ExtraUnitLight;
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((Class->Harvester || Class->Weeder) && IsHarvesting && !Locomotion->Is_Moving_Now()) {
#else
		if (Class->Harvester && IsHarvesting && !Locomotion->Is_Moving_Now()) {
#endif
			Point2D pixel;
			FacingType face = (FacingType)PrimaryFacing.Current().As_Dir8();
			Coord_Pixel(Move_Coord(Render_Coord(), face, 30), pixel);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const int row = 7 - face;
#else
			FacingType face2 = (FacingType)PrimaryFacing.Current().As_Dir8();
			int row = 7 - face2;
#endif
			if (TemporalTargetingMe == NULL) {
				if (!IsBeingWarpedOut()) {
					if (!IsWarpingIn()) {
						#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						const auto* shape=harvesting_shape;
						auto* drawer=AnimDrawer;
						int frame=row*15+int((uint32_t(Frame)+uint32_t(TotalFramesWalked))%15u);
						if (GameExtensions::Battle::Enabled(YR_B_AIR_DRAW) && IsClearlyVisibleTo(PlayerPtr)) {
							const int ore=int(cptr->Tiberium_Type_Here());
							const int id=GameExtensions::Battle::AirArt::Draw(*this,3,-2,ore,frame,row);
							if (!Vehicle_Draw_Current(this)) return;
							if (id==-1) shape=nullptr;
							if (unsigned(id)<unsigned(AnimTypes.Count()) && AnimTypes[id]) {
								const auto* art=static_cast<const ShapeSet*>(AnimTypes[id]->Get_Image_Data());
								if (art && art->Get_Count()>0) {
									shape=art;
									drawer=GameExtensions::Battle::AirArt::GatherPalette(*AnimTypes[id],drawer);
									if (!Vehicle_Draw_Current(this)) return;
									frame=GameExtensions::Battle::AirArt::Draw(*this,4,frame%art->Get_Count(),ore,frame,row,art->Get_Count());
									if (!Vehicle_Draw_Current(this)) return;
								}
							}
						}
						if (drawer && shape && unsigned(frame)<unsigned(shape->Get_Count()))
							Draw_Shape(*LogicalSurface,*drawer,shape,frame,pixel,cliprect,ShapeFlags_Type(0x2a00),NULL,Get_Z_Adjust()-2,ZGRAD_GROUND,brightness);
#else
						Draw_Shape(*LogicalSurface, *AnimDrawer, harvesting_shape, row * 15 + (Frame + TotalFramesWalked) % 15, pixel, cliprect, ShapeFlags_Type(0x2a00), NULL, Get_Z_Adjust() - 2, ZGRAD_GROUND, brightness);
#endif
					}
				}
			}
		}

		UnitTypeClass * oldclass = Class;
#if defined(YR_X64_DX11)
		UnloadingArt artOverride(*const_cast<UnitClass*>(this));
#else
		if (Class->Harvester && IsDumping) {
			if (Class->UnloadingClass != NULL) {
				((UnitClass *)this)->Class = Class->UnloadingClass;
			}
		}
#endif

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
			if (CurrentTube==TUBE_NONE && !Deployed && oldclass==Class &&
				GameExtensions::Battle::Enabled(YR_B_UNIT_ART) &&
				IsClearlyVisibleTo(PlayerPtr) && Visual_Character()==VISUAL_NORMAL) {
				if (auto* art=GameExtensions::Battle::UnitArt(*this,cptr->Land_Type()==LAND_WATER))
					water=static_cast<UnitTypeClass*>(art);
				if (!Vehicle_Draw_Current(this)) return;
			}
			if (water) drawclass = water;
			else if (Deployed && Class->UnloadingClass && !(Observations && GameExtensions::ChargeModel(*this))) drawclass = Class->UnloadingClass;
		}

		if (LiftedUnit>=0 && !disguise && CurrentTube==TUBE_NONE) {
			auto* record=TargetTracker.Find_Index(LiftedUnit);
			auto* cargo=record && record->Data &&
				(record->Data->Fetch_RTTI()==RTTI_UNIT || record->Data->Fetch_RTTI()==RTTI_AIRCRAFT) ?
				static_cast<FootClass*>(record->Data) : nullptr;
			if (cargo && cargo->Transporter==this && cargo->Fetch_ID()==LiftedUnit && cargo->Techno_Type_Class() &&
				cargo->Locomotion && GameExtensions::LiftRulesActive()) {
				const auto pos=GameExtensions::Units::SlingPosition(*this);
#if defined(YR_X64_DX11)
				if (!Vehicle_Draw_Current(this)) return;
				YR::ECS::ActorPassScope payload(YR::ECS::ActorPass::Payload);
				std::optional<YR::Display::RenderActorScope> load;
				if (YR::Display::RenderActorScope::Bound(this)) {
					load.emplace(*cargo, YR::ECS::ActorPass::Payload, nullptr);
					if (!YR::Display::ActorCurrent(cargo)) return;
				}
#endif
				Point2D a,b;
#if defined(YR_X64_DX11)
				YR::Display::ProjectObject(*this, PositionCoord, a);
#else
				TacticalMap->Coord_To_Pixel(PositionCoord, a);
#endif
				TacticalMap->Coord_To_Pixel(pos, b);
				auto hook = origin.Hook(a, b);
				if (cargo->Fetch_RTTI()==RTTI_AIRCRAFT) {
					// A suspended aircraft draws itself at the hook, like the
					// native carryall draws its cargo.
					static_cast<AircraftClass*>(cargo)->Draw_It(hook, cliprect);
				}
				// Render only the payload art. Draw_It would also register a
				// second selectable object and issue independent HUD updates.
				else {
					auto* ucargo=static_cast<UnitClass*>(cargo);
					// The art-only call skips Draw_It's native sling offset.
					hook.Y += YR::ECS::UnitDrawOrigin::TransportOffset(ucargo->IsInTransport);
					if (ucargo->Class->IsVoxel) {
#ifdef YR_UNIT_GLB
						if (auto* mesh=YR::Glb::Find(ucargo->Class))
							YR::Glb::Draw(*ucargo,*ucargo->Class,*mesh,hook,cliprect,brightness);
						else
#endif
						if (ucargo->Class->Voxel.VoxLib) ucargo->Unit_Draw_Voxel(hook,cliprect,brightness,0,ucargo->Class);
					} else ucargo->Unit_Draw_Shape(hook,cliprect,brightness,0,ucargo->Class);
				}
			}
			if (!Vehicle_Draw_Current(this)) return;
		}
		if (CurrentTube == TUBE_NONE) {
			auto* unit = const_cast<UnitClass*>(this);
			if (drawclass->Fetch_RTTI() == RTTI_UNITTYPE && drawclass->IsVoxel) {
#ifdef YR_UNIT_GLB
				if (auto* mesh=YR::Glb::Find(static_cast<UnitTypeClass*>(drawclass)))
					YR::Glb::Draw(*unit,*static_cast<UnitTypeClass*>(drawclass),*mesh,adjusted_point,cliprect,brightness);
				else
#endif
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

#if defined(YR_X64_DX11)
		artOverride.Restore();
		if (!Vehicle_Draw_Current(this)) return;
#else
		((UnitClass *)this)->Class = oldclass;
#endif

		if (Flagged != HOUSE_NONE) {
			Draw_Shape(*LogicalSurface, *ColorSchemes[Houses[Flagged]->Scheme]->Converter, (ShapeSet const *)FileSystem::LoadFile("FLAGFLY.SHP", false), Frame % 14, raw_point, cliprect, ShapeFlags_Type(0xa00), NULL, 0, ZGRAD_GROUND, brightness);
		}

		BASECLASS::Draw_It(raw_point, cliprect);
#if defined(YR_X64_DX11)
		if (!Vehicle_Draw_Current(this)) return;
#endif

		if (TargetingLaserTimer != 0) {
			Draw_Target_Laser();
		}
	}
}

static int HarvesterRate(const UnitClass& unit)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Modules::Interested(YR_PARAM_HARVEST_RATE))
		return GameExtensions::Modules::Parameter(unit,YR_PARAM_HARVEST_RATE,Rule->HarvesterLoadRate,0,INT_MAX/3);
#endif
	return Rule->HarvesterLoadRate;
}
static double DumpThreshold(const UnitClass& unit)
{
	double ticks=Rule->HarvesterDumpRate*TICKS_PER_MINUTE;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Modules::rateMask&YR_RATE_DUMP) {
		double end=ticks;
		GameExtensions::Modules::Rates(unit,YR_RATE_DUMP,ticks,end);
	}
#endif
	return ticks;
}

// FUNCTION: GAMEMD 0x0073D450
bool UnitClass::Harvesting(void)
{
	CellClass * ptr = &Map[Get_Coord()];

	if (NavCom != NULL) {
		return(true);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int collect=0;
	if (Class->Capacity>0 && Tiberium_Load()<1) {
		const auto land=ptr->Land_Type();
		const bool veins=land==LAND_WEEDS && ptr->OverlayData>=OVERLAYDATA_FIRST_SOLID_VEIN;
		const bool ore=land==LAND_TIBERIUM;
		const bool weed=Class->Weeder,miner=Class->Harvester;
		if (GameExtensions::Battle::Weeds::Collect(weed,miner,veins,ore)) collect=weed ? 2 : 1;
		if ((weed || miner) && (ore || veins) && GameExtensions::Battle::Enabled(YR_B_ECONOMY)) {
			auto event=GameExtensions::Battle::Native(YR_B_ECONOMY,-1,House,this);
			event.kind=YR_B_ECON_COLLECT;
			event.type_index=Class->Fetch_Heap_ID();
			event.instance=(miner ? 1 : 0)|(weed ? 2 : 0)|(ore ? 4 : 0)|(veins ? 8 : 0);
			const int selected=GameExtensions::Battle::Reduce(event,0,2);
			// A read-only decision can veto, never grant an unsupported resource.
			if (!selected) collect=0;
			else if (selected==1 && miner && ore) collect=1;
			else if (selected==2 && weed && veins) collect=2;
		}
	}
	if (collect) {
		if (collect==2) {
#else
	if (Class->Harvester && Tiberium_Load() < 1 && ptr->Land_Type() == LAND_TIBERIUM) {
		if (Class->Weeder) {
#endif
			ptr->Reduce_Weed();
			Storage.Increase_Amount(1, 0);
			Animation.Set_Stage(0);
			Animation.Set_Rate(HarvesterRate(*this) * 3);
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
			Animation.Set_Rate(HarvesterRate(*this));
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
static bool Deploy_Harvester(const UnitClass& u)
{
	// A refinery docking order must continue to unload, even before the
	// first animation tick. Only an actual alternative deploy action competes.
	if (!(u.Class->Harvester || u.Class->Weeder) ||
		!(u.Class->DeploysInto || u.Class->DeployFire || u.Class->IsSimpleDeployer) ||
		(u.RadioLinkCount() && u.RadioLinks[0] && u.RadioLinks[0]->Fetch_RTTI()==RTTI_BUILDING)) return false;
	const auto* v = GameExtensions::RuleViews::Type(u.Class);
	return GameExtensions::RuleViews::CanDeployHarvester(u.Class, u.IsDumping,
		v && v->deploy_without_ore && u.Storage.Get_Total_Value() != 0);
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
const WeaponTypeClass* UnitClass::Deploy_Fire_Weapon(int& slot) const
{
	slot = Class->DeployFireWeapon;
	if (slot == -1) {
		auto* dest=&Map[Get_Cell()];
		slot = (Can_Fire(dest,0,true)==FIRE_OK || (GameExtensions::Sea::Unified(*this) &&
			GameExtensions::Sea::PrepareShot(*const_cast<UnitClass*>(this),dest,0))) ? 0 : 1;
	}
	if (unsigned(slot)>=TechnoTypeClass::MAX_WEAPONS) return nullptr;
	const auto* data = Is_Valid_Weapon_Index(slot) ? Get_Class_Weapon_Data(slot) : nullptr;
	if ((!data || !data->Weapon) && slot > 0) {
		slot = 0;
		data = Get_Class_Weapon_Data(0);
	}
	return data ? data->Weapon : nullptr;
}

bool UnitClass::Deploy_Fire_Cooling_Down() const
{
	if (DeployFireTimer.Value()<=0 || !Class || !Class->DeployFire || Class->IsSimpleDeployer) return false;
	int slot;
	const auto* weapon=Deploy_Fire_Weapon(slot);
	return weapon && weapon->FireOnce;
}
#endif

// FUNCTION: GAMEMD 0x0073D630
int UnitClass::Do_MISSION_UNLOAD(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Tunnel reports Is_Moving for every non-idle phase, including the dig timers.
	// Check the active locomotor: a subterranean type may be driving on the surface.
	if (Locomotion && Locomotion->Is_Moving()) {
		IPersistPtr motion(Locomotion);
		CLSID id;
		if (motion && SUCCEEDED(motion->GetClassID(&id)) && id == CLSID_TunnelLocomotion) return 1;
	}
	if (BunkerLinkedItem) {
		auto* bunker = As_Building(BunkerLinkedItem);
		if (bunker && bunker->BunkerLinkedItem == this) bunker->EmptyBunker();
		else BunkerLinkedItem = nullptr;
		if (BunkerLinkedItem || MissionQueue != MISSION_MOVE) QueueMission(MISSION_GUARD,false);
		return 1;
	}
	// A linked miner must finish the dock transaction before any manual
	// passenger or deploy action can take over the shared unload mission.
	if ((Class->Harvester || Class->Weeder) && (IsDumping || HasAnyLink())) return Unload_Ore();
	if (!Deploying && !Undeploying && !IsDeploying && !GameExtensions::RuleViews::DeploymentAllowed(*this,false)) {
		QueueMission(MISSION_GUARD,false);
		return 1;
	}
	if (LiftedUnit>=0) {
		auto* tile=Get_Cell_Ptr();
		if (!tile || !Locomotion || Locomotion->Is_Moving_Now() || !At_Sling_Height(*this,*tile,tile->IsUnderBridge)) return 1;
		const bool dropped=Drop_Lift();
		if (!dropped && LiftedUnit>=0 && VerifiedLanding) return 5;
		VerifiedLanding=false;
		QueueMission(MISSION_GUARD,false);
		return 1;
	}
	if (In_Air() && Cargo.How_Many()>0 && Class->BalloonHover) {
		const auto* cfg=GameExtensions::Units::LiftTraits(Class->Name());
		if (cfg && (cfg->flags&YR_LIFT_ENABLE) && !(cfg->flags&YR_LIFT_PARADROP) && HeightAGL>16) return 1;
		if (cfg && (cfg->flags&YR_LIFT_PARADROP)) {
			auto* rider=Cargo.Attached_Object();
			if (!rider) return 15;
			const bool oldBridge=rider->IsOnBridge, oldFalling=rider->IsFalling;
			Coord drop;
			const auto* tile=Cabin_Drop_Point(*this,*rider,drop);
			if (!tile) return 15;
			rider=RemoveFirstPassenger();
			const YR::Common::Engine::UnloadScope unloading(rider);
			if (!rider->Paradrop(drop)) {
				rider->IsOnBridge=oldBridge;
				rider->IsFalling=oldFalling;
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
		if (cfg && (cfg->flags&YR_DIVE_DEPLOY) &&
			(!GameExtensions::Sea::Unified(*this) || Class->IsSimpleDeployer || !Class->DeployFire)) return 1;
	}
#endif
	Cell cell;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Deploy_Uses_Passengers(*this, true)) {
#else
	if (BunkerLinkedItem != NULL) {
		if (Get_Cell_Ptr()->Cell_Building() != NULL) Get_Cell_Ptr()->Cell_Building()->EmptyBunker();
	} else if (Class->Max_Passengers() > 0) {
#endif
		enum { INITIAL, MANEUVERING, OPENING_DOOR, UNLOADING, CLOSING_DOOR };
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto* last=Cargo.Attached_Object();
		const bool instant=last && !In_Air() && GameExtensions::Counters::Slots::FastTransfer(*this,*last,true);
		if (Status==INITIAL && instant) {
			if (Locomotion && Locomotion->Is_Moving()) return 10;
			NonPassengerCount=Class->Gunner && Cargo.How_Many()>1 ? 1 : 0;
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto* first=Cargo.Attached_Object();
			const auto* riderType=first ? first->Techno_Type_Class() : nullptr;
			const bool waterRider=riderType && (riderType->Speed==SPEED_FLOAT ||
				riderType->MZone==MZONE_AMPHIBIOUS || riderType->MZone==MZONE_AMPHIBIOUS_CRUSHER ||
				riderType->MZone==MZONE_AMPHIBIOUS_DESTROYER);
			if (NavCom==NULL && !IsOnBridge && current_cell.Land_Type()==LAND_WATER &&
				!(waterRider && GameExtensions::RuleViews::AmphibiousEnter(Class))) {
#else
			if (NavCom == NULL && current_cell.Land_Type() == LAND_WATER) {
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// One visit per rider present on entry. Stop at a blocked exit,
				// a queued seat or a callback which replenished the hold.
				bool unloaded=false;
				int remaining=Cargo.How_Many();
				do {
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						const bool amphibiousUnload=GameExtensions::RuleViews::AmphibiousEnter(Class);
						const bool originalBridge=passenger->IsOnBridge;
						const auto legal=[&](Cell target) {
							const auto* tile=YR::Common::Space::Lookup(Map,target);
							if (!tile) return false;
							if (amphibiousUnload) passenger->IsOnBridge=IsOnBridge && tile->IsUnderBridge;
							const int height=amphibiousUnload ? tile->Height+
								(passenger->IsOnBridge ? BRIDGE_CELL_HEIGHT : 0) : Get_Cell_Height();
							const bool allowed=passenger->Can_Enter_Cell(tile,facing,height,NULL,true)==MOVE_OK;
							passenger->IsOnBridge=originalBridge;
							return allowed;
						};
						bool far_allowed=legal(far_cell),near_allowed=legal(near_cell);
#else
						bool far_allowed = passenger->Can_Enter_Cell(&Map[far_cell], facing, Get_Cell_Height(), NULL, true) == MOVE_OK;
						bool near_allowed = passenger->Can_Enter_Cell(&Map[near_cell], facing, Get_Cell_Height(), NULL, true) == MOVE_OK;
#endif
						if (!near_allowed || (!far_allowed && prefer_far)) {
							if (prefer_far && attempt + 1 == FACING_COUNT) {
								attempt = 0;
								prefer_far = false;
							}
							continue;
						}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (Map[near_cell].IsUnderBridge && !amphibiousUnload) continue;
#else
						if (Map[near_cell].IsUnderBridge) continue;
#endif
						++ScenarioInit;
						Coord position = Coord(near_cell);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (amphibiousUnload) {
							passenger->IsOnBridge=IsOnBridge && Map[near_cell].IsUnderBridge;
							position=Map[near_cell].Center_Coord();
							if (passenger->IsOnBridge) position.Z+=BRIDGE_LEPTON_HEIGHT;
						} else
#endif
						if (passenger->Fetch_RTTI() == RTTI_INFANTRY) {
							position = Map.Closest_Free_Spot(position, false);
						} else {
							near_cell = Map.Nearby_Location(near_cell, passenger->Techno_Type_Class()->Speed, -1, MZONE_NORMAL, false, Point2D(1, 1), false, false, false, true, Cell(0, 0), false, false);
							position = Coord(Map[near_cell].Center_Coord().As_Cell());
						}
						placed = passenger->Unlimbo(position, DirType(facing).As_Dir256());
						--ScenarioInit;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!placed) passenger->IsOnBridge=originalBridge;
						else passenger->LastAdjacencyCell=near_cell;
#endif
						if (placed) {
							if (Class->OpenTopped) ExitedOpenTopped(passenger);
							if (Class->OpenTopped && House != passenger->House) passenger->Assign_Target(NULL);
							passenger->Transporter = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							passenger->IsInTransport=false;
							// Custom Unlimbo implementations may bypass TechnoClass::Unlimbo.
							// Restore the owner only after a successful exit.
							if (passenger->PassengerOriginalHouse) passenger->Restore_Passenger_Owner();
#endif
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
					} else if (!instant && Techno_Type_Class()->LeaveTransportSound != -1) {
						VocClass::PlayIndexAtPos(Techno_Type_Class()->LeaveTransportSound, PositionCoord, 0);
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!placed) break;
					unloaded=true;
#endif
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!instant || !passenger || Cargo.How_Many()!=--remaining ||
					remaining<=NonPassengerCount) break;
				auto* next=Cargo.Attached_Object();
				if (!next || !GameExtensions::Counters::Slots::FastTransfer(*this,*next,true)) break;
				} while (true);
				if (instant && unloaded && Class->LeaveTransportSound!=-1)
					VocClass::PlayIndexAtPos(Class->LeaveTransportSound,PositionCoord,0);
				if (instant) { Status=Cargo.How_Many()<=NonPassengerCount ? CLOSING_DOOR : UNLOADING; return 15; }
#endif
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
	} else if (Class->DeployFire && !Class->IsSimpleDeployer
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& (!(Class->Harvester || Class->Weeder) ||
			!GameExtensions::RuleViews::CanDeployHarvester(Class,false,false) || Deploy_Harvester(*this))
#endif
	) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A pending stop or move takes precedence over another deploy shot.
		if (MissionQueue != MISSION_NONE && MissionQueue != MISSION_UNLOAD) return 1;
		int slot;
		const auto* weapon=Deploy_Fire_Weapon(slot);
		if (!weapon || (weapon->FireOnce && DeployFireTimer.Value()>0)) {
			QueueMission(MISSION_GUARD, true);
			return 1;
		}
		auto* cell = &Map[Get_Cell()];
		Assign_Target(cell);
		if (Can_Fire(cell, slot, true) == FIRE_OK) {
			const bool once = weapon->FireOnce;
			const int rof = weapon->ROF;
			const int unload = once ? Current_Mission_Control().Normal_Delay() : 0;
			const YR::Common::Combat::Engine::Identity shooter(this);
			Fire_At(cell, slot);
			if (!shooter.Matches(this) || !IsActive || IsInLimbo || Strength <= 0) return 1;
			if (once) {
				if (CurrentMission == MISSION_UNLOAD) {
					if (TarCom == cell) Assign_Target(nullptr);
					if (MissionQueue == MISSION_NONE || MissionQueue == MISSION_UNLOAD) QueueMission(MISSION_GUARD, true);
				}
				// Reuse the existing mission jitter, with no second random draw.
				const int jitter=Random_Pick(0,2);
				DeployFireTimer=int(std::clamp<int64_t>(int64_t(unload)+jitter,0,(std::max)(0,rof)));
				return 14+jitter;
			}
		}
#else
		Assign_Target(&Map[Get_Cell()]);
		if (Can_Fire(TarCom, 0, true) == FIRE_OK) Fire_At(TarCom, 0);
#endif
		return(Random_Pick(0, 2) + 14);
	}
	if ((!Class->Harvester && !Class->Weeder)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		|| Deploy_Harvester(*this)
#endif
	) {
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
				// A warp can start during the deploy animation. The original
				// locomotor owns the saved delay until Process_Delay finishes.
				if (Class->Conversion.Deploy && !Deployed && (WarpingOut ||
					(!Deploying && !InAir && (PrimaryFacing.Is_Rotating() || Locomotion->Is_Moving_Now())))) return 1;
				if (!Deployed && !Deploying && !InAir) {
					if (Class->Conversion.Deploy && !Can_Convert_Here(*this)) {
						QueueMission(MISSION_GUARD, false);
						Commence();
						return 1;
					}
					if (!GameExtensions::RuleViews::DeploymentAllowed(*this,true)) {
						QueueMission(MISSION_GUARD,false);
						Commence();
						return 1;
					}
					if (GameExtensions::Battle::DeathArt::DeploymentAnimation(*this)) {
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Unload_Ore();
}

int UnitClass::Unload_Ore()
{
#endif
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
				if (Animation.Fetch_Stage() >= DumpThreshold(*this)) {
					building->UpdateRefinerySmokeSystems();
					if (!building->Anim_Active(BANIM_SPECIAL_ONE)) building->PlayNthAnim(BANIM_SPECIAL_ONE, building->HealthRatio <= Rule->ConditionYellow, false, 0);
					int slot = Storage.First_Used_Slot();
					HouseClass * owner = building->Owner_HouseClass();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					bool exchanged=false;
					if (!Class->Weeder && GameExtensions::Counters::Active(YR_CT_HARVEST))
						slot=GameExtensions::Counters::Unload(Storage,owner,slot,exchanged,building,Class);
#endif
					int purifiers = GameExtensions::TechnoPolicy::OrePurifierCount(*owner, owner->NumOrePurifiers);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					purifiers = GameExtensions::Counters::VirtualPurifierCount(*owner, purifiers);
					if (!owner->IsHuman && Session.Type != GAME_NORMAL) purifiers = int((std::min)(int64_t(INT_MAX),int64_t(purifiers)+owner->AI_Rule_Value(Rule->AIVirtualPurifiers)));
#else
					if (!owner->IsHuman && Session.Type != GAME_NORMAL) purifiers += Rule->AIVirtualPurifiers[owner->Difficulty];
#endif
					float amount = slot != -1 ? Storage.Get_Amount(slot) : 0.0f;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					amount=GameExtensions::RuleViews::DumpAmount(Class,amount);
#endif
					float bonus = (float)purifiers * Rule->PurifierBonus * amount;
					float removed;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (exchanged) {
						Animation.Set_Stage(0);
					} else
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Class->Capacity>0 && Tiberium_Load()>=1) {
#else
			if (!Class->Weeder && Tiberium_Load() >= 1) {
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Teleport resets navigation before the station check. Keep the
						// archived map cell for the native return comparison only.
						AbstractClass* returnCell = nullptr;
						if (!hastarget && clsid == CLSID_TeleportLocomotion && NavCom && Is_Target_Cell(NavCom))
							returnCell = NavCom;
#endif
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
						default:
							if (!hastarget && (NavCom || returnCell) && GameExtensions::Battle::Enabled(YR_B_ECONOMY) &&
								GameExtensions::Battle::Economy::Query(YR_B_ECON_RESCAN,Class->Fetch_Heap_ID(),
									Class->Fetch_RTTI(),0,House,this)) {
								// Once on return with an archived destination. The native search
								// stops at the first usable ring. Cap by distance as well as long
								// scan range. Caching the result would require tracking ore and
								// occupancy changes for every prospective tile per miner.
								const int previous=Distance(NavCom ? NavCom : returnCell);
								const int limit=GameExtensions::Battle::UnitRule(YR_B_RULE_ORE_LIMIT,*this,nullptr,
									previous,0,INT_MAX,scan);
								const int radius=GameExtensions::Battle::Economy::Radius(scan,limit,CELL_LEPTON_W);
								const Cell ore=radius ? ScanForTiberium(radius,false) : CELL_NONE;
								ok=false;
								if (ore!=CELL_NONE && Map.Is_Valid(ore) &&
									GameExtensions::Battle::Economy::Nearer(Distance(&Map[ore]),limit)) {
									ok=ore==Center_Coord().As_Cell();
									Assign_Destination(ok ? nullptr : &Map[ore],true);
								} else if (!NavCom && returnCell) Assign_Destination(returnCell,true);
							} else ok=Goto_Tiberium(scan,hastarget);
							break;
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
				Animation.Set_Rate(HarvesterRate(*this));
			}

			if (Animation.Fetch_Stage() < 9) return(1);
			if (!Harvesting()) {
				IsHarvesting = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (Class->Capacity>0 && Tiberium_Load()>=1) {
#else
				if (Class->Harvester && Tiberium_Load() == 1) {
#endif
					Status = FINDHOME;
					Cell cell;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!Class->Weeder) {
#else
					if (Class->Harvester) {
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!Class->Weeder) {
#else
				if (Class->Harvester) {
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Modules::quickUnloadActive && GameExtensions::Modules::TryQuickUnload(*this)) return 1;
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				BuildingClass* const declined = close ? nearest : nullptr;
#endif
				ScenarioInit++;
				nearest = TryNearestDockBuilding((TypeList<BuildingTypeClass *> *)&Class->Dock, 0, 1);
				ScenarioInit--;
				if (nearest != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// Queue distance must not prevent taking a released berth.
					if (GameExtensions::Modules::reserveDockActive && nearest != declined) {
						const int reserved = GameExtensions::Modules::ReserveDock(*this, *nearest);
						if (reserved < 0) return 1;
						if (reserved > 0) {
							Status = HEADINGHOME;
							break;
						}
					}
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!teleporter) {
							const Cell from = Get_Cell();
							nearby = Map.Nearby_Location(nearby, Class->Speed,
								Map.Get_Cell_Zone(&from, Class->MZone, IsOnBridge), Class->MZone);
						} else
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Vacate a refinery before retrying. Stay on Harvest so that new
			// ore can be found without a guard order or a second ore search.
			if (const auto* dock = Map[Get_Coord()].Cell_Building();
				dock && (dock->Class->IsRefinery || dock->Class->IsWeeder)) {
				const auto exit = Nearby_Location(dock);
				if (exit != CELL_NONE) Assign_Destination(&Map[exit], false);
				return 15;
			}
			Status = LOOKING;
			return 100;
#else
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
#endif
	}
	int delay = Current_Mission_Control().Normal_Delay();
	return(delay + Random_Pick(0, 2));
}

// FUNCTION: GAMEMD 0x0073EFC0
int UnitClass::Do_MISSION_HUNT(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Movement_Blocked(true)) {
		QueueMission(MISSION_GUARD,false);
		Commence();
		return Do_MISSION_GUARD();
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool scripted=Status==2 && GameExtensions::RulesActive();
	if (scripted) Status=0;
#else
	const bool scripted=false;
#endif
	if (Class->DeploysInto != NULL && (scripted || Rule->BuildConst.Is_In_List(Class->DeploysInto) || TarCom != NULL || House->Is_Human_Player())) {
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (dir!=FACING_COUNT && cellptr && cellptr!=&InvalidCell && GameExtensions::Modules::BalloonPath(*this) &&
		Map.In_Radar(cellptr->CellID)) return MOVE_OK;
	if (!cellptr || cellptr==&InvalidCell) return MOVE_NO;
	const bool deck=cellptr->IsUnderBridge && (cell_height==-1 || abs(cell_height-cellptr->Height)>1);
	if (!DiveDepth && !GameExtensions::Hull::Fits(*this,*cellptr,dir,cell_height,cellptr2,use_locomotor_enter_check,deck))
		return MOVE_NO;
	return Can_Enter_Single(cellptr,dir,cell_height,cellptr2,use_locomotor_enter_check);
}
MoveType UnitClass::Can_Enter_Single(const CellClass* cellptr,FacingType dir,int cell_height,
	const CellClass* cellptr2,bool use_locomotor_enter_check) const
{
#endif
	bool bridge = cellptr->IsUnderBridge && (cell_height == -1 || abs(cell_height - cellptr->Height) > 1);
	unsigned char flags = cellptr->Flag.Composite;
	bool vehicle = cellptr->Flag.Occupy.Vehicle;
	HousesType inftype = cellptr->InfType;
	TubeClass *tunnel = cellptr->Get_Tunnel();
	LandType movement_land=cellptr->Land_Type();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool belowDeck=GameExtensions::Environment::UnderPlatform(*this,*cellptr);
	if (belowDeck) movement_land=LAND_WATER;
	const bool waterLane=movement_land==LAND_WATER && !IsOnBridge;
	const bool diver=waterLane && GameExtensions::Sea::Diver(*this);
	const bool submerged=diver && DiveDepth>0;
	if (diver && GameExtensions::Sea::Reserved(*this,*cellptr)) return MOVE_MOVING_BLOCK;
	if (submerged) {
		bridge=false;
		flags &= belowDeck ? ~0x3f : ~0x20;
		if (belowDeck) inftype=HOUSE_NONE;
		vehicle=false;
	}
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
	if (submerged && cellptr->IsUnderBridge && cell_height==-1) cell_height=cellptr->Height;
	// A ship can pass below a bridge. Only an explicit upper-level step
	// uses road cost here. An unspecified level is resolved by Can_Reach.
	if (bridge && cell_height == cellptr->Height + BRIDGE_CELL_HEIGHT &&
		unsigned(Class->Speed) < SPEED_COUNT && Ground[LAND_ROAD].Cost[Class->Speed] == 0) return MOVE_NO;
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
			if (CrushPolicy::Overlay(*this,*Class,*optr,true)) {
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((belowDeck && obj->RTTI==RTTI_INFANTRY) ||
			(!waterLane && obj->RTTI==RTTI_UNIT && static_cast<const UnitClass*>(obj)->DiveDepth>0 &&
			GameExtensions::Environment::UnderPlatform(*static_cast<const UnitClass*>(obj),*cellptr))) {
			obj=obj->Next;
			continue;
		}
		if (waterLane && obj->RTTI==RTTI_UNIT && obj!=this) {
			const auto& other=*static_cast<const UnitClass*>(obj);
			const bool otherDiver=GameExtensions::Sea::Diver(other);
			if ((belowDeck || !(diver && otherDiver)) && submerged!=(otherDiver && other.DiveDepth>0)) {
				obj=obj->Next;
				continue;
			}
		}
		if (obj->RTTI==RTTI_TERRAIN && GameExtensions::RuleViews::PassableTerrain(obj)) {
			obj=obj->Next;
			continue;
		}
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					const auto side=FacingType(GameExtensions::RuleViews::BibDirection(building->Class));
#else
					const auto side=FACING_E;
#endif
					if (Map[Adjacent_Cell(cellptr->CellID,side)].Cell_Building() != building) {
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
					if (CrushPolicy::Enabled(*this,*Class) && obj->IsCrushable((TechnoClass *)this)) {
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
				if (!CrushPolicy::Enabled(*this,*Class)) {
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
	// Keep the explicit Ctrl+Alt escort ahead of the repair cursor. A
	// damaged friend would otherwise become a single repair order and
	// non-vehicle escorts (e.g. infantry) would become a selection.
	if (action == ACTION_GUARD_AREA && object && object != this && object->Is_Foot()) return action;
	if ((action==ACTION_SELECT || action==ACTION_NONE) && object &&
		(object->Fetch_RTTI()==RTTI_UNIT || object->Fetch_RTTI()==RTTI_AIRCRAFT) &&
		Can_Tote(*this,*static_cast<FootClass const*>(object))) return ACTION_TOTE;
#endif
	if (action == ACTION_TOGGLE_SELECT) {
		return(ACTION_TOGGLE_SELECT);
	}

	if (Combat_Damage(-1) < 0 && House->Is_Player_Control() && action != ACTION_SELF) {
		if (House->Is_Ally(object)) {
			if (object->IsStrange() && object != this && object->Considered_Vehicle()) {
				if (object->Fetch_RTTI() != RTTI_AIRCRAFT ||
					Map[object->Center_Coord()].Cell_Building() == NULL) {
					if (object->HealthRatio < Rule->ConditionGreen
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						|| (object->Is_Techno() && GameExtensions::Shield::CanRepair(*this,*static_cast<const TechnoClass*>(object)))
#endif
					) {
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
		if (CrushPolicy::Enabled(*this,*Class) &&
			object->IsCrushable((UnitClass *)this)) {
			action = ACTION_MOVE;
		} else {
			action = ACTION_SELECT;
		}
	}

	if (action == ACTION_SELF) {
		if (Planning_Allows_Event_Type(action)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!GameExtensions::RuleViews::DeploymentAllowed(*this,false)) return ACTION_NO_DEPLOY;
			if ((Class->Harvester || Class->Weeder) &&
				(Class->DeploysInto || Class->DeployFire || Class->IsSimpleDeployer) &&
				!Deploy_Uses_Passengers(*this,false) && !Deploy_Harvester(*this) &&
				GameExtensions::RuleViews::CanDeployHarvester(Class,false,false)) return ACTION_NO_DEPLOY;
#endif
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
			if (Class->MZone == MZONE_FLYER
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !((Class->Harvester || Class->Weeder) && !Class->BalloonHover &&
					IsEqualCLSID(Class->Locomotor, CLSID_JumpjetLocomotion) &&
					Class->Dock.Is_In_List(static_cast<const BuildingClass*>(object)->Class))
#endif
			) {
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
					((FootClass const *)object)->Locomotion->Is_Moving()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					&& !GameExtensions::Units::HoverBoarding(*static_cast<const FootClass*>(object))
#endif
				) {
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		} else {
#else
		} else if (Class->Teleporter) {
#endif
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

	if (Class->DeploysInto != NULL && Rule->BuildConst.Is_In_List(Class->DeploysInto) && House->IsBaseBuilding && !House->Is_Human_Player()
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		&& GameExtensions::Battle::Rally::Deploy(House->ConYards.Count(),ProductionAdmission::AutoDeployAllowed(),
			House->Expansion.vehicle,Fetch_ID())
#endif
	) {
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Reaching the cell ends horizontal travel, not the pickup mission.
	// Update_Lift owns the approach and guard transition until attachment.
	if (LiftRequest>=0 && MissionQueue==MISSION_NONE) return 1;
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (fire==FIRE_RANGE && Movement_Blocked(true)) return FIRE_ILLEGAL;
	if (fire==FIRE_OK && !GameExtensions::Hull::CanAim(*this,target)) return FIRE_FACING;
#endif

	if (fire == FIRE_OK || fire == FIRE_FACING) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->DeployToFire && Can_Deploy_Now() && !Can_Deploy_For_Fire(PositionCell)) {
#else
		bool buildable = Map[(Coord const &)PositionCoord].Can_Build_Here();
		if (Class->DeployToFire && Deploy_To_Fire() && !buildable) {
#endif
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
			if (techno == NULL || !techno->IsStrange() || (techno->HealthRatio >= Rule->ConditionGreen
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !GameExtensions::Shield::CanRepair(*this,*techno,which)
#endif
			)) {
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto aim=GetTargetDirection(target);
			const auto required=Class->IsTurretEquipped ?
				GameExtensions::Battle::Rig::Direction(*this,target,aim,1) : aim;
			if (rot < (turret - required)) {
#else
			if (rot < (turret - GetTargetDirection(target))) {
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* weap = YR::ECS::WeaponAt(*this,which);
#else
	WeaponTypeClass const * weap = Get_Class_Weapon_Data(which)->Weapon;
#endif
	if (weap == NULL) return(NULL);

	bool sync = false;
	if (which == 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const int burst = YR::ECS::LaunchPattern::SyncPhase(BurstIndex,weap->Burst);
#else
		int burst = BurstIndex % weap->Burst;
#endif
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

			if (!sync && Class->FiringFrames > 0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				&& !GameExtensions::Battle::SequenceActive(*this,which)
#endif
			) {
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
		if (CrushPolicy::Enabled(*this,*Class) && Distance(TarCom) < Rule->CrushDistance && target != NULL && ((ObjectClass *)target)->IsCrushable(this) && (Class->IsAutoCrush || !House->Is_Human_Player())) {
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

	if (CrushPolicy::Aggressive(*this,*Class) &&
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

	if (CrushPolicy::Enabled(*this,*Class)) {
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
				if (object->IsCrushable(this) && (!House->Is_Ally(object) || Class->IsTrain) && !object->IsFalling &&
					(Relative_Distance(object->Center_Coord()) < CELL_LEPTON * 64
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					 || (object->Fetch_RTTI()==RTTI_BUILDING && Relative_Distance(cell.As_Coord())<CELL_LEPTON*64 &&
						GameExtensions::Battle::DeathGate(YR_B_DEATH_FOUNDATION,
							*static_cast<BuildingClass*>(object),this,nullptr,false))
#endif
					)) {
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
						namespace Battle=GameExtensions::Battle;
						using YR::Common::Combat::Engine::Identity;
						const bool policy=Battle::Enabled(YR_B_DEATH_GATE) && object->Is_Techno();
						auto* dying=policy ? static_cast<TechnoClass*>(object) : nullptr;
						const bool fire=dying && Battle::DeathGate(YR_B_DEATH_CRUSHED,*dying,this,nullptr,false);
						const Identity crusher(fire ? this : nullptr),target(fire ? object : nullptr),following(fire ? next : nullptr);
						const auto originalOwner=fire ? Battle::HouseKey(dying->House) : YR_BHouseV1{};
						Battle::DeathLoadout loadout;
						const bool replace=fire && Battle::DeathChoice(*dying,this,nullptr,loadout);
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (fire && (!target.Matches(object) || !crusher.Matches(this) || !dying->IsActive ||
							dying->IsInLimbo || !dying->House || dying->House->Fetch_ID()!=originalOwner.id)) return;
#endif
						object->RegisterDestruction(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (fire && (!target.Matches(object) || !dying->IsActive || dying->IsInLimbo)) return;
#endif
						object->Mark(MARK_UP);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						// Unlink the crushed object before its own area effect. The
						// blast may retire the crusher or reorder the rest of the cell.
						if (fire && target.Matches(object) && dying->IsActive && !dying->IsInLimbo &&
							dying->House && dying->House->Fetch_ID()==originalOwner.id) {
							if (!replace) dying->FireDeathWeapon(0);
							else if (dying->Fetch_RTTI()!=RTTI_BUILDING ||
								GameExtensions::Site::DeathWeapon(*static_cast<BuildingClass*>(dying))) {
								if (!Battle::FireReplacement(*dying,loadout)) dying->FireDeathWeapon(0);
							}
						}
						if (fire && (!target.Matches(object) || !dying->IsActive || dying->IsInLimbo)) return;
#endif
						object->Limbo();
						object->Delete_Me();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (fire && (!crusher.Matches(this) || !IsActive || IsInLimbo || Strength<=0)) return;
						if (fire && next && (!following.Matches(next) || !next->IsActive || next->IsInLimbo)) next=nullptr;
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!GameExtensions::Modules::CloakFlag(*Class,YR_HIDE_CRUSH))
#endif
					Do_Uncloak(false);
				if (crushed_unit && RockingForwardsPerFrame == 0.0f) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					RockingForwardsPerFrame=GameExtensions::AdvancedDrive::SignedTilt(*this,GameExtensions::Modules::CrushStep(*Class,false,-0.05f));
#else
					RockingForwardsPerFrame = -0.05f;
#endif
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00741970
void UnitClass::Assign_Destination(AbstractClass * target, bool immediate)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target && Movement_Blocked(false)) return;
	if (SpeedHeld) {
		HeldSpeedDestination=target;
		if (target) return;
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target && (target->Fetch_RTTI()==RTTI_UNIT || target->Fetch_RTTI()==RTTI_AIRCRAFT) &&
		(CurrentMission==MISSION_MOVE || MissionQueue==MISSION_MOVE) &&
		Can_Tote(*this,*static_cast<FootClass*>(target))) {
		LiftRequest=target->Fetch_ID();
		target=static_cast<FootClass*>(target)->Get_Cell_Ptr();
	}
	if (AutoDeployCell && !DeploySiteOnly && target && (!Is_Target_Cell(target) ||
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			exitcell=GameExtensions::RuleViews::FactoryDoor(*wf,exitcell);
			if (!Map.Is_Valid(exitcell)) return;
#endif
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
				// An occupied dock must go through the same queue for all miners.
				// Sending a jumpjet straight to the building can stack two occupants.
				QueueMission(MISSION_HARVEST, false);
				if (MissionQueue == MISSION_HARVEST) Commence();
				if (CurrentMission == MISSION_HARVEST) {
					Status = 2; // FINDHOME in Do_MISSION_HARVEST
					IsHarvesting = false;
					if (ArchiveTarget == b) ArchiveTarget = nullptr;
				}
				target = nullptr;
#else
				Cell nearby = Map.Nearby_Location(b->Get_Coord().As_Cell(), SPEED_WHEEL, Map.Get_Cell_Zone(&b->Get_Coord().As_Cell(), Class->MZone, false), Class->MZone, false, Point2D(1, 1), false, true, false, false);
				if (nearby != CELL_NONE) {
					target = &Map[nearby];
				} else {
					target = NULL;
				}
#endif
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SpawnManager && GameExtensions::Battle::AggressiveStance(*this)) {
		const int first=Class->HasMultipleTurrets() && !Class->IsGattling ? Get_Current_Weapon_Number() :
			Class->IsGattling ? CurrentGattlingStage*2 : 0;
		const auto spawner=[&](int slot) {
			const auto* data=unsigned(slot)<TechnoTypeClass::MAX_WEAPONS && Is_Valid_Weapon_Index(slot) ? Get_Class_Weapon_Data(slot) : nullptr;
			return data && data->Weapon && data->Weapon->Spawner;
		};
		if ((spawner(first) || (!(Class->HasMultipleTurrets() && !Class->IsGattling) && spawner(first+1))) &&
			SpawnManager->Ground_Acquisition_Warhead()) threat=ThreatType(threat|THREAT_BUILDINGS);
	}
#endif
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
	if (!CrushPolicy::Enabled(*this,*Class) || it == NULL || !((ObjectClass const *)it)->IsCrushable((TechnoClass *)this)) return(false);

	if ((Center_Coord() - it->Center_Coord()).Length() > Rule->CrushDistance) return(false);

	if ((House->Is_Human_Player() && !Rule->IsAutoCrush && !Class->IsAutoCrush) || House->Difficulty == DIFF_HARD) return(false);

	if (!House->Is_Human_Player() && House->IQ < Rule->IQCrush) return(false);

	if (it->IsDisguisedAs(House)) return(false);

	return(true);
}

// FUNCTION: GAMEMD 0x00743A50
void UnitClass::Scatter(Coord const & threat, bool forced, bool nokidding)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Movement_Blocked(true)) return;
#endif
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

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Rule->ExtendedScatterAction) {
		if (Is_Yielding() || IsDumping || IsRotating || Current_Mission_Control().IsParalyzed) return;
		auto facing=threat==COORD_NONE ? PrimaryFacing.Current().As_Dir8() :
			DirType().Direction(threat,PositionCoord).As_Dir8();
		Yield_To_Cell(Facing_Add(facing,Random_Pick(FACING_0,FACING_90)-FACING_45));
		return;
	}
#endif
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
		DeploySiteOnly=0;
		RetainMoveTarget=0;
		AutoDeployCell=0;
		LiftRequest=-1;
		GameExtensions::Sea::ForgetRoute(*this);
		DiveDepth=SurfaceDelay=DiveDirection=0;
		GameExtensions::AdvancedDrive::Reset(*this);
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DiveDepth>0 && Class && Class->Underwater && !IsOnBridge) return;
#endif
	CellClass &cell = Map[coord];
	if (Map.Get_Height_GL(coord) + BRIDGE_LEPTON_HEIGHT <= coord.Z && cell.IsUnderBridge) {
		cell.BridgeFlag.Occupy.Vehicle = true;
	} else {
		cell.Flag.Occupy.Vehicle = true;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::RuleViews::WatchOccupation(cell);
#endif
}

// FUNCTION: GAMEMD 0x00744210
void UnitClass::Clear_Occupy_Bit(Coord const & coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DiveDepth>0 && Class && Class->Underwater && !IsOnBridge) return;
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsFalling) return false;
#endif
	if (CurrentMission == MISSION_STICKY || CurrentMission == MISSION_RESCUE) {
		return(false);
	}

	if (Deploying || Undeploying || IsDumping) {
		return(false);
	}

	if (MissionQueue != MISSION_ENTER) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool waitForStop=!House || !House->Is_Human_Player() || MissionQueue==MISSION_UNLOAD ||
			CurrentMission==MISSION_ENTER || CurrentMission==MISSION_CAPTURE || CurrentMission==MISSION_EATEN ||
			CurrentMission==MISSION_SABOTAGE;
		if (waitForStop && Locomotion->Is_Moving_Now() && HeightAGL >= 0 &&
#else
		if (Locomotion->Is_Moving_Now() && HeightAGL >= 0 &&
#endif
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
		GameExtensions::AdvancedDrive::Reset(*this);
		DeploySiteOnly=0;
		AutoDeployCell=0;
		RetainMoveTarget=0;
		AutoDeployOwner=-1;
		AutoDeployDeadline=0;
		LiftRequest=LiftedUnit=BoardingRider=-1;
		VerifiedLanding=false;
		return error;
	};
	if (FAILED(result)) return failed(result);
	const HRESULT following = NativeSave::RequestReference(YR_RAW_LINK(FollowingMe), RTTI_UNIT);
	DeploySample=DeployMs ? GetTickCount() : 0;
	if (DeployMs>300000 || unsigned(AutoDeployCell)>MAP_CELL_W*MAP_CELL_H || RetainMoveTarget>1 || DeploySiteOnly>1 || (DeploySiteOnly && !AutoDeployCell) ||
		(AutoDeployCell && AutoDeployOwner<0)) return failed(Swizzler.Fail(STG_E_INVALIDHEADER));
	if (!GameExtensions::Transport::ValidLiftReferences(Fetch_ID(),LiftRequest,LiftedUnit) ||
		ReverseOrder>1 || DriveBack>1 || DriveSeen < -1 || DriveDistance<0 || unsigned(DriveAltitude)>32767 ||
		DriveHurt < -1 || DriveTick < -1 || DriveSpin < -15 || DriveSpin > 15 || DriveShift>1 ||
		DriveBrake>1 || DriveHeading>8 || DriveUnpowered>2 || !(DriveBoost>=0. && DriveBoost<=3.) ||
		!(DriveLift>=-65536. && DriveLift<=65536.) ||
		unsigned(DiveDepth)>32767 || SurfaceDelay<0 || DiveDirection < -1 || DiveDirection > 1 || BoardingRider < -1 ||
		BoardingRider==Fetch_ID()) return failed(Swizzler.Fail(STG_E_INVALIDHEADER));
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ElectricBolt->ClearOwner();
#else
		ElectricBolt->~EBolt();
#endif
		ElectricBolt = NULL;
	}
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x00744640
void UnitClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(DeployAmmoApplied);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (DriveSeen>=0) { crc(DriveSeen); crc(DriveX); crc(DriveY); crc(DriveZ); crc(DriveDistance); }
	if (DriveHurt>=0 || DriveTick>=0 || DriveLift || DriveSpin || DriveShift || DriveBrake || DriveHeading!=8 || DriveUnpowered || DriveBoost) {
		crc(DriveHurt); crc(DriveTick); crc(DriveLift); crc(int(DriveSpin));
		crc(int(DriveShift)); crc(int(DriveBrake)); crc(int(DriveHeading));
		crc(int(DriveUnpowered)); crc(DriveBoost);
	}
	if (DriveBack || ReverseOrder || DriveAltitude) { crc(int(DriveBack)); crc(int(ReverseOrder)); crc(DriveAltitude); }
	if (RetainMoveTarget) crc(int(RetainMoveTarget));
	crc(int(DeployFireTimer));
	if (AutoDeployCell) {
		crc(AutoDeployCell); crc(AutoDeployOwner); crc(int(AutoDeployDeadline)); crc(int(DeploySiteOnly));
	}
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
	if (target && target==TarCom) RetainMoveTarget=0;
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
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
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
#endif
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
		int direct=12, path=15;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (GameExtensions::Modules::Interested(YR_PARAM_TUNNEL_DISTANCE))
			direct=GameExtensions::Modules::Parameter(*this,YR_PARAM_TUNNEL_DISTANCE,direct,0,INT_MAX);
#endif
		if (distance < direct && Map.In_Local_Radar(*from, true) && Map.In_Local_Radar(*to, true)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Modules::Interested(YR_PARAM_TUNNEL_PATH))
				path=GameExtensions::Modules::Parameter(*this,YR_PARAM_TUNNEL_PATH,path,0,INT_MAX);
#endif
			return(Search.Test_Cell_Walk(*from, *to, this, false, Map[*to].IsUnderBridge, MZONE_NORMAL) > path);
		}
	}
	return(true);
}


extern BulletClass * __fastcall Create_Bullet(BulletTypeClass const * type, AbstractClass * target, TechnoClass * payback, int strength, WarheadTypeClass const * warhead, int max_speed, bool bright);
// FUNCTION: GAMEMD 0x00746100
bool UnitClass::INoticeSink_Unknown(DWORD unknown, DWORD unknown2)
{
	if ((Class->BalloonHover || Class->JumpJet) && unknown == 0x117b && HasAnyLink()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->Harvester || Class->Weeder) {
			auto* factory = As_Building(FUN_0065AD30(0));
			if (factory && factory->Class->IsWeaponsFactory) QueueMission(MISSION_HARVEST, true);
		}
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!newowner || !House) return false;
#endif
	if (newowner != House) {
		UnitClass * follower = FollowingMe;
		IsFollowing = false;
		if (follower != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (follower==this || YR::ECS::CaptureTrain::Visiting(follower)) {
				FollowingMe=nullptr;
			} else if (!YR::ECS::CaptureTrain::Visiting(this)) {
				const auto* before=House;
				const YR::ECS::CaptureTurn leader(*this), car(*follower);
				const YR::ECS::CaptureTrain chain(leader);
				YR::Common::Engine::CaptureDependent(*follower, newowner, true, [&] {
					// A trigger can attach another car or move this one to
					// another leader. Do not resurrect the old relationship.
					if (!leader.Current(before) || FollowingMe!=follower) return;
					if (car.Current(newowner)) follower->IsFollowing=true;
					else FollowingMe=nullptr;
				});
				if (!leader.Current(before)) return false;
			}
#else
			follower->Captured(newowner, true);
			FollowingMe = follower;
			follower->IsFollowing = true;
#endif
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool changed=BASECLASS::Captured(newowner,true);
		if (changed) RetainMoveTarget=0;
		return changed;
#else
		return(BASECLASS::Captured(newowner, true));
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GameExtensions::Modules::ApplyDisguise(*this,true)) {
		Plot_On_Radar();
		return;
	}
	if (Class && Class->PermaDisguise && House) {
		Disguised=true;
		Disguise=Class;
		DisguisedAsHouse=House;
		Plot_On_Radar();
		return;
	}
#endif
	Disguised = false;
	Plot_On_Radar();
	Disguise = NULL;
	DisguisedAsHouse = NULL;
}

// FUNCTION: GAMEMD 0x00746750
bool UnitClass::IsDisguisedAs(HouseClass * house) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return YR::ECS::Detection::Fooled(*this,house,[this](HousesType slot) {
		return Map[Center_Coord().As_Cell()].Is_Disguise_Sensed(slot);
	});
#else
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
#endif
}

// FUNCTION: GAMEMD 0x00746810
inline void UnitClass::Init(void)
{
	TechnoClass::Init();
	if (Class != NULL) {
		if (House != NULL && House->Class->VeteranUnits.Is_In_List(Class)) {
			Veterancy.Set_Veteran(true);
		}
		if (House != NULL && House->WarFactoryInfiltrated && !Class->Naval && Class->IsTrainable
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& !GameExtensions::Airport::Restricted(*Class)
#endif
		) {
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Movement removes a stationary terrain mask, not a vehicle identity.
	if (Disguised && Disguise && Disguise->Fetch_RTTI()==RTTI_UNITTYPE) {
		if (MindControlRingAnim) MindControlRingAnim->Invisible=!House->Is_Player_Control();
		return;
	}
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			ObjectTypeClass* image=nullptr;
			if (!GameExtensions::Modules::ChooseTerrain(Class,image)) {
				const int count=Rule->DefaultMirageDisguises.Count();
				if (count>0) image=(ObjectTypeClass*)Rule->DefaultMirageDisguises[Random_Pick(0,count-1)];
			}
			if (image) Disguise_As_Type(image);
#else
			int index = Random_Pick(0, Rule->DefaultMirageDisguises.Count() - 1);
			index = MIN(index, Rule->DefaultMirageDisguises.Count() - 1);
			Disguise_As_Type((ObjectTypeClass *)Rule->DefaultMirageDisguises[index]);
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Simple deployers retain the ordinary secondary default.
		const int slot = Class->DeployFireWeapon == -1 ? 1 : Class->DeployFireWeapon;
		if (unsigned(slot) < TechnoTypeClass::MAX_WEAPONS && Is_Valid_Weapon_Index(slot)) return slot;
#else
		return(Class->DeployFireWeapon);
#endif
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!GameExtensions::Battle::DeathGate(YR_B_DEATH_DESTROY_FX,*this,nullptr,nullptr,true))
		ExplosiveCargo(*this);
	else
#endif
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
