// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#include "geometry.h"
#include "brain.h"
#include "crc.h"
#include "ftimer.h"
#include "globals.h"
#include "noinit.h"
#include "cast.h"
#define INCLUDE_COM
#include "always.h"
#include "temporal.h"
#include "crc.h"
#include "globals.h"
#include "noinit.h"
#include "swizzle.h"
#include "techno.h"
#include "_rules.h"
#include "anim.h"
#include "foot.h"
#include "building.h"
#include "house.h"
#include "rules.h"
#include "super.h"
#include "slavemgr.h"
#include "techtype.h"
#include "weapon.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "warhead.h"
#include "game/ares_triggers.h"
#include "animtype.h"
#include "game/extensions/techno_policy.h"
#include "game/extensions/shields.h"
#include "game/extensions/yrpp_a.h"
#include "game/extensions/yrpp_b_native.h"

bool GameExtensions::Modules::WarpOutOfRange(const TechnoClass& owner,const TechnoClass& target) noexcept
{
	const bool passenger=owner.InOpenToppedTransport;
	const auto key=passenger ? YR_PARAM_OPEN_WARP_CELLS : YR_PARAM_KEEP_WARP_CELLS;
	const TechnoClass* source=&owner;
	int cells=Rule->OpenToppedWarpDistance;
	bool applied=false;
	if (Interested(key)) {
		const TechnoClass* carrier=passenger ? owner.Transporter : nullptr;
		if (!passenger || (carrier && carrier->IsActive && !carrier->IsInLimbo && !carrier->DestructionSettled)) {
			if (carrier) source=carrier;
			cells=Parameter(*source,key,cells,0,INT_MAX,&applied);
		}
	}
	// Without an explicit override, only passengers have a native range gate.
	if (!applied) {
		if (!passenger) return false;
		source=&owner;
	}
	// Native object distance accounts for the target building's footprint.
	const int distance = passenger ? source->Distance(&target) :
		source->Center_Coord().Distance_To(target.Center_Coord());
	return distance > int64_t(cells)*CELL_LEPTON;
}

static WarheadTypeClass const * Temporal_Warhead(TechnoClass const * owner)
{
	if (!owner) return nullptr;
	const auto *weapon = owner->TemporalImUsing ? owner->TemporalImUsing->Active_Weapon() : nullptr;
	return weapon ? weapon->WarheadPtr : nullptr;
}
#endif

// SYNTHETIC: GAMEMD 0x0071A1C0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x0071A1F0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x0071A210 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x0071A230 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x0071A250 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x0071A270 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x0071A290 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x0071A2D0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x0071A300 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x0071A330 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x0071A360 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x0071A370 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x0071A390 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x0071A3B0 SYMBOL
// _$E42

DynamicVectorClass<TemporalClass *> Temporals;

// SYNTHETIC: GAMEMD 0x0071A3D0 SYMBOL
// _$E91
// SYNTHETIC: GAMEMD 0x0071A410 SYMBOL
// _$E89

// FUNCTION: GAMEMD 0x0071A450
TemporalClass::TemporalClass(void) :
	BASECLASS(),
	LifeTimer()
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	WeaponSlot = 0;
#endif
	Temporals.Add(this);
}

// FUNCTION: GAMEMD 0x0071A4E0
TemporalClass::TemporalClass(TechnoClass * owner) :
	BASECLASS(),
	LifeTimer()
{
	Owner = owner;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	WeaponSlot = 0;
#endif
	Target = NULL;
	LifeTimer = CDTimerClass<FrameTimerClass>();
	NextTemporal = NULL;
	PrevTemporal = NULL;
	Temporals.Add(this);
	WarpRemaining = 0;
	WarpPerStep = 0;
	unknown_pointer_38 = NULL;
	SourceSW = NULL;
}

// FUNCTION: GAMEMD 0x0071A5A0
TemporalClass::TemporalClass(NoInitClass const & x) :
	BASECLASS(x),
	LifeTimer(x)
{
}

// FUNCTION: GAMEMD 0x0071A5D0
TemporalClass::~TemporalClass(void)
{
	Temporals.Delete(this);
}

