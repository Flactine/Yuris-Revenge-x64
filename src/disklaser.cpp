// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/battle_scene.h"
#include "game/ecs/effect_turn.h"
#include "game/ecs/ordered_pass.h"
#include "persistence/load_reference.h"
#include "persistence/reference_kind.h"
#endif
#include "combat.h"
#include "weapon.h"
#include "geometry.h"
#include <math.h>
#include "vector.h"
#include "disklaser.h"
#include "crc.h"
#include "face.h"
#include "swizzle.h"
#include "techno.h"

// SYNTHETIC: GAMEMD 0x004A6A60 SYMBOL
// _$E4
// SYNTHETIC: GAMEMD 0x004A6A90 SYMBOL
// _$E7
// SYNTHETIC: GAMEMD 0x004A6AB0 SYMBOL
// _$E10
// SYNTHETIC: GAMEMD 0x004A6AD0 SYMBOL
// _$E13
// SYNTHETIC: GAMEMD 0x004A6AF0 SYMBOL
// _$E16
// SYNTHETIC: GAMEMD 0x004A6B10 SYMBOL
// _$E19
// SYNTHETIC: GAMEMD 0x004A6B30 SYMBOL
// _$E22
// SYNTHETIC: GAMEMD 0x004A6B70 SYMBOL
// _$E25
// SYNTHETIC: GAMEMD 0x004A6BA0 SYMBOL
// _$E28
// SYNTHETIC: GAMEMD 0x004A6BD0 SYMBOL
// _$E31
// SYNTHETIC: GAMEMD 0x004A6C00 SYMBOL
// _$E34
// SYNTHETIC: GAMEMD 0x004A6C10 SYMBOL
// _$E37
// SYNTHETIC: GAMEMD 0x004A6C30 SYMBOL
// _$E40
// SYNTHETIC: GAMEMD 0x004A6C50 SYMBOL
// _$E45

extern const CLSID CLSID_DiskLaserClass;
extern DynamicVectorClass<AbstractClass *> ObjectsToDelete;
#include "weapon.h"
#include "geometry.h"

// SYNTHETIC: GAMEMD 0x004A6C70 SYMBOL
// _$E72
// SYNTHETIC: GAMEMD 0x004A6CB0 SYMBOL
// _$E70
DynamicVectorClass<DiskLaserClass *> DiskLasers;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
using DiskTurn = YR::ECS::EffectTurn<DiskLaserClass,true>;
using YR::ECS::DiskPass;
}
void DiskLaserClass::Update_All()
{
    // The rim advances every other turn. Keep its one-turn skip and
    // process only the original live range, even if a callback erases it.
    DiskPass::Run<true>(DiskLasers, [](DiskLaserClass& disk) { disk.AI(); });
}
#endif

// SYNTHETIC: GAMEMD 0x004A6CF0 SYMBOL
// _$E75
Point2D DiskLaserClass::DrawCoords[16] = {
	Point2D((int)(fastmath::cos(ONE_RAD * 270.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 270.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 292.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 292.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 315.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 315.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 337.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 337.0) * 240.0)),
	Point2D((int)(fastmath::cos(0.0) * 240.0), (int)(fastmath::sin(0.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 22.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 22.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 45.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 45.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 67.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 67.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 90.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 90.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 112.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 112.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 135.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 135.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 157.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 157.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 180.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 180.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 202.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 202.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 235.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 235.0) * 240.0)),
	Point2D((int)(fastmath::cos(ONE_RAD * 257.0) * 240.0), (int)(fastmath::sin(ONE_RAD * 257.0) * 240.0))
};

// FUNCTION: GAMEMD 0x004A71A0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void DiskLaserClass::Fire(TechnoClass * owner, AbstractClass * target, WeaponTypeClass * weapon, int damage)
#else
void DiskLaserClass::Fire(TechnoClass * owner, TechnoClass * target, WeaponTypeClass * weapon, int damage)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (Delay == Queued) return;
    DiskTurn::Retire(this);
#endif
	if (owner == NULL) {
		Mark_For_Removal();
		return;
	}
	if (target == NULL) {
		Mark_For_Removal();
		return;
	}
	if (weapon == NULL) {
		Mark_For_Removal();
		return;
	}
	Owner = owner;
	Damage = damage;
	Target = target;
	Weapon = weapon;
	DirType dir = ::Direction(owner->Center_Coord(), target->Center_Coord());
	Facing = ((int)(((((unsigned int)dir.Raw >> 11) + 1) >> 1) & 0xf) + 8) % 16;
	Delay = 0;
	Progress = 0;
}

