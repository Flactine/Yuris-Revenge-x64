// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include <cstring>
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#include "unit.h"
#include "game/extensions/yrpp_b3_air.inc"
#include "game/extensions/phase3_rules.h"
#include "game/extensions/shield_visuals.h"
#include "game/ares_ui.h"
#include "ccini.h"
#include "builtype.h"
#include <vector>
#include "game/extensions/yrpp_a.h"
#include "voc.h"
#include <climits>
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/anim_attachment.h"
#include "game/ecs/animation_view.h"
#include "game/ecs/animation_turn.h"
#include "game/animation_submit.h"
#include "game/render_effect.h"
#include "game/common_coverage.h"
#include "swizzle.h"
#include "game/extensions/control_session.h"
#include "game/extensions/rule_views.h"
#include "display/bloom_settings.h"
#if defined(YR_X64_DX11)
#include "display/water_settings.h"
#include "display/local_lights.h"
#include "game/water_animation.h"
#include "game/view_cull.h"
#include "game/building_shadow.h"
#include "game/seasonal_art.h"
#include "game/water_impacts.h"
#endif
#endif
#include "anim.h"
#include "_bench.h"
#include "_convert.h"
#include "_map.h"
#include "_palette.h"
#include "_rtti.h"
#include "_rules.h"
#include "_surface.h"
#include "_tactica.h"
#include "animtype.h"
#include "bench.h"
#include "ccrand.h"
#include "cell.h"
#include "combat.h"
#include "conquer.h"
#include "crc.h"
#include "draw.h"
#include "globals.h"
#include "goptions.h"
#include "bullet.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "weapon.h"
#endif
#include "house.h"
#include "incdec.h"
#include "inline.h"
#include "lightcon.h"
#include "notify.h"
#include "overlay.h"
#include "overtype.h"
#include "partsys.h"
#include "rules.h"
#include "scenario.h"
#include "scheme.h"
#include "session.h"
#include "setpal.h"
#include "shapeset.h"
#include "msanim.h"
#include "smudtype.h"
#include "sun.h"
#include "swizzle.h"
#include "tactical.h"
#include "techno.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/observer_visibility.h"
#include "game/common_conversion.h"
#endif
#include "tiberium.h"
#include "tracker.h"
#include "bench.hh"
#include "fastmath.h"
#include "coord.h"
#include <math.h>
#include "geometry.h"
#include <d3d.h>
#include "bound.h"
#include "zbuffer.h"
#include "dsurface.h"
#include "building.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_B3_ART_V1)
#include "game/extensions/yrpp_b3_expiry.inc"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/engine_combat.h"
#include "game/ecs/debris_turn.h"
#include "game/engine_bounce_hits.h"
#endif

inline int AnimClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

inline HRESULT STDMETHODCALLTYPE AnimClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_AnimClass;
	return(S_OK);
}

inline RTTIType AnimClass::Fetch_RTTI(void) const
{
	return(RTTI_ANIM);
}

inline AnimClass::AnimClass(NoInitClass const & x) : BASECLASS(x), Animation(x), Bounce(x) {}

// SYNTHETIC: GAMEMD 0x00421C90 SYMBOL
// _$E2

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/attached_visual.h"
static AnimAttachmentIndex<ObjectClass, AnimClass> AnimAttachments;

static void RemoveAnimationAttachment(AnimClass* anim)
{
	// A direct Release or reparent can bypass AnimPointerExpired. All
	// detach paths still have the previous owner at this point.
	if (anim->OwnerObject && GameExtensions::Shield::enabled &&
			AnimAttachments.Find(anim->Fetch_ID())==anim && anim->OwnerObject->Is_Techno()) {
		auto& owner=*static_cast<TechnoClass*>(anim->OwnerObject);
		if (owner.ShieldAnimation && owner.ShieldAnimation==anim->Fetch_ID())
			GameExtensions::Shield::ForgetIdle(owner);
	}
	AnimAttachments.Remove(anim);
}

AnimClass* YR::Visuals::Attached(int id) noexcept
{
	auto* anim=AnimAttachments.Find(id);
	return anim && anim->IsActive && anim->OwnerObject && anim->Fetch_ID()==id ? anim : nullptr;
}

bool YR::Visuals::SetAttachedOffset(int id,int x,int y) noexcept
{
	auto* anim=Attached(id);
	if (!anim) return false;
	int priorX=0,priorY=0;
	AnimAttachments.Offset(id,priorX,priorY);
	if (priorX==x && priorY==y) return true;
	anim->Mark(MARK_CHANGE);
	return AnimAttachments.SetOffset(id,x,y);
}

// The original three paths all infer End only for the -1 sentinel.
// An unresolved SHP cannot supply a length. Retain one logical frame for
// explicitly invisible effects instead of dereferencing a missing shape.
static void Resolve_Animation_Bounds(AnimTypeClass& type)
{
	if (type.End == -1) {
		const auto* image = static_cast<const ShapeSet*>(type.Get_Image_Data());
		type.End = image ? image->Get_Count() / (type.Shadow ? 2 : 1) : 1;
	}
	if (type.LoopEnd == -1) type.LoopEnd = type.End;
}

bool YR::Visuals::PrepareAttachedType(int id,const AnimTypeClass* requested,bool restart) noexcept
{
	auto* anim=Attached(id);
	if (!anim || !anim->Type || !requested || anim->TimeToDie) return false;
	if (anim->Type==requested) return true;
	auto* next=const_cast<AnimTypeClass*>(requested);
	if (next->End<0) {
		const auto* image=static_cast<const ShapeSet*>(next->Get_Image_Data());
		if (!image) return false;
		next->End=image->Get_Count()/(next->Shadow ? 2 : 1);
	}
	if (next->End<=0) return false;
	if (next->LoopEnd<0) next->LoopEnd=next->End;
	const double fraction=anim->Type->End>0 ?
		double(anim->Animation.Fetch_Stage())/anim->Type->End : 0.;
	int rate=next->Rate;
	if ((next->RandomRate.Min || next->RandomRate.Max) && next->RandomRate.Min<=next->RandomRate.Max)
		rate=Random_Pick(next->RandomRate.Min,next->RandomRate.Max);
	if (next->Normalized) rate=Options.Normalize_Delay(rate);
	anim->Mark(MARK_CHANGE);
	anim->Type=next;
	anim->Accum=0.;
	anim->UnableToContinue=false;
	anim->Reverse=next->Reverse;
	anim->Animation.Set_Rate(rate);
	anim->Animation.Set_Step(next->Reverse ? -1 : 1);
	anim->Animation.Set_Stage(restart ? (next->Reverse ? next->End : next->Start) :
		int((std::clamp)(next->End*fraction,0.,double(next->End))));
	// Preserve the remaining loop count. The caller stages Start on restart
	// after the effect book is stable, since it can cause an explosion.
	return Attached(id)==anim;
}

void Clear_Anim_Attachments()
{
	AnimAttachments.Clear();
#if defined(YR_X64_DX11)
	YR::Display::buildingWaterLines.Clear();
	YR::Display::Clear_Building_Shadows();
	YR::Display::waterImpacts.Clear();
	YR::Display::localLights.Begin(0);
#endif
}

#endif
extern DynamicVectorClass<AnimClass *> MoveFlashes;
namespace Game { extern bool bDirect3DIsUseable; }
void __fastcall Set_Palette(PaletteClass const & palette, int rate, void (* callback)(void));

class AudioEvent;
AudioEvent * __fastcall FUN_00750D40(Coord const & coord, AudioController * controller);
bool __fastcall Psychic_Detector_Covers_Cell(HouseClass * house, CellClass * cell);
#include "side.h"

namespace FPSCounter { extern unsigned CurrentFrameRate; }
namespace Detail { unsigned GetMinFrameRate(void); }
#include "texture3d.h"

extern Texture3DCache * DAT_008A0E10;

// SYNTHETIC: GAMEMD 0x00421CB0 SYMBOL
// _$E106
// SYNTHETIC: GAMEMD 0x00421CE0 SYMBOL
// _$E109
// SYNTHETIC: GAMEMD 0x00421D00 SYMBOL
// _$E112
// SYNTHETIC: GAMEMD 0x00421D20 SYMBOL
// _$E115
// SYNTHETIC: GAMEMD 0x00421D40 SYMBOL
// _$E118
// SYNTHETIC: GAMEMD 0x00421D60 SYMBOL
// _$E121
// SYNTHETIC: GAMEMD 0x00421D80 SYMBOL
// _$E124
// SYNTHETIC: GAMEMD 0x00421DC0 SYMBOL
// _$E127
// SYNTHETIC: GAMEMD 0x00421DF0 SYMBOL
// _$E130
// SYNTHETIC: GAMEMD 0x00421E20 SYMBOL
// _$E133
// SYNTHETIC: GAMEMD 0x00421E50 SYMBOL
// _$E136
// SYNTHETIC: GAMEMD 0x00421E60 SYMBOL
// _$E139
// SYNTHETIC: GAMEMD 0x00421E80 SYMBOL
// _$E142

// FUNCTION: GAMEMD 0x00421EA0
AnimClass::AnimClass(AnimTypeClass const * type, Coord const & coord, int timedelay, int loop, ShapeFlags_Type flags, int zadjust, bool reverse) :
	BASECLASS(),
	Animation(),
	Type((AnimTypeClass *)type),
	YR_RAW_LINK(OwnerObject)(NULL),
	unknown_D0(-1),
	LightConvert(NULL),
	LightConvertIndex(-1),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PaletteName{},
#endif
	TintColor(1000),
	ZAdjust(0),
	YSortAdjust(0),
	FlamingGuyCoords(COORD_NONE),
	FlamingGuyRetries(0),
	IsBuildingAnim(false),
	UnderTemporal(false),
	Paused(false),
	Unpaused(false),
	PausedAnimFrame(0),
	Reverse(false),
	Bounce(),
	TranslucencyLevel(0),
	TimeToDie(false),
	YR_RAW_LINK(AttachedBullet)(NULL),
	Owner(NULL),
	LoopDelay(timedelay),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Accum(type && type->DamageDelay > 0 && type->Damage >= 1 ? 0.0 : 1.0),
#else
	Accum(1.0),
#endif
	AnimFlags(flags),
	HasExtras(false),
	RemainingIterations(1),
	UseCellLightConvert(false),
	DeleteOnMapCleanup(false),
	IsInert(false),
	IsFogged(false),
	FlamingGuyExpire(false),
	UnableToContinue(false),
	SkipProcessOnce(true),
	Invisible(false),
	PowerOff(false)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	, AnchorMode(0), FiringOwnerResolved(false), YR_RAW_LINK(AnimationInvoker)(nullptr), YR_RAW_LINK(ParentBuilding)(nullptr)
#endif
{
	PaletteName[0] = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FiringWeapon = -1;
	FiringSlot = FiringX = FiringY = FiringZ = 0;
	BloomFromBright = false;
	BloomFromCombat = false;
#endif
	Create_ID();
	StartSoundAudioController.Init();
	StopSoundAudioController.Init();
	Anims.Add(this);
	IsActive = true;

	if (Type == NULL) {
		Delete_Me();
		return;
	}

	YSortAdjust = Type->YSortAdjust;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	Resolve_Animation_Bounds(*Type);
#else
	if (Type->End == -1) {
		Type->End = ((ShapeSet const *)Type->Get_Image_Data())->Get_Count();
		if (Type->Shadow) {
			Type->End /= 2;
		}
	}
	if (Type->LoopEnd == -1) {
		Type->LoopEnd = Type->End;
	}
#endif

	if (zadjust != 0) {
		ZAdjust = zadjust;
	} else {
		ZAdjust = Type->ZAdjust;
	}

	int delay = Type->Rate;
	if (Type->RandomRate.Min != 0 || Type->RandomRate.Max != 0) {
		if (Type->RandomRate.Min <= Type->RandomRate.Max) {
			delay = Random_Pick(Type->RandomRate.Min, Type->RandomRate.Max);
		}
	}
	if (Type->Normalized) {
		Animation.Set_Rate(Options.Normalize_Delay(delay));
	} else {
		Animation.Set_Rate(delay);
	}

	Animation.Set_Stage(0);

	if (Type->Layer == LAYER_AIR || Type->Layer == LAYER_TOP) {
		Height = Rule->FlightLevel;
	} else {
		HeightAGL = 0;
	}

	if (reverse) {
		Reverse = true;
	}
	if (Type->Reverse || Reverse) {
		Animation.Set_Stage(Type->LoopEnd - 1);
		Animation.Set_Step(-Animation.Fetch_Step());
	}

	if (!Type->Bouncer && !Type->IsMeteor) {
		BASECLASS::Unlimbo(coord, DIR_N);
	} else {
		HasExtras = true;
		if (Type->IsMeteor) {
			Vector3 velocity((abs(Scen->RandomNumber) % int(Type->MaxXYVel * 2)) - Type->MaxXYVel,
							(float)((abs(Scen->RandomNumber) % int(Type->MaxXYVel * 2)) - Type->MaxXYVel), Type->MinZVel);

			float negy = -velocity.Y;
			if (velocity.X < negy) {
				velocity.X = -velocity.X;
				velocity.Y = -velocity.Y;
			}

			int time = 70 - abs(Scen->RandomNumber() % 20);
			int x = coord.X - time * velocity.X;
			int y = coord.Y - time * velocity.Y;
			int z = coord.Z - time * velocity.Z;
			Coord ucoord(x, y, z);
			BASECLASS::Unlimbo(ucoord, DIR_N);

			Bounce.Init(Center_Coord(), Type->Elasticity, 1.4f, 0.0, velocity, 0.0);
		} else {
			BASECLASS::Unlimbo(coord, DIR_N);

			Coord center = Center_Coord() + Coord(0, 0, 10);
			int r1 = Scen->RandomNumber, r2 = Scen->RandomNumber, r3 = Scen->RandomNumber;
			float x = (abs(r3) % int(Type->MaxXYVel * 2)) - Type->MaxXYVel;
			float y = (abs(r2) % int(Type->MaxXYVel * 2)) - Type->MaxXYVel;
			float z = (abs(r1) % int(Type->MaxZVel - Type->MinZVel + 1.0)) + Type->MinZVel;

			Vector3 velocity(x, y, z);
			Bounce.Init(center, Type->Elasticity, 1.4f, 0.0, velocity, 0.0);
		}
	}

	if (Type == Rule->FlareAnim) {
		Map.RevealArea2((Coord *)&coord, Rule->DropZoneRadius / 256, PlayerPtr, 0, 0, 0, 1, 0);
		Map.RevealArea2((Coord *)&coord, Rule->DropZoneRadius / 256, PlayerPtr, 0, 0, 0, 1, 1);
	}

	loop = MAX(loop, 1);
	RemainingIterations = loop * Type->LoopCount;
	RemainingIterations = MAX(RemainingIterations, 1);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Type && GameExtensions::Battle::Enabled(YR_B_SPAWN))
		GameExtensions::Battle::Life(YR_B_SPAWN,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
			{PositionCoord.X,PositionCoord.Y,PositionCoord.Z},OwnerObject,Owner);
	// Only fresh live animations. Load restores the system's own source link.
	if (Type && !IsInLimbo && GameExtensions::Battle::Enabled(YR_B_ANIM_SYSTEM) &&
		Map.Is_Valid(PositionCoord.As_Cell())) {
		auto e=GameExtensions::Battle::Native(YR_B_ANIM_SYSTEM,-1,Owner,OwnerObject);
		e.instance=ID;
		e.type_index=Type->Fetch_Heap_ID();
		e.kind=HasExtras;
		e.position={PositionCoord.X,PositionCoord.Y,PositionCoord.Z};
		e.data.scene.type_name=Type->Name();
		const auto index=GameExtensions::Battle::Reduce(e,-1,ParticleSystemTypes.Count()-1);
		if (index>=0 && ParticleSystemTypes[index])
			new ParticleSystemClass(ParticleSystemTypes[index],PositionCoord,&Map[PositionCoord],
				this,PositionCoord,Owner,true);
	}