// FUNCTION: GAMEMD 0x0071A650
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
WeaponTypeClass const *TemporalClass::Active_Weapon() const
{
	if (!Owner || WeaponSlot < 0 || WeaponSlot >= TechnoTypeClass::MAX_WEAPONS) return nullptr;
	const auto *slot = Owner->Get_Class_Weapon_Data(WeaponSlot);
	const auto *weapon = slot ? slot->Weapon : nullptr;
	return weapon && weapon->WarheadPtr && weapon->WarheadPtr->Temporal ? weapon : nullptr;
}
#endif
void TemporalClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(WeaponSlot);
#endif
}

// FUNCTION: GAMEMD 0x0071A660
HRESULT STDMETHODCALLTYPE TemporalClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) TemporalClass(NoInitClass());
		Swizzle_Pointer(&Owner);
		Swizzle_Pointer(&Target);
		Swizzle_Pointer(&NextTemporal);
		Swizzle_Pointer(&PrevTemporal);
		Swizzle_Pointer(&unknown_pointer_38);
		Swizzle_Pointer(&SourceSW);
	}
	return(result);
}

// FUNCTION: GAMEMD 0x0071A700
HRESULT STDMETHODCALLTYPE TemporalClass::Save(IStream * stream, BOOL cleardirty)
{
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x0071A720
HRESULT STDMETHODCALLTYPE TemporalClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_TemporalClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x0071A760
void TemporalClass::AI(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// Warped targets skip the regular Techno AI that expires the hover flag.
	if (Target) Target->IsMouseHovering = false;
#endif
	if (Target != NULL && Target->TemporalTargetingMe == this && NextTemporal != NULL) {
		Target->TemporalTargetingMe = NULL;
		Target->BeingWarpedOut = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Shield::Temporal(*Target,false);
#endif
		Detach();
		return;
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Owner && Target && (Owner->InOpenToppedTransport || GameExtensions::Modules::Interested(YR_PARAM_KEEP_WARP_CELLS))) {
		if (GameExtensions::Modules::WarpOutOfRange(*Owner,*Target)) {
#else
	if (Owner != NULL && Owner->InOpenToppedTransport && Target != NULL) {
		if (Owner->Center_Coord().Distance_To(Target->Center_Coord()) > (Rule->OpenToppedWarpDistance << 8)) {
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			TechnoClass* target = Target;
#endif
			LetGo();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (target->TemporalTargetingMe) {
				GameExtensions::TechnoPolicy::FreezeTimers(
					*target, target->IsUnderEMP() || target->Deactivated, false);
			}
#endif
			return;
		}
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const int step = GetWarpPerStep();
	if (Target && !step) {
		// A successor takes over the temporal pause after this attacker detaches.
		if (PrevTemporal) {
			GameExtensions::TechnoPolicy::FreezeTimers(
				*Target, Target->IsUnderEMP() || Target->Deactivated, true);
		}
		LetGo();
		return;
	}
	if (Target) {
		GameExtensions::TechnoPolicy::FreezeTimers(
			*Target, Target->IsUnderEMP() || Target->Deactivated, true);
	}
	WarpRemaining = WarpRemaining > step ? WarpRemaining - step : 0;
	if (Target) GameExtensions::Shield::Temporal(*Target,true);
#else
	WarpRemaining -= GetWarpPerStep();
#endif
	if (WarpRemaining > 0) {
		return;
	}

	if (Target == NULL) {
		FUN_0071ADB0();
	} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const auto *weapon = Active_Weapon();
		if (weapon && weapon->AbductorTemporal && Owner &&
			(AresTriggers::Abduct(*Target, *Owner, *weapon, true) || !Target)) return;
		const auto *wh = Temporal_Warhead(Owner);
		const auto effect=GameExtensions::Modules::WarpEffect(*Target,YR_WARP_AWAY);
		const auto *anim = effect.animation>=0 ? AnimTypes[effect.animation] :
			(wh && wh->TemporalWarpAway ? wh->TemporalWarpAway : Rule->WarpAway);
		if (anim) {
			auto* created=new AnimClass(anim, Coord(Target->Position), 0, 1, ShapeFlags_Type(0x600), 0, false);
			if (created && effect.animation>=0) created->Owner=Target->House;
		}
#else
		new AnimClass(Rule->WarpAway, Coord(Target->Position), 0, 1, ShapeFlags_Type(0x600), 0, false);
#endif
	}

	if (Target != NULL) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		if (Owner->Techno_Type_Class()->IsTrainable) {
			TechnoTypeClass const * target_type = Target->Techno_Type_Class();
			TechnoTypeClass const * owner_type = Owner->Techno_Type_Class();
			Owner->Veterancy.Made_A_Kill(owner_type->Cost_Of(Owner->House), target_type->Cost_Of(Target->House));
		}
#endif

		if (Target->RTTI == RTTI_BUILDING) {
			BuildingClass * building = (BuildingClass *)Target;
			if (building != NULL) {
				if (building->GetOccupantCount() > 0) {
					building->KillOccupants(NULL);
				}
				if (!ScenarioInit) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (building->Class->Tunnel.ID) building->Kill_Cargo(Owner);
#endif
					while (building->Cargo.Is_Something_Attached()) {
						delete building->Cargo.Detach_Object();
					}
				}
			}
			if (SourceSW != NULL) {
				SourceSW->SetOnHold(false);
				SourceSW = NULL;
			}
			if (Target->BunkerLinkedItem != NULL) {
				As_Building(Target)->UnloadBunker();
			}
			if (Target->SlaveManager != NULL) {
				Target->SlaveManager->Killed(Owner, NULL);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (const auto * wh = Temporal_Warhead(Owner); !wh || !wh->SuppressUnitLost) Target->Death_Announcement(Owner);
#else
			Target->Death_Announcement(Owner);
#endif
			Target->RegisterDestruction(Owner);
			Target->Delete_Me();
			building->House->Production_Status_Changed();
		} else {
			if (Target->BunkerLinkedItem != NULL) {
				As_Building(Target->BunkerLinkedItem)->ClearBunker();
			}
			if (Target->SlaveManager != NULL) {
				Target->SlaveManager->Killed(Owner, NULL);
			}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (const auto * wh = Temporal_Warhead(Owner); !wh || !wh->SuppressUnitLost) Target->Death_Announcement(Owner);
#else
			Target->Death_Announcement(Owner);
#endif
			Target->RegisterDestruction(Owner);
			Target->Delete_Me();
		}
		if (Owner != NULL) {
			Owner->Enter_Idle_Mode(false, true);
		}
	}

	FUN_0071ADB0();
}

// FUNCTION: GAMEMD 0x0071AB10
int TemporalClass::GetWarpPerStep(int helpercount)
{
	int helpers = 0;
	if (PrevTemporal != NULL && helpercount <= 50) {
		helpers = PrevTemporal->GetWarpPerStep(helpercount + 1);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const auto *weapon = Active_Weapon();
	WarpPerStep = weapon && weapon->Attack > 0 ? weapon->Attack : 0;
	if (WarpPerStep && Target && GameExtensions::Battle::Enabled(YR_B_TEMPORAL_STEP))
		WarpPerStep=GameExtensions::Battle::TemporalStep(*Owner,*Target,*weapon,WeaponSlot,WarpPerStep);
	return helpers > INT_MAX - WarpPerStep ? INT_MAX : WarpPerStep + helpers;
#else
	WarpPerStep = Owner->Get_Class_Weapon_Data(Owner->What_Weapon_Should_I_Use(NULL))->Weapon->Attack;
	return(WarpPerStep + helpers);
#endif
}

#include "cell.h"
#include "unit.h"
#include "unittype.h"
#include "spawnmgr.h"
#include "capmgr.h"
#include "revent.h"
#include "vox.h"

// FUNCTION: GAMEMD 0x0071AB60
void TemporalClass::FUN_0071AB60(AbstractClass * ptr)
{
	if (ptr == Owner) {
		if (Target != NULL) {
			LetGo();
			Target = NULL;
			YR_LINKS_CHANGED(Owner);
		}
	} else if (ptr == Target) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Expiry can notify linked controllers in either order. Drop the
		// reverse link before the controller forgets its target. Do not
		// refresh a disappearing building or disturb a replacement owner.
		if (NextTemporal || PrevTemporal) {
			LetGo();
		} else if (Target && Target->TemporalTargetingMe == this) {
			FUN_0071ACB0();
		}
#endif
		FUN_0071ADB0();
	}
}

// FUNCTION: GAMEMD 0x0071ABC0
void TemporalClass::LetGo(void)
{
	if (NextTemporal == NULL) {
		if (PrevTemporal != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Target && Target->TemporalTargetingMe == this) {
#else
			if (Target != NULL) {
#endif
				Target->TemporalTargetingMe = PrevTemporal;
			}
			PrevTemporal->NextTemporal = NULL;
			PrevTemporal->WarpRemaining = WarpRemaining;
		} else {
			Restore_Target();
		}
	} else {
		if (PrevTemporal != NULL) {
			PrevTemporal->NextTemporal = NextTemporal;
			if (NextTemporal != NULL) {
				NextTemporal->PrevTemporal = PrevTemporal;
			}
		} else {
			NextTemporal->PrevTemporal = NULL;
		}
	}
	Target = NULL;
	YR_LINKS_CHANGED(Owner);
	PrevTemporal = NULL;
	NextTemporal = NULL;
	SourceSW = NULL;
	unknown_pointer_38 = NULL;
}

// FUNCTION: GAMEMD 0x0071ACB0
void TemporalClass::FUN_0071ACB0(void)
{
	if (Target != NULL) {
		Target->TemporalTargetingMe = NULL;
		Target->BeingWarpedOut = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Shield::Temporal(*Target,false);
#endif
		Target = NULL;
		YR_LINKS_CHANGED(Owner);
	}
}

// FUNCTION: GAMEMD 0x0071ACD0
void TemporalClass::Restore_Target(void)
{
	if (Target != NULL) {
		Target->TemporalTargetingMe = NULL;
		Target->BeingWarpedOut = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Shield::Temporal(*Target,false);
#endif
		if (Target->Fetch_RTTI() == RTTI_BUILDING) {
			BuildingClass * building = (BuildingClass *)Target;
			building->House->RecalcPower = true;
			building->EnableTemporal();
			building->House->IsRecalcNeeded = true;
		}
		Target->Mark(MARK_CHANGE);
	}
}

// FUNCTION: GAMEMD 0x0071AD30
void TemporalClass::FUN_0071AD30(void)
{
}

// FUNCTION: GAMEMD 0x0071AD40
void TemporalClass::JustLetGo(void)
{
	if (Target != NULL) {
		Target->BeingWarpedOut = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Shield::Temporal(*Target,false);
#endif
		Target->TemporalTargetingMe = NULL;
		Target = NULL;
		YR_LINKS_CHANGED(Owner);
	}
	if (PrevTemporal != NULL) {
		if (PrevTemporal->NextTemporal == this) {
			PrevTemporal->NextTemporal = NULL;
		}
		PrevTemporal->Detach();
		PrevTemporal = NULL;
	}
	if (NextTemporal != NULL) {
		if (NextTemporal->PrevTemporal == this) {
			NextTemporal->PrevTemporal = NULL;
		}
		NextTemporal->Detach();
		NextTemporal = NULL;
	}
	PrevTemporal = NULL;
	NextTemporal = NULL;
	SourceSW = NULL;
	unknown_pointer_38 = NULL;
}

// FUNCTION: GAMEMD 0x0071ADB0
void TemporalClass::FUN_0071ADB0(void)
{
	Target = NULL;
	YR_LINKS_CHANGED(Owner);
	PrevTemporal = NULL;
	NextTemporal = NULL;
	SourceSW = NULL;
	unknown_pointer_38 = NULL;
	if (Owner != NULL) {
		Owner->Enter_Idle_Mode(false, true);
	}
}

// FUNCTION: GAMEMD 0x0071ADE0
void TemporalClass::Detach(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A slave's expiry may already have released this link.
	if (!Target) return;
#endif
	Target->BeingWarpedOut = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::Shield::Temporal(*Target,false);
#endif
	Target->TemporalTargetingMe = NULL;
	Target = NULL;
	YR_LINKS_CHANGED(Owner);
	if (PrevTemporal != NULL) {
		if (PrevTemporal->NextTemporal == this) {
			PrevTemporal->NextTemporal = NULL;
		}
		PrevTemporal->Detach();
	}
	if (NextTemporal != NULL) {
		if (NextTemporal->PrevTemporal == this) {
			NextTemporal->PrevTemporal = NULL;
		}
		NextTemporal->Detach();
	}
	PrevTemporal = NULL;
	NextTemporal = NULL;
	SourceSW = NULL;
	unknown_pointer_38 = NULL;
	if (Owner != NULL) {
		Owner->Enter_Idle_Mode(false, true);
	}
}

// FUNCTION: GAMEMD 0x0071AE50
bool TemporalClass::CanWarpTarget(TechnoClass * target)
{
	if (target == NULL) {
		return(false);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!target->Techno_Type_Class()->Warpable || target->Has_Ability(ABILITY_UNWARPABLE)) {
#else
	if (!target->Techno_Type_Class()->Warpable) {
#endif
		return(false);
	}
	if (target->IsIronCurtained()) {
		return(false);
	}
	if (target->Fetch_RTTI() == RTTI_UNIT) {
		RadioClass * contact = target->FUN_0065AD30(0);
		if (contact != NULL && contact->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)contact)->Class->IsWeaponsFactory) {
			if (Map[target->Get_Coord()].Cell_Building() == contact) {
				return(false);
			}
		}
	}
	return(true);
}

// FUNCTION: GAMEMD 0x0071AF20
void TemporalClass::Fire(TechnoClass * target)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!CanWarpTarget(target) || !Owner || Owner->TemporalTargetingMe) return;
	if (Owner->InOpenToppedTransport && Owner->Transporter && Owner->Transporter->IsBeingWarpedOut()) return;
	const auto *temporalWeapon = Active_Weapon();
	if (!temporalWeapon || temporalWeapon->Attack <= 0) return;