#include "_map.h"
#include "_rules.h"
#include "builtype.h"
#include "building.h"
#include "house.h"
#include "laser.h"
#include "map.h"
#include "rules.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "anim.h"
#include "warhead.h"
#endif
#include "voc.h"
#include "inline.h"


// FUNCTION: GAMEMD 0x004A7340
void DiskLaserClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    DiskTurn turn(this);
    if (!turn.Live() || Delay == Queued) return;
    if (!Owner || !Target || !Weapon) {
        if (ObjectLinks::Unresolved(this)) return;
        Mark_For_Removal();
        return;
    }
#endif
	if (Delay < 0) {
		Mark_For_Removal();
		return;
	}
	if (Delay > 0) {
		Delay--;
		return;
	}

	int distance;
	{
		Coord oc = Owner->Center_Coord();
		if (Owner->In_Air()) {
			oc.Z = Target->Center_Coord().Z;
		}
		distance = Distance(oc, Target->Center_Coord());
	}
	if (Target->Fetch_RTTI() == RTTI_BUILDING) {
		BuildingClass * building = (BuildingClass *)Target;
		if (building != NULL) {
			distance += -(building->Class->Height(false) + building->Class->Width()) * 64;
			if (distance < 0) {
				distance = 0;
			}
		}
	}
	if (distance > Weapon->Range) {
		Mark_For_Removal();
		return;
	}
	if (Owner->IsCrashing) {
		Mark_For_Removal();
		return;
	}

	Coord fire = Owner->Fire_Coord(0, Coord(0, 0, 0));
	int ia = (Facing + Progress) % 16;
	int ib = (Facing - Progress + 16) % 16;
	int ic = (Facing + Progress + 1) % 16;
	int id = (Facing - Progress + 15) % 16;

	RGBClass color;
	RGBClass const * inner;
	RGBClass const * outer;
	if (Weapon->IsHouseColor) {
		inner = &Owner->House->LaserColor;
		color.Set_Red(inner->Get_Red() >> 1);
		color.Set_Green(inner->Get_Green() >> 1);
		color.Set_Blue(inner->Get_Blue() >> 1);
		outer = &color;
	} else {
		inner = &Weapon->LaserInnerColor;
		outer = &Weapon->LaserOuterColor;
	}
	RGBClass const * spread = &Weapon->LaserOuterSpread;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int radius=240;
	if (GameExtensions::Battle::Enabled(YR_B_DISK_RADIUS)) {
		auto e=GameExtensions::Battle::Native(YR_B_DISK_RADIUS,240,Owner->House,Owner,Target);
		e.data.combat.weapon=Weapon->Fetch_ID();
		e.position={fire.X,fire.Y,fire.Z};
		e.instance=ID;
		radius=GameExtensions::Battle::Reduce(e,0,32767);
        if (!turn.Live() || Delay < 0) return;
	}
	// Use the original sectors, and evaluate only the 1 or 4 requested
	// coordinates. Never overwrite the shared table for a different weapon.
	const auto rim=[radius](int i) {
		if (radius==240) return DrawCoords[i];
		static constexpr int degrees[]={270,292,315,337,0,22,45,67,90,112,135,157,180,202,235,257};
		const double angle=ONE_RAD*degrees[i];
		return Point2D(int(fastmath::cos(angle)*radius),int(fastmath::sin(angle)*radius));
	};
#else
	const auto rim=[](int i) { return DrawCoords[i]; };