#endif

	if (LoopDelay == 0) {
		Start();
	}
}

// FUNCTION: GAMEMD 0x00422720
AnimClass::AnimClass(void) :
	BASECLASS(),
	Animation(),
	Type(NULL),
	YR_RAW_LINK(OwnerObject)(NULL),
	unknown_D0(-1),
	LightConvert(NULL),
	LightConvertIndex(-1),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PaletteName{},
#endif
	TintColor(1000),
	ZAdjust(0),
	YSortAdjust(0),
	IsBuildingAnim(false),
	UnderTemporal(false),
	Paused(false),
	Unpaused(false),
	PausedAnimFrame(0),
	Reverse(false),
	Bounce(),
	TimeToDie(false),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR_RAW_LINK(AttachedBullet)(nullptr),
	Owner(nullptr),
#endif
	LoopDelay(0),
	Accum(0.0),
	HasExtras(false),
	RemainingIterations(1),
	UseCellLightConvert(false),
	DeleteOnMapCleanup(false),
#if defined(YR_X64_DX11)
	IsFogged(false),
#endif
	UnableToContinue(false),
	SkipProcessOnce(true),
	Invisible(false),
	PowerOff(false)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	, AnchorMode(0), FiringOwnerResolved(false), YR_RAW_LINK(AnimationInvoker)(nullptr), YR_RAW_LINK(ParentBuilding)(nullptr)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	FiringWeapon = -1;
	FiringSlot = FiringX = FiringY = FiringZ = 0;
	BloomFromBright = false;
	BloomFromCombat = false;
#endif
	Anims.Add(this);
	StartSoundAudioController.Init();
	StopSoundAudioController.Init();
	IsActive = true;
}