#endif
	if (target != NULL) {
		if (target->SpawnManager != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			target->SpawnManager->KillNodes(true);
#else
			target->SpawnManager->KillNodes();
#endif
		}
		if (target->CaptureManager != NULL) {
			target->CaptureManager->FreeAll();
		}
	}

	if (Owner->TemporalImUsing != NULL && Owner->TemporalImUsing->Target != NULL) {
		Owner->TemporalImUsing->LetGo();
	}

	if (CanWarpTarget(target) && Owner->TemporalTargetingMe == NULL) {
		Target = target;
		YR_LINKS_CHANGED(Owner);
		if (Target->TemporalTargetingMe == NULL) {
			Target->TemporalTargetingMe = this;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (Target->LocomotorTarget) Target->ReleaseLocomotor(true);
			// Only the first freeze needs to interrupt the passengers. Each
			// temporal link can own a different target or share a chain.
			if (Target->TClass->OpenTopped) {
				int remaining = Target->Cargo.How_Many();
				for (auto* rider = Target->Cargo.Attached_Object(); rider && remaining-- > 0;) {
					auto* next = As_Foot(rider->Next);
					TemporalClass* link = rider->TemporalImUsing;
					if (link && link->Owner == rider && link->Target) link->LetGo();
					rider = next;
				}
			}
			if (Target->Effects.Head) Target->Effects.Hide(false);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			WarpRemaining = temporalWeapon->WarheadPtr->Warp_Time(Target->Strength, Target->Techno_Type_Class()->MaxStrength);
#else
			WarpRemaining = Target->Techno_Type_Class()->MaxStrength * 10;
#endif
			if (Target != NULL && Target->Fetch_RTTI() == RTTI_UNIT) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				const auto * wh = Temporal_Warhead(Owner);
				if (As_Unit(Target)->Class->Harvester && Target->House == PlayerPtr && (!wh || wh->Malicious)) {
#else
				if (As_Unit(Target)->Class->Harvester && Target->House == PlayerPtr) {
#endif
					if (RadarEventClass::Create(RADAREVENT_HARVESTER_ATTACKED, Target->Destination_Coord().As_Cell())) {
						VoxClass::Play("EVA_OreMinerUnderAttack", -1, -1);
					}
				}
			}
			if (Target->Fetch_RTTI() == RTTI_BUILDING && !Target->Techno_Type_Class()->IsInsignificant && !Target->IsStrange()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				auto * building = As_Building(Target);
				const auto * wh = Temporal_Warhead(Owner);
				if (!wh || wh->Malicious || !building->Class->UndeploysInto || !building->Class->ResourceGatherer) Target->House->Attacked(building);
#else
				Target->House->Attacked(As_Building(Target));
#endif
			}
		} else {
			NextTemporal = Target->TemporalTargetingMe;
			PrevTemporal = NextTemporal->PrevTemporal;
			NextTemporal->PrevTemporal = this;
			if (PrevTemporal != NULL) {
				PrevTemporal->NextTemporal = this;
			}
		}

		Target->BeingWarpedOut = true;
		if (Target->Techno_Type_Class()->IsGattling) {
			Target->GattlingRateDown(1);
		}
		if (Target->Fetch_RTTI() == RTTI_BUILDING) {
			BuildingClass * building = (BuildingClass *)Target;
			building->House->RecalcPower = true;
			building->DisableTemporal();
			building->House->IsRecalcNeeded = true;
		}
		Target->Mark(MARK_CHANGE);
		if (Target->TemporalImUsing != NULL && Target->TemporalImUsing->Target != NULL) {
			Target->TemporalImUsing->LetGo();
		}
		if (PlayerPtr != NULL) {
			Target->Unselect();
		}
	}
}