#endif
	if (ia == ib && Progress != 0) {
		Coord start = fire + rim(ia);
		Coord end;
		if (Target != NULL && (Target->AbstractFlags & 2)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            end = static_cast<ObjectClass*>(Target)->Target_Coord();
#else
			end = Target->Target_Coord();
#endif
		} else {
			end = Target->As_Coord();
		}
		new LaserDrawClass(start, end, 0, true, *inner, *outer, *spread, Weapon->LaserDuration, false, true, 1.0f, 0.0f);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (auto const *warhead = Weapon->WarheadPtr) {
			if (Rule->DiskLaserAnimEnabled) {
				if (auto *anim = Combat_Anim(Damage, warhead, LAND_CLEAR, end))
					Mark_Bright_Anim(new AnimClass(anim, end), warhead, Weapon->IsBright);
			}
            if (!turn.Live() || Delay < 0) return;
			if (Weapon->IsBright) {
				const unsigned flags = (warhead->CLDisableRed ? 2u : 0u) |
					(warhead->CLDisableGreen ? 4u : 0u) | (warhead->CLDisableBlue ? 8u : 0u);
				Combat_Lighting(end, Damage, warhead, true, flags);
                if (!turn.Live() || Delay < 0) return;
			}
		}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        // A lethal impact can retire either endpoint or re-enter this disk.
        // Commit the shot first. Keep the firing sound if just the victim died.
        Delay = -1;
#endif
		Explosion_Damage(end, Damage, Owner, Weapon->WarheadPtr, true, NULL);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        if (!turn.Live() || !Owner) return;
#endif
		if (Weapon->Sound.Count() > 0) {
			VocClass::PlayAt(Weapon->Sound.Pick(Owner->SoundRandomSeed), start);
		}
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		Delay = -1;
#endif
		return;
	}

	{
		int duration = 8 - Progress;
		Point2D const & pa = rim(ia);
		Point2D const & pb = rim(ib);
		Point2D const & pc = rim(ic);
		Point2D const & pd = rim(id);
		Coord a = fire + pa;
		Coord c = fire + pc;
		if (Progress == 0 && Rule->DiskLaserChargeUp != -1) {
			VocClass::PlayAt(Rule->DiskLaserChargeUp, a);
		}
		new LaserDrawClass(a, c, 0, true, *inner, *outer, *spread, duration, false, true, 1.0f, 0.5f);
		a = fire + pb;
		c = fire + pd;
		new LaserDrawClass(a, c, 0, true, *inner, *outer, *spread, duration, false, true, 1.0f, 0.5f);
	}
	Delay = 1;
	Progress++;
}


// FUNCTION: GAMEMD 0x004A7900
void DiskLaserClass::PointerGotInvalid(AbstractClass * invalid)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (!invalid || (invalid != Owner && invalid != Target)) return;
    if (invalid == Owner) Owner = nullptr;
    if (invalid == Target) Target = nullptr;
    Mark_For_Removal();
#else
	if (invalid == Owner) {
		Delay = -1;
		ObjectsToDelete.Add(this);
	}
	if (invalid == Target) {
		Delay = -1;
		ObjectsToDelete.Add(this);
	}
#endif
}

// FUNCTION: GAMEMD 0x004A79D0
void DiskLaserClass::Mark_For_Removal(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (Delay == Queued) return;
    Delay = ObjectsToDelete.Add(this) ? Queued : -1;
#else
	Delay = -1;
	ObjectsToDelete.Add(this);
#endif
}

// FUNCTION: GAMEMD 0x004A7A30
DiskLaserClass::DiskLaserClass(void) :
	BASECLASS()
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    YR_RAW_LINK(Owner) = nullptr;
    YR_RAW_LINK(Target) = nullptr;
    ObjectLinks::Register(this);
#else
	Owner = NULL;
	Target = NULL;
#endif
	Weapon = NULL;
	Delay = 0;
	Facing = 0;
	Progress = 0;
	Damage = 0;
	DiskLasers.Add(this);
}

// FUNCTION: GAMEMD 0x004A7AD0
DiskLaserClass::DiskLaserClass(NoInitClass const & x) :
	BASECLASS(x)
{
}

// FUNCTION: GAMEMD 0x004A7B00
DiskLaserClass::~DiskLaserClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    DiskTurn::Retire(this);
    ObjectLinks::Unregister(this);
    if (Delay == Queued) ObjectsToDelete.Delete(this);
    const int slot = DiskLasers.ID(this);
    if (slot >= 0 && DiskLasers.Delete_Index(slot)) DiskPass::Erased(DiskLasers, slot);
#else
	DiskLasers.Delete(this);
#endif
}

// FUNCTION: GAMEMD 0x004A7B80
void DiskLaserClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    crc(Delay < 0 ? -1 : Delay);
    if (Delay < 0 || ObjectLinks::Unresolved(this)) return;
    crc(Facing);
    crc(Progress);
    crc(Damage);
    crc(Owner ? Owner->Fetch_ID() : -1);
    crc(Target ? int(Target->Fetch_RTTI()) : int(RTTI_NONE));
    if (Target && Target->Fetch_RTTI()==RTTI_CELL) {
        auto cell = Target->Center_Coord().As_Cell();
        crc(cell.X);
        crc(cell.Y);
    } else crc(Target ? Target->Fetch_ID() : -1);
    crc(Weapon ? Weapon->Fetch_ID() : -1);
