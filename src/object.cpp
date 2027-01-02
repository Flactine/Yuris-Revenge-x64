// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/rule_views.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/unit_parts.h"
#include "game/extensions/yrpp_b_native.h"
#include "game/common_space.h"
#include "game/ecs/spatial.h"
#include "game/ecs/terrain_turn.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_ui.h"
#include "game/extensions/yard_ui.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_triggers.h"
#include "game/spawn_replay.h"
#include "game/frame_cost.h"
#if defined(YR_X64_DX11)
#include "game/ground_view.h"
#include "game/ecs/tactical_markers.h"
#include "game/ecs/building_view.h"
#include "game/ecs/render_motion.h"
#include "globals.h"
#include "game/draw_projection.h"
#include "game/render_effect.h"
#include "game/battle_view.h"
#include "game/view_cull.h"
#endif
#include "game/extensions/service_lookup.h"
#include "game/extensions/scenario_display.h"
#endif
#include "geometry.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_drop.h"
#include "game/engine_hit_watch.h"
#include "game/extensions/counter_runtime.h"
#include "game/ecs/hull_hit.h"
#include "game/ecs/hull_damage.h"
#include "game/ecs/hull_events.h"
#include "game/extensions/techno_policy.h"
#include "game/extensions/attach_runtime.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/environment_runtime.h"
#include "game/extensions/shields.h"
#include "game/extensions/shield_break.h"
#include "game/extensions/yrpp_b2_settled.inc"
#include "game/extensions/yrpp_b2_share.inc"
#include "game/extensions/observation_runtime.h"
#include "game/extensions/battle_visuals.h"
#include "game/extensions/battle_scene.h"
#include "game/extensions/map_events.h"
#include "game/extensions/unit_runtime.h"
#include "unit.h"
#endif
#include "object.h"
#include "_logic.h"
#include "_map.h"
#include "_rtti.h"
#include "_rules.h"
#include "_tactica.h"
#include "alphashp.h"
#include "anim.h"
#include "animtype.h"
#include "assert.h"
#include "bomb.h"
#include "building.h"
#include "builtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "scenario.h"
#endif
#include "cell.h"
#include "combat.h"
#include "conquer.h"
#include "dsurface.h"
#include "_rect.h"
#include "foot.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "linetrail.h"
#include "logic.h"
#include "map.h"
#include "mono.h"
#include "objtype.h"
#include "rules.h"
#include "session.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/observer_visibility.h"
#endif
#include "shapeset.h"
#include "swizzle.h"
#include "tactical.h"
#include "terrtype.h"
#include "tag.h"
#include "tagtype.h"
#include "tracker.h"
#include "vector.h"
#include "voc.h"

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "parasite.h"
#include "warhead.h"
#include <cstdint>
#include <limits>
#endif

extern bool Debug_Map;

// SYNTHETIC: GAMEMD 0x005F36F0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x005F3720 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x005F3740 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x005F3760 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x005F3780 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x005F37A0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x005F37C0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x005F3800 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x005F3830 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x005F3860 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x005F3890 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x005F38A0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x005F38C0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x005F38E0 SYMBOL
// _$E41
void __fastcall SetNavCycleMode(int mode);
#include "msanim.h"

#define	GRAVITY	1.4

// FUNCTION: GAMEMD 0x005F3900
ObjectClass::ObjectClass(void) :
	BASECLASS(),
	Riser(0,0,0),
	YR_RAW_LINK(Next)(NULL),
	YR_RAW_LINK(Tag)(NULL),
	AttachedBomb(NULL),
	CustomSound(-1),
	BombVisible(false),
	Strength(255),
	EstimatedHealth(255),
	IsDown(false),
	IsToDamage(true),
	unknown_7C(0),
	IsToDisplay(false),
	IsInLimbo(true),
	InOpenToppedTransport(false),
	YR_RAW_LINK(IsSelected)(false),
	IsAnimAttached(false),
	YR_RAW_LINK(Parachute)(NULL),
	IsOnBridge(false),
	IsFalling(false),
	IsABomb(false),
	IsToExplode(false),
	IsActive(true),
	Layer(LAYER_NONE),
	IsSubmittedToLayer(false),
	IsVisible(true),
	Position(COORD_NONE),
	LineTrailer(NULL)
{
	AmbientSoundController.Init();
	CustomSoundController.Init();
	Objects.Add(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ObjectLinks::Register(this);
#else
	ObjectPtrTracker.Add(this);
#endif
	AbstractTypePtrTracker.Add(this);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	TagPtrTracker.Add(this);
#endif
	AbstractFlags |= 2;
}

// FUNCTION: GAMEMD 0x005F3B50
ObjectClass::ObjectClass(NoInitClass const & x) :
	BASECLASS(x)
{
}

// FUNCTION: GAMEMD 0x005F3B80
ObjectClass::~ObjectClass(void)
{
#if defined(YR_X64_DX11)
	YR::Display::RenderEffectScope::Retire(this);
#endif
	if (AttachedBomb != NULL) {
		AttachedBomb->Disarm();
	}
	ObjectsToDelete.Delete(this);
	Objects.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ObjectLinks::Unregister(this);
#else
	ObjectPtrTracker.Delete(this);
#endif
	AbstractTypePtrTracker.Delete(this);
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	TagPtrTracker.Delete(this);
#endif
	Next = NULL;
	IsActive = false;
	AmbientSoundController.Stop();
	CustomSoundController.Stop();
	AmbientSoundController.FUN_00405C00();
	CustomSoundController.FUN_00405C00();
	Clear_Line_Trail();
	if (IsSubmittedToLayer) {
		Logic.Remove(this);
	}
}

// FUNCTION: GAMEMD 0x005F3D90
void ObjectClass::Clear_Line_Trail(void)
{
	if (LineTrailer != NULL) {
		LineTrailer->Release_Owner();
		LineTrailer = NULL;
	}
}

// FUNCTION: GAMEMD 0x005F3DB0
DirType AbstractClass::GetTargetDirection(AbstractClass const * target) const
{
	return(Direction(Center_Coord(), target->Center_Coord()));
}

// FUNCTION: GAMEMD 0x005F3E30
void const * ObjectClass::Get_Image_Data(void) const
{
	return(Class_Of()->Get_Image_Data());
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b3_mount.inc"
#include "game/extensions/yrpp_b3_special.inc"
#include "bullet.h"
#include "bullettype.h"
#endif
char const *ObjectClass::Selection_Group() const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (auto *type = Techno_Type_Class()) {
		if (Fetch_RTTI()==RTTI_UNIT && GameExtensions::Battle::Enabled(YR_B_MOUNT_DRAW))
			return GameExtensions::Battle::Mount::Group(*static_cast<const TechnoClass*>(this),type->Selection_Group());
		return type->Selection_Group();
	}
#endif
	return Class_Of()->IniName;
}

// FUNCTION: GAMEMD 0x005F3E50
bool ObjectClass::Is_Type_Named(char const * name) const
{
	return(*Class_Of() == name);
}

// FUNCTION: GAMEMD 0x005F3E70
void ObjectClass::AI(void)
{
	if (!IsInLimbo) {
		if (Class_Of() != NULL && Class_Of()->AmbientSound != -1) {
			VocClass::PlayAt(Class_Of()->AmbientSound, Get_Coord(), &AmbientSoundController);
		}
		if (CustomSound != -1) {
			VocClass::PlayAt(CustomSound, Get_Coord(), &CustomSoundController);
		}
	}

	if (IsFalling) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool parachuted=false;
		if (Is_Foot() && GameExtensions::Battle::DisplaceStep(*static_cast<FootClass*>(this),true) &&
			(!IsActive || IsInLimbo || HeightAGL>0)) return;
#endif
		LayerType layer = In_Which_Layer();

		Height += Riser.Z;
		if (HeightAGL <= 0) {
			HeightAGL = 0;
			IsFalling = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			parachuted=Parachute!=nullptr;
			if (Is_Foot()) {
				auto& foot = *static_cast<FootClass*>(this);
				parachuted = parachuted || foot.IsParadropping;
				foot.IsParadropping = false;
				GameExtensions::Battle::Descent(foot, false);
			}
#endif
			Per_Cell_Process(PCP_END);

			if (Parachute != NULL) {
				Parachute->RemainingIterations = 0;
			}
		}

		if (!IsInLimbo) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto *type = Is_Techno() ? Techno_Type_Class() : nullptr;
			const bool chute = type ? Parachute != nullptr : IsAnimAttached;
			const int cap = chute ? Rule->ParachuteMaxFallRate : Rule->NoParachuteMaxFallRate;
			const int prior = Riser.Z;
			const int next = type ? type->Flight.Fall_Speed(prior, chute, cap) : MAX(prior - 1, cap);
			Riser.Z = next;
			if (IsFalling && IsActive && Fetch_RTTI()==RTTI_BULLET && GameExtensions::Battle::Enabled(YR_B_UNIT_RULE)) {
				const auto* projectile=static_cast<const BulletClass*>(this);
				if (projectile->Class) {
					Riser.Z=GameExtensions::Battle::Special::ProjectileFall(Fetch_ID(),projectile->Class->Fetch_ID(),
						prior,next,Rule->ParachuteMaxFallRate,Rule->NoParachuteMaxFallRate,chute);
				}
			}
#else
			if (IsAnimAttached) {
				Riser.Z -= 1;
				Riser.Z = MAX(Riser.Z, Rule->ParachuteMaxFallRate);
			} else {
				Riser.Z -= GRAVITY;
				Riser.Z = MAX(Riser.Z, Rule->NoParachuteMaxFallRate);
			}
#endif

			if (layer != In_Which_Layer()) {
				Map.Submit(this);
			}

			if (!IsFalling) {
				if (IsToExplode && Strength > 0) {
					int damage = Strength;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (Is_Foot() && GameExtensions::Battle::Enabled(YR_B_FALL_DAMAGE)) {
						const auto* cell=YR::Common::Space::Lookup(Map,Get_Coord().As_Cell());
						damage=GameExtensions::Battle::LandingDamage(*static_cast<FootClass*>(this),damage,cell,parachuted);
					}
					if (damage>0)
#endif
						Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, true);
				}

				if (Fetch_RTTI() == RTTI_ANIM) {
					AnimClass * anim = (AnimClass *)this;
					if (anim->Type->IsFlamingGuy) {
						anim->FlamingGuyExpire = true;
						anim->Animation.Set_Rate(1);
						anim->Animation.Set_Stage(FACING_COUNT * anim->Type->RunningFrames + 1);
						if (Map[Get_Coord()].Land_Type() == LAND_WATER) {
							new AnimClass(Rule->SplashList[0], Get_Coord() + Coord(0, 0, 3));
						}
					}
				}
			}
		} else {
			Map.Remove(this);
		}
	}
}