// FUNCTION: GAMEMD 0x004228E0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "lightstorm.h"
#endif
AnimClass::~AnimClass(void)
{
#if defined(YR_X64_DX11)
	YR::Display::RenderEffectScope::Retire(this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::DebrisTurn::Sprite::Retire(this);
	YR::ECS::DebrisTurn::Impact::Retire(this);
	if (Type && GameExtensions::Battle::Enabled(YR_B_DESTROY))
		GameExtensions::Battle::Life(YR_B_DESTROY,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
			{PositionCoord.X,PositionCoord.Y,PositionCoord.Z});
#endif
#if defined(YR_X64_DX11)
	if (IsBuildingAnim) {
		YR::Display::buildingWaterLines.Forget(this);
		YR::Display::Forget_Animation_Shadow(this);
	}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (OwnerObject && OwnerObject->Parachute==this) OwnerObject->Parachute=nullptr;
	// Custom short animations may expire between storm AI ticks.
	GameExtensions::Control::ReleaseSpawn(*this);
	if (PsyDom::Anim == this) PsyDom::Anim = nullptr;
	if (LightningStorm::CloudsManifesting.Count()) LightningStorm::CloudsManifesting.Delete(this);
	if (LightningStorm::CloudsPresent.Count()) LightningStorm::CloudsPresent.Delete(this);
	if (LightningStorm::BoltsPresent.Count()) LightningStorm::BoltsPresent.Delete(this);
#endif
	Detach_This_From_All(this, true);
	if (GameActive) {
		if (OwnerObject != NULL) {
			ObjectClass * to = OwnerObject;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!AnimAttachments.HasOther(this, Anims)) {
#else
			int index;
			for (index = 0; index < Anims.Count(); index++) {
				if (Anims[index] != this && Anims[index]->OwnerObject == OwnerObject) break;
			}

			if (index == Anims.Count()) {
#endif
				to->Fire_Out();
				to->IsAnimAttached = false;
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (OwnerObject && Type && GameExtensions::Battle::Enabled(YR_B_UNLINK))
			    GameExtensions::Battle::Life(YR_B_UNLINK,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
			        {PositionCoord.X,PositionCoord.Y,PositionCoord.Z},nullptr,nullptr,OwnerObject->Fetch_ID());
			RemoveAnimationAttachment(this);
			AnchorMode=0;
#endif
			OwnerObject = NULL;
		}
		AnimClass::Limbo();
	}

	AbstractTypePtrTracker.Delete(this);

	if (Type != NULL) {
		Type->Free_Image();
	}

	StartSoundAudioController.EndLooping();
	StopSoundAudioController.EndLooping();
	StartSoundAudioController.FUN_00405C00();
	StopSoundAudioController.FUN_00405C00();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (OwnerObject && Type && GameExtensions::Battle::Enabled(YR_B_UNLINK))
	    GameExtensions::Battle::Life(YR_B_UNLINK,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
	        {PositionCoord.X,PositionCoord.Y,PositionCoord.Z},nullptr,nullptr,OwnerObject->Fetch_ID());
	RemoveAnimationAttachment(this);
	AnchorMode=0;
#endif
	OwnerObject = NULL;
	Type = NULL;

	if (Fetch_ID() == -2) {
		MoveFlashes.Delete(this);
	} else {
		Anims.Delete(this);
	}
}

// FUNCTION: GAMEMD 0x00422B20
AnimType Anim_From_Name(char const * name)
{
	if (name == NULL) return(ANIM_NONE);

	if (strcmpi(name, "<none>") == 0) return(ANIM_NONE);

	for (AnimType anim = ANIM_FIRST; anim < AnimTypes.Count(); anim++) {
		if (stricmp(AnimTypes[anim]->IniName, name) == 0) {
			return(anim);
		}
	}
	return(ANIM_NONE);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Called just after a flying parent changes layer. Even an attachment
// already on that layer must follow the newly submitted parent.
void Resubmit_Attached_Anims(ObjectClass* owner)
{
	if (!owner || !owner->IsAnimAttached) return;
	AnimAttachments.Resubmit(owner, [owner](AnimClass* anim) {
		if (anim && anim->OwnerObject == owner && anim->IsActive && !anim->IsInLimbo)
			Map.Submit(anim);
	});
}
#endif

// FUNCTION: GAMEMD 0x00422B80
void Shorten_Attached_Anims(ObjectClass * obj)
{
	if (obj != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AnimAttachments.Shorten(obj, Anims);
#else
		for (int index = 0; index < Anims.Count(); index++) {
			AnimClass * anim = Anims[index];

			if (anim->OwnerObject == obj) {
				anim->RemainingIterations = 0;
			}
		}
#endif
	}
}

// FUNCTION: GAMEMD 0x00422BC0
int AnimClass::Sort_Y(void) const
{
	return(BASECLASS::Sort_Y() + YSortAdjust);
}

// FUNCTION: GAMEMD 0x00422BE0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool GameExtensions::Battle::ExtendFrame(const ObjectClass& obj,int x,int y) noexcept
{
	if (obj.Fetch_RTTI()!=RTTI_ANIM) return false;
	const auto& a=static_cast<const AnimClass&>(obj);
	if (!a.Type) return false;
	int dx=0,dy=0;
	if (a.OwnerObject && AnimAttachments.Offset(a.Fetch_ID(),dx,dy)) {
		const auto* image=static_cast<const ShapeSet*>(a.Type->Get_Image_Data());
		// An attached image can reach the screen even when its origin fails
		// the ordinary projection bounds. Keep the original generous margin.
		const YR::ECS::AnimationOffset offset{dx, dy};
		if (image && offset.CanReach(x, y, a.Type->YDrawOffset, image->Get_Width(), image->Get_Height(),
			TacticalRect.X, TacticalRect.Y, TacticalRect.Width, TacticalRect.Height)) return true;
	}
	if (!Enabled(YR_B_EXTEND_FRAME)) return false;
	auto e=Native(YR_B_EXTEND_FRAME,0,a.Owner,a.OwnerObject,a.AnimationInvoker);
	e.instance=a.Fetch_ID();
	e.type_index=a.Type->Fetch_Heap_ID();
	e.position={x,y,a.ZAdjust};
	e.data.scene.type_name=a.Type->Name();
	return Reduce(e,0,1)==1;
}

YR_BReplyV1 GameExtensions::Battle::AnimDraw(const AnimClass& a) noexcept
{
	if (!a.Type || !Enabled(YR_B_ANIM_DRAW)) return {};
	auto e=Native(YR_B_ANIM_DRAW,0,a.Owner,a.OwnerObject,a.AnimationInvoker);
	e.instance=a.Fetch_ID();
	e.type_index=a.Type->Fetch_Heap_ID();
	const Coord point=a.Center_Coord();
	e.position={point.X,point.Y,point.Z};
	e.kind=a.Type->AltPalette ? 4 : 0;
	if (a.OwnerObject) {
		if (a.OwnerObject->IsInLimbo) e.kind|=1;
		else if (PlayerPtr && a.OwnerObject->Visual_Character(true,PlayerPtr)==VISUAL_HIDDEN) e.kind|=2;
	}
	auto& d=e.data.anim_draw;
	d.name=a.Type->Name();
	d.viewer=HouseKey(PlayerPtr);
	d.stage=a.Animation.Fetch_Stage();
	d.frames=a.Type->End;
	d.level=a.TranslucencyLevel;
	d.tiled=a.Type->Tiled;
	d.translucent=a.Type->Translucent;
	d.observer=Session.MultiplayerObserver!=0;
	const TechnoClass* attached=a.OwnerObject && a.OwnerObject->Is_Techno() ?
		static_cast<const TechnoClass*>(a.OwnerObject) : a.ParentBuilding;
	const auto* actor=attached ? attached : a.AnimationInvoker;
	d.parent_owner=HouseKey(attached ? attached->House : a.Owner);
	if (actor) {
		d.cloaked=actor->Cloak==CLOAKED || actor->Cloak==CLOAKING;
		d.allied=PlayerPtr && actor->House && actor->House->Is_Ally(PlayerPtr);
		if (d.cloaked && PlayerPtr && Map.Is_Valid(actor->PositionCoord.As_Cell()))
			d.sensed=YR::Common::Coverage::Sensed(Map[actor->PositionCoord],PlayerPtr->HeapID);
	}
	d.invoker_allied=PlayerPtr && a.AnimationInvoker && a.AnimationInvoker->House &&
		a.AnimationInvoker->House->Is_Ally(PlayerPtr);
	return Decide(e);
}
#endif

Coord AnimClass::Center_Coord(void) const
{
	if (OwnerObject != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (AnchorMode) {
			Coord anchor = OwnerObject->Get_Coord() + BASECLASS::Center_Coord();
			if (AnchorMode==2 && Map.Is_Valid(anchor.As_Cell())) anchor.Z=Map.Get_Height_GL(anchor);
			return anchor;
		}
#endif
		return(OwnerObject->Center_Coord() + BASECLASS::Center_Coord());
	}
	return(BASECLASS::Center_Coord());
}

// FUNCTION: GAMEMD 0x00422C70
bool AnimClass::Render(Rect & rect, bool forced, bool extras_only) const
{
	if (LoopDelay != 0) {
		return(false);
	}
	return(BASECLASS::Render(rect, forced, extras_only));
}

#if defined(YR_X64_DX11)
bool YR::Display::Animated_Shadow_Caster(const AnimClass& a)
{
	if (!a.Type || !a.IsBuildingAnim || !a.IsActive || a.IsInLimbo || a.Invisible ||
		a.IsFogged || a.LoopDelay || a.HasExtras || a.UnderTemporal || a.TranslucencyLevel ||
		a.BloomFromBright || a.BloomFromCombat || (a.AnimFlags & SHAPE_DARKEN)) return false;
	const auto& t=*a.Type;
	if (t.DetailLevel>Options.DetailLevel ||
		(t.DetailLevel>1 && FPSCounter::CurrentFrameRate<Detail::GetMinFrameRate())) return false;
	// Original building slots also contain glows and smoke. Explicit
	// shadows identify physical parts even when rendered at full brightness.
	return !t.Flat && !t.Tiled && !t.Translucent && !t.Translucency && !t.Flamer &&
		!t.Scorch && !t.IsMeteor && !t.IsFlamingGuy && !t.IsVeins &&
		(t.Shadow || (!t.UseNormalLight && t.BloomEmission<=0));
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static YR::ECS::AnimationOffset AnimBracketOffset(const AnimClass& anim, const Rect& clip,
	const Point2D& origin, YR::ECS::AnimationOffset fallback) noexcept
{
	const auto* host = anim.OwnerObject;
	if (!host || !host->Is_Techno() || !TacticalMap || !anim.Type) return fallback;
	const int index = anim.Type->Fetch_Heap_ID();
	if (unsigned(index) >= unsigned(AnimTypes.Count()) || AnimTypes[index] != anim.Type) return fallback;
	const auto key = GameExtensions::Battle::Ref(host);
	if (!key.registration || !key.generation || unsigned(key.kind) > YR_TECHNO_BUILDING) return fallback;

	// Resolve both axes once per type and rules/art generation. No cached
	// entry owns a host, shape, live shield or position.
	struct Entry {
		uint64_t generation{}, revision{};
		YR::ECS::AnimationBrackets rules{};
	};
	static std::vector<Entry> slots;
	if (size_t(index) >= slots.size()) {
		try { slots.resize(AnimTypes.Count()); } catch (...) { return fallback; }
	}
	auto& slot = slots[index];
	const auto revision = AresUI::AssetRevision();
	if (slot.generation != key.generation || slot.revision != revision) {
		const char* section = anim.Type->Name();
		Entry next{key.generation, revision};
		auto& x = next.rules.x;
		auto& y = next.rules.y;
		x.enabled = ArtINI.Get_Bool(section, "XDrawOffset.ApplyBracketWidth", false);
		if (x.enabled) {
			x.invert = ArtINI.Get_Bool(section, "XDrawOffset.InvertBracketShift", false);
			x.adjust = ArtINI.Get_Int(section, "XDrawOffset.BracketAdjust", 0);
			x.building = ArtINI.Get_Int(section, "XDrawOffset.BracketAdjust.Buildings", x.adjust);
		}
		y.enabled = ArtINI.Get_Bool(section, "YDrawOffset.ApplyBracketHeight", false);
		if (y.enabled) {
			y.invert = ArtINI.Get_Bool(section, "YDrawOffset.InvertBracketShift", false);
			y.adjust = ArtINI.Get_Int(section, "YDrawOffset.BracketAdjust", 0);
			y.building = ArtINI.Get_Int(section, "YDrawOffset.BracketAdjust.Buildings", y.adjust);
		}
		slot = next;
	}
	if (!slot.rules.x.enabled && !slot.rules.y.enabled) return fallback;
	const auto* parent = static_cast<const TechnoClass*>(host);
	Point2D pos;
	if (!TacticalMap->Coord_To_Pixel(parent->Get_Coord(), pos)) return fallback;
	YR::ECS::AnimationBracketView view{slot.rules};
	view.x = int64_t(pos.X) + TacticalRect.X - clip.X;
	view.y = int64_t(pos.Y) + TacticalRect.Y - clip.Y;
	view.building = key.kind == YR_TECHNO_BUILDING;
	view.infantry = key.kind == YR_TECHNO_INFANTRY;
	if (view.building) {
		const auto* type = static_cast<const BuildingClass*>(parent)->Class;
		if (!type) return fallback;
		view.zHeight = type->ZHeight;
		if (view.rules.x.enabled) view.width = type->Width();
		if (view.rules.x.enabled || view.MoveY()) view.height = type->Height(false);
		if (view.MoveX() || (view.MoveY() && view.ValidHeight())) {
			const auto box = type->Lepton_Dimensions();
			const auto fix = TacticalMap->Coord_To_Pixel_Absolute(Coord(-box.X / 2, box.Y / 2, box.Z));
			view.fixX = fix.X;
			view.fixY = fix.Y;
		}
	} else if (view.rules.y.enabled) {
		if (const auto* type = parent->Techno_Type_Class()) view.delta = type->PixelSelectionBracketDelta;
		else view.rules.y.enabled = false;
	}
	// Shield callbacks may change the host. All geometry and both rules
	// have been copied, and neither host nor the type cache is read again.
	int shieldDelta{};
	const bool hasShield = view.ReadShield() && GameExtensions::Shield::enabled &&
		GameExtensions::Shield::BracketOffset(*parent, shieldDelta);
	return view.Resolve({origin.X, origin.Y}, fallback, hasShield, shieldDelta);
}

// A one-level remap cannot turn black at alpha zero. Custom registries
// need not contain pairs, so never borrow the next house's color.
static ConvertClass* AnimationScheme(int index, bool shadeRemap, ConvertClass* fallback = nullptr)
{
	if (unsigned(index) >= unsigned(ColorSchemes.Count())) return fallback;
	const auto* scheme = ColorSchemes[index];
	if (!scheme || !scheme->Converter) return fallback;
	if (shadeRemap && scheme->IntensityLevels == 1 && index + 1 < ColorSchemes.Count()) {
		const auto* lit = ColorSchemes[index + 1];
		if (lit && lit->Converter && lit->IntensityLevels > 1 && scheme->Name && lit->Name &&
			!_stricmp(scheme->Name, lit->Name)) return lit->Converter;
	}
	return scheme->Converter;
}

#endif

// FUNCTION: GAMEMD 0x00422CA0
void AnimClass::Draw_It(Point2D const & inputPoint, Rect const & cliprect) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Type) return;
	// A canopy is drawn above its landing cell. Test the attached world
	// position (including the local Z offset) against the sight plane.
	// Native parabombs attach their canopy without setting Parachute.
	const bool canopy = OwnerObject && (OwnerObject->Parachute == this ||
		(Rule && Type == Rule->BombParachute && OwnerObject->RTTI == RTTI_BULLET));
	if (canopy && !Debug_Map && Map.Is_Shrouded(Center_Coord())) return;
	const bool attachedToTechno = OwnerObject && OwnerObject->Is_Techno();
	if (attachedToTechno) {
		const auto* owner=static_cast<const TechnoClass*>(OwnerObject);
		if (owner->MindControlRingAnim==this && (owner->Cloak==CLOAKED || owner->Cloak==UNCLOAKING)) return;
	}
	auto draw=GameExtensions::Battle::AnimDraw(*this);
	if (draw.value==2 || !YR::Display::EffectCurrent(this)) return;
	// Attached effects can be shifted into the shroud by YDrawOffset or
	// by the extension's screen offset while the building remains visible.
	// Let SHAPE_ALPHA mask the actual sprite rows, including partial reveals.
	const bool shadeRemap = canopy || (attachedToTechno && Type->AltPalette && !IsBuildingAnim && !Type->Tiled);
#endif
	Point2D point=inputPoint;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::AnimationOffset attachment;
	if (OwnerObject && AnimAttachments.Offset(Fetch_ID(), attachment.x, attachment.y) &&
		!attachment.Apply(point.X, point.Y)) return;
#endif
	if (Game::bDirect3DIsUseable && DepthBuffer != NULL && Is_Type_Named("RING1")) {
		int elapsed = Animation.Fetch_Stage() * Animation.Fetch_Rate() - Animation.Timer.Value();
		int rate = Animation.Fetch_Rate();
		elapsed += rate;
		int duration = Stage_Count() * rate;
		int radius = elapsed + 8;
		Point2D top_left(point.X - (radius << 1), point.Y - radius);
		Point2D bottom_right(point.X + (radius << 1), point.Y + radius);
		int remaining = (duration - elapsed) << 8;
		int red = remaining / duration;
		red = Bound(red, 0, 255);
		int first_third = duration / 3;
		int green = elapsed < first_third ? (elapsed << 8) / first_third : remaining / (duration - first_third);
		green = Bound(green, 0, 255) * 2 / 3;
		int last_third = duration * 2 / 3;
		int blue = elapsed < last_third ? (elapsed << 8) / last_third : remaining / (duration - last_third);
		blue = Bound(blue, 0, 255);
		int zadjust = ZAdjust + Type->YDrawOffset - TacticalMap->Z_Lepton_To_Pixel(Height) - 2;
		unsigned depth = (unsigned short)(DepthBuffer->Get_Scroll() + DepthBuffer->Bounds.Y - point.Y - TacticalRect.Y);
		zadjust += depth;
		float upper_z = (float)((zadjust + radius) & 0xFFFF) / 65535.0f;
		float lower_z = (float)((zadjust - radius) & 0xFFFF) / 65535.0f;
		Triangle3D tri[2];
		tri[0].Set_Color(red, green, blue);
		tri[1].Set_Color(red, green, blue);
		tri[0].Set_Vertex(0, top_left.X, top_left.Y, upper_z, 0.0f, 0.0f);
		tri[0].Set_Vertex(1, top_left.X, bottom_right.Y, lower_z, 0.0f, 1.0f);
		tri[0].Set_Vertex(2, bottom_right.X, bottom_right.Y, lower_z, 1.0f, 1.0f);
		tri[1].Set_Vertex(0, top_left.X, top_left.Y, upper_z, 0.0f, 0.0f);
		tri[1].Set_Vertex(1, bottom_right.X, bottom_right.Y, lower_z, 1.0f, 1.0f);
		tri[1].Set_Vertex(2, bottom_right.X, top_left.Y, upper_z, 1.0f, 0.0f);
		DAT_008A0E10->Add(tri[0]);
		DAT_008A0E10->Add(tri[1]);
		return;
	}
	if (FPSCounter::CurrentFrameRate < Detail::GetMinFrameRate() && Type->DetailLevel > 1) {
		return;
	}
	if (!Invisible && Type->DetailLevel <= Options.DetailLevel && (!IsFogged || !Type->ShouldFogRemove)) {
		ShapeSet const * shapefile = (ShapeSet const *)Get_Image_Data();
#if defined(YR_X64_DX11)
		const auto* measuredImage = shapefile;
#endif
		if (shapefile != NULL) {
			int flags = AnimFlags;
			int shapenum = Type->Start + Animation.Fetch_Stage();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Battle::Enabled(YR_B_DRAW)) {
				const int count=shapefile->Get_Count()/(Type->Shadow ? 2 : 1);
				shapenum=GameExtensions::Battle::Scene(YR_B_DRAW,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
					{point.X,point.Y,ZAdjust},{shapenum,0,LightConvertIndex},shapenum,0,count-1);
				if (!YR::Display::EffectCurrent(this)) return;
			}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Read the stage after the frame callback. The displayed frame can
			// be replaced independently of the native fade progression.
			const YR::ECS::AnimationOpacity opacity{
				UnderTemporal, Type->DoubleThick, Type->TranslucencyDetailLevel <= Options.DetailLevel,
				Type->Translucent, Animation.Fetch_Stage(), Type->End, int(draw.count),
				Type->Translucency, TranslucencyLevel};
			const auto blend = opacity.Evaluate();
			if (blend.skip) return;
			flags |= YR::Display::AnimationBlendFlag(blend.temporalPercent);
			flags |= YR::Display::AnimationBlendFlag(blend.percent);
#else
			if (UnderTemporal) {
				if (Type->DoubleThick) {
					flags |= SHAPE_TRANSLUCENT75;
				}
				else {
					flags |= SHAPE_TRANSLUCENT50;
				}
			}

			if (Type->TranslucencyDetailLevel <= Options.DetailLevel) {
				if (Type->Translucent) {
					if (TranslucencyLevel >= 15) {
						return;
					}
					if (Animation.Fetch_Stage() > Type->End * 0.6) {
						flags |= SHAPE_TRANSLUCENT75;
					} else if (Animation.Fetch_Stage() > Type->End * 0.4) {
						flags |= SHAPE_TRANSLUCENT50;
					} else if (Animation.Fetch_Stage() > Type->End * 0.2) {
						flags |= SHAPE_TRANSLUCENT25;
					}
				} else if (Type->Translucency > 0) {
					if (TranslucencyLevel >= 15) {
						return;
					}
					if (Type->Translucency == 25) {
						flags |= SHAPE_TRANSLUCENT25;
					} else if (Type->Translucency == 50) {
						flags |= SHAPE_TRANSLUCENT50;
					} else if (Type->Translucency == 75) {
						flags |= SHAPE_TRANSLUCENT75;
					}
				} else if (TranslucencyLevel != 0) {
					if (TranslucencyLevel > 15) {
						return;
					}
					if (TranslucencyLevel > 10) {
						flags |= SHAPE_TRANSLUCENT50;
					} else if (TranslucencyLevel > 5) {
						flags |= SHAPE_TRANSLUCENT50;
					} else {
						flags |= SHAPE_TRANSLUCENT25;
					}
				}
			}
#endif
			if ((flags & SHAPE_DARKEN) == 0) {
				flags |= SHAPE_ALPHA;
			}

			int height = HeightAGL;
			int brightness = 1000;
			ConvertClass * convert;

			if (Type->IsVeins) {
				convert = ColorSchemes[PlayerPtr->Scheme]->Converter;
				if (!Type->UseNormalLight) {
					brightness = Map[Render_Coord()].TileBrightness;
				}
			} else if (UseCellLightConvert) {
				CellClass * cellptr = &Map[Render_Coord().As_Cell()];
				if (cellptr->Drawer == NULL) {
					cellptr->Init_Drawer(0, 0x10000, 0, 1000, 1000, 1000);
				}
				convert = cellptr->Drawer;
				if (!Type->UseNormalLight) {
					brightness = cellptr->TileBrightness;
				}
			} else if (LightConvert != NULL) {
				convert = LightConvert;
				if (!Type->UseNormalLight) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					brightness = Type->Makes_Infantry() ? Map[Render_Coord().As_Cell()].Brightness : TintColor;
#else
					brightness = TintColor;
#endif
				}
			} else {
				convert = AnimDrawer;
				if (Type->AltPalette) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					convert = AnimationScheme(0, shadeRemap, convert);
#else
					convert = ColorSchemes[0]->Converter;
#endif
				}
				if (!Type->UseNormalLight) {
					brightness = Map[Render_Coord().As_Cell()].Brightness;
				}
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const UnitClass* deployUnit = nullptr;
			bool unitDrawer = false;
			if (OwnerObject && OwnerObject->Fetch_RTTI() == RTTI_UNIT) {
				const auto* unit = static_cast<const UnitClass*>(OwnerObject);
				if (unit->DeployAnim == this) {
					deployUnit = unit;
					const auto* art = GameExtensions::RuleViews::Type(unit->Techno_Type_Class());
					unitDrawer = (!art || art->deploy_unit_drawer) && unit->IsClearlyVisibleTo(PlayerPtr);
					if (!YR::Display::EffectCurrent(this)) return;
					if (unitDrawer && !Type->UseNormalLight) {
						const int light = GameExtensions::Battle::AirArt::JumpjetLight(*unit,
							Map[unit->Get_Cell()].Brightness, unit->HeightAGL, 0, true);
						if (!YR::Display::EffectCurrent(this)) return;
						brightness = unit->GetEffectTintIntensity(unit->Apparent_Brightness(light));
					}
				}
			}
			if (Type->CustomPalette[0]) convert = AresUI::Palette(Type->CustomPalette, convert);
			// A building's named DestroyAnim palette and the canopy's lit
			// converter are already remapped. A generic unlit house scheme
			// would lose the art indices or ignore the per-pixel shroud.
			// An explicit SPRITE replacement still takes precedence below.
			const bool inherited = LightConvert && (PaletteName[0] || canopy);
			if (shadeRemap && !inherited) draw.vz = 1.; // Request the owner's shaded variant.
			ConvertClass* paletteOverride = inherited ? convert : GameExtensions::Battle::AnimPalette(draw);
			// Default remap is a fallback for the ordinary AltPalette path.
			// Preserve explicit art palettes, cell lighting and particle tint.
			if (Type->AltPalette && !Owner && !paletteOverride && !Type->IsVeins &&
				!UseCellLightConvert && !LightConvert && !Type->CustomPalette[0]) {
				const int scheme=GameExtensions::Phase3Rules::UnownedAnimScheme(Type,
					AnimationInvoker ? AnimationInvoker->House : nullptr);
				if (!YR::Display::EffectCurrent(this)) return;
				paletteOverride = AnimationScheme(scheme, shadeRemap);
			}
			if (paletteOverride) convert=paletteOverride;
			GameExtensions::Battle::ScaleScope bScale;
			if (GameExtensions::Battle::Enabled(YR_B_SPRITE)) {
				auto r=GameExtensions::Battle::Sprite(YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),shapenum,
					point.X,point.Y,brightness,Owner,OwnerObject,Type->Tiled);
				if (r.value<0 || !YR::Display::EffectCurrent(this)) return;
				const int image=int(r.vz)-1;
				auto* replacement=unsigned(image)<unsigned(AnimTypes.Count()) && AnimTypes[image] ?
					static_cast<const ShapeSet*>(AnimTypes[image]->Get_Image_Data()) : nullptr;
				if (replacement && r.value<replacement->Get_Count()/(Type->Shadow ? 2 : 1)) shapefile=replacement;
				if (r.value<shapefile->Get_Count()/(Type->Shadow ? 2 : 1)) shapenum=r.value;
				paletteOverride=GameExtensions::Battle::SpritePalette(r,paletteOverride);
				if (paletteOverride) convert=paletteOverride;
				// The bracket uses the original clip-relative point. Apply its
				// displacement to the already offset image exactly once.
				const auto shift = AnimBracketOffset(*this, cliprect, inputPoint, {r.dx, r.dy});
				if (!YR::Display::EffectCurrent(this)) return;
				point.X += shift.x;
				point.Y += shift.y;
				bScale.set(shapefile,int(r.vx));
				if (r.vy) brightness=int(r.vy)-1;
			}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!convert && (HasExtras || !Type->Tiled)) return;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool extras = HasExtras;
			const bool extraShadow = extras &&
				GameExtensions::Battle::ExtraShadow(YR_B_ANIMATION,Type->Fetch_Heap_ID(),Type->Name());
			if (extras && !YR::Display::EffectCurrent(this)) return;
			if (extraShadow) {
#else
			if (HasExtras) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// The extra shadow precedes tint callbacks and attachment lighting.
				const auto extra = YR::Display::CaptureAnimationDraw(cliprect, point, shapenum, flags);
				extra.ExtraShadow(Type->YDrawOffset, TacticalMap->Z_Lepton_To_Pixel(height),
					TacticalMap->Z_Lepton_To_Pixel(Height), YR::Display::AnimationSubmit{*LogicalSurface, *convert, shapefile});
#else
				Draw_Shape(*LogicalSurface, *convert, shapefile, shapenum, point + Point2D(0, Type->YDrawOffset + TacticalMap->Z_Lepton_To_Pixel(height)), cliprect, ShapeFlags_Type(SHAPE_ZGRAD | SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_DARKEN), 0, Type->YDrawOffset - TacticalMap->Z_Lepton_To_Pixel(Height), ZGRAD_GROUND, 1000, 0, 0, 0, Point2D(0, 0));
#endif
			}

			WORD tint = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (unitDrawer) {
				if (deployUnit->IsIronCurtained()) tint |= YR::View::ProtectionTint(*deployUnit);
				if (deployUnit->TechnoClass::Berzerk) tint |= YR::View::ColorAddTint(Rule->BerserkColor);
				if (deployUnit->Targeting_Airstrike()) tint |= YR::View::ColorAddTint(Rule->LaserTargetColor);
				if (GameExtensions::Battle::Enabled(YR_B_TINT)) {
					tint = GameExtensions::Battle::Tint(*deployUnit, tint);
					if (!YR::Display::EffectCurrent(this)) return;
				}
				if (GameExtensions::Battle::Enabled(YR_B_COLORIZE)) {
					int light = brightness;
					GameExtensions::Battle::Colorize(*deployUnit, YR_B_COLOR_ATTACHMENT,
						Map[deployUnit->Get_Cell()].Is_Shrouded(), light, tint);
					if (!YR::Display::EffectCurrent(this)) return;
					if (!Type->UseNormalLight) brightness = light;
				}
			}
#endif
#if defined(YR_X64_DX11)
			const BuildingClass* surfaceOwner = nullptr;
#endif
			if (IsBuildingAnim) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				BuildingClass* building = ParentBuilding;
				if (building && (!building->IsActive || building->IsInLimbo)) building=nullptr;
#else
				BuildingClass * building = Map[Center_Coord()].Cell_Building();
#endif
#if defined(YR_X64_DX11)
				if (shapefile == measuredImage && !Type->Tiled && !Type->YDrawOffset) surfaceOwner = building;
#endif
				if (building != NULL) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
					if (building->Targeting_Airstrike() != NULL) {
						BYTE red = Rule->ColorAdd[Rule->LaserTargetColor].Get_Red();
						BYTE green = Rule->ColorAdd[Rule->LaserTargetColor].Get_Green();
						BYTE blue = Rule->ColorAdd[Rule->LaserTargetColor].Get_Blue();
						switch (DSurface::Get_Primary_Color_Mode()) {
						case 2: tint = (((red << 6) | green) << 5) | blue;
							// Fall through to accumulate the packed colors.
						case 1: tint |= (((green >> 1) | (red << 5)) << 6) | blue;
							// Fall through.
						default: tint |= (((green >> 1) | (red << 5)) << 5) | blue;
						}
					}
#else
					if (building->Targeting_Airstrike()) tint |= YR::View::AirstrikeTint(*building);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (building->IsIronCurtained()) tint |= YR::View::ProtectionTint(*building);
#else
					if (building->IsIronCurtained() && building->ForceShielded == 1) {
						BYTE red = Rule->ColorAdd[Rule->ForceShieldColor].Get_Red();
						BYTE green = Rule->ColorAdd[Rule->ForceShieldColor].Get_Green();
						BYTE blue = Rule->ColorAdd[Rule->ForceShieldColor].Get_Blue();
						switch (DSurface::Get_Primary_Color_Mode()) {
						case 2: tint |= (((red << 6) | green) << 5) | blue;
							// Fall through to accumulate the packed colors.
						case 1: tint |= (((green >> 1) | (red << 5)) << 6) | blue;
							// Fall through.
						default: tint |= (((green >> 1) | (red << 5)) << 5) | blue;
						}
					}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                    if (GameExtensions::Battle::Enabled(YR_B_TINT)) {
                        tint=GameExtensions::Battle::Tint(*building,tint);
                        if (!YR::Display::EffectCurrent(this)) return;
                    }
                    if (GameExtensions::Battle::Enabled(YR_B_COLORIZE)) {
                        int adjusted=brightness;
                        GameExtensions::Battle::Colorize(*building,YR_B_COLOR_ATTACHMENT,
                            Map[Center_Coord()].Is_Shrouded(),adjusted,tint);
                        if (!YR::Display::EffectCurrent(this)) return;
                        if (!Type->UseNormalLight) brightness=adjusted;
                    }
#endif
				}
			}
