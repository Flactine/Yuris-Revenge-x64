// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/battle_scene.h"
#include "game/extensions/achievement_combat.h"
#include "unit.h"
#include "unittype.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/rule_views.h"
#include "game/extensions/yrpp_a.h"
#include "psystype.h"
#endif
#include "geometry.h"
#include "parasite.h"
#include "anim.h"
#include "crc.h"
#include "foot.h"
#include "globals.h"
#include "notify.h"
#include "tracker.h"
#include "swizzle.h"
#include "_map.h"
#include "cell.h"
#include "house.h"
#include "inline.h"
#include "weapon.h"
#include "partsys.h"
#include "_rules.h"
#include "rules.h"
#include "warhead.h"
#include "scenario.h"
#include <new.h>


// SYNTHETIC: GAMEMD 0x00628F80 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00628FB0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00628FD0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00628FF0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00629010 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00629030 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00629050 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00629090 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x006290C0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x006290F0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00629120 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00629130 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00629150 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00629170 SYMBOL
// _$E41
// SYNTHETIC: GAMEMD 0x00629190 SYMBOL
// _$E123
// SYNTHETIC: GAMEMD 0x006291D0 SYMBOL
// _$E121
DynamicVectorClass<ParasiteClass *> Parasites;

// FUNCTION: GAMEMD 0x00629210
ParasiteClass::ParasiteClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	WeaponSlot = 0;
	Owner = Victim = nullptr;
	YR_RAW_LINK(GrappleAnim) = nullptr;
	GrappleAnimGotInvalid = false;
	GrappleAnimFrame = GrappleAnimDelay = GrappleState = 0;
#endif
	Parasites.Add(this);
}

// FUNCTION: GAMEMD 0x006292B0
ParasiteClass::ParasiteClass(FootClass * owner)
{
	Owner = owner;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	WeaponSlot = 0;
#endif
	Victim = NULL;
	DamageDeliveryTimer = 0;
	SuppressionTimer = 0;
	GrappleAnimGotInvalid = false;
	GrappleAnimFrame = 0;
	GrappleAnimDelay = 0;
	YR_RAW_LINK(GrappleAnim) = NULL;
	GrappleState = 0;
	Parasites.Add(this);
}

// FUNCTION: GAMEMD 0x00629390
ParasiteClass::ParasiteClass(NoInitClass const & x) :
	AbstractClass(x)
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	, SuppressionTimer(x), DamageDeliveryTimer(x)
#endif
{
}

// FUNCTION: GAMEMD 0x006293E0
ParasiteClass::~ParasiteClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (ObjectLinks::Unresolved(this)) {
		YR_RAW_LINK(GrappleAnim) = nullptr;
		ObjectLinks::Unregister(this);
	}
#endif
	Clear_Grapple();
	Parasites.Delete(this);
}

// FUNCTION: GAMEMD 0x006294D0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
WeaponTypeClass const *ParasiteClass::Active_Weapon() const
{
	if (!Owner || WeaponSlot < 0 || WeaponSlot >= TechnoTypeClass::MAX_WEAPONS) return nullptr;
	const auto *slot = Owner->Get_Class_Weapon_Data(WeaponSlot);
	const auto *weapon = slot ? slot->Weapon : nullptr;
	return weapon && weapon->WarheadPtr && weapon->WarheadPtr->Parasite ? weapon : nullptr;
}
#endif
void ParasiteClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(WeaponSlot);
#endif
	if (GrappleAnim != NULL) {
		crc(GrappleAnim->Fetch_ID());
	}
	crc(GrappleState);
	crc(GrappleAnimFrame);
	crc(GrappleAnimDelay);
	crc(GrappleAnimGotInvalid);
}

// FUNCTION: GAMEMD 0x00629530
void ParasiteClass::Clear_Grapple(void)
{
	GrappleAnimFrame = 0;
	GrappleAnimDelay = 0;
	GrappleState = 0;
	if (GrappleAnim != NULL) {
		GrappleAnim->Delete_Me();
		GrappleAnim = NULL;
	}
	if (GrappleAnimGotInvalid) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		AnimPtrTracker.Delete(this);
#endif
		GrappleAnimGotInvalid = false;
	}
}