// FUNCTION: GAMEMD 0x0071B190
int TemporalClass::Fetch_Object_Size(void) const
{
	return(sizeof(*this));
}

// FUNCTION: GAMEMD 0x0071B1A0
RTTIType TemporalClass::Fetch_RTTI(void) const
{
	return(RTTI_TEMPORAL);
}

// SYNTHETIC: GAMEMD 0x0071B1B0
// ??_GTemporalClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x0071B240
// ?Clear@?$DynamicVectorClass@PAVTemporalClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0071B270
// ?ID@?$DynamicVectorClass@PAVTemporalClass@@@@UAEHPBQAVTemporalClass@@@Z
// TEMPLATE: GAMEMD 0x0071B290
// ?GetItem@?$VectorClass@PAVTemporalClass@@@@UBEPAVTemporalClass@@H@Z
// TEMPLATE: GAMEMD 0x0071B2A0
// ??8?$VectorClass@PAVTemporalClass@@@@UBE_NABV0@@Z
// TEMPLATE: GAMEMD 0x0071B2E0
// ?Resize@?$VectorClass@PAVTemporalClass@@@@UAE_NHPBQAVTemporalClass@@@Z
// TEMPLATE: GAMEMD 0x0071B390
// ?Clear@?$VectorClass@PAVTemporalClass@@@@UAEXXZ
// TEMPLATE: GAMEMD 0x0071B3C0
// ?ID@?$VectorClass@PAVTemporalClass@@@@UAEHABQAVTemporalClass@@@Z
// TEMPLATE: GAMEMD 0x0071B400
// ?ID@?$VectorClass@PAVTemporalClass@@@@UAEHPBQAVTemporalClass@@@Z
// TEMPLATE: GAMEMD 0x0071B420
// ?Resize@?$DynamicVectorClass@PAVTemporalClass@@@@UAE_NHPBQAVTemporalClass@@@Z
// TEMPLATE: GAMEMD 0x0071B4D0
// ?ID@?$DynamicVectorClass@PAVTemporalClass@@@@UAEHABQAVTemporalClass@@@Z
// SYNTHETIC: GAMEMD 0x0071B500
// ??_G?$VectorClass@PAVTemporalClass@@@@UAEPAXI@Z
// SYNTHETIC: GAMEMD 0x0071B550
// ??_G?$DynamicVectorClass@PAVTemporalClass@@@@UAEPAXI@Z