#if defined(YR_X64_DX11)
			const auto lightCenter = Center_Coord();
			auto& lightCell = Map[Cell(lightCenter)];
			const bool shrouded = lightCell.Is_Shrouded();
			YR::Display::ShroudCullScope candidate(YR::Display::ShroudCullScope::sprite,
				shrouded && !IsBuildingAnim && !Type->Tiled);
#else
			const bool shrouded = Map[Cell(Center_Coord())].Is_Shrouded();
#endif
			if (shrouded) {
				tint = 0;
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			YR::Display::BloomEmissionScope emission(YR::Display::Animation_Bloom_Emission(
				Type->BloomEmission, BloomFromBright, !shrouded, BloomFromCombat, IsBuildingAnim), IsBuildingAnim);
#endif
#if defined(YR_X64_DX11)
			using namespace YR::Display;
			if (localLights.intensity && localLights.count < LocalLights::Capacity &&
				!shrouded && !lightCell.IsFogged && !IsFogged && !Type->Tiled && !PowerOff && Rule) {
				// The three damage-fire slots are the same ones spawned by BuildingClass.
				const bool fire = Type == Rule->SmallFire || Type == Rule->LargeFire || Type->IsFlamingGuy ||
					(Rule->OnFire.Count() > 0 && Type == Rule->OnFire[0]) ||
					(Rule->OnFire.Count() > 1 && Type == Rule->OnFire[1]) ||
					(Rule->OnFire.Count() > 2 && Type == Rule->OnFire[2]);
				if (fire || BloomFromCombat) {
					localLights.Animation(point.X + cliprect.X, point.Y + cliprect.Y + Type->YDrawOffset,
						TacticalMap->Z_Lepton_To_Pixel(lightCenter.Z) - Type->YDrawOffset,
						shapefile->Get_Width(), fire, BloomFromBright, Animation.Fetch_Stage(), Stage_Count());
				}
			}
			const bool visible = waterCamera.enabled && !shrouded && !IsFogged && !Type->Tiled;
			SeasonalScope season(IsBuildingAnim && !IsFogged && !shrouded && !Type->Tiled && shapefile == measuredImage
				? (OwnerObject && OwnerObject->Fetch_RTTI() == RTTI_BUILDING
					? static_cast<const BuildingClass*>(OwnerObject) : surfaceOwner) : nullptr, Type);
			FacadeScope light(IsBuildingAnim && !shrouded && !IsFogged ?
				Animation_Facade(this, surfaceOwner, point.X + cliprect.X, point.Y + cliprect.Y) : FacadeView{});
			WaterReflectionScope reflection(visible && IsBuildingAnim && waterCamera.reflection > 0
				? buildingWaterLines.Profile(this, point.X + cliprect.X, point.Y + cliprect.Y) : WaterProfile{});
			WaterWakeScope wake(visible && waterCamera.waves > 0 && Type == Rule->Wake
				? Water_Wake_Phase(Animation.Fetch_Stage(), Stage_Count()) : -1);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// All material, lighting, shroud and reflection scopes stay active
			// while the value-only commands are submitted in native order.
			if (Type->Tiled) {
				const auto* image = reinterpret_cast<const SHPStruct*>(shapefile);
				int pitch = image->GetFrameBounds(0).Height;
				if (draw.dx) pitch = draw.dx;
				if (pitch <= 0) return;
				auto* palette = paletteOverride ? paletteOverride : AresUI::Palette(Type->CustomPalette, AnimDrawer);
				if (!palette) return;
				const auto tiles = YR::Display::CaptureAnimationDraw(TacticalRect, point, shapenum, flags, brightness, tint);
				tiles.Tiles(pitch, draw.dy != 0, Type->YDrawOffset, ZAdjust, TacticalMap->Z_Lepton_To_Pixel(Height),
					YR::Display::AnimationSubmit{*LogicalSurface, *palette, shapefile});
			} else {
				const auto body = YR::Display::CaptureAnimationDraw(cliprect, point, shapenum, flags, brightness, tint);
				const bool flat = Type->Flat;
				body.Body(flat, Type->YDrawOffset, ZAdjust, TacticalMap->Z_Lepton_To_Pixel(Height),
					YR::Display::AnimationSubmit{*LogicalSurface, *convert, shapefile});
				if (!flat && Type->Shadow
#if defined(YR_X64_DX11)
					&& !(IsBuildingAnim && YR::Display::Replaces_Animation_Shadow(this))
#endif
				) {
					// A deploying airborne unit casts on the destination floor,
					// without the body's screen offset, brightness or tint.
					Point2D shadowPoint = point;
					int shadowZ = Height;
					if (deployUnit && deployUnit->HeightAGL > 0) {
						const Coord floor = Map[deployUnit->Get_Cell()].Center_Coord();
						TacticalMap->Coord_To_Pixel(floor, shadowPoint);
						shadowZ = floor.Z;
					}
					const auto shadow = YR::Display::CaptureAnimationDraw(cliprect, shadowPoint, shapenum, flags);
					shadow.CastShadow(shapefile->Get_Count(), TacticalMap->Z_Lepton_To_Pixel(shadowZ),
						YR::Display::AnimationSubmit{*LogicalSurface, *convert, shapefile});
				}
			}
#else
			if (Type->Tiled) {
				int frameheight = ((SHPStruct const *)shapefile)->GetFrameBounds(0).Height;
				Point2D origin = point;
				Point2D drawpoint = origin - Point2D(0, frameheight / 2);
				bool done = false;
				int height_offset = ZAdjust + Type->YDrawOffset - TacticalMap->Z_Lepton_To_Pixel(Height) - 50;
				while (!done) {
					Draw_Shape(*LogicalSurface, *AnimDrawer, shapefile, shapenum, Point2D(origin.X, drawpoint.Y + Type->YDrawOffset), TacticalRect, ShapeFlags_Type(flags | SHAPE_ZGRAD), 0, height_offset, ZGRAD_90DEG, brightness, tint, 0, 0, Point2D(0, 0));
					if (drawpoint.Y < 0) {
						done = true;
					}
					drawpoint.Y -= frameheight;
					height_offset -= frameheight + frameheight / 2;
				}
			} else if (Type->Flat) {
				Draw_Shape(*LogicalSurface, *convert, shapefile, shapenum, point + Point2D(0, Type->YDrawOffset), cliprect, ShapeFlags_Type(flags | SHAPE_ZGRAD), 0, ZAdjust + Type->YDrawOffset - TacticalMap->Z_Lepton_To_Pixel(Height) - 3, ZGRAD_GROUND, brightness, tint, 0, 0, Point2D(0, 0));
			} else {
				Draw_Shape(*LogicalSurface, *convert, shapefile, shapenum, point + Point2D(0, Type->YDrawOffset), cliprect, ShapeFlags_Type(flags | SHAPE_ZGRAD), 0, ZAdjust + Type->YDrawOffset - TacticalMap->Z_Lepton_To_Pixel(Height) - 2, ZGRAD_90DEG, brightness, tint, 0, 0, Point2D(0, 0));
				if (Type->Shadow) {
					Draw_Shape(*LogicalSurface, *convert, shapefile, shapenum + shapefile->Get_Count() / 2, point, cliprect, ShapeFlags_Type((flags & ~SHAPE_TRANSLUCENT75) | SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_DARKEN), 0, -2 - TacticalMap->Z_Lepton_To_Pixel(Height), ZGRAD_GROUND, 1000, 0, 0, 0, Point2D(0, 0));
				}
			}
#endif
		}
	}
}