// FUNCTION: GAMEMD 0x006295B0
HRESULT STDMETHODCALLTYPE ParasiteClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (result >= 0) {
		new (this) ParasiteClass(NoInitClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ObjectLinks::RestoreAnimationWatch(this, GrappleAnim != nullptr);
#else
		if (GrappleAnim != NULL) {
			AnimPtrTracker.Add(this);
		}
#endif
		Swizzle_Pointer(&Owner);
		Swizzle_Pointer(&Victim);
		Swizzle_Pointer(&YR_RAW_LINK(GrappleAnim));
	}
	return(result);
}

// FUNCTION: GAMEMD 0x006296B0
HRESULT STDMETHODCALLTYPE ParasiteClass::Save(IStream * stream, BOOL cleardirty)
{
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x006296D0
HRESULT STDMETHODCALLTYPE ParasiteClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_ParasiteClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x00629710
void ParasiteClass::Reset_Grapple_Counters(void)
{
	GrappleAnimDelay = 0;
	GrappleAnimFrame = 0;
}

// FUNCTION: GAMEMD 0x00629720
bool ParasiteClass::UpdateGrapple(void)
{
	DirType dir = Victim->PrimaryFacing.Current();
	int base;
	int limit;
	switch (GrappleState) {
		case 0:
		case 1:
			base = 0;
			limit = 3;
			break;
		case 2:
			base = 80;
			limit = 4;
			break;
		default:
			base = 160;
			limit = 4;
			break;
	}
	if (++GrappleAnimDelay >= limit) {
		GrappleAnimDelay = 0;
		if (++GrappleAnimFrame >= 10) {
			return true;
		}
		if (GrappleAnim != NULL) {
			GrappleAnim->Animation.Set_Rate(128);
			GrappleAnim->Animation.Set_Stage(GrappleAnimFrame + base + dir.As_Dir8() * 10);
		}
	}
	return false;
}

// FUNCTION: GAMEMD 0x006297F0
void ParasiteClass::UpdateSquid(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto *weapon = Active_Weapon();
	if (!weapon) {
		if (Owner && Victim) ExitUnit();
		return;
	}
#else
	WeaponTypeClass * weapon = Owner->Get_Class_Weapon_Data(0)->Weapon;
#endif
	int damage;
	WarheadTypeClass const * warhead = weapon->WarheadPtr;
	Coord coord = Victim->Position;
	CellClass * cell = Victim->Get_Cell_Ptr();
	double factor = 1.0;
	if (cell != NULL && !cell->Is_Tile_Water()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto* source=Owner;
		const int id=source->Fetch_ID();
		ExitUnit();
		if (TargetTracker[id]==source) source->ParalysisTimer=0;
#else
		ExitUnit();
		if (Owner != NULL) {
			Owner->ParalysisTimer = 0;
		}
#endif
		return;
	}
	Victim->ParalysisTimer = warhead->Paralyzes;

	switch (GrappleState) {
		case 0:
		{
			Victim->AngleRotatedSideways = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            const int chosen=GameExtensions::Modules::ParasiteFor(*Owner->Techno_Type_Class(),*warhead).grapple;
            const AnimType anim=chosen>=0 ? AnimType(chosen) :
                chosen==YR_PARASITE_OFF ? AnimType(-1) : AnimTypeClass::From_Name("SQDG");
#else
			AnimType anim = AnimTypeClass::From_Name("SQDG");
#endif
			if (anim != -1) {
				AnimTypeClass * type = AnimTypes[anim];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
                // AnimClass infers an unspecified end frame from the image.
                // Missing art must not interrupt the grapple state machine.
                if (type && (type->End!=-1 || type->Get_Image_Data())) {
#else
                if (type != NULL) {
#endif
                    AnimClass * grapple = new AnimClass(type, coord, 0, 1, ShapeFlags_Type(0x600), 0, false);
					if (grapple != NULL) {
						GrappleAnim = grapple;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
						AnimPtrTracker.Add(this);
#endif
					}
				}
			}
			GrappleState = 1;
			Reset_Grapple_Counters();
			UpdateGrapple();
			break;
		}

		case 1:
			if (UpdateGrapple()) {
				GrappleState = Scen->RandomNumber(0, 1) ? 2 : 3;
				Reset_Grapple_Counters();
				UpdateGrapple();
				Victim->CreateWakes(coord);
			}
			break;

		case 2:
			factor = -1.0;

		case 3:
			if (UpdateGrapple()) {
				GrappleState = 4;
				Reset_Grapple_Counters();
				UpdateGrapple();
			}
			{
				double angle = GrappleAnimFrame * factor * 0.31415926535897931;
				Victim->AngleRotatedSideways = (float)fastmath::sin(angle) * 0.78539819f;
			}
			break;

		case 4:
		{
			Victim->AngleRotatedSideways = 0;
			int count = Rule->SplashList.Count();
			double rad = -Victim->PrimaryFacing.Current().As_Radian();
			double cosine = fastmath::cos(rad);
			double sine = fastmath::sin(rad);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (count > 0)
#endif
			for (int i = 0; i < 3; i++) {
				double dx = i * 128.0 - 128.0;
				double dy = 64.0;
				if (Scen->RandomNumber(0, 1)) {
					dy = -64.0;
				}
				int ox = (int)(dx * cosine - dy * sine);
				int oy = (int)(dx * sine + dy * cosine);
				Coord splash = coord + Coord(ox, oy, 0);
				new AnimClass(Rule->SplashList[Scen->RandomNumber(0, count - 1)], splash, 2, 1, ShapeFlags_Type(0x600), -10, false);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (warhead->Culling && warhead->Affects_House(Owner->House, Victim->House) &&
				warhead->Should_Cull(*Victim, Owner)) {
				if (Victim->Fetch_RTTI()==RTTI_UNIT && Rule->C4Warhead &&
					!GameExtensions::Modules::Movement(*Victim->Techno_Type_Class(), YR_MOVE_SQUID_SINK, 1)) {
					// Failed exit can delete the parasite and its owner synchronously.
					auto* source=Owner;
					auto* target=Victim;
					const int from=source->Fetch_ID(), to=target->Fetch_ID();
					Clear_Grapple();
					ExitUnit();
					if (TargetTracker[from]!=source) source=nullptr;
					if (source) source->ParalysisTimer=0;
					if (TargetTracker[to]==target && target->Strength>0) {
						int lethal=target->Strength;
						target->Take_Damage(lethal,0,Rule->C4Warhead,source,true,false,nullptr);
					}
					return;
				}
#else
			if (warhead->Culling && (Victim->GetHealthStatus() == HEALTH_RED || (Victim->GetHealthStatus() == HEALTH_YELLOW && Owner->Veterancy.Is_Elite()))) {
#endif
				if (Owner->Techno_Type_Class()->IsTrainable
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					&& !Owner->House->Is_Ally(Victim)
#endif
				) {
					TechnoTypeClass const * victimtype = Victim->Techno_Type_Class();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					Victim->Credit_Kill_Experience(*Owner, victimtype->Cost_Of(Victim->House));
#else
					TechnoTypeClass const * ownertype = Owner->Techno_Type_Class();
					Owner->Veterancy.Made_A_Kill(ownertype->Cost_Of(Owner->House), victimtype->Cost_Of(Victim->House));
#endif
				}
				FootClass * victim = Victim;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// ExitUnit may destroy both the parasite and its owner. Do not
				// dereference this after it, even for the native sinking path.
				auto* source=Owner;
				const int from=source->Fetch_ID(), to=victim->Fetch_ID();
				Clear_Grapple();
				ExitUnit();
				if (TargetTracker[from]!=source) source=nullptr;
				if (source) source->ParalysisTimer=0;
				if (TargetTracker[to]!=victim || victim->Strength<=0) return;
				victim->IsSinking=true;
				victim->Death_Announcement(source);
				if (TargetTracker[to]==victim) victim->Stun();
				return;
#else
				ExitUnit();
				victim->IsSinking = true;
				victim->Death_Announcement(Owner);
				victim->Stun();
				Clear_Grapple();
				Owner->ParalysisTimer = 0;
				return;
#endif
			}
			damage = weapon->Attack;
			Victim->Take_Damage(damage, 0, warhead, Owner, false, true, NULL);
			if (Victim != NULL) {
				GrappleState = Scen->RandomNumber(0, 1) ? 2 : 3;
				Reset_Grapple_Counters();
				UpdateGrapple();
				Victim->CreateWakes(coord);
			} else {
				Clear_Grapple();
			}
			break;
		}

		default:
			ExitUnit();
			break;
	}

	AnimClass * grapple = GrappleAnim;
	if (grapple != NULL && Owner != NULL && Victim != NULL) {
		CellClass * vcell = Victim->Get_Cell_Ptr();
		if (Victim != grapple->OwnerObject) {
			grapple->Attach_To(Victim);
			grapple->LightConvert = Owner->GetRemapColour();
			if (vcell != NULL) {
				grapple->TintColor = vcell->Brightness;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00629E90
void FootClass::CreateWakes(Coord coords)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto* animation=GameExtensions::Battle::Wake(*this,YR_B_GRAPPLE,Rule->Wake);
#endif
	double rad = -PrimaryFacing.Current().As_Radian();
	double cosine = fastmath::cos(rad);
	double sine = fastmath::sin(rad);
	for (int i = 0; i < 3; i++) {
		double dx = Scen->RandomNumber(-180, 180);
		double dy = Scen->RandomNumber(-64, 64);
		int ox = (int)(dx * cosine - dy * sine);
		int oy = (int)(dx * sine + dy * cosine);
		Coord wake = coords + Coord(ox, oy, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (animation) new AnimClass(animation, wake, 0, 1, ShapeFlags_Type(0x600), 0, false);
#else
		new AnimClass(Rule->Wake, wake, 0, 1, ShapeFlags_Type(0x600), 0, false);
#endif
	}
}

// FUNCTION: GAMEMD 0x00629FD0
void ParasiteClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Owner) return;
#endif
	if (Victim == NULL) {
		return;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Rule && Rule->UpdateParasites && Owner->IsInLimbo && Owner->IsActive && Victim->IsActive)
		Owner->Set_Coord(Victim->Get_Coord());
#endif
	if (Owner->Techno_Type_Class()->Naval && Owner->Techno_Type_Class()->Organic) {
		UpdateSquid();
		return;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto *weapon = Active_Weapon();
	if (!weapon) {
		if (Owner && Victim) ExitUnit();
		return;
	}
#else
	WeaponTypeClass * weapon = Owner->Get_Class_Weapon_Data(0)->Weapon;
#endif
	WarheadTypeClass const * warhead = weapon->WarheadPtr;
	Coord coord = Victim->Position;
	if (DamageDeliveryTimer != 0) {
		return;
	}
	DamageDeliveryTimer = weapon->ROF;
	Victim->ParalysisTimer = warhead->Paralyzes;
	int damage;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    const auto policy=GameExtensions::Modules::ParasiteFor(*Owner->Techno_Type_Class(),*warhead);
    const auto kind=Victim->Fetch_RTTI();
    const unsigned category=kind==RTTI_INFANTRY ? YR_CULL_INFANTRY :
        kind==RTTI_UNIT ? YR_CULL_UNIT : kind==RTTI_AIRCRAFT ? YR_CULL_AIRCRAFT : 0;
    if (policy.cull & category) {
#else
	if (Victim->Fetch_RTTI() == RTTI_INFANTRY) {
#endif
		damage = Victim->Strength;
		Victim->Take_Damage(damage, 0, warhead, Owner, true, true, NULL);
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
        const auto* system=policy.system>=0 ? ParticleSystemTypes[policy.system] :
            policy.system==YR_PARASITE_OFF ? nullptr : Rule->DefaultSparkSystem;
        if (system) new ParticleSystemClass(system,coord,nullptr,nullptr,COORD_NONE,nullptr);
#else
		new ParticleSystemClass(Rule->DefaultSparkSystem, coord, NULL, NULL, COORD_NONE, NULL);
#endif
		DirType dir = Victim->PrimaryFacing.Current();
		if (weapon->Anim.Count() != 0) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			AnimTypeClass const * type = weapon->Anim[weapon->Anim.Count() == 8 ? (int)dir.As_Dir8() : 0];
#else
			AnimTypeClass const * type = weapon->Anim[dir.As_Dir8()];
#endif
			if (type != NULL) {
				new AnimClass(type, coord, 0, 1, ShapeFlags_Type(0x600), 0, false);
			}
		}
		dir = dir.Left_90();
		int side = Scen->RandomNumber(0, 1) ? -2 : 2;
		double rad = dir.As_Radian();
		Coord pushed((int)(fastmath::cos(rad) * side + coord.X), (int)(coord.Y - fastmath::sin(rad) * side), coord.Z);
		Victim->vt_entry_3D8(pushed, 1.5f, false);
		damage = weapon->Attack;
		Victim->Take_Damage(damage, 0, warhead, Owner, false, true, NULL);
	}
}

// FUNCTION: GAMEMD 0x0062A260
void ParasiteClass::Detach(AbstractClass const * target, bool all)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (target == Owner) {
		if (all) {
			if (Victim && Victim->ParasiteEatingMe == Owner) Victim->ParasiteEatingMe = nullptr;
			Victim = nullptr;
			Owner = nullptr;
		}
		return;
	}
#else
	if (target == Owner) {
		Owner = NULL;
		return;
	}
#endif
	if (target == Victim) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Losing sight of a cloaking victim leaves the infection intact.
		if (!all) return;
		if (!Victim || !Owner) { Victim = nullptr; return; }
		if (Victim->ParasiteEatingMe == Owner) Victim->ParasiteEatingMe = nullptr;
#endif
		if (!ScenarioActive) {
			Victim = NULL;
			return;
		}
		if (SuppressionTimer > 0 && !Owner->IsIronCurtained()) {
			Victim->ParasiteEatingMe = NULL;
			Victim = NULL;
			Owner->Delete_Me();
			return;
		}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool falling = !Owner->Techno_Type_Class()->Naval &&
			(Owner->RTTI == RTTI_UNIT || Owner->RTTI == RTTI_INFANTRY) &&
			Victim->Get_Height_AGL() > 200;
		Coord coord;
		if (falling) {
			coord = Victim->Position;
			Owner->IsOnBridge = false;
			Owner->IsFalling = true;
			Owner->IsABomb = true;
		} else {
			coord = FUN_0062AC30();
		}
#else
		Coord coord = FUN_0062AC30();
#endif
		ScenarioInit++;
		if (coord != COORD_NONE && Owner->Unlimbo(coord, Victim->PrimaryFacing.Current().As_Dir256())) {
			ScenarioInit--;
			if (Owner->ShouldBeReselectOnUnlimbo && Owner->House->Is_Player_Control()) {
				Owner->ShouldBeReselectOnUnlimbo = false;
				Owner->Select();
			}
			if (Owner->OldTeam != NULL) {
				Owner->OldTeam->AddMember(Owner, false);
			}
			if (!Owner->HaveMegaMission()) {
				Owner->Assign_Archive_Target(NULL);
				Owner->Assign_Target(NULL);
				Owner->Assign_Destination(NULL, true);
			}
			Owner->Enter_Idle_Mode(false, true);
			Owner->UpdateSight(false, false, false, NULL, 0);
			Coord pos = Owner->Position;
			Map.RevealArea3(pos, Owner->LastSightRange - 3, Owner->LastSightRange + 3, 0);
			Victim = NULL;
		} else {
			ScenarioInit--;
			Owner->Strength = 0;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Victim = nullptr;
			Owner->Delete_Me();
#else
			Owner->Delete_Me();
			Victim = NULL;
#endif
		}
		return;
	}
	if (target == GrappleAnim) {
		GrappleAnim = NULL;
		GrappleAnimGotInvalid = true;
	}
}

// FUNCTION: GAMEMD 0x0062A4A0
void ParasiteClass::ExitUnit(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Owner || !Victim) return;
#endif
	bool naval = Owner->Techno_Type_Class()->Naval;
	int face = Victim->PrimaryFacing.Current().As_Dir8();
	DirType dir;
	if (face >= 0 && face <= 2) {
		dir = Victim->PrimaryFacing.Current().Right_90();
	} else {
		dir = Victim->PrimaryFacing.Current().Left_90();
	}
	Cell cell;
	Coord coord;
	CellClass * cellptr;
	if (naval) {
		cell = Adjacent_Cell(Victim->Get_Cell(), dir.As_Dir8());
		goto placed;
	}
	if (SuppressionTimer == 0) {
		cell = Victim->Get_Cell();
placed:
		cellptr = &Map[cell];
		if (!cellptr->Is_Clear_To_Move(Owner->Techno_Type_Class()->Speed, false, false, Map.Get_Cell_Zone(&cell, Owner->Techno_Type_Class()->MZone, false), Owner->Techno_Type_Class()->MZone, -1, true)) {
			cell = Victim->Nearby_Location(NULL);
		}
		coord = COORD_NONE;
		if (!(cell == CELL_NONE)) {
			coord = Map[cell].Center_Coord();
		}
		if (cell == CELL_NONE || coord == COORD_NONE || !CanExistOnVictimCell() || !Owner->Unlimbo(coord, dir.As_Dir256())) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Deleting the owner can destroy this parasite synchronously.
			Victim->AngleRotatedSideways = 0;
			Victim->ParalysisTimer = 0;
			Victim->ParasiteEatingMe = nullptr;
			Victim = nullptr;
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			Owner->Strength = 0;
			Owner->Delete_Me();
			return;
		} else {
#else
			Owner->Strength = 0;
			Owner->Delete_Me();
		} else {
#endif
			if (Owner->ShouldBeReselectOnUnlimbo && Owner->House->Is_Player_Control()) {
				Owner->ShouldBeReselectOnUnlimbo = false;
				Owner->Select();
			}
			if (Owner->OldTeam != NULL) {
				Owner->OldTeam->AddMember(Owner, false);
			}
			if (!Owner->HaveMegaMission()) {
				Owner->Assign_Archive_Target(NULL);
				Owner->Assign_Target(NULL);
				Owner->Assign_Destination(NULL, true);
			}
			Owner->Enter_Idle_Mode(false, true);
			Owner->UpdateSight(false, false, false, NULL, 0);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const auto *weapon = Active_Weapon();
			Owner->ParalysisTimer = weapon && weapon->ROF > 0 ?
				(weapon->ROF > INT_MAX / 3 ? INT_MAX : weapon->ROF * 3) : 0;
#else
			Owner->ParalysisTimer = Owner->Get_Class_Weapon_Data(0)->Weapon->ROF * 3;
#endif
			Clear_Grapple();
		}
		Victim->AngleRotatedSideways = 0;
		Victim->ParalysisTimer = 0;
		Victim->ParasiteEatingMe = NULL;
		Victim = NULL;
	} else {
		Owner->Strength = 0;
		Victim->ParalysisTimer = 0;
		Victim->ParasiteEatingMe = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Victim = nullptr;
		Owner->Delete_Me();
#else
		Owner->Delete_Me();
		Victim = NULL;
#endif
	}
}

// FUNCTION: GAMEMD 0x0062A8E0
bool ParasiteClass::CanInfect(FootClass * victim) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Owner || Victim || victim == Owner || !Active_Weapon()) return false;
#endif
	if (victim == NULL || victim->IsInLimbo || !victim->IsActive || victim->Strength == 0 || victim->ParasiteEatingMe != NULL) {
		return false;
	} else if (!victim->Techno_Type_Class()->Parasiteable || victim->BunkerLinkedItem != NULL) {
		return false;
	} else if (Owner != NULL && Owner->Techno_Type_Class()->Naval && victim->Get_Cell_Ptr() != NULL &&
			   !victim->Get_Cell_Ptr()->Is_Tile_Water()) {
		return false;
	} else {
		return true;
	}
}

// FUNCTION: GAMEMD 0x0062A980
void ParasiteClass::TryInfect(FootClass * target)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Owner || Victim) return;
#endif
	Clear_Grapple();
	DamageDeliveryTimer = 0;
	if (!CanInfect(target)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const Cell previous=Owner->LastAdjacencyCell;
		if (previous==CELL_NONE || !Map.In_Radar(previous) ||
			!Owner->Unlimbo(Map[previous].Center_Coord(),DIR_N)) {
			const auto* type=Owner->Techno_Type_Class();
			const Cell alternate=type && previous!=CELL_NONE && Map.In_Radar(previous) ?
				Map.Nearby_Location(previous,type->Speed,-1,type->MZone) : CELL_NONE;
			if (alternate==CELL_NONE || !Owner->Unlimbo(Map[alternate].Center_Coord(),DIR_N)) {
				Owner->Delete_Me();
				return;
			}
		}
#else
		if (!Owner->Unlimbo(Map[Owner->LastAdjacencyCell].Center_Coord(), DIR_N)) {
			Owner->Delete_Me();
			return;
		}
#endif
		Owner->vt_entry_48C(false, false, false, NULL);
		Map.RevealArea3(Coord(Owner->Position), Owner->LastSightRange - 3, Owner->LastSightRange + 2, 0);
		if (!Owner->HaveMegaMission()) {
			Owner->Assign_Target(NULL);
			Owner->Assign_Destination(NULL, true);
		}
		Owner->Enter_Idle_Mode(false, true);
		return;
	}
	Coord position;
	position = Coord(target->Position);
	Owner->Locomotion->Force_Track(-1, position);
	target->ParasiteEatingMe = Owner;
	Victim = target;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    if (GameExtensions::AchievementCombat::Local(Owner->House) && Owner->Techno_Type_Class() &&
        GameExtensions::Control::EventTypeInGroup("DroneTypes",Owner->Techno_Type_Class()->Name()) &&
        target->Fetch_RTTI()==RTTI_UNIT && GameExtensions::AchievementCombat::Enemy(PlayerPtr,target->House)) {
        const auto* type=static_cast<UnitClass*>(target)->Class;
        if (type && (type->Harvester || type->Weeder))
            GameExtensions::Control::AddEventFlag("DroneInfections");
    }