#endif
}

// FUNCTION: GAMEMD 0x004A7B90
HRESULT STDMETHODCALLTYPE DiskLaserClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (Delay == Queued) return STG_E_INVALIDFUNCTION;
#endif
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) DiskLaserClass(NoInitClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        DiskTurn::Retire(this);
        ObjectLinks::Restoring(this);
        // The transient deletion queue is not serialized.
        if (Delay < 0) Delay = -1;
        if (unsigned(Facing) >= 16 || unsigned(Progress) > 8 ||
            (Delay >= 0 && (!Owner || !Target || !Weapon))) {
            YR_RAW_LINK(Owner) = nullptr;
            YR_RAW_LINK(Target) = nullptr;
            Weapon = nullptr;
            return STG_E_INVALIDHEADER;
        }
        result = NativeSave::RequestReference(YR_RAW_LINK(Owner),NativeSave::TechnoReference);
        if (SUCCEEDED(result)) result = NativeSave::RequestReference(YR_RAW_LINK(Target),NativeSave::SceneReference);
        if (SUCCEEDED(result)) result = NativeSave::RequestReference(Weapon,RTTI_WEAPONTYPE);
#else
		Swizzle_Pointer(&Owner);
		Swizzle_Pointer(&Target);
		Swizzle_Pointer(&Weapon);
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x004A7C10
HRESULT STDMETHODCALLTYPE DiskLaserClass::Save(IStream * stream, BOOL cleardirty)
{
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x004A7C30
HRESULT STDMETHODCALLTYPE DiskLaserClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_DiskLaserClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x004A7C70
int DiskLaserClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x004A7C80
RTTIType DiskLaserClass::Fetch_RTTI(void) const
{
	return(RTTI_DISKLASER);
}

// SYNTHETIC: GAMEMD 0x004A7C90
// ??_GDiskLaserClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x004A7D20
// ?Clear@?$DynamicVectorClass@PAVDiskLaserClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x004A7D50
// ?ID@?$DynamicVectorClass@PAVDiskLaserClass@@@@UAEHPBQAVDiskLaserClass@@@Z

// TEMPLATE: GAMEMD 0x004A7D70
// ?GetItem@?$VectorClass@PAVDiskLaserClass@@@@UBEPAVDiskLaserClass@@H@Z

// TEMPLATE: GAMEMD 0x004A7D80
// ??8?$VectorClass@PAVDiskLaserClass@@@@UBE_NABV0@@Z

// TEMPLATE: GAMEMD 0x004A7DC0
// ?Resize@?$VectorClass@PAVDiskLaserClass@@@@UAE_NHPBQAVDiskLaserClass@@@Z

// TEMPLATE: GAMEMD 0x004A7E70
// ?Clear@?$VectorClass@PAVDiskLaserClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x004A7EA0
// ?ID@?$VectorClass@PAVDiskLaserClass@@@@UAEHABQAVDiskLaserClass@@@Z

// TEMPLATE: GAMEMD 0x004A7EE0
// ?ID@?$VectorClass@PAVDiskLaserClass@@@@UAEHPBQAVDiskLaserClass@@@Z

// TEMPLATE: GAMEMD 0x004A7F00
// ?Resize@?$DynamicVectorClass@PAVDiskLaserClass@@@@UAE_NHPBQAVDiskLaserClass@@@Z

// TEMPLATE: GAMEMD 0x004A7FB0
// ?ID@?$DynamicVectorClass@PAVDiskLaserClass@@@@UAEHABQAVDiskLaserClass@@@Z

// TEMPLATE: GAMEMD 0x004A7FE0
// ?Add@?$DynamicVectorClass@PAVAbstractClass@@@@QAE_NABQAVAbstractClass@@@Z

// TEMPLATE: GAMEMD 0x004A8030
// ??_G?$VectorClass@PAVDiskLaserClass@@@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x004A8080
// ??_G?$DynamicVectorClass@PAVDiskLaserClass@@@@UAEPAXI@Z