// FUNCTION: GAMEMD 0x004238B0
bool AnimClass::Mark(MarkType mark)
{
	if (BASECLASS::Mark(mark)) {
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x004238D0
Cell const * AnimClass::Occupy_List(bool) const
{
	static Cell _simple[] = {REFRESH_EOL};

	return(_simple);
}

// SYNTHETIC: GAMEMD 0x00423920 SYMBOL
// _$E172

// FUNCTION: GAMEMD 0x00423930
BounceResultType AnimClass::Bounce_AI(void)
{
	BounceClass & bounce = Bounce;
	BounceResultType bounce_result = bounce.AI();

	if (Type->IsMeteor) {
		bounce.Velocity.Z += bounce.Gravity;
	}

	switch (bounce_result) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		case BOUNCE_IMPACT: {
			YR::ECS::DebrisTurn::Impact impact(this);
			if (Type->BounceAnim) new AnimClass(Type->BounceAnim, Center_Coord());
			if (!impact.Live()) return bounce_result;
			if (Type->Warhead && int(Type->Damage) && Type->DamageRadius >= 0) {
				const Coord point = bounce.Get_Bounce_Coord();
				if (!YR::ECS::DebrisTurn::Contacts(Map[point].Cell_Occupier(), point, Type->DamageRadius,
					[](ObjectClass& obj) { return obj.Center_Coord(); },
					[&](ObjectClass& obj, int distance) {
						int damage = int(Type->Damage);
						obj.Take_Damage(damage, TacticalMap->Z_Lepton_To_Pixel(distance), Type->Warhead);
						return impact.Live();
					})) return bounce_result;
			}
			break;
		}
		case BOUNCE_SETTLED:
			// AI still owns the expiry animation and damage. Let it retire
			// the sprite once, after these effects have observed its owner.
			break;
#else
		case BOUNCE_IMPACT: {
			if (Type->BounceAnim != NULL) {
				new AnimClass(Type->BounceAnim, Center_Coord());
			}
			ObjectClass * optr = Map[bounce.Get_Bounce_Coord()].Cell_Occupier();
			while (optr != NULL) {
				Coord cdiff = bounce.Get_Bounce_Coord() - optr->Center_Coord();
				int rad = abs(cdiff.X) + abs(cdiff.Y);
				if (rad <= Type->DamageRadius
				) {
					int damage = (int)Type->Damage;
					optr->Take_Damage(damage, TacticalMap->Z_Lepton_To_Pixel(rad), Type->Warhead);
				}
				optr = optr->Next;
			}
			break;
		}
		case BOUNCE_SETTLED:
			Delete_Me();
			break;
#endif
	}

	Set_Coord(bounce.Get_Bounce_Coord());

	return(bounce_result);
}

#include "houstype.h"
#include "infantry.h"
#include "infatype.h"

// FUNCTION: GAMEMD 0x00423AC0
void AnimClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Released loops can be paused or ping-pong forever at the endpoints.
	// Retire in the normal animation tick, outside the effect's lease update.
	if (TimeToDie && Invisible && RemainingIterations==1) {
		Delete_Me();
		return;
	}
	if (Type && GameExtensions::Battle::Enabled(YR_B_UPDATE))
		GameExtensions::Battle::Life(YR_B_UPDATE,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
			{PositionCoord.X,PositionCoord.Y,PositionCoord.Z},OwnerObject,Owner);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (FiringWeapon>=0) Update_Firing_Anim();
#endif
	if (!IsInert && Type->Report != -1) {
		FUN_00750D40(Center_Coord(), &StartSoundAudioController);
	}

	if (Type->IsFlamingGuy) {
		Flaming_Guy_AI();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!IsActive) return;
#endif
		BASECLASS::AI();
	}

	if (Type->PsiWarning) {
		Invisible = !Psychic_Detector_Covers_Cell(Owner, &Map[Center_Coord()]);
	}

	if (Type == Rule->Behind) {
		if (!Options.ShowHidden) {
			Invisible = true;
		} else {
			Invisible = false;
		}
	}

	if (Type->HideIfNoOre) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool subscribed=GameExtensions::Battle::Enabled(YR_B_ORE_THRESHOLD);
		// Attach_To stores a relative offset. The ore event and its comparison need the same world cell.
		const bool attached=subscribed && OwnerObject!=nullptr;
		const Coord native=Get_Coord();
		const Coord point=attached ? Center_Coord() : native;
		const int value=Map[point].Tiberium_Value();
		if (subscribed) {
			auto e=GameExtensions::Battle::Native(YR_B_ORE_THRESHOLD,0,Owner,OwnerObject);
			e.kind=YR_B_ANIMATION;
			e.instance=ID;
			e.type_index=Type->Fetch_Heap_ID();
			e.position={point.X,point.Y,point.Z};
			e.data.scene.resource=value;
			const int64_t limit=GameExtensions::Battle::Reduce(e,INT_MIN,INT_MAX);
			if (limit) Invisible=value<=(limit<0 ? -limit : limit);
			else Invisible=!(attached ? Map[native].Tiberium_Value() : value);
		} else Invisible=!value;
#else
		CellClass * cellptr = Get_Cell_Ptr();
		if (cellptr != NULL && cellptr->Tiberium_Value() != 0) {
			Invisible = false;
		} else {
			Invisible = true;
		}
#endif
	}

	if (Type->MakeInfantry != -1) {
		Set_Occupy_Bit(PositionCoord);
	}

	if (Unpaused && PausedAnimFrame == Animation.Fetch_Stage()) {
		Unpaused = false;
	}

	if (HasExtras) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::ECS::DebrisTurn::Sprite turn(this);
		if (!turn.Live()) return;
#endif
		BounceResultType bounce_result = Bounce_AI();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!turn.Live() || !Type) return;
#endif
		if (bounce_result == BOUNCE_SETTLED || bounce_result == BOUNCE_IMPACT) {
			bool water = Map[Get_Coord()].Land_Type() == LAND_WATER;
			bool bridge = PositionCoord.Z >= Map.Get_Height_GL(PositionCoord) + BRIDGE_LEPTON_HEIGHT;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (water && !bridge && GameExtensions::Battle::Enabled(YR_B_ANIM_WATER))
				water=!GameExtensions::Battle::Scene(YR_B_ANIM_WATER,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
					{PositionCoord.X,PositionCoord.Y,PositionCoord.Z},{},0,0,1);
			if (!turn.Live()) return;
			const auto at=Bounce.Get_Bounce_Coord();
			const int handled=GameExtensions::Battle::DebrisImpact(YR_B_ANIMATION,Type->Fetch_Heap_ID(),
				Type->Name(),Owner,AnimationInvoker,{at.X,at.Y,at.Z},water && !bridge,Type->IsMeteor,
				int(Type->Damage),Type->Warhead,Type->ExpireAnim);
			if (!turn.Live()) return;
			if (handled>=0) {
				water=handled==0;
			} else if (water && !bridge) {
				if (!Type->IsMeteor && Rule->Wake) new AnimClass(Rule->Wake,PositionCoord);
				if (!turn.Live()) return;
				const int n=Rule->SplashList.Count();
				if (n>0) {
					const auto* splash=Rule->SplashList[Type->IsMeteor ? n-1 : 0];
					if (splash) new AnimClass(splash,PositionCoord+Coord(0,0,3));
				}
#else
			if (water && !bridge) {
				if (Type->IsMeteor) {
					new AnimClass(Rule->SplashList[Rule->SplashList.Count()-1], PositionCoord + Coord(0, 0, 3));
				} else {
					new AnimClass(Rule->Wake, PositionCoord);
					new AnimClass(Rule->SplashList[0], PositionCoord + Coord(0, 0, 3));
				}
#endif
			} else {
				if (Type->ExpireAnim != NULL) {
					Vector3 bouncecoord = Bounce.MyCoord;
					new AnimClass(Type->ExpireAnim, Coord(bouncecoord.X, bouncecoord.Y, bouncecoord.Z), 0, 1, ShapeFlags_Type(SHAPE_CENTER|SHAPE_WIN_REL|SHAPE_ZGRAD), -30);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!turn.Live()) return;
					if (Type->Warhead != NULL && Type->Damage != 0) {
#endif
					Explosion_Damage(Bounce.Get_Bounce_Coord(), Type->Damage, NULL, Type->Warhead, true, NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!turn.Live()) return;
#endif
					Combat_Lighting(Bounce.Get_Bounce_Coord(), Type->Damage, Type->Warhead);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					}
#endif
				}
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (!turn.Live()) return;
#endif
			if (!water || bridge) {
				Coord coord = Bounce.Get_Bounce_Coord();
				if (Type->Spawns != NULL && Type->SpawnCount > 0) {
					int count = Random_Pick(0, Type->SpawnCount) + Random_Pick(0, Type->SpawnCount);
					for (int i = 0; i < count; i++) {
						new AnimClass(Type->Spawns, coord);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (!turn.Live()) return;
#endif
					}
				}

				Rect updaterect(0, 0, 0, 0);
				if (Type->IsTiberium && !bridge) {
					for (int x = -Type->TiberiumSpreadRadius; x <= Type->TiberiumSpreadRadius; x++) {
						for (int y = -Type->TiberiumSpreadRadius; y <= Type->TiberiumSpreadRadius; y++) {
							if ((int)fastmath::sqrt((double)x * (double)x + (double)y * (double)y) <= Type->TiberiumSpreadRadius) {
								CellClass * cellptr = &Map[Cell(AdjacentCell[x & 0x07] + Cell(coord))];
								if (cellptr->Can_Tiberium_Germinate(NULL) && Type->TiberiumSpawnType != NULL) {
									new OverlayClass(OverlayTypes[Type->TiberiumSpawnType->HeapID + Random_Pick(0, 3)], cellptr->Fetch_CellID());
									cellptr->OverlayData = Random_Pick(0, 2);
									Rect overlayrect = cellptr->Overlay_Render_Rect();
									overlayrect.Y -= TacticalRect.Y;
									updaterect = Union(updaterect, overlayrect);
								}
							}
						}
					}
					TacticalMap->Register_Dirty_Area(updaterect);
				}
			}

			Delete_Me();
			return;
		}
	}

	if (IsActive && !UnableToContinue) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Type->TrailerAnim && Type->TrailerSeperation > 0 &&
			(Type->TrailerSeperation == 1 || Frame % Type->TrailerSeperation == 0)) {
			if (auto* child = new AnimClass(Type->TrailerAnim, Center_Coord(), 1, 1))
				GameExtensions::Battle::BindOwnedAnimation(*child, AnimationInvoker, Owner);
		}
#else
		if (Type->TrailerAnim != NULL && (Type->TrailerSeperation == 1 || (Frame % Type->TrailerSeperation == 0))) {
			new AnimClass(Type->TrailerAnim, Center_Coord(), 1);
		}
#endif
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!UnableToContinue && GameExtensions::Battle::Enabled(YR_B_CELL_PULSE) &&
		!GameExtensions::Battle::CellPulse(this)) return;