#endif
}

// FUNCTION: GAMEMD 0x0062AB40
bool ParasiteClass::CanExistOnVictimCell(void) const
{
	if (Victim == NULL) {
		return false;
	}
	if (Victim->In_Air()) {
		return false;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Victim->Get_Cell_Ptr()) return false;
	const auto* type = Owner ? Owner->Techno_Type_Class() : nullptr;
	// Override only the naval exemption. Both paths still need an empty
	// building slot, and disabling the exemption need not block dry land.
	bool naval = type && type->Naval;
	if (type) GameExtensions::RuleViews::AllowWaterExit(type, naval);
	if (!naval) {
#else
	if (!Owner->Techno_Type_Class()->Naval) {
#endif
		if (Owner != NULL && Owner->Fetch_RTTI() == RTTI_UNIT && Victim->Get_Cell_Ptr()->Cell_Terrain(false) != NULL) {
			return false;
		}
		LandType land = Victim->Get_Cell_Ptr()->Land_Type();
		if (land == LAND_WATER || land == LAND_BEACH || land == LAND_ROCK) {
			bool blocked = true;
			if (Victim->Get_Cell_Ptr()->IsUnderBridge) {
				blocked = false;
			}
			int overlay = Victim->Get_Cell_Ptr()->Overlay;
			if (overlay >= 0x4A && overlay <= 0x63) {
				blocked = false;
			}
			if ((overlay < 0xCD || overlay > 0xE6) && blocked) {
				return false;
			}
		}
	}
	return Victim->Get_Cell_Ptr()->Cell_Building() ? false : true;
}

// FUNCTION: GAMEMD 0x0062AC30
Coord ParasiteClass::FUN_0062AC30(void)
{
	if (Victim == NULL) {
		return COORD_NONE;
	}
	Coord coord;
	if (CanExistOnVictimCell()) {
		coord = Victim->Position;
		if (Owner != NULL && Owner->Fetch_RTTI() == RTTI_UNIT) {
			coord = Map[coord].Center_Coord();
			if (Victim->IsOnBridge) {
				coord.Z += BRIDGE_LEPTON_HEIGHT;
			}
		}
		if (Victim->IsOnBridge) {
			Owner->IsOnBridge = true;
		} else {
			Owner->IsOnBridge = false;
		}
		return coord;
	}
	FacingType face = Victim->PrimaryFacing.Current().As_Dir8();
	CellClass * victimcell = Victim->Get_Cell_Ptr();
	CellClass * cell = &victimcell->Adjacent_Cell(face);
	if (!Owner->Techno_Type_Class()->Naval) {
		LandType land = cell->Land_Type();
		if (land == LAND_WATER || land == LAND_BEACH || land == LAND_ROCK) {
			bool blocked = true;
			if (Victim->Get_Cell_Ptr()->IsUnderBridge) {
				blocked = false;
			}
			int overlay = Victim->Get_Cell_Ptr()->Overlay;
			if (overlay >= 0x4A && overlay <= 0x63) {
				blocked = false;
			}
			if ((overlay < 0xCD || overlay > 0xE6) && blocked) {
				return COORD_NONE;
			}
		}
	}
	coord = cell->Closest_Free_Spot(cell->Center_Coord(), false, false, false);
	if (Owner != NULL && Owner->Fetch_RTTI() == RTTI_UNIT) {
		coord = Map[coord].Center_Coord();
	}
	if (Victim->IsOnBridge) {
		if (Map[coord].IsUnderBridge) {
			coord.Z += BRIDGE_LEPTON_HEIGHT;
			Owner->IsOnBridge = true;
		} else {
			Owner->IsOnBridge = false;
		}
	} else {
		if (Map[coord].IsUnderBridge) {
			if (coord.Z < victimcell->Center_Coord().Z) {
				coord.Z += BRIDGE_LEPTON_HEIGHT;
				Owner->IsOnBridge = true;
			} else {
				Owner->IsOnBridge = false;
			}
		} else {
			Owner->IsOnBridge = false;
		}
	}
	if (coord != COORD_NONE) {
		return coord;
	}
	return COORD_NONE;
}

// FUNCTION: GAMEMD 0x0062AF50
int ParasiteClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x0062AF60
RTTIType ParasiteClass::Fetch_RTTI(void) const
{
	return(RTTI_PARASITE);
}

// SYNTHETIC: GAMEMD 0x0062AF70
// ??_GParasiteClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0062B070
// ?Clear@?$DynamicVectorClass@PAVParasiteClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x0062B0A0
// ?ID@?$DynamicVectorClass@PAVParasiteClass@@@@UAEHPBQAVParasiteClass@@@Z

// TEMPLATE: GAMEMD 0x0062B0C0
// ?GetItem@?$VectorClass@PAVParasiteClass@@@@UBEPAVParasiteClass@@H@Z

// TEMPLATE: GAMEMD 0x0062B0D0
// ??8?$VectorClass@PAVParasiteClass@@@@UBE_NABV0@@Z

// TEMPLATE: GAMEMD 0x0062B110
// ?Resize@?$VectorClass@PAVParasiteClass@@@@UAE_NHPBQAVParasiteClass@@@Z

// TEMPLATE: GAMEMD 0x0062B1C0
// ?Clear@?$VectorClass@PAVParasiteClass@@@@UAEXXZ

// TEMPLATE: GAMEMD 0x0062B1F0
// ?ID@?$VectorClass@PAVParasiteClass@@@@UAEHABQAVParasiteClass@@@Z

// TEMPLATE: GAMEMD 0x0062B230
// ?ID@?$VectorClass@PAVParasiteClass@@@@UAEHPBQAVParasiteClass@@@Z

// TEMPLATE: GAMEMD 0x0062B250
// ?Resize@?$DynamicVectorClass@PAVParasiteClass@@@@UAE_NHPBQAVParasiteClass@@@Z

// TEMPLATE: GAMEMD 0x0062B300
// ?ID@?$DynamicVectorClass@PAVParasiteClass@@@@UAEHABQAVParasiteClass@@@Z

// SYNTHETIC: GAMEMD 0x0062B330
// ??_G?$VectorClass@PAVParasiteClass@@@@UAEPAXI@Z

// SYNTHETIC: GAMEMD 0x0062B380
// ??_G?$DynamicVectorClass@PAVParasiteClass@@@@UAEPAXI@Z