// FUNCTION: GAMEMD 0x005F4160
void ObjectClass::Fall_From_Height(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A destroyed bridge removes the deck below a parachute, not the chute.
	// Keep any armed impact, but do not arm an ordinary paradrop.
	const bool dropping = IsFalling && IsOnBridge && Is_Foot() &&
		(Parachute || static_cast<FootClass*>(this)->IsParadropping);
	if (!dropping) IsToExplode = true;
	IsFalling = true;
#else
	IsFalling = true;
	IsToExplode = true;
#endif

	Mark(MARK_UP);
	Map.Remove(this);
	IsOnBridge = false;
	Map.Submit(this);
	Mark(MARK_DOWN);

	if (Is_Foot()) {
		FootClass * foot = (FootClass *)this;
		if (!foot->Locomotion->Is_Moving()) {
			foot->Clear_Occupy_Bit(Get_Coord());
		} else {
			foot->Locomotion->Mark_All_Occupation_Bits(MARK_UP);
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Battle::Descent(*foot,true);
#endif
	}
}

// FUNCTION: GAMEMD 0x005F4240
ActionType ObjectClass::What_Action(ObjectClass const *, bool) const
{
	return(ACTION_NONE);
}

// FUNCTION: GAMEMD 0x005F4250
ActionType ObjectClass::What_Action(Cell const &, bool, bool) const
{
	return(ACTION_NONE);
}

// FUNCTION: GAMEMD 0x005F4260
LayerType ObjectClass::In_Which_Layer(void) const
{
	if (!In_Air()) {
		return(LAYER_GROUND);
	}
	if (HeightAGL < Rule->JumpjetCruiseHeight) {
		return(LAYER_AIR);
	}
	return(LAYER_TOP);
}

// FUNCTION: GAMEMD 0x005F42A0
int ObjectClass::Get_Ownable(void) const
{
	return(0x7FFFFFFF);
}

// FUNCTION: GAMEMD 0x005F42B0
bool ObjectClass::Can_Repair(void) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x005F42C0
bool ObjectClass::Can_Demolish(void) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x005F42D0
bool ObjectClass::Can_Player_Fire(void) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x005F42E0
bool ObjectClass::Can_Player_Move(void) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x005F42F0
void ObjectClass::RegisterDestruction(TechnoClass *)
{
}

// FUNCTION: GAMEMD 0x005F4300
void ObjectClass::Record_The_Kill(HouseClass *)
{
}

// FUNCTION: GAMEMD 0x005F4310
void ObjectClass::Do_Shimmer(void)
{
}

// FUNCTION: GAMEMD 0x005F4320
int ObjectClass::Exit_Object(TechnoClass *, Cell)
{
	return(0);
}

// FUNCTION: GAMEMD 0x005F4330
void ObjectClass::Hidden(void)
{
}

// FUNCTION: GAMEMD 0x005F4340
void ObjectClass::Look(bool, bool)
{
}

// FUNCTION: GAMEMD 0x005F4350
bool ObjectClass::Active_Click_With(ActionType, ObjectClass *, bool)
{
	return(false);
}

// FUNCTION: GAMEMD 0x005F4360
bool ObjectClass::Active_Click_With(ActionType, Cell const &, Cell const &, bool)
{
	return(false);
}

// FUNCTION: GAMEMD 0x005F4370
void ObjectClass::Clicked_As_Target(int)
{
}

// FUNCTION: GAMEMD 0x005F4380
bool ObjectClass::In_Range(Coord const &, int) const
{
	return(false);
}

// FUNCTION: GAMEMD 0x005F4390
int ObjectClass::Weapon_Range(int) const
{
	return(0);
}

// FUNCTION: GAMEMD 0x005F43A0
void ObjectClass::Scatter(Coord const &, bool, bool)
{
}

// FUNCTION: GAMEMD 0x005F43B0
bool ObjectClass::Catch_Fire(void)
{
	return(false);
}

// FUNCTION: GAMEMD 0x005F43C0
void ObjectClass::Fire_Out(void)
{
}

// FUNCTION: GAMEMD 0x005F43D0
int ObjectClass::Value(void) const
{
	return(0);
}

// FUNCTION: GAMEMD 0x005F43E0
MissionType ObjectClass::Get_Mission(void) const
{
	return(MISSION_NONE);
}

// FUNCTION: GAMEMD 0x005F43F0
void ObjectClass::Repair(int)
{
}

// FUNCTION: GAMEMD 0x005F4400
void ObjectClass::Sell_Back(int)
{
}

// FUNCTION: GAMEMD 0x005F4410
void ObjectClass::Move(FacingType facing)
{
	Mark(MARK_UP);
	Coord coord = Adjacent_Cell(PositionCoord, facing);
	if (Can_Enter_Cell(&Map[coord], facing) == MOVE_OK) {
		PositionCoord = coord;
	}
	Mark(MARK_DOWN);
}

// FUNCTION: GAMEMD 0x005F44A0
void ObjectClass::Unselect(void)
{
	if (IsSelected) {
		CurrentObject.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::Spawn::Replay::SelectionChanged();
		GameExtensions::SelectionChanged();
#endif
		IsSelected = false;
		if (Map.Object_To_Follow() == this) {
			Map.Set_To_Follow(NULL);
		}
	}
}

// FUNCTION: GAMEMD 0x005F4520
bool ObjectClass::Select(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* filter = GameExtensions::Lookup<YR_SelectionV1>(YR_SELECTION_SERVICE, 1);
	if (filter && filter->deny && Fetch_RTTI() == RTTI_BUILDING) {
		const auto* building = static_cast<const BuildingClass*>(this);
		if (building->Class && building->Class->Size == BSIZE_00 &&
			filter->deny(filter->state, nullptr, 1)) return false;
	}
#endif
	if (!Debug_Map && (IsInLimbo || IsSelected || !CanBeSelected())) {
		return(false);
	}

	TechnoClass * techno = Dynamic_Cast<TechnoClass *>(this);
	if (!Debug_Map && Can_Player_Move() && techno && techno->IsALoaner) {
		return(false);
	}
	if (techno && techno->IsBeingWarpedOut()) {
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (filter && filter->deny && techno) {
		const auto* type = techno->Techno_Type_Class();
		if (type && filter->deny(filter->state, type->Name(), 0)) return false;
	}
#endif

	if (Map.PendingObject) {
		return(false);
	}

	if (CurrentObject.Count() > 0) {
		HouseClass * tryhptr = Owner_HouseClass();
		HouseClass * oldhptr = CurrentObject[0]->Owner_HouseClass();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if ((!oldhptr->Is_Player_Control() && !GameExtensions::Battle::SharedOrders::Local(CurrentObject[0])) ||
			(!tryhptr->Is_Player_Control() && !GameExtensions::Battle::SharedOrders::Local(this))) {
#else
		if (oldhptr->Is_Player_Control() != tryhptr->Is_Player_Control() || !oldhptr->Is_Player_Control()) {
#endif
			Unselect_All();
		}
	}

	if (Is_Techno() && ((TechnoTypeClass *)Class_Of())->IsLeader) {
		CurrentObject.Add_Head(this);
	} else {
		CurrentObject.Add(this);
	}

	SetNavCycleMode(0);
	IsSelected = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Spawn::Replay::SelectionChanged();
	GameExtensions::SelectionChanged();
	if (techno && techno->House && techno->House->Is_Player_Control()) {
		if (const int duration = GameExtensions::RuleViews::SelectionFlash()) Clicked_As_Target(duration);
	}
	if (Fetch_RTTI() == RTTI_BUILDING)
		GameExtensions::Yard::Building(*static_cast<BuildingClass*>(this), false);
#endif

	return(true);
}

#if defined(YR_X64_DX11)
extern Rect TacticalDimensions;
bool YR::Display::ProjectObject(const ObjectClass& subject, const Coord& coord, Point2D& pixel)
{
	auto* record = YR::ECS::visibleDrawInput;
	if (!record) return TacticalMap->Coord_To_Pixel(coord, pixel);
	const auto anchor = YR::ECS::SpatialPosition::Read(subject);
	if (record->Matches(TargetTracker, subject.ID, int(subject.RTTI), anchor.point,
		anchor.layer.deck, CurrentBattleView(), TacticalMap->TacPixelX, TacticalMap->TacPixelY,
		TacticalDimensions.Width, TacticalDimensions.Height, displayLayerRevision)) {
		return record->ProjectAnchor(coord, pixel, [](const Coord& world, Point2D& out) {
			return TacticalMap->Coord_To_Pixel(world, out);
		});
	}
	return TacticalMap->Coord_To_Pixel(coord, pixel);
}
#endif

// FUNCTION: GAMEMD 0x005F4730
Rect ObjectClass::Get_Visual_Rect(void) const
{
	Point2D point;
#if defined(YR_X64_DX11)
	YR::Display::ProjectObject(*this, Render_Coord(), point);
#else
	TacticalMap->Coord_To_Pixel(Render_Coord(), point);
#endif

	SHPStruct const * shape = (SHPStruct const *)Get_Image_Data();
	if (shape == NULL) {
		return(RECT_NONE);
	}

	Rect shape_rect = shape->GetFrameBounds(0);
	Rect visual_rect(
		point.X + shape_rect.X - shape->Width/2,
		point.Y + shape_rect.Y - shape->Height/2,
		shape_rect.Width,
		shape_rect.Height);

	if (TacticalRect.Is_Overlapping(visual_rect + TacticalRect.TopLeft)) {
		return(visual_rect);
	}

	return(RECT_NONE);
}

// FUNCTION: GAMEMD 0x005F4870
Rect ObjectClass::Get_Render_Rect(void)
{
	Point2D drawpoint;
#if defined(YR_X64_DX11)
	YR::Display::ProjectObject(*this, Render_Coord(), drawpoint);
#else
	TacticalMap->Coord_To_Pixel(Render_Coord(), drawpoint);
#endif

	SHPStruct const * sdata = (SHPStruct const *)Class_Of()->Get_Image_Data();
	if (sdata == NULL) {
		return(RECT_NONE);
	}
	int frame = 0;
	BuildingClass * bptr = (BuildingClass *)this;
	if (RTTI == RTTI_BUILDING && bptr->Class->IsFirestormWall) {
		frame = 15;
	}

	Rect rect1 = sdata->GetFrameBounds(frame);
	Rect rect2 = sdata->GetFrameBounds(frame + (sdata->Count / 2));

	int width = sdata->Width;
	int height = sdata->Height;

	Rect a = Union(rect1, rect2);

	if (RTTI == RTTI_BUILDING && bptr->Class->BibShape) {
		Rect rect2 = ((SHPStruct const *)bptr->Class->BibShape)->GetFrameBounds(0);
		a = Union(a, rect2);
	}

	Rect result(drawpoint.X + a.X - width / 2, drawpoint.Y + a.Y - height / 2, a.Width, a.Height);
	return(result);
}

// FUNCTION: GAMEMD 0x005F4B10
bool ObjectClass::Render(Rect & cliprect, bool forced, bool extras_only) const
{
	Point2D point;

	if (Debug_Map || !MainWindow || (forced || IsToDisplay) && !IsInLimbo) {
		IsToDisplay = false;

#if defined(YR_X64_DX11)
		const auto coord = YR::Display::AnimationProjectionScope::TakeOrRenderCoord(*this);
		if (YR::Display::RenderEffectScope::Project(this, coord, point) ||
			YR::Display::ProjectObject(*this, coord, point) || RTTI == RTTI_PARTICLESYSTEM
#else
		if (TacticalMap->Coord_To_Pixel(Render_Coord(), point) || RTTI == RTTI_PARTICLESYSTEM
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			|| (RTTI == RTTI_ANIM && GameExtensions::Battle::ExtendFrame(*this,point.X,point.Y)
#if defined(YR_X64_DX11)
				&& YR::Display::EffectCurrent(this)
#endif
			)
#endif
		) {

			cliprect = Intersect(cliprect, TacticalRect);

			if (cliprect.X > TacticalRect.X) {
				point.X += TacticalRect.X - cliprect.X;
			}

			if (cliprect.Y > TacticalRect.Y) {
				point.Y += TacticalRect.Y - cliprect.Y;
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Environment::cones && !extras_only &&
				(RTTI==RTTI_UNIT || RTTI==RTTI_INFANTRY || RTTI==RTTI_AIRCRAFT || RTTI==RTTI_BUILDING))
				GameExtensions::Environment::Draw(*static_cast<const TechnoClass*>(this),cliprect);
			if (FrameCost::active || FrameCost::Local::level >= 3 ||
				(FrameCost::Local::level == 2 && (RTTI == RTTI_PARTICLE || RTTI == RTTI_PARTICLESYSTEM))) {
				using namespace FrameCost;
				Stage stage;
				switch (RTTI) {
				case RTTI_UNIT: case RTTI_INFANTRY: case RTTI_AIRCRAFT:
					stage = DrawUnits; Add(UnitDraws); break;
				case RTTI_ANIM: stage = DrawAnims; Add(AnimDraws); break;
				case RTTI_PARTICLE: case RTTI_PARTICLESYSTEM:
					stage = DrawParticles; Add(ParticleDraws); break;
				case RTTI_BUILDING: stage = DrawBuildings; Add(BuildingDraws); break;
				default: stage = DrawOther; Add(OtherDraws); break;
				}
				if (stage == DrawAnims) {
					const auto *type = static_cast<const AnimClass *>(this)->Type;
					FrameCost::ReplayScope scope(AnimReplay);
					FrameCost::CallTimer draw_cost(stage, RTTI_ANIM, type ? unsigned(type->HeapID) + 1 : 0);
					Draw_It(point, cliprect);
				} else if (stage == DrawOther) {
					FrameCost::ReplayScope scope(OtherReplay);
					FrameCost::CallTimer draw_cost(stage, unsigned(RTTI));
					Draw_It(point, cliprect);
				} else {
					FrameCost::Timer draw_cost(stage);
					Draw_It(point, cliprect);
				}
			} else
#endif
			Draw_It(point, cliprect);

			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005F4D10
void ObjectClass::Mark_For_Redraw(void)
{
	if (!IsToDisplay) {
		IsToDisplay = true;
		Map.Flag_To_Redraw();
	}
}

// FUNCTION: GAMEMD 0x005F4D30
bool ObjectClass::Limbo(void)
{
	if (GameActive && !IsInLimbo) {
#if defined(YR_X64_DX11)
		if (auto* motion = YR::ECS::RenderMotion::active) motion->Remove(ID);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (IsFalling && Is_Foot()) GameExtensions::Battle::Descent(*static_cast<FootClass*>(this),false);
#endif

		Unselect();

		Detach_All();

		Mark(MARK_UP);

		Map.Remove(this);

		AmbientSoundController.Stop();
		CustomSoundController.End();

		if (Class_Of() != NULL && Class_Of()->IsSentient && (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH || Fetch_ID() != -2)) {
			Logic.Remove(this);
		}

		if (Class_Of() != NULL && Class_Of()->AlphaImageData != NULL) {

			Point2D point;
			Coord coord = Center_Coord();
			TacticalMap->Coord_To_Pixel(coord, point);

			SHPStruct const * alpha = (SHPStruct const *)Class_Of()->AlphaImageData;
			point -= Point2D(alpha->Width/2, alpha->Height/2);

			TacticalMap->Register_Dirty_Area(Rect(point, alpha->Width, alpha->Height), true);
		}

		Hidden();
		IsInLimbo = true;
		IsToDisplay = false;
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005F4EC0
bool ObjectClass::Unlimbo(Coord const & coord, Dir256 )
{
	if (coord == COORD_NONE) {
		return(false);
	}

	if (GameActive && IsInLimbo && !IsDown) {
		if (ScenarioInit || Can_Enter_Cell(&Map[coord], FACING_NONE, -1, NULL, false) == MOVE_OK) {
			IsInLimbo = false;
			IsToDisplay = false;

			ObjectTypeClass const * objclass = Class_Of();
			Coord ucoord = coord;
			if (objclass != NULL) {
				ucoord = objclass->Coord_Fixup(coord);
			}
			Set_Coord(ucoord);

			if (Mark(MARK_DOWN)) {
				if (IsActive) {
					if (In_Which_Layer() != LAYER_NONE) {
						Map.Submit(this);
					}

					if (objclass != NULL) {

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (objclass->IsSentient && (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH || Fetch_ID() != -2)) {
							bool submit = RTTI != RTTI_TERRAIN;
							if (!submit) {
								const auto* terrain = static_cast<const TerrainTypeClass*>(objclass);
								submit = YR::ECS::TerrainTurn::OnPlacement(terrain->IsTiberiumSpawn, terrain->IsAnimated, [&] {
									if (!GameExtensions::Battle::Enabled(YR_B_TERRAIN_CYCLE)) return false;
									YR_BSceneV1 scene{};
									scene.flags = 2;
									return GameExtensions::Battle::Scene(YR_B_TERRAIN_CYCLE, YR_B_GROUND,
										Fetch_ID(), terrain->Fetch_Heap_ID(), {}, scene, 0, 0, 1) == 1;
								});
							}
							if (submit) Logic.Submit(this);
						}
#else
						if (objclass->IsSentient && (RTTI != RTTI_TERRAIN || (RTTI == RTTI_TERRAIN && ((TerrainTypeClass const *)objclass)->IsTiberiumSpawn)) && (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH || Fetch_ID() != -2)) {
							Logic.Submit(this);
						}
#endif

						if (objclass->AlphaImageData != NULL
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
							&& GameExtensions::Battle::AllowAlpha(*this)
#endif
						) {

							Point2D point;
							Coord center = Center_Coord();
							TacticalMap->Coord_To_Pixel(center, point);
							point += Point2D(TacticalMap->TacPixelX, TacticalMap->TacPixelY);

							SHPStruct const * alpha = (SHPStruct const *)Class_Of()->AlphaImageData;
							point -= Point2D(alpha->Width/2, alpha->Height/2);

							new AlphaShapeClass(this, point.X, point.Y);

							if (!ScenarioInit) {
								Point2D dpoint = point - Point2D(TacticalMap->TacPixelX, TacticalMap->TacPixelY);
								TacticalMap->Register_Dirty_Area(Rect(dpoint, alpha->Width, alpha->Height), true);
							}
						}
					}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// Building lights enter the map without an ObjectTypeClass.
					if (objclass && objclass->UseLineTrail) {
#else
					if (Class_Of()->UseLineTrail) {
#endif
						LineTrailer = new LineTrail();
						if (LineTrailer) {
							RGBClass color = Rule->LineTrailColorOverride;
							if (color.Get_Red() == 0 && color.Get_Green() == 0 && color.Get_Blue() == 0) {
								RGBClass c = Class_Of()->LineTrailColor;
								LineTrailer->Color = c;
							} else {
								RGBClass c = Rule->LineTrailColorOverride;
								LineTrailer->Color = c;
							}
							LineTrailer->Set_Decrement(Class_Of()->LineTrailColorDecrement);
							LineTrailer->Owner = this;
						}
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (IsFalling && Is_Foot()) GameExtensions::Battle::Descent(*static_cast<FootClass*>(this),true);
#endif
				}
				return(true);
			} else {
				IsInLimbo = true;
			}
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005F5230
void ObjectClass::Detach(AbstractClass const * target, bool all)
{
	if (Tag == target) {
		if (Tag) {
			Tag->AttachCount--;
			Tag = NULL;
		}
	}

	if (all) {
		if (target == Next) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Cargo owns the splice and the corresponding seat count.
			if (target && !ObjectLinks::IsPassenger(this)) {
#else
			if (target) {
#endif
				Next = Next->Next;
			}
		}
	}

	if (target == Parachute) {
		Parachute = NULL;
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Other partial detachments (e.g. entering a tunnel) must still deselect.
// Scope this exception to the exact object across virtual Detach_All calls.
static const TechnoClass* CloakDetach = nullptr;

bool YR::View::DetachingForCloak(const TechnoClass& object)
{
	return CloakDetach==&object;
}

void YR::View::DetachForCloak(TechnoClass& object)
{
	const auto* previous = CloakDetach;
	CloakDetach = &object;
	object.Detach_All(false);
	CloakDetach = previous;
}
#endif

// FUNCTION: GAMEMD 0x005F5280
void ObjectClass::Detach_All(bool all)
{
	Clear_Line_Trail();

	HouseClass * owner = Owner_HouseClass();
	bool sensed = false;
	bool unselect = false;

	if (all) {
		unselect = true;
	} else {
		if (Is_Techno()) {
			if (((TechnoClass *)this)->Is_Sensed_By_Player()) {
				sensed = true;
			}
		}
		if (!(owner != NULL && (owner->Is_Player_Control() || sensed))) {
			unselect = true;
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unselect && (all || CloakDetach!=this || !IsSelected || !YR::View::SharesCloak(*CloakDetach))) {
#else
	if (unselect) {
#endif
		Unselect();
	}

	if (Map.Object_To_Follow() == this) {
		Map.Set_To_Follow(NULL);
	}

	Detach_This_From_All(this, all);
}

// FUNCTION: GAMEMD 0x005F5320
RadioMessageType ObjectClass::Receive_Message(RadioClass *, RadioMessageType message, RadioMessageParam & )
{
	switch (message) {
		case RADIO_REDRAW:
			Mark(MARK_CHANGE);
			return(RADIO_ROGER);

		case RADIO_NEED_REPAIR:
			if (HealthRatio >= Rule->ConditionGreen) {
				return(RADIO_NEGATIVE);
			}
			return(RADIO_ROGER);

		default:
			break;
	}
	return(RADIO_STATIC);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
// Record just this hull write before 606 or death callbacks can change HP
// again. Publish on return as in HouseCounterHooks::Damage. Each nested
// write owns its own amount, without walking a stack of earlier hits.
struct HullCounterChange {
	using Identity=YR::Common::Combat::Engine::Identity;
	Identity actor,recipient;
	TechnoClass* source=nullptr;
	TechnoClass* target=nullptr;
	HouseClass *owner=nullptr,*other=nullptr;
	const WarheadTypeClass* head=nullptr;
	int delta=0;
	HullCounterChange(ObjectClass& victim,const WarheadTypeClass* wh,TechnoClass* from,HouseClass* house)
	{
		if (!wh || (!GameExtensions::Counters::Active(YR_CT_DAMAGE) && !GameExtensions::Counters::Active(YR_CT_HEAL)) ||
			!victim.Is_Techno()) return;
		// A shield-break trigger can change ownership or retire the source.
		target=static_cast<TechnoClass*>(&victim);
		owner=from && from->House ? from->House : house;
		other=target->House;
		head=wh;
	}
	void Record(int before,TechnoClass* from)
	{
		if (!target || before<=0) return;
		const int amount=before-(std::max)(0,target->Strength);
		if (!amount || !GameExtensions::Counters::Active(amount>0 ? YR_CT_DAMAGE : YR_CT_HEAL)) return;
		delta=amount;
		source=from;
		recipient=Identity(target);
		actor=source==target ? recipient : Identity(source);
	}
	~HullCounterChange()
	{
		if (!delta) return;
		auto* victim=recipient.Matches(target) ? target : nullptr;
		auto* from=source==target ? victim : actor.Matches(source) ? source : nullptr;
		GameExtensions::Counters::Run(delta>0 ? YR_CT_DAMAGE : YR_CT_HEAL,owner,head->Name(),
			from,victim,std::abs(delta),other);
	}
};

struct NativeHullHit {
	ObjectClass& object;
	TechnoClass*& source;
	const WarheadTypeClass* warhead;
	int distance;
	GameExtensions::Obs::ShieldHit* pending;
	YR::Common::Combat::HealthChange* settled;
	HullCounterChange& credit;

	bool Relative() const { return warhead && warhead->Uses_Relative_Damage(); }
	bool Techno() const { return object.Is_Techno(); }
	int Convert(int amount) const { return warhead->Relative_Damage(object,amount); }
	int Armor(int amount) const { return Modify_Damage(amount,warhead,object.Class_Of()->Armor,distance); }
	bool BuildingMinimum() const {
		return object.RTTI==RTTI_BUILDING && warhead && Scen && Rule && !Scen->Special.IsInert &&
			!static_cast<BuildingClass&>(object).Class->CanC4;
	}

	bool ApplyEvasion(int& damage) const {
		if (!pending) return true;
		auto& victim=static_cast<TechnoClass&>(object);
		// Only residual hull damage reaches this point. Spending the last
		// charge can detonate an expiry weapon and retire either endpoint.
		const YR::Common::Combat::Engine::EffectRecipient recipient(&victim);
		const YR::Common::Combat::Engine::HitSource attacker(source);
		damage=GameExtensions::Obs::HullDamage(victim,*pending,damage);
		if (!recipient.LiveRecipient(&victim)) return false;
		attacker.Refresh(source,victim);
		return true;
	}

	int Health() const { return object.Strength; }
	int Maximum() const { return object.Class_Of()->MaxStrength; }
	bool Heal(unsigned amount,int maximum) const {
		const auto change=YR::Common::Combat::Engine::Heal(object,amount,maximum);
		if (settled) *settled=change;
		if (change.Delta()) credit.Record(change.before,source);
		return change.Delta()!=0;
	}
	bool Credit(int previous) const { return GameExtensions::CreditHealthChange(source,object,previous); }
	int FlashDuration() const { return warhead ? warhead->FlashDuration : 0; }
	void Flash(int frames) const { object.Clicked_As_Target(frames); }

	bool Cull() const {
		if (!warhead || !warhead->Culling) return false;
		// UpdateSquid already rolled before entering its fallback damage path.
		const auto* parasite=source && (source->AbstractFlags & 4)
			? static_cast<FootClass*>(source)->ParasiteImUsing : nullptr;
		return (!parasite || parasite->Victim!=&object || parasite->GrappleState!=4) &&
			warhead->Should_Cull(object,source);
	}
	bool PreventKill() const {
		return Techno() && ((warhead && GameExtensions::WarheadPolicy::SuppressKill(warhead)) ||
			GameExtensions::PhobosUnkillable(static_cast<TechnoClass&>(object)));
	}
	void Set(int health) const {
		YR::Common::Combat::Engine::SetHealth(object,health,YR::Common::Combat::Change::Damage);
	}
	bool CanCrawl() const {
		if (object.RTTI!=RTTI_INFANTRY) return false;
		const auto& infantry=static_cast<InfantryClass&>(object);
		return infantry.Class->IsCyborg && !infantry.IsProne;
	}
	void Explode() const {
		// Null art still follows native animation registration and deferred deletion.
		new AnimClass(Rule->InfantryExplode,object.Get_Coord(),0,1,ShapeFlags_Type(0x600),0,false);
	}
	void Crawl() const {
		auto& infantry=static_cast<InfantryClass&>(object);
		infantry.IsProne=true;
		infantry.Do_Action(DO_CRAWL,true);
	}
};

struct NativeHullEvents {
	static constexpr auto Yellow=TEVENT_ENTER_YELLOW,YellowAny=TEVENT_ENTER_YELLOW_ANY;
	static constexpr auto Red=TEVENT_ENTER_RED,RedAny=TEVENT_ENTER_RED_ANY;
	static constexpr auto First=TEVENT_FIRST_DAMAGED,FirstAny=TEVENT_FIRST_DAMAGED_ANY;
	static constexpr auto Attacked=TEVENT_ATTACKED,AttackedBy=TEVENT_ATTACKED_BY;
	using Ares=YR::ECS::HullEvents::Ares;
	ObjectClass& object;
	TechnoClass*& source;
	const WarheadTypeClass* warhead;
	HouseClass* killer;
	YR::Common::Combat::Engine::HitWatch identities{};

	bool Active() const { return object.IsActive; }
	bool Tagged() const { return object.Tag!=nullptr; }
	bool Sourced() const { return source!=nullptr; }
	int Health() const { return object.Strength; }
	bool Settled() const {
		return object.Is_Techno() && static_cast<const TechnoClass&>(object).DestructionSettled;
	}
	bool Credit(int previous) {
		auto* owner=source ? source->House : nullptr;
		if (!GameExtensions::CreditDamage(source,object,previous,warhead,killer)) return false;
		YR::Common::Combat::Engine::HitSource::RevokeTransfer(source,owner,&killer);
		return true;
	}
	void Watch() { identities.Start(object,source); }
	bool Refresh() { return identities.Resume(object,source,&killer); }
	bool WasFull(int before) const {
		const auto* type=object.Class_Of();
		return type && before==type->MaxStrength;
	}
	void Spring(TEventType event,bool withSource) const {
		object.Spring_Tag(event,&object,CELL_NONE,false,withSource ? source : nullptr);
	}
	HouseClass* Actor() const { return source ? source->House : nullptr; }
	HouseClass* Killer() const { return killer; }
	void DamageEvent(Ares event,HouseClass* actor) const {
		AresTriggers::DamageEvent(object,int(event),actor,event==Ares::DamageAny ? nullptr : source);
	}
	bool Provokes() const {
		return GameExtensions::Battle::Provokes(YR_B_RESPONSE_TAG,object,source,warhead);
	}
	void Death() const { YR::Common::Combat::Engine::CreditDeath(object,source,killer); }
	void Detach() const { object.Detach_All(true); }
	void Redraw() const { if (object.IsSelected) object.Mark(MARK_CHANGE); }
};
} // namespace
#endif

// FUNCTION: GAMEMD 0x005F5390
ResultType ObjectClass::Take_Damage(int & damage, int distance, WarheadTypeClass const * warhead, TechnoClass * source, bool forced, bool, HouseClass * killer)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Direct base calls (including non-virtual scripted hits) bypass TechnoClass.
	if (!forced && warhead && Is_Techno() && GameExtensions::Shield::enabled && damage && IsActive && Strength>0 &&
		GameExtensions::Shield::PrepareReceipt(*static_cast<TechnoClass*>(this)) &&
		!GameExtensions::Shield::Receive(*static_cast<TechnoClass*>(this),source,*warhead,damage,distance,killer))
		return RESULT_ALREADY_DESTROYED;
	return Take_Hull_Damage(damage,distance,warhead,source,forced,killer,nullptr);
}
ResultType ObjectClass::Take_Hull_Damage(int& damage,int distance,const WarheadTypeClass* warhead,
	TechnoClass* source,bool forced,HouseClass* killer,GameExtensions::Obs::ShieldHit* pending,
	YR::Common::Combat::HealthChange* settled)
{
	// Each invocation reports only its own write. Nested weapons and triggers
	// have independent results, even if this hit leaves the hull untouched.
	if (settled) *settled={Strength,Strength,YR::Common::Combat::Change::Set};
#endif
	ResultType result = RESULT_NONE;
	int oldstrength = Strength;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (oldstrength<=0 || !IsActive) return RESULT_ALREADY_DESTROYED;
#endif

	if (oldstrength > 0 && damage != 0 && (forced || !Class_Of()->IsImmune)) {
		int maxstrength = Class_Of()->MaxStrength;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		using YR::ECS::HullHit;
		HullCounterChange credit(*this,warhead,source,killer);
		NativeHullHit hit{*this,source,warhead,distance,pending,settled,credit};
		const auto outcome=HullHit::Resolve(hit,damage,oldstrength,maxstrength,distance,forced);
		if (outcome==HullHit::Result::Removed) return RESULT_ALREADY_DESTROYED;
		if (outcome==HullHit::Result::Complete) return RESULT_NONE;
#else
		if (!forced) {
			damage = Modify_Damage(damage, warhead, Class_Of()->Armor, distance);
		}
		if (this && RTTI == RTTI_BUILDING && !((RTTI == RTTI_BUILDING) ? (BuildingClass *)this : (BuildingClass *)NULL)->Class->CanC4) {
			int clamped = damage;
			if (clamped < 1) {
				clamped = 1;
			}
			damage = clamped;
		}
		if (damage == 0) return(RESULT_NONE);

		if (damage < 0) {
			int oldstrength = Strength;
			Strength -= damage;
			if (Strength > maxstrength) {
				Strength = maxstrength;
			}
			if (oldstrength != Strength) {
				Clicked_As_Target(7);
			}
			return(RESULT_NONE);
		}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		using YR::ECS::HullDamage;
		const auto loss=HullDamage::Resolve(hit,damage,oldstrength,maxstrength,Rule->ConditionRed,forced);
		damage=loss.amount;
		const auto severity=loss.Commit(hit,forced);
		result=severity==HullDamage::Severity::Major ? RESULT_MAJOR :
			severity==HullDamage::Severity::Half ? RESULT_HALF : RESULT_LIGHT;
		if (settled) *settled={oldstrength,Strength,YR::Common::Combat::Change::Damage};
		credit.Record(oldstrength,source);
		using YR::ECS::HullEvents;
		NativeHullEvents events{*this,source,warhead,killer};
		const auto end=HullEvents::Resolve(events,oldstrength,severity);
		if (end==HullEvents::Result::Removed) return RESULT_ALREADY_DESTROYED;
		if (end==HullEvents::Result::Destroyed) return RESULT_DESTROYED;
#else
		result = RESULT_LIGHT;

		if (oldstrength > damage) {

			if (oldstrength >= (maxstrength >> 1) && (oldstrength-damage) < (maxstrength >> 1)) {
				result = RESULT_HALF;
			}
		} else {
			damage = oldstrength;
		}

		if (oldstrength > maxstrength * Rule->ConditionRed && (oldstrength - damage) < maxstrength * Rule->ConditionRed) {
			result = RESULT_MAJOR;
		}

		Strength = oldstrength - damage;

		if (Strength <= 0 && RTTI == RTTI_INFANTRY && !forced) {
			InfantryClass * inf = (InfantryClass*)this;
			if (inf->Class->IsCyborg && !inf->IsProne) {
				new AnimClass(Rule->InfantryExplode, Get_Coord(), 0, 1, ShapeFlags_Type(0x600), 0, false);
				int strength = inf->Class->MaxStrength;
				strength *= 0.25;
				Strength = strength;
				if (strength <= 1)	{
					strength = 1;
				}
				Strength = strength;
				inf->IsProne = true;
				inf->Do_Action(DO_CRAWL, true);
				result = RESULT_MAJOR;
			}
		}

		int pretag_strength = Strength;
		if (result == RESULT_HALF) {
			if (source && Tag != NULL) Tag->Spring(TEVENT_ENTER_YELLOW, this);

			if (IsActive) {
				if (Tag != NULL) Tag->Spring(TEVENT_ENTER_YELLOW_ANY, this);
			} else {
				return(RESULT_ALREADY_DESTROYED);
			}
		}

		if (IsActive) {
			if (result == RESULT_MAJOR) {
				if (source && Tag != NULL) Tag->Spring(TEVENT_ENTER_RED, this);

				if (IsActive) {
					if (Tag != NULL) Tag->Spring(TEVENT_ENTER_RED_ANY, this);
				} else {
					return(RESULT_ALREADY_DESTROYED);
				}
			}
		}

		if (IsActive) {
			if (Strength != oldstrength && Class_Of() != NULL && oldstrength == Class_Of()->MaxStrength) {
				if (source && Tag != NULL) Tag->Spring(TEVENT_FIRST_DAMAGED, this);
				if (Tag != NULL && IsActive) Tag->Spring(TEVENT_FIRST_DAMAGED_ANY, this);

				if (Tag != NULL) {
					if (IsActive) {
						if (source) Tag->Spring(TEVENT_FIRST_DAMAGED_ANY, this, CELL_NONE, false, source);
					} else {
						return(RESULT_ALREADY_DESTROYED);
					}
				}
			}
		} else {
			return(RESULT_ALREADY_DESTROYED);
		}

		if (IsActive && (pretag_strength <= 0 || Strength > 0)) {

			if (IsActive) {
				if (Strength == 0) {
					HouseClass * source_house = NULL;
					if (source) {
						source_house = source->House;
					}
					if (killer != NULL && (source == NULL || killer != source_house)) {
						Record_The_Kill(killer);
					} else {
						RegisterDestruction(source);
					}
					result = RESULT_DESTROYED;
					Detach_All(true);
				}
			}

			if (IsActive) {
				if (source) {
					if (Tag && result != RESULT_DESTROYED) {
						Tag->Spring(TEVENT_ATTACKED, this, CELL_NONE, 0, source);
					}
				}
			}

			if (IsActive
			) {
				if (source) {
					if (Tag && result != RESULT_DESTROYED) {
						Tag->Spring(TEVENT_ATTACKED_BY, this, CELL_NONE, 0, source);
					}
				}
			}

			if (IsActive) {
				if (result != RESULT_NONE && IsSelected) {
					Mark(MARK_CHANGE);
				}
			}
		} else {
			return(RESULT_ALREADY_DESTROYED);
		}
#endif
	}

	return(result);
}

// FUNCTION: GAMEMD 0x005F5850
bool ObjectClass::Mark(MarkType mark)
{
	if (!IsInLimbo) {

		if (mark == MARK_CHANGE) {
			if (IsToDisplay) return(false);
			if (IsDown) {
				Mark_For_Redraw();
				return(true);
			}
			return(false);
		}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		// These unused threat lookups require an owner even during removal.
		if (RTTI != RTTI_BUILDING || !((BuildingClass *)this)->Class->ToTile || mark != MARK_UP) {
			TechnoClass * tech = Dynamic_Cast<TechnoClass *>(this);
			if (tech != NULL) {
				int threat = tech->Risk();
				HousesType house = tech->Owner();
				Cell cell = Get_Cell();
			}
		}
#endif

		if ((mark == MARK_DOWN || mark == MARK_DOWN_FORCED) && !IsDown) {
			IsDown = true;
			Mark_For_Redraw();
			return(true);
		}

		if (mark == MARK_UP && IsDown) {
			IsDown = false;
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005F5930
bool ObjectClass::Revealed(HouseClass * house)
{
	return(house != NULL);
}

// FUNCTION: GAMEMD 0x005F5940
bool ObjectClass::Paradrop(Coord const & coord)
{
	CellClass * cellptr;
	AnimClass * anim;

	if (Map.In_Local_Radar(coord)) {
		IsFalling = true;
		cellptr = &Map[coord];
		if (cellptr != NULL) {
			bool ok = true;
			if (cellptr->IsUnderBridge) {
				IsOnBridge = true;
				if (!cellptr->IsBridgeTraversable) {
					ok = false;
				}
			}
			if (ok) {
				if (Is_Techno()) {
					MZoneType mz = Techno_Type_Class()->MZone;
					Cell cell = coord.As_Cell();
					ok = cellptr->Is_Clear_To_Move(Techno_Type_Class()->Speed, false, false, Map.Get_Cell_Zone(&cell, mz, IsOnBridge), mz, -1, true);
				}
				if (ok && Unlimbo(coord, (Dir256)0x80)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (Is_Foot()) static_cast<FootClass*>(this)->IsParadropping = true;
#endif
					Set_Coord(coord);

					if (Fetch_RTTI() == RTTI_BULLET) {
						anim = new AnimClass(Rule->BombParachute, coord, 0, 1, (ShapeFlags_Type)0x600, 0, false);
					} else {
						Coord drop = coord;
						drop.Z += 75;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						const auto *chute = AresDrop::Chute(Owner_HouseClass(), Is_Techno() ? Techno_Type_Class() : nullptr);
						anim = chute ? new AnimClass(chute, drop, 0, 1, (ShapeFlags_Type)0x600, 0, false) : nullptr;
#else
						anim = new AnimClass(Rule->Parachute, drop, 0, 1, (ShapeFlags_Type)0x600, 0, false);
#endif
						Parachute = anim;
					}
					if (anim != NULL) {
						anim->Attach_To(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!anim->Owner) anim->Owner=Owner_HouseClass();
						if (Fetch_RTTI()!=RTTI_BULLET && anim->Type && anim->Type->ShouldUseCellDrawer) {
#else
						if (Fetch_RTTI() != RTTI_BULLET) {
#endif
							anim->LightConvert = GetRemapColour();
							anim->TintColor = Get_Cell_Ptr()->Brightness;
						}
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					// Infantry already issues its native order in InfantryClass::Paradrop.
					if (Fetch_RTTI()==RTTI_UNIT && GameExtensions::Battle::Enabled(YR_B_SPECIAL_RULE)) {
						auto* unit=static_cast<UnitClass*>(this);
						auto mission=GameExtensions::Battle::Special::Landing(*unit,MISSION_NONE);
						if (mission!=MISSION_NONE) unit->QueueMission(mission,false);
					}
#endif
					return(true);
				}
			}
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005F5B50
bool ObjectClass::Attach_Tag(TagClass * tag)
{
	if (Tag != NULL) {
		TagClass * tptr = Tag;
		tptr->AttachCount--;
		Tag = NULL;
	}

	if (tag) {
		Tag = tag;
		tag->AttachCount++;
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005F5B90
Cell const * ObjectClass::Occupy_List(bool placement) const
{
	static Cell const _list[] = {REFRESH_EOL};

	if (Class_Of() == NULL) {
		return(_list);
	}

	return(Class_Of()->Occupy_List(placement));
}

// SYNTHETIC: GAMEMD 0x005F5C10 SYMBOL
// _$E160

// FUNCTION: GAMEMD 0x005F5C20
BuildingClass * ObjectClass::Who_Can_Build_Me(bool intheory, bool legal) const
{
	return(Class_Of()->Who_Can_Build_Me(intheory, legal, false, Owner_HouseClass()));
}

// FUNCTION: GAMEMD 0x005F5C60
double ObjectClass::Get_Health_Ratio(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return YR::Common::Combat::ReadHealth(*this).Ratio();
#else
	return((double)Strength / Class_Of()->MaxStrength);
#endif
}

// FUNCTION: GAMEMD 0x005F5C80
void ObjectClass::Set_Health_Ratio(double health)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Round once before storing health. Even 29/100 can scale back to just below 29.
	const double scaled = health > 0 ? Class_Of()->MaxStrength * health : 0.;
	const int value = scaled >= INT_MAX ? INT_MAX : scaled <= INT_MIN ? INT_MIN : static_cast<int>(scaled + 0.5);
	YR::Common::Combat::Engine::SetHealth(*this, health > 0 && !value ? 1 : value);
#else
	if (health > 0) {
		Strength = (int)(Class_Of()->MaxStrength * health);
		if (Strength == 0) Strength = 1;
	} else {
		Strength = 0;
	}
#endif
}

// FUNCTION: GAMEMD 0x005F5CD0
bool ObjectClass::Is_Red_HP(void) const
{
	return(HealthRatio <= Rule->ConditionRed && Strength > 0);
}

// FUNCTION: GAMEMD 0x005F5D20
bool ObjectClass::Is_Yellow_HP(void) const
{
	return(HealthRatio > Rule->ConditionRed && HealthRatio <= Rule->ConditionYellow);
}

// FUNCTION: GAMEMD 0x005F5D90
bool ObjectClass::Is_Green_HP(void) const
{
	return(HealthRatio > Rule->ConditionYellow);
}

// FUNCTION: GAMEMD 0x005F5DD0
HealthState ObjectClass::GetHealthStatus(void) const
{
	if (Is_Red_HP()) {
		return(HEALTH_RED);
	}
	if (Is_Yellow_HP()) {
		return(HEALTH_YELLOW);
	}
	return(HEALTH_GREEN);
}

// FUNCTION: GAMEMD 0x005F5E80
HRESULT STDMETHODCALLTYPE ObjectClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ObjectLinks::Restoring(this);
#endif
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		Swizzle_Pointer(&YR_RAW_LINK(Next));
		Swizzle_Pointer(&YR_RAW_LINK(Tag));
		Swizzle_Pointer(&AttachedBomb);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&unknown_18);
#else
		Swizzle_Pointer((void **)&unknown_18);
#endif
		Swizzle_Pointer(&YR_RAW_LINK(Parachute));
		AmbientSoundController.Init();
		CustomSoundController.Init();
		LineTrailer = NULL;
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x005F5F00
int ObjectClass::Get_Cell_Height(void) const
{
	CellClass * cell = Get_Cell_Ptr();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return YR::ECS::SpatialLayer{IsOnBridge}.Level(cell->Height);
#else
	return(cell->Height + (IsOnBridge ? BRIDGE_CELL_HEIGHT : 0));
#endif
}

// FUNCTION: GAMEMD 0x005F5F30
int ObjectClass::Get_Height(void) const
{
	return(Position.Z);
}

// FUNCTION: GAMEMD 0x005F5F40
int ObjectClass::Get_Height_AGL(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto p = YR::ECS::SpatialPosition::Read(*this);
	return p.layer.Relative(p.point.Z, Map.Get_Height_GL(p.point));
#else
	int height = Position.Z - Map.Get_Height_GL(PositionCoord);
	if (IsOnBridge) {
		height -= BRIDGE_LEPTON_HEIGHT;
	}
	return(height);
#endif
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
// Height changes retain the existing occupancy transaction, including
// repeated heights. Sample the ground after MARK_UP, as in the native path.
void Store_Object_Height(ObjectClass& object, int height, bool relative)
{
	const bool marked = object.IsDown;
	if (marked) object.Mark(MARK_UP);
	if (relative) height += Map.Get_Height_GL(object.Position);
#if defined(YR_X64_DX11)
	// A refused MARK_UP leaves a placed slot with no subsequent down
	// notification. The height write still changes its selection pixel.
	if (object.IsDown && object.Position.Z != height && object.RTTI == RTTI_BUILDING)
		YR::ECS::BuildingPositionChanged(Buildings, &object);
#endif
	YR::ECS::SpatialWrite{object.Position}.Height(height);
#if defined(YR_X64_DX11)
	if (auto* motion = YR::ECS::RenderMotion::active)
		motion->Write(object.ID, object.Position, object.IsOnBridge);
#endif
	if (marked) object.Mark(MARK_DOWN);
}
}
#endif

// FUNCTION: GAMEMD 0x005F5FA0
void ObjectClass::Set_Height_AGL(int height)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Store_Object_Height(*this, YR::ECS::SpatialLayer{IsOnBridge}.AboveTerrain(height), true);
#else
	if (IsOnBridge) {
		height += BRIDGE_LEPTON_HEIGHT;
	}
	if (IsDown) {
		Mark(MARK_UP);
		Position.Z = height + Map.Get_Height_GL(PositionCoord);
		Mark(MARK_DOWN);
	} else {
		Position.Z = height + Map.Get_Height_GL(PositionCoord);
	}
#endif
}

// FUNCTION: GAMEMD 0x005F6060
void ObjectClass::Set_Height(int z)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Store_Object_Height(*this, z, false);
#else
	if (IsDown) {
		Mark(MARK_UP);
		Position.Z = z;
		Mark(MARK_DOWN);
	} else {
		Position.Z = z;
	}
#endif
}

// FUNCTION: GAMEMD 0x005F60A0
void ObjectClass::Set_Occupy_Bit(Coord const & coord)
{
	if (Map.Get_Height_GL(coord) + BRIDGE_LEPTON_HEIGHT <= coord.Z && Map[coord].IsUnderBridge) {
		Map[coord].BridgeFlag.Occupy.Monolith = true;
	} else {
		Map[coord].Flag.Occupy.Monolith = true;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::RuleViews::WatchOccupation(Map[coord]);
#endif
}

// FUNCTION: GAMEMD 0x005F6120
void ObjectClass::Clear_Occupy_Bit(Coord const & coord)
{
	if (Map.Get_Height_GL(coord) + BRIDGE_LEPTON_HEIGHT <= coord.Z && Map[coord].IsUnderBridge) {
		Map[coord].BridgeFlag.Occupy.Monolith = false;
	} else {
		Map[coord].Flag.Occupy.Monolith = false;
	}
}

// FUNCTION: GAMEMD 0x005F61A0
VoxelDataStruct::~VoxelDataStruct(void)
{
	delete VoxLib;
	VoxLib = NULL;
	delete MotLib;
	MotLib = NULL;
}

// FUNCTION: GAMEMD 0x005F61F0
bool ObjectClass::operator < (ObjectClass const & object) const
{
	return(Sort_Y() < object.Sort_Y());
}

// FUNCTION: GAMEMD 0x005F6220
bool ObjectClass::operator > (ObjectClass const & object) const
{
	return((Sort_Y() > object.Sort_Y()) ? true : false);
}

// FUNCTION: GAMEMD 0x005F6250
void ObjectClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);

	if (Next != NULL) {
		crc(Next->Fetch_ID());
	}

	if (Tag != NULL) {
		crc(Tag->Fetch_ID());
	}

	crc(Strength);
	crc(IsDown);
	if (Session.Type == GAME_NORMAL || Session.Type == GAME_SKIRMISH) {
		crc(IsToDisplay);
		crc(IsSelected);
	}
	crc(IsInLimbo);
	crc(IsAnimAttached);
	crc(IsOnBridge);
	crc(IsFalling);
	crc(IsToExplode);
	crc(IsActive);
	crc(Position.X);
	crc(Position.Y);
	crc(Position.Z);
}

// FUNCTION: GAMEMD 0x005F6360
int ObjectClass::Distance(AbstractClass const * target) const
{
	if (target == NULL) {
		return(0);
	}
	int dist = Center_Coord().Distance_To(target->Center_Coord());
	BuildingClass * obj = target->RTTI == RTTI_BUILDING ? (BuildingClass *)target : NULL;
	if (obj) {
		dist -= ((obj->Class->Width() + obj->Class->Height()) * (CELL_LEPTON / 4));
		if (dist < 0) dist = 0;
	}
	return(dist);
}

// FUNCTION: GAMEMD 0x005F6440
int ObjectClass::Planar_Distance(AbstractClass const * target) const
{
	if (target == NULL) {
		return(0);
	}
	int dist = Point2D(Center_Coord()).Distance_To(Point2D(target->Center_Coord()));
	BuildingClass * obj = target->RTTI == RTTI_BUILDING ? (BuildingClass *)target : NULL;
	if (obj) {
		dist -= ((obj->Class->Width() + obj->Class->Height()) * (CELL_LEPTON / 4));
		if (dist < 0) dist = 0;
	}
	return(dist);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static int Relative_Distance_Squared(Coord const & center, Coord const & target)
{
	const auto dx = static_cast<std::int64_t>(center.X) - target.X;
	const auto dy = static_cast<std::int64_t>(center.Y) - target.Y;
	constexpr int max_distance = std::numeric_limits<int>::max();
	// An axis delta greater than floor(sqrt(INT_MAX)) already saturates the result.
	constexpr int max_axis_delta = 46340;
	if (dx < -max_axis_delta || dx > max_axis_delta ||
		dy < -max_axis_delta || dy > max_axis_delta) {
		return max_distance;
	}
	const auto distance = dx * dx + dy * dy;
	return distance > max_distance ? max_distance : static_cast<int>(distance);
}
#endif

// FUNCTION: GAMEMD 0x005F6500
int ObjectClass::Relative_Distance(AbstractClass const * target) const
{
	if (target == NULL) {
		return(0);
	}

	Coord center = Center_Coord();
	Coord target_center = target->Center_Coord();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Relative_Distance_Squared(center, target_center);
#else
	Point2D pt(center.X - target_center.X, center.Y - target_center.Y);
	return((pt.X * pt.X) + (pt.Y * pt.Y));
#endif
}

// FUNCTION: GAMEMD 0x005F6560
int ObjectClass::Relative_Distance(Coord const & coord) const
{
	Coord center = Center_Coord();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return Relative_Distance_Squared(center, coord);
#else
	Point2D pt(center.X - coord.X, center.Y - coord.Y);
	return((pt.X * pt.X) + (pt.Y * pt.Y));
#endif
}

// FUNCTION: GAMEMD 0x005F65A0
Coord ObjectClass::Center_Coord(void) const
{
	return(PositionCoord);
}

// FUNCTION: GAMEMD 0x005F65D0
void ObjectClass::Editor_Draw_It(Point2D const & point, Rect const & cliprect) const
{
	Draw_It(point, cliprect);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void ObjectClass::Transfer_Attached_Bomb(ObjectClass * destination)
{
	if (destination == NULL || destination == this || AttachedBomb == NULL || destination->AttachedBomb != NULL) return;
	destination->AttachedBomb = AttachedBomb;
	AttachedBomb->Target = destination;
	destination->BombVisible = BombVisible;
	AttachedBomb = NULL;
	BombVisible = false;
}
#endif

// FUNCTION: GAMEMD 0x005F65F0
void ObjectClass::Delete_Me(void)
{
#if defined(YR_X64_DX11)
	YR::Display::RenderEffectScope::Retire(this);
#endif
	if (AttachedBomb != NULL) {
		AttachedBomb->Disarm();
	}
	if (this != NULL && (AbstractFlags & 1)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto& actor=*static_cast<TechnoClass*>(this);
		if (actor.IsInLimbo && actor.HiddenTick!=TechnoClass::HiddenRole::None) {
			Logic.Remove(this);
			actor.HiddenTick=TechnoClass::HiddenRole::None;
		}
#endif
		((TechnoClass *)this)->Kill_Cargo(NULL);
	}
	Detach_This_From_All(this, true);
	Limbo();
	IsActive = false;
	ObjectsToDelete.Add(this);
}

// FUNCTION: GAMEMD 0x005F6690
bool ObjectClass::Is_Inactive(void) const
{
	return(IsActive==false);
}

// FUNCTION: GAMEMD 0x005F66A0
Rect Vector_Rect(DynamicVectorClass<ObjectClass *> const & list)
{
	Rect bounds(0, 0, 0, 0);

	if (list.Count() > 0) {
		bounds.X = list[0]->PositionCoord.X;
		bounds.Y = list[0]->PositionCoord.Y;

		for (int i = list.Count() - 1; i >= 0; i--) {
			Coord coord = list[i]->PositionCoord;
			int x = coord.X;
			int y = coord.Y;

			if (x < bounds.X) {
				bounds.Width += bounds.X - x;
				bounds.X = x;
			}
			if (y < bounds.Y) {
				bounds.Height += bounds.Y - y;
				bounds.Y = y;
			}
			if (x > bounds.X + bounds.Width) {
				bounds.Width = x - bounds.X;
			}
			if (y > bounds.Y + bounds.Height) {
				bounds.Height = y - bounds.Y;
			}
		}
	}
	return(bounds);
}

// FUNCTION: GAMEMD 0x005F6790
Coord Vector_Center(DynamicVectorClass<ObjectClass *> const & list)
{
	Coord center = Coord(0, 0, 0);
	int count = list.Count();
	for (int i = count - 1; i >= 0; i--) {
		center += list[i]->PositionCoord;
	}
	center.X /= count;
	center.Y /= count;
	center.Z /= count;
	return(center);
}

// FUNCTION: GAMEMD 0x005F6810
ObjectClass * Vector_Closest_Object(DynamicVectorClass<ObjectClass *> const & list, Coord const & coord)
{
	ObjectClass * closest = NULL;
	int mindist = 99999999;

	for (int i = list.Count() - 1; i >= 0; i--) {
		if (closest == NULL) {
			closest = list[i];
			mindist = coord.Distance_To(closest->PositionCoord);
		} else {
			int dist = Distance(coord, list[i]->PositionCoord);
			if (dist < mindist) {
				closest = list[i];
				mindist = dist;
			}
		}
	}
	return(closest);
}

#if defined(YR_X64_DX11)
void ObjectClass::Wake_Tactical_Marker() const noexcept
{
	if (auto* markers = YR::ECS::tacticalMarkers.get(); markers && markers->Active() && Is_Techno()) {
		markers->Wake(ID, Technos.Count(), [this](int i) { return Technos[i] == this; });
	}
}
#endif

// FUNCTION: GAMEMD 0x005F6940
void ObjectClass::Set_Coord(Coord const & coord)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool changed = YR::ECS::SpatialWrite{Position}.Store(coord, [this](int x, int y, int nx, int ny) {
#if defined(YR_X64_DX11)
		if (Layer == LAYER_GROUND) {
			YR::Display::groundView.Move(x, y, nx, ny, ID, [this](int slot, int count) noexcept {
				const auto& layer = DisplayClass::Layer[LAYER_GROUND];
				return layer.Count() == count && layer[slot] == this;
			});
		}
#endif
	});
	const auto kind = Fetch_RTTI();
	// Foot and height changes inside MARK_UP/DOWN already dirty on re-entry.
	if (changed && kind == RTTI_AIRCRAFT && IsDown && !IsInLimbo)
		ObjectClass::Mark_For_Redraw();
#if defined(YR_X64_DX11)
	if (changed && YR::ECS::RenderMotion::active)
		YR::ECS::RenderMotion::active->Write(ID, Position, IsOnBridge);
	// A limbo/marked-up building will invalidate when it enters the map.
	if (changed && kind == RTTI_BUILDING && IsDown) YR::ECS::BuildingPositionChanged(Buildings, this);
#endif
	if (kind == RTTI_UNIT) {
		const auto& carrier=*static_cast<const UnitClass*>(this);
		if (carrier.LiftedUnit>=0) GameExtensions::Units::RefreshPayloadIndex(carrier);
	}
#else
	Position = coord;
#endif
}

// FUNCTION: GAMEMD 0x005F6960
CellClass * ObjectClass::Get_Cell_Ptr(void) const
{
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
	Map[Get_Coord()];
#endif
	return(&Map[Get_Coord()]);
}

// FUNCTION: GAMEMD 0x005F69C0
Cell ObjectClass::Get_Target_Cell(void) const
{
	return(Destination_Coord().As_Cell());
}

// FUNCTION: GAMEMD 0x005F6A10
CellClass * ObjectClass::Get_Target_Cell_Ptr(void) const
{
	return(&Map[Destination_Coord().As_Cell()]);
}

// FUNCTION: GAMEMD 0x005F6A70
bool ObjectClass::Is_Moving_Onto_Bridge(TechnoClass * docker) const
{
	bool bridge = IsOnBridge;

	Coord destination = Destination_Coord(docker);
	int dest_height = Map.Get_Height_GL(destination);
	int current_height = Map.Get_Height_GL(PositionCoord);

	if (!IsOnBridge) {
		if (current_height - dest_height > 3 * LEVEL_LEPTON_H) {
			if (Map[destination].IsUnderBridge) {
				return(true);
			}
		}
	}

	if (IsOnBridge) {
		if (dest_height - current_height > 3 * LEVEL_LEPTON_H) {
			return(false);
		}
	}
	return(bridge);
}

// FUNCTION: GAMEMD 0x005F6B50
void ObjectClass::Set_Waypoint_Path(PathType path, char index)
{
}

// FUNCTION: GAMEMD 0x005F6B60
bool ObjectClass::On_Ground(void) const
{
	if (IsDown) {
		if (Get_Height_AGL() < LEVEL_LEPTON_H * 2) {
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005F6B90
bool ObjectClass::In_Air(void) const
{
	if (IsDown) {
		if (Get_Height_AGL() >= LEVEL_LEPTON_H * 2) {
			return(true);
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005F6BC0
TechnoTypeClass const * ObjectClass::Techno_Type_Class(void) const
{
	return(0);
}

// FUNCTION: GAMEMD 0x005F6BD0
int ObjectClass::Sort_Y(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Is_Techno()) return GameExtensions::Units::Parts::Sort(*static_cast<const TechnoClass*>(this),Render_Coord().Y+Render_Coord().X);
#endif
	return(Render_Coord().Y + Render_Coord().X);
}

// FUNCTION: GAMEMD 0x005F6C10
bool ObjectClass::Considered_Vehicle(void) const
{
	return(Get_Height_AGL() > -20);
}

// FUNCTION: GAMEMD 0x005F6C30
bool ObjectClass::CanBeSelected(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Is_Techno() && GameExtensions::Units::Parts::Transparent(*static_cast<const TechnoClass*>(this))) return false;
	if (!Session.MultiplayerObserver && IsDisguisedAs(PlayerPtr)) {
#else
	if (IsDisguisedAs(PlayerPtr)) {
#endif
		if (GetDisguiseHouse(true) == NULL) {
			return(false);
		}
	}
	return(Class_Of()->IsSelectable);
}

// FUNCTION: GAMEMD 0x005F6C70
bool ObjectClass::CanBeSelectedNow(void) const
{
	return(CanBeSelected());
}

// FUNCTION: GAMEMD 0x005F6C80
Coord ObjectClass::Docking_Coord(TechnoClass * ) const
{
	return(Center_Coord());
}

// FUNCTION: GAMEMD 0x005F6CB0
void ObjectClass::Set_Ambient_Sound(int sound)
{
	CustomSound = sound;
	if (sound == -1) {
		CustomSoundController.End();
	}
}

// FUNCTION: GAMEMD 0x005F6CD0
bool ObjectClass::IsCrushable(TechnoClass * crusher) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    using namespace GameExtensions::Modules;
    if (crushActive && crusher) {
        const auto* source=crusher->Techno_Type_Class();
        if (!source) return false;
        const auto& type=*source;
        if (const auto* row=CrushLevels(type)) {
            if (crusher==this || !crusher->House) return false;
            const int power=CrushPower(*crusher,type,*row);
            if (power<=0) return false;
            if (!Is_Techno()) return Class_Of() && Class_Of()->IsCrushable;
            if (crusher->House->Is_Ally(this) || IsIronCurtained()) return false;
            const auto* target=Techno_Type_Class();
            if (!target) return false;
            if (const auto* defense=CrushLevels(*target))
                return power>CrushDefense(*static_cast<const TechnoClass*>(this),*defense);
        }
    }
#endif
	if (crusher != NULL && crusher->Techno_Type_Class()->OmniCrusher && this != NULL && (AbstractFlags & 1) && !Techno_Type_Class()->OmniCrushResistant && Fetch_RTTI() != RTTI_BUILDING && !crusher->House->Is_Ally(this) && !IsIronCurtained()) {
		return(true);
	}
	if (Class_Of()->IsCrushable && this != NULL && (AbstractFlags & 1) && !((TechnoClass *)this)->Uncrushable && !crusher->House->Is_Ally(this) && !IsIronCurtained()) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x005F6DA0
void ObjectClass::AnimPointerExpired(AnimClass * anim)
{
	if (anim == Parachute) {
		Parachute = 0;
	}
}

// SYNTHETIC: GAMEMD 0x005F6DC0
// ??_GObjectClass@@UAEPAXI@Z