#endif
	if (Type == Rule->FlareAnim && Map[Center_Coord()].Cell_Building()) {
		UnableToContinue = true;
	}

	if (UnableToContinue) {
		Delete_Me();
		return;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	namespace Playback = YR::ECS::AnimationTurn;
	const auto turn = Playback::Begin(SkipProcessOnce, LoopDelay, IsActive);
	if (turn == Playback::Work::Start) {
		Start();
	} else if (turn == Playback::Work::Play) {
#else
	if (SkipProcessOnce) {
		SkipProcessOnce = false;
		return;
	}

	if (LoopDelay) {
		LoopDelay--;
		if (!LoopDelay) {
			Start();
		}
	} else if (IsActive) {
#endif
		if (Type->IsAnimatedTiberium) {
			OverlayType overlay = Map[Center_Coord() - Coord(CELL_LEPTON * 1.5, CELL_LEPTON * 1.5, 0)].Overlay;
			if (overlay == OVERLAY_NONE || OverlayTypes[overlay]->CellAnim != Type) {
				UnableToContinue = true;
			}
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Resolve_Animation_Bounds(*Type);
#else
		if (Type->End == -1) {
			Type->End = ((ShapeSet const *)Type->Get_Image_Data())->Get_Count();
			if (Type->Shadow) {
				Type->End /= 2;
			}
		}
		if (Type->LoopEnd == -1) {
			Type->LoopEnd = Type->End;
		}
#endif

		Mark(MARK_CHANGE);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Playback::Advance(Animation, PowerOff, Paused)) {
#else
		if (!PowerOff && !Paused && Animation.Graphic_Logic()) {
#endif
			int stage = Animation.Fetch_Stage();

			if (Type->Damage > 0 && !HasExtras) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				int damage = Type->Damage_Tick(Accum, OwnerObject && OwnerObject->Fetch_RTTI() == RTTI_TERRAIN, IsInert);
				if (!IsInert && GameExtensions::Battle::Enabled(YR_B_ANIM_DAMAGE)) {
					auto event=GameExtensions::Battle::Native(YR_B_ANIM_DAMAGE,damage,Owner,OwnerObject,AnimationInvoker);
					event.instance=ID;
					event.type_index=Type->Fetch_Heap_ID();
					const auto point=Center_Coord();
					event.position={point.X,point.Y,point.Z};
					event.data.scene.frame=stage;
					event.data.scene.layer=Type->End;
					event.data.scene.resource=Type->DamageWeapon ? Type->DamageWeapon->Fetch_ID() : -1;
					event.data.scene.type_name=Type->Name();
					damage=GameExtensions::Battle::Reduce(event,0,INT_MAX);
				}
				if (damage > 0) {
					const YR::Common::Combat::Engine::Identity live(this);
					const Coord position = Center_Coord();
					TechnoClass* firer=nullptr;
					HouseClass* damageOwner=Owner;
					int credit=0;
					if (GameExtensions::Battle::Enabled(YR_B_ANIM_HIT)) {
						auto e=GameExtensions::Battle::Native(YR_B_ANIM_HIT,0,Owner,OwnerObject,AnimationInvoker);
						e.instance=ID;
						e.type_index=Type->Fetch_Heap_ID();
						e.position={position.X,position.Y,position.Z};
						e.data.scene.frame=stage;
						e.data.scene.layer=Type->End;
						e.data.scene.resource=Type->DamageWeapon ? Type->DamageWeapon->Fetch_ID() : -1;
						e.data.scene.type_name=Type->Name();
						credit=GameExtensions::Battle::AnimCredit(e,damageOwner);
						if (credit&1) firer=AnimationInvoker;
						if (!firer && (credit&2) && OwnerObject && OwnerObject->Is_Techno())
							firer=static_cast<TechnoClass*>(OwnerObject);
						if (!firer && (credit&4) && IsBuildingAnim && Map.Is_Valid(position.As_Cell()))
							firer=Map[position].Cell_Building();
					}
					if (auto *weapon = Type->DamageWeapon) {
						if (weapon->Bullet && weapon->WarheadPtr && Map.In_Radar(position.As_Cell())) {
							auto *bullet = Create_Bullet(weapon->Bullet, &Map[position.As_Cell()], firer,
								damage, weapon->WarheadPtr, 0, weapon->IsBright);
							if (bullet) {
								bullet->Set_Weapon_Type(weapon);
								if ((credit&8) && damageOwner) {
									bullet->FiringOwnerSlot=damageOwner->HeapID;
									bullet->FiringOwnerID=damageOwner->Fetch_ID();
								}
								bullet->Limbo();
								bullet->Detonate(position);
								bullet->Release();
							}
						}
					} else {
						const auto *warhead = Type->Warhead ? Type->Warhead :
							(_stricmp(Type->IniName, "INVISO") == 0 ? Rule->C4Warhead : Rule->FlameDamage2);
						// Preserve native house filters independently of unit credit.
						if (warhead) Explosion_Damage(position, damage, firer, warhead, true, damageOwner);
					}
#else
				if (OwnerObject != NULL && OwnerObject->Fetch_RTTI() == RTTI_TERRAIN) {
					Accum += Type->Damage * 5;
				} else {
					Accum += Type->Damage;
				}

				if (Accum >= 1 && !IsInert) {
					int damage = Accum;
					Accum -= damage;
					if (strcmp(Type->IniName, "INVISO") == 0) {
						Explosion_Damage(Center_Coord(), damage, NULL, Rule->C4Warhead, true, NULL);
					} else {
						Explosion_Damage(Center_Coord(), damage, NULL, Rule->FlameDamage2, true, NULL);
					}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!live.Matches(this) || !IsActive || !Type) return;
#else
					if (!IsActive) {
						return;
					}
#endif
				}
			}

			if (Type->MiddleFrameIndex && Type->Start+stage == Type->MiddleFrameIndex && !HasExtras) {
				Middle();
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto boundary = Playback::Finish(*Type, Reverse, stage, RemainingIterations);
			if (boundary == Playback::Boundary::Bounce) {
				Animation.Set_Step(-Animation.Fetch_Step());
				return;
			}
			if (boundary != Playback::Boundary::Continue) {
				if (boundary == Playback::Boundary::Restart) {
#else
			if (Type->PingPong) {
				if ((RemainingIterations <= 1 && (stage >= Type->End || stage == 0)) || (RemainingIterations > 1 && (stage >= Type->LoopEnd-Type->Start || stage == Type->Start))) {
					Animation.Set_Step(-Animation.Fetch_Step());
					return;
				}
			}

			if ((RemainingIterations <= 1 && stage >= Type->End) || (RemainingIterations > 1 && stage >= Type->LoopEnd-Type->Start) || (Type->Shadow && !Type->Reverse && !Reverse && stage >= Type->LoopEnd-Type->Start) || ((Type->Reverse || Reverse) && stage <= 0)) {
				if (RemainingIterations && RemainingIterations != UCHAR_MAX) RemainingIterations--;
				if (RemainingIterations) {
#endif
					if (!Type->Reverse && !Reverse) {
						Animation.Set_Stage(Type->LoopStart-Type->Start);
					} else {
						Animation.Set_Stage(Type->LoopEnd);
					}
					if (Type->RandomLoopDelay.Min != 0 || Type->RandomLoopDelay.Max != 0) {
						LoopDelay = Random_Pick(Type->RandomLoopDelay.Min, Type->RandomLoopDelay.Max);
					}
				} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64) && defined(YR_B3_ART_V1)
					GameExtensions::Battle::Expiry::Emit(*this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (!Type->Next) {
						if (Type->MakeInfantry!=-1) Clear_Occupy_Bit(PositionCoord);
						if (GameExtensions::Modules::animationPlacementActive) {
							const YR::Common::Combat::Engine::Identity live(this);
							GameExtensions::Modules::AnimationPlacement(*this);
							if (!live.Matches(this) || !IsActive || !Type) return;
						}
					}
#endif
					if (Type->Next != NULL) {
						Type = Type->Next;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						Resolve_Animation_Bounds(*Type);
#else
						if (Type->End == -1) {
							Type->End = ((ShapeSet const *)Type->Get_Image_Data())->Get_Count();
							if (Type->Shadow) {
								Type->End /= 2;
							}
						}
						if (Type->LoopEnd == -1) {
							Type->LoopEnd = Type->End;
						}
#endif

						UnableToContinue = false;
						RemainingIterations = Type->LoopCount;
						Accum = 0;
						int delay = Type->Rate;
						if (Type->RandomRate.Min != 0 || Type->RandomRate.Max != 0) {
							delay = Random_Pick(Type->RandomRate.Min, Type->RandomRate.Max);
						}
						if (Type->Normalized) {
							Animation.Set_Rate(Options.Normalize_Delay(delay));
						} else {
							Animation.Set_Rate(delay);
						}
						Animation.Set_Stage(Type->Start);
						Start();
					} else if (Type->MakeInfantry != -1) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
						Clear_Occupy_Bit(PositionCoord);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (Type->MakeInfantry >= 0 && Type->MakeInfantry < Rule->AnimToInfantry.Count()) {
#else
						if (Type->MakeInfantry <= Rule->AnimToInfantry.Count()) {
#endif
							if (Owner == NULL || Owner->IsDefeated) {
								int count = Houses.Count();
								SideType side = SideClass::From_Name("Civilian");
								for (int i = 0; i < count; i++) {
									if (Houses[i]->Class->Side == side) {
										Owner = Houses[i];
										break;
									}
								}
							}
							if (Owner != NULL) {
								InfantryClass * infantry = (InfantryClass *)InfantryTypes[Rule->AnimToInfantry[Type->MakeInfantry]->HeapID]->Create_One_Of(Owner);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								if (infantry != NULL && infantry->Unlimbo(PositionCoord, DIR_SE)) {
									GameExtensions::Control::SpawnLanded(*this,*infantry);
#else
								if (infantry->Unlimbo(PositionCoord, DIR_SE)) {
#endif
									Cell cell = Center_Coord().As_Cell();
									CellClass * cellptr = &Map[cell];
									if (cellptr != NULL && cellptr->IsUnderBridge && PositionCoord.Z > cellptr->Center_Coord().Z) {
										infantry->Mark(MARK_UP);
										infantry->IsOnBridge = true;
										infantry->Mark(MARK_DOWN);
									}
									if (!Owner->IsHuman) {
										infantry->QueueMission(MISSION_HUNT, false);
									}
								} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
									delete infantry;
#else
									Animation.Set_Stage(Animation.Fetch_Stage() - 1);
									return;
#endif
								}
							}
						}
						TimeToDie = true;
						Delete_Me();
					} else {
						TimeToDie = true;
						Delete_Me();
					}
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00424B50
void AnimClass::Attach_To(ObjectClass * owner)
{
	if (OwnerObject != NULL) {
		ObjectClass * to = OwnerObject;

		bool down = IsDown;
		if (down) {
			Map.Remove(this);
		}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!AnimAttachments.HasOther(this, Anims)) {
#else
		int index;
		for (index = 0; index < Anims.Count(); index++) {
			if (Anims[index] != this && Anims[index]->OwnerObject == OwnerObject) break;
		}

		if (index == Anims.Count()) {
#endif
			to->Fire_Out();
			to->IsAnimAttached = false;
		}

		Coord center = Center_Coord();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (OwnerObject && Type && GameExtensions::Battle::Enabled(YR_B_UNLINK))
		    GameExtensions::Battle::Life(YR_B_UNLINK,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
		        {PositionCoord.X,PositionCoord.Y,PositionCoord.Z},nullptr,nullptr,OwnerObject->Fetch_ID());
		RemoveAnimationAttachment(this);
		AnchorMode=0;
#endif
		OwnerObject = NULL;

		Set_Coord(center);

		if (down) {
			Map.Submit(this);
		}
	}

	if (owner == NULL) return;

	Coord center = Center_Coord();
	Map.Remove(this);
	owner->IsAnimAttached = true;
	OwnerObject = owner;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AnimAttachments.Add(this);
	if (Type && GameExtensions::Battle::Enabled(YR_B_LINK))
		GameExtensions::Battle::Life(YR_B_LINK,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
			{center.X,center.Y,center.Z},owner,Owner,owner->Fetch_ID());
	if (Type && GameExtensions::Battle::Enabled(YR_B_ANCHOR)) {
		auto e=GameExtensions::Battle::Native(YR_B_ANCHOR,0,Owner,owner,AnimationInvoker);
		e.instance=ID;
		e.type_index=Type->Fetch_Heap_ID();
		e.position={center.X,center.Y,center.Z};
		e.data.scene.type_name=Type->Name();
		AnchorMode=static_cast<unsigned char>(GameExtensions::Battle::Reduce(e,0,2));
	}
	if (AnchorMode) Set_Coord(Coord(0,0,0));
	else
#endif
	Set_Coord(center - owner->Center_Coord());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A failed or deferred Unlimbo leaves no layer entry for Limbo to retire.
	// Remember the attachment, but let a successful Unlimbo submit it.
	if (IsInLimbo) return;
#endif
	Map.Submit(this);
}

// FUNCTION: GAMEMD 0x00424C90
void AnimClass::FUN_00424C90(BulletClass * bullet)
{
	AttachedBullet = bullet;
}

// FUNCTION: GAMEMD 0x00424CA0
void AnimClass::FUN_00424CA0(HouseClass * house)
{
	Owner = house;
}

// FUNCTION: GAMEMD 0x00424CB0
LayerType AnimClass::In_Which_Layer(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Type && OwnerObject && OwnerObject!=this && OwnerObject->Is_Techno() &&
		GameExtensions::Battle::Scene(YR_B_LAYER,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
			{PositionCoord.X,PositionCoord.Y,PositionCoord.Z},{},0,0,1)) return OwnerObject->In_Which_Layer();
#endif
	if (OwnerObject != NULL) {
		return(LAYER_GROUND);
	}
	if (Type != NULL) {
		return(Type->Layer);
	}
	return(LAYER_AIR);
}

// FUNCTION: GAMEMD 0x00424CE0
void AnimClass::Start(void)
{
	Mark(MARK_CHANGE);

	if (!IsInert && Type->Report != -1) {
		VocClass::PlayAt(Type->Report, Center_Coord(), &StartSoundAudioController);
	} else {
		StartSoundAudioController.Stop();
	}
	StopSoundAudioController.Stop();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Type && GameExtensions::Battle::Enabled(YR_B_VOICE)) {
		const Coord at = Center_Coord();
		auto e = GameExtensions::Battle::Native(YR_B_VOICE,-1,Owner,OwnerObject,AnimationInvoker);
		e.kind = YR_B_ANIM_VOICE;
		e.instance = ID;
		e.type_index = Type->Fetch_Heap_ID();
		e.position = {at.X,at.Y,at.Z};
		e.data.scene.type_name = Type->Name();
		e.data.scene.resource = Type->Report;
		const int voc = GameExtensions::Battle::Reduce(e,-1,VocArray.Count()-1);
		if (voc >= 0) VocClass::PlayAt(voc,at);
	}
#endif

	if (Type->MiddleFrameIndex == 0) {
		Middle();
	}

	if (!IsInert && Type->TiberiumChainReaction) {
		const auto reactionCenter=Center_Coord();
		CellClass * cptr = &Map[reactionCenter];
		TiberiumType tib = cptr->Tiberium_Type_Here();

		if (tib != TIBERIUM_NONE) {
			TiberiumClass * tiberium = Tiberiums[tib];
			cptr->Reduce_Tiberium(cptr->OverlayData + 1);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (tiberium->Debris.Count() > 0 && Scen->RandomNumber(0, 99) < tiberium->DebrisChance) {
#else
			if (tiberium->Debris.Count() > 0 && (abs(Scen->RandomNumber) % 3) == 0) {
#endif
				AnimClass * debris = new AnimClass(tiberium->Debris[Random_Pick(0, tiberium->Debris.Count()-1)], Center_Coord() + Coord(0, 0, 10));
				debris->LightConvert = ColorSchemes[tiberium->Color]->Converter;
				debris->TintColor = cptr->Brightness;
			}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto *warhead = tiberium->ExplosionWarhead ? tiberium->ExplosionWarhead : Rule->C4Warhead;
			// Attached anims store a relative PositionCoord. Damage must
			// use the same world coordinate as the resource consumed above.
			if (warhead) Explosion_Damage(reactionCenter, tiberium->HasExplosionDamage ?
				tiberium->ExplosionDamage : Rule->TiberiumExplosionDamage, nullptr, warhead, false, nullptr);
#else
			Explosion_Damage(PositionCoord, Rule->TiberiumExplosionDamage, NULL, Rule->C4Warhead, false, NULL);
#endif

			cptr->Recalc_Attributes();
			Map.Update_Cell_Zone(cptr->CellID);
			Map.Update_Cell_Subzones(cptr->CellID);
		}
	}
}

// FUNCTION: GAMEMD 0x00424F00
void AnimClass::Middle(void)
{
	Cell cell = Center_Coord().As_Cell();
	CellClass * cellptr = &Map[cell];

	int width = 30;
	int height = 30;

	SHPStruct const * shape = (SHPStruct const *)Get_Image_Data();
	if (shape != NULL) {
		if (Type->MiddleFrameWidth == -1) {
			Type->MiddleFrameWidth = shape->GetFrameBounds(Type->MiddleFrameIndex).Width;
		}
		if (Type->MiddleFrameHeight == -1) {
			Type->MiddleFrameHeight = shape->GetFrameBounds(Type->MiddleFrameIndex).Height;
		}
		width = Type->MiddleFrameWidth;
		height = Type->MiddleFrameHeight;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (GasSystem && Type->NumParticles > 0 && unsigned(Type->SpawnsParticle) < unsigned(ParticleTypes.Count())) {
		auto *particle = ParticleTypes[Type->SpawnsParticle];
		if (particle && (Type->ParticleRange.Minimum || Type->ParticleRange.Maximum)) {
			const Coord center = Center_Coord();
			const int aboveGround = center.Z - Map.Get_Height_GL(center);
			const double step = (2.0 * M_PI) / Type->NumParticles;
			// Draw one synchronized radius and angle per sector, interleaved with particle creation.
			for (int i = 0; i < Type->NumParticles; ++i) {
				const auto offset = Type->ParticleRange.Offset(Scen->RandomNumber, i, step);
				Coord pos(center.X + offset.X, center.Y + offset.Y, center.Z);
				if (unsigned(pos.X) >= MAP_CELL_W * CELL_LEPTON_W || unsigned(pos.Y) >= MAP_CELL_H * CELL_LEPTON_H) continue;
				auto &ground = Map[pos];
				if (&ground == &InvalidCell) continue;
				pos.Z = ground.Get_Height(pos) + aboveGround;
				GasSystem->Spawn_Particle(particle, pos);
			}
		} else if (particle) {
			// No extra random draws on the stock path.
			for (int i = 0; i < Type->NumParticles; ++i) GasSystem->Spawn_Particle(particle, PositionCoord);
		}
	}
#else
	if (Type->SpawnsParticle != -1) {
		for (int i = 0; i < Type->NumParticles; i++) {
			Coord pos = PositionCoord;
			GasSystem->Spawn_Particle(ParticleTypes[Type->SpawnsParticle], pos);
		}
	}
#endif

	if (HeightAGL < 30) {
		if (Type->Scorch && (!Type->Crater || Scen->RandomNumber(0, 0x7FFFFFFE) * (1.0 / 2147483646.0) < 0.5)) {
			SmudgeTypeClass::Scorch_The_Ground(Center_Coord(), width, height, false);
		} else if (Type->Crater) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (GameExtensions::Battle::Scene(YR_B_CRATER,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
					{PositionCoord.X,PositionCoord.Y,PositionCoord.Z},{},1,0,1))
#endif
				cellptr->Reduce_Tiberium(6);
			if (Type->ForceBigCraters) {
				SmudgeTypeClass::Crater_The_Ground(Center_Coord(), 300, 300, true);
			} else {
				SmudgeTypeClass::Crater_The_Ground(Center_Coord(), width, height, false);
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00425150
void AnimClass::Detach(AbstractClass const * target, bool all)
{
	BASECLASS::Detach(target, all);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Keep the original (possibly customized) ring across a cloak or pack.
	if (target && target==OwnerObject && OwnerObject->Is_Techno()) {
		const auto* owner=static_cast<const TechnoClass*>(OwnerObject);
		// Resolve the policy on the currently attached art, including a
		// damaged variant that is about to change on the next shield tick.
		if (!all && owner->ShieldAnimation==ID && Type && YR::View::DetachingForCloak(*owner) &&
			!ArtINI.Get_Bool(Type->Name(),"DetachOnCloak",true)) return;
		if (owner->MindControlRingAnim==this &&
			(all ? YR::Common::Conversion::Engine::RetainsControlDuringPacking(*owner)
				: YR::View::DetachingForCloak(*owner))) return;
	}
	if (!all && target && target==OwnerObject && Type && GameExtensions::Battle::Enabled(YR_B_KEEP_ANIM)) {
		auto e=GameExtensions::Battle::Native(YR_B_KEEP_ANIM,0,Owner,OwnerObject,AnimationInvoker);
		e.instance=ID;
		e.type_index=Type->Fetch_Heap_ID();
		e.data.scene.type_name=Type->Name();
		if (GameExtensions::Battle::Reduce(e,0,1)==1) return;
	}
	if (all && target && AnimationInvoker==target) AnimationInvoker=nullptr;
	if (all && target && ParentBuilding==target) ParentBuilding=nullptr;
#endif
	if (OwnerObject == target && target != NULL) {
		Map.Remove(this);
		OwnerObject->AnimPointerExpired(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (OwnerObject && Type && GameExtensions::Battle::Enabled(YR_B_UNLINK))
		    GameExtensions::Battle::Life(YR_B_UNLINK,YR_B_ANIMATION,ID,Type->Fetch_Heap_ID(),
		        {PositionCoord.X,PositionCoord.Y,PositionCoord.Z},nullptr,nullptr,OwnerObject->Fetch_ID());
		RemoveAnimationAttachment(this);
		AnchorMode=0;
#endif
		OwnerObject = NULL;
		UnableToContinue = true;
		Mark(MARK_UP);
	}
	if (Type == target) {
		Type = NULL;
	}
	if (AttachedBullet == target) {
		AttachedBullet = NULL;
		Delete_Me();
	}
	if (Owner == target) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Owner=nullptr;
#endif
		AttachedBullet = NULL;
		Delete_Me();
	}
}

// FUNCTION: GAMEMD 0x004251F0
void AnimClass::Do_Atom_Damage(HousesType ownerhouse, Cell const & cell)
{
	Coord coord(cell.X * 256 + 128, cell.Y * 256 + 128, 0);
	Explosion_Damage(coord, Rule->AtomDamage, NULL, Rule->NukeWarhead, false, NULL);
	if (Session.Type == GAME_NORMAL) {
		Set_Palette(GamePalette, 30, Call_Back);
	}
}

// FUNCTION: GAMEMD 0x00425260
void AnimClass::Disable(void)
{
	PowerOff = true;
}

// FUNCTION: GAMEMD 0x00425270
void AnimClass::Enable(void)
{
	PowerOff = false;
}

// FUNCTION: GAMEMD 0x00425280
HRESULT STDMETHODCALLTYPE AnimClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AnimAttachments.BeginLoad();
#endif
		new (this) AnimClass(NoInitClass());
		StartSoundAudioController.Init();
		StopSoundAudioController.Init();

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Request clears the slot immediately. Check presence in the image,
		// then queue every fixup before rejecting an invalid anchor.
		const bool validAnchor=AnchorMode<=2 && (!AnchorMode || YR_RAW_LINK(OwnerObject));
#endif
		Swizzle_Pointer(&Type);
		Swizzle_Pointer(&YR_RAW_LINK(OwnerObject));
		Swizzle_Pointer(&YR_RAW_LINK(AttachedBullet));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&YR_RAW_LINK(AnimationInvoker));
		Swizzle_Pointer(&YR_RAW_LINK(ParentBuilding));
#endif
		Swizzle_Pointer(&Owner);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// A saved converter is a process-local pointer. Only a resolved
		// palette or scheme below may publish a converter in this process.
		LightConvert=nullptr;
		if (!validAnchor || !std::memchr(PaletteName,0,sizeof PaletteName))
			return Swizzler.Fail(STG_E_INVALIDHEADER);
#endif

		if (LightConvertIndex > -1) {
			if (LightConvertIndex < ColorSchemes.Count()) {
				LightConvert = ColorSchemes[LightConvertIndex]->Converter;
				return(result);
			}
		} else {
			if (PaletteName[0] != '\0') {
				DynamicVectorClass<ColorScheme *> * palette = ColorScheme::GeneratePalette(PaletteName);
				if (palette != NULL) {
					ColorScheme * scheme = palette->GetItem(0);
					if (scheme != NULL) {
						LightConvert = scheme->Converter;
						return(result);
					}
				}
			}
			LightConvert = NULL;
		}
	}
	return(result);
}

// FUNCTION: GAMEMD 0x004253B0
HRESULT STDMETHODCALLTYPE AnimClass::Save(IStream * stream, BOOL cleardirty)
{
	if (LightConvert != NULL) {
		for (int index = ColorSchemes.Count() - 1; index >= 0; index--) {
			if (LightConvert == ColorSchemes[index]->Converter) {
				LightConvertIndex = index;
				goto done;
			}
		}
	}
	LightConvertIndex = -1;
done:
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x00425410
void AnimClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	if (OwnerObject != NULL) {
		crc(OwnerObject->Fetch_ID());
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(int(AnchorMode));crc(FiringOwnerResolved);
	crc(AnimationInvoker ? AnimationInvoker->Fetch_ID() : -1);
	crc(ParentBuilding ? ParentBuilding->Fetch_ID() : -1);
#endif
	crc((int)unknown_D0);
	crc(TintColor);
	crc(ZAdjust);
	crc(YSortAdjust);
	crc(LoopDelay);
	crc(Accum);
	crc(AnimFlags);
	crc(HasExtras);
	crc((int)RemainingIterations);
	crc(UseCellLightConvert);
	crc(DeleteOnMapCleanup);
	crc(UnableToContinue);
	crc(SkipProcessOnce);
	crc(PowerOff);
}

// FUNCTION: GAMEMD 0x00425510
int AnimClass::Stage_Count(void) const
{
	return(Type->End);
}

// FUNCTION: GAMEMD 0x00425520
ObjectTypeClass const * AnimClass::Class_Of(void) const
{
	return(Type);
}

// FUNCTION: GAMEMD 0x00425530
bool AnimClass::Limbo(void)
{
	if (Type != NULL && Type->IsVeins) {
		Map[(Coord const &)PositionCoord].IsAnimAttached = false;
	}

	if (BASECLASS::Limbo()) {
		Map.Remove(this);
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x004255B0
void AnimClass::Delete_Me(void)
{
#if defined(YR_X64_DX11)
	YR::Display::RenderEffectScope::Retire(this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::DebrisTurn::Sprite::Retire(this);
	YR::ECS::DebrisTurn::Impact::Retire(this);
#endif
	if (OwnerObject != NULL) {
		OwnerObject->AnimPointerExpired(this);
	}
	Attach_To(NULL);
	StartSoundAudioController.EndLooping();
	if (!IsInert && Type != NULL && Type->StopSound != -1) {
		VocClass::PlayAt(Type->StopSound, Center_Coord(), &StopSoundAudioController);
	}
	BASECLASS::Delete_Me();
}

// FUNCTION: GAMEMD 0x00425630
int AnimClass::Get_Height(void) const
{
	int z = Get_Coord().Z;
	if (OwnerObject != NULL) {
		z += OwnerObject->Get_Coord().Z;
	}
	return(z);
}

static inline Coord _Move_Coord(Coord const & start, DirType const & dir, int distance)
{
	double radians = dir.As_Radian();
	int y = start.Y - fastmath::sin(radians) * distance;
	int x = start.X + fastmath::cos(radians) * distance;
	Coord c;
	c.X = x;
	c.Y = y;
	c.Z = start.Z;
	return(c);
}

// FUNCTION: GAMEMD 0x00425670
void AnimClass::Flaming_Guy_AI(void)
{
	static const int _max_distance = 18;
	static const int _max_tries = 7;
	static const int _frame_divisor = 3;
	static const int _min_stage = 0;

	if (!FlamingGuyExpire) {
		Animation.Set_Rate(0);
	}

	if (FlamingGuyCoords != COORD_NONE && !FlamingGuyExpire) {
		Coord coord = PositionCoord;
		coord.Z = 0;
		Coord target = FlamingGuyCoords;
		target.Z = 0;
		if (coord.Distance_To(target) <= _max_distance) {
			if (!IsFalling) {
				Coord nextcoord = Next_Flaming_Guy_Coord();
				bool sink = (Map[FlamingGuyCoords].Land_Type() == LAND_WATER || Map[FlamingGuyCoords].Land_Type() == LAND_BEACH) && HeightAGL <= LEVEL_LEPTON_H;
				if (nextcoord != COORD_NONE && FlamingGuyRetries < _max_tries && !sink) {
					FlamingGuyRetries++;
					int z = PositionCoord.Z;
					Coord oldcoord = FlamingGuyCoords;
					if (z <= Map.Get_Height_GL(oldcoord) + 2 * LEVEL_LEPTON_H) {
						oldcoord.Z = Map.Get_Height_GL(oldcoord);
					} else {
						oldcoord.Z = Map.Get_Height_GL(oldcoord) + BRIDGE_LEPTON_HEIGHT;
					}
					PositionCoord = oldcoord;
					FlamingGuyCoords = nextcoord;
				} else {
					FlamingGuyCoords = COORD_NONE;
					FlamingGuyExpire = true;
					Animation.Set_Rate(1);
					Animation.Set_Stage(Type->RunningFrames * FACING_COUNT + 1);
					return;
				}
			}
		} else {
			int z = PositionCoord.Z;
			DirType direction = Direction(FlamingGuyCoords);
			Coord newcoord = _Move_Coord(PositionCoord, direction, _max_distance);
			if (z <= Map.Get_Height_GL(newcoord) + 2 * LEVEL_LEPTON_H) {
				newcoord.Z = Map.Get_Height_GL(newcoord);
			} else {
				newcoord.Z = Map.Get_Height_GL(newcoord) + BRIDGE_LEPTON_HEIGHT;
			}
			PositionCoord = newcoord;
		}

		if (!IsFalling) {
			Cell position = PositionCoord.As_Cell();
			if (PositionCoord.Z >= Map.Get_Height_GL(PositionCoord) + BRIDGE_LEPTON_HEIGHT) {
				if (!Map[Get_Coord()].IsUnderBridge && !Map[Adjacent_Cell(position, FACING_W)].IsUnderBridge && !Map[Adjacent_Cell(position, FACING_N)].IsUnderBridge) {
					IsFalling = true;
				}
			}
		}
	} else {
		if (!IsFalling) {
			if (!FlamingGuyExpire) {
				Coord nextcoord = Next_Flaming_Guy_Coord();
				if (nextcoord != COORD_NONE) {
					FlamingGuyCoords = nextcoord;
				} else {
					FlamingGuyCoords = COORD_NONE;
					FlamingGuyExpire = true;
					Animation.Set_Rate(1);
					Animation.Set_Stage(Type->RunningFrames * FACING_COUNT + 1);
				}
			}
		}
	}

	if (!FlamingGuyExpire) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Type->RunningFrames <= 0) {
			Delete_Me();
			return;
		}
#endif
		int stage = _min_stage;
		if (FlamingGuyCoords != COORD_NONE) {
			stage = Type->RunningFrames * (Facing_Sub(-1, ::Direction(Center_Coord(), FlamingGuyCoords).As_Dir8()));
		}
		Animation.Set_Stage(stage + Frame / _frame_divisor % Type->RunningFrames);
		return;
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto* image = static_cast<const ShapeSet*>(Get_Image_Data());
		if (!image || Animation.Fetch_Stage() >= image->Get_Count() / 2 - 1) {
#else
		int stage = ((ShapeSet const *)Get_Image_Data())->Get_Count() / 2 - 1;
		if (Animation.Fetch_Stage() >= stage) {
#endif
			Delete_Me();
		}
	}
}

// FUNCTION: GAMEMD 0x00425D10
Coord AnimClass::Next_Flaming_Guy_Coord(void)
{
	bool any = false;

	Cell cell = PositionCoord.As_Cell();
	int mindist = 10000;
	Cell mincell = CELL_NONE;

	for (int x = cell.X - 5; x < cell.X + 5; x++) {
		any = true;
		for (int y = cell.Y - 5; y < cell.Y + 5; y++) {
			if (Map.In_Local_Radar(Cell(x, y))) {
				CellClass * cellptr = &Map[Cell(x, y)];
				if (cellptr->Land_Type() == LAND_WATER && !cellptr->IsUnderBridge && !cellptr->Adjacent_Cell(FACING_W).IsUnderBridge && !cellptr->Adjacent_Cell(FACING_N).IsUnderBridge) {
					int dist = cellptr->CellID != cell ? Point2D(x - cell.X, y - cell.Y).Length() : 0;
					if (x > cell.X || y > cell.Y) {
						dist -= 3;
					}
					if (dist < mindist) {
						mindist = dist;
						mincell = Cell(x, y);
					}
				}
			}
		}
	}

	if (any && mincell != CELL_NONE) {
		int dx = mincell.X - cell.X;
		int dy = mincell.Y - cell.Y;
		Point2D step(0, 0);
		if (dx < 0) {
			step.X = -1;
		} else if (dx > 0) {
			step.X = 1;
		}
		if (dy < 0) {
			step.Y = -1;
		} else if (dy > 0) {
			step.Y = 1;
		}

		if (Is_Valid_Flaming_Guy_Cell(cell + Cell(step.X, step.Y))) {
			return(Coord(Cell(cell.X + step.X, cell.Y + step.Y)));
		}

		if (Is_Valid_Flaming_Guy_Cell(cell + Cell(step.X, 0))) {
			return(Cell(cell.X + step.X, cell.Y).As_Coord());
		}

		if (Is_Valid_Flaming_Guy_Cell(cell + Cell(0, step.Y))) {
			return(Cell(cell.X, cell.Y + step.Y).As_Coord());
		}
	}

	if (CELL_NONE == Cell(0, 0)) {
		FacingType dir = Random_Pick(FACING_FIRST, FacingType(FACING_COUNT - 1));
		for (int i = 0; i < FACING_COUNT; i++) {
			FacingType facing = FacingType((dir + i) % FACING_COUNT);
			Cell const & offset = AdjacentCell[(int)facing & 7];
			Cell newcell = cell + offset;
			if (Is_Valid_Flaming_Guy_Cell(newcell)) {
				return(newcell.As_Coord());
			}
		}
	}

	return(COORD_NONE);
}

// FUNCTION: GAMEMD 0x004260F0
bool AnimClass::Is_Valid_Flaming_Guy_Cell(Cell const & cell)
{
	CellClass * cptr = &Map[cell];

	if (cptr->IsUnderBridge && Get_Coord().Z - LEVEL_LEPTON_H * cptr->Height > 2 * LEVEL_LEPTON_H) {
		if ((cptr->BridgeFlag.Occupy.Building || cptr->BridgeFlag.Occupy.Monolith || cptr->BridgeFlag.Occupy.Vehicle)) {
			return(false);
		}
	} else {
		if (cptr->Land_Type() == LAND_ROCK || cptr->Land_Type() == LAND_TUNNEL || cptr->Land_Type() == LAND_WALL) {
			return(false);
		}
		if (cptr->Overlay != OVERLAY_NONE && OverlayTypes[cptr->Overlay]->IsWall) {
			return(false);
		}
		if ((cptr->Flag.Occupy.Building || cptr->Flag.Occupy.Monolith || cptr->Flag.Occupy.Vehicle) || LEVEL_LEPTON_H * cptr->Height - Get_Coord().Z > 2 * LEVEL_LEPTON_H) {
			return(false);
		}
	}
	return(true);
}

// FUNCTION: GAMEMD 0x004261D0
void AnimClass::Post_Load_Game(void)
{
#if defined(YR_X64_DX11)
	YR::Display::waterImpacts.Clear();
	YR::Display::localLights.Begin(0);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AnimAttachments.Clear();
#endif
	for (int i = 0; i < Anims.Count(); i++) {
		AnimClass * anim = Anims[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		AnimAttachments.Add(anim);
		// References are fixed up here. Reuse the load pass to restore
		// exactly the shield leases owned by these attachments.
		if (anim->OwnerObject && anim->OwnerObject->Is_Techno()) {
			auto& owner=*static_cast<TechnoClass*>(anim->OwnerObject);
			if (owner.ShieldAnimation==anim->Fetch_ID()) GameExtensions::Shield::RestoreIdle(owner);
		}
#endif
		if (anim->Type->IsAnimatedTiberium) {
			CellClass * cptr = &Map[anim->Get_Coord()];
			TiberiumType tib = cptr->Tiberium_Type_Here();
			if (tib != TIBERIUM_NONE) {
				TiberiumClass * tptr = Tiberiums[tib];
				if (tptr != NULL) {
					anim->LightConvert = ColorSchemes[tptr->Color]->Converter;
				}
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00426270
void AnimClass::Set_Occupy_Bit(Coord const & coord)
{
	int spot_index = CellClass::Spot_Index(coord);
	CellClass & cell = Map[coord];
	if (Map.Get_Height_GL(coord) + BRIDGE_LEPTON_HEIGHT <= coord.Z && cell.IsUnderBridge) {
		cell.BridgeFlag.Composite |= (1 << spot_index);
		cell.BridgeInfType = ((AbstractClass *)this)->Owner();
	} else {
		cell.Flag.Composite |= (1 << spot_index);
		cell.InfType = ((AbstractClass *)this)->Owner();
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::RuleViews::WatchOccupation(cell);
#endif
}

// FUNCTION: GAMEMD 0x00426300
void AnimClass::Clear_Occupy_Bit(Coord const & coord)
{
	int spot_index = CellClass::Spot_Index(coord);
	CellClass & cell = Map[coord];
	int height = Map.Get_Height_GL(coord);

	if (height + BRIDGE_LEPTON_HEIGHT <= coord.Z) {
		cell.BridgeFlag.Composite &= ~(1 << spot_index);
		if (!(cell.BridgeFlag.Composite & 0x1C)) {
			cell.BridgeInfType = HOUSE_NONE;
		}
	} else {
		cell.Flag.Composite &= ~(1 << spot_index);
		if (!(cell.Flag.Composite & 0x1C)) {
			cell.InfType = HOUSE_NONE;
		}
	}
}

// FUNCTION: GAMEMD 0x00426390
// ObjectClass::Is_Players_Army

// FUNCTION: GAMEMD 0x004263A0
// ObjectClass::Visual_Character

// FUNCTION: GAMEMD 0x004263B0
// ObjectClass::IsStrange

// FUNCTION: GAMEMD 0x004263C0
// ObjectClass::Full_Name

// FUNCTION: GAMEMD 0x004263D0
// ObjectClass::Fire_Coord

// FUNCTION: GAMEMD 0x00426410
// ObjectClass::Occupies_Cells

// FUNCTION: GAMEMD 0x00426420
// ObjectClass::IsDisguised

// FUNCTION: GAMEMD 0x00426430
// ObjectClass::IsDisguisedAs

// TEMPLATE: GAMEMD 0x00426440
// ?Draw_Pre_Render@ObjectClass@@UBEXABVPoint2D@@ABV?$TRect@H@@@Z

// TEMPLATE: GAMEMD 0x00426450
// ?Draw_Post_Render@ObjectClass@@UBEXABVPoint2D@@ABV?$TRect@H@@@Z

// FUNCTION: GAMEMD 0x00426460
// ObjectClass::IronCurtain

// FUNCTION: GAMEMD 0x00426470
// ObjectClass::StopAirstrikeTimer

// FUNCTION: GAMEMD 0x00426480
// ObjectClass::StartAirstrikeTimer

// FUNCTION: GAMEMD 0x00426490
// ObjectClass::IsIronCurtained

// FUNCTION: GAMEMD 0x004264A0
// ObjectClass::Destroy

// FUNCTION: GAMEMD 0x004264B0
// ObjectClass::Per_Cell_Process

// FUNCTION: GAMEMD 0x004264C0
// ObjectClass::Can_Enter_Cell

// FUNCTION: GAMEMD 0x004264D0
// ObjectClass::Can_Reach

// FUNCTION: GAMEMD 0x004264E0
// ObjectClass::IsBeingWarpedOut

// FUNCTION: GAMEMD 0x004264F0
// ObjectClass::IsWarpingIn

// FUNCTION: GAMEMD 0x00426500
// ObjectClass::IsWarpingSomethingOut

// FUNCTION: GAMEMD 0x00426510
// ObjectClass::IsNotWarping

// FUNCTION: GAMEMD 0x00426520
// ObjectClass::GetRemapColour

// FUNCTION: GAMEMD 0x00426530
// AnimClass::Fetch_Object_Size

// FUNCTION: GAMEMD 0x00426540
// AnimClass::GetClassID

// FUNCTION: GAMEMD 0x00426580
// AnimClass::Fetch_RTTI

// SYNTHETIC: GAMEMD 0x00426590
// ??_GAnimClass@@UAEPAXI@Z

// FUNCTION: GAMEMD 0x004265B0
// DirType::Direction

// TEMPLATE: GAMEMD 0x00426620
// ??0?$CDTimerClass@VFrameTimerClass@@@@QAE@ABVNoInitClass@@@Z

// TEMPLATE: GAMEMD 0x00426630
// ??B?$CDTimerClass@VFrameTimerClass@@@@QBEHXZ
