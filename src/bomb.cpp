// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/directional_hit.h"
#include "game/extensions/battle_visuals.h"
#include "animtype.h"
#include "session.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/passenger_limbo.h"
#endif
#include "ftimer.h"
#include "globals.h"
#include "geometry.h"
#include "bomb.h"
#include "_map.h"
#include "_rules.h"
#include "anim.h"
#include "bomblist.h"
#include "builtype.h"
#include "building.h"
#include "cell.h"
#include "combat.h"
#include "crc.h"
#include "house.h"
#include "isotype.h"
#include "map.h"
#include "noinit.h"
#include "rules.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "weapon.h"
#include "houstype.h"
#include "persiststream.h"
#include "shapeset.h"
#endif
#include "techno.h"
#include "swizzle.h"
#include "techtype.h"
#include "voc.h"

// SYNTHETIC: GAMEMD 0x00438340 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00438370 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00438390 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x004383B0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x004383D0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x004383F0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00438410 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00438450 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00438480 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x004384B0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x004384E0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x004384F0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00438510 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00438530 SYMBOL
// _$E41


AudioEvent * __fastcall FUN_00750D40(Coord const & coord, AudioController * controller);

extern "C" const CLSID CLSID_BombClass;

DynamicVectorClass<BombClass *> Bombs;

// SYNTHETIC: GAMEMD 0x00438550 SYMBOL
// _$E188

// SYNTHETIC: GAMEMD 0x00438590 SYMBOL
// _$E186

// FUNCTION: GAMEMD 0x004385D0
BombClass::BombClass(void) :
	BASECLASS(),
	ShouldPlayTickingSound(false)
{
	OwnerHouse = NULL;
	Target = NULL;
	Harmless = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	SourceWeapon = nullptr;
	Owner = nullptr;
	DeathBomb = false;
	PlantingFrame = DetonationFrame = 0;
#endif
	Audio.Init();
	TickSound = Rule->BombTickingSound;
	Bombs.Add(this);
}

// FUNCTION: GAMEMD 0x00438670
BombClass::~BombClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Battle::BombLease::Release(this);
#endif
	Audio.FUN_00405C00();
	Bombs.Delete(this);
}

// FUNCTION: GAMEMD 0x004386F0
BombClass::BombClass(NoInitClass const & x) :
	BASECLASS(x)
{
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
YR_BEventV1 BombQuery(const BombClass& bomb,unsigned stage,int kind,int original)
{
	auto e=GameExtensions::Battle::Native(stage,original,bomb.OwnerHouse,bomb.Owner,bomb.Target);
	e.kind=kind;
	e.instance=bomb.Fetch_ID();
	e.type_index=bomb.SourceWeapon ? bomb.SourceWeapon->Fetch_ID() : -1;
	e.data.scene.type_name=bomb.SourceWeapon ? bomb.SourceWeapon->Name() : nullptr;
	if (stage==YR_B_BOMB_MARKER) e.data.scene.observer=Session.MultiplayerObserver;
	return e;
}

bool MarkerOwner(const HouseClass* owner,int mask)
{
	if (!owner) return false;
	if (mask<0) return owner->Is_Player_Control();
	if (!PlayerPtr) return false;
	if (owner==PlayerPtr) return mask&YR_B_MARK_SELF;
	if (owner->Class && !_stricmp(owner->Class->Name(),"Neutral")) return mask&YR_B_MARK_NEUTRAL;
	return mask&(owner->Is_Ally(PlayerPtr) ? YR_B_MARK_ALLY : YR_B_MARK_ENEMY);
}
}
bool GameExtensions::Battle::BombCenter(const ObjectClass& target,bool local) noexcept
{
	const auto stage=local ? YR_B_BOMB_MARKER : YR_B_BOMB_CENTER;
	const auto* b=target.AttachedBomb;
	return b && Enabled(stage) && !b->Harmless && b->Target==&target && !target.IsInLimbo &&
		Reduce(BombQuery(*b,stage,1,0),0,1)!=0;
}
#endif

// FUNCTION: GAMEMD 0x00438720
void BombClass::Detonate(void)
{
	if (Target != NULL && !Harmless) {
		bool limbo = Target->IsInLimbo;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		const bool center=Target->AttachedBomb==this && GameExtensions::Battle::BombCenter(*Target,false);
#endif
		Target->AttachedBomb = NULL;
		if (limbo) {
			Target->BombVisible = false;
			Harmless = true;
		} else {
			Target->BombVisible = false;
			Harmless = true;
			Coord coord = Target->Position;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (center) coord=Target->Center_Coord();
			auto const *settings = SourceWeapon ? &SourceWeapon->Ivan : nullptr;
			int damage = settings && settings->Damage != INT_MIN ? settings->Damage : Rule->IvanDamage;
			auto *wh = settings && settings->Warhead ? settings->Warhead : Rule->IvanWarhead;
			if (wh) {
				auto* victim=Target->Owner_HouseClass();
				{
					GameExtensions::Directional::Explosion intended(Target->Is_Techno() ? static_cast<TechnoClass*>(Target) : nullptr);
					Explosion_Damage(coord, damage, Owner, wh, true, OwnerHouse);
				}
				if (auto *anim = Combat_Anim(damage, wh, Map[Cell(coord)].Land_Type(), coord)) {
					auto* effect=new AnimClass(anim,coord,0,1,ShapeFlags_Type(0x2600),Get_Explosion_Z(coord));
					if (effect) {
						if (anim->Makes_Infantry()) effect->Set_Infantry_Owner(OwnerHouse,victim,OwnerHouse,false);
						if (!effect->Owner) effect->Owner=OwnerHouse;
						GameExtensions::Battle::BindInvoker(*effect,Owner,OwnerHouse);
					}
					Mark_Bright_Anim(effect,wh,SourceWeapon && SourceWeapon->IsBright);
				}
			}
			if ((!settings || settings->Bridges) && Target && Target->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)Target)->Class->IsBridgeRepairHut) {
#else
			Explosion_Damage(coord, Rule->IvanDamage, Owner, Rule->IvanWarhead, true, NULL);
			new AnimClass(Combat_Anim(Rule->IvanDamage, Rule->IvanWarhead, Map[Cell(coord)].Land_Type(), coord), coord, 0, 1, ShapeFlags_Type(0x2600), Get_Explosion_Z(coord));
			if (Target != NULL && Target->Fetch_RTTI() == RTTI_BUILDING && ((BuildingClass *)Target)->Class->IsBridgeRepairHut) {
#endif
				bool found = false;
				for (int y = -2; y < 3; y++) {
					for (int x = -2; x < 3; x++) {
						IsometricTileType tile = Map[Cell(x, y) + Target->Get_Cell()].ITType;
						OverlayType overlay = Map[Cell(x, y) + Target->Get_Cell()].Overlay;
						if ((tile >= IsometricTileTypeClass::TrainBridgeSet && tile < IsometricTileTypeClass::TrainBridgeSet + 16) || (overlay >= 0x4A && overlay <= 0x65)) {
							found = true;
						}
					}
				}
				if (found) {
					Map.DestroyWoodBridgeAt(Target->Get_Cell());
				} else {
					Map.DestroyConcreteBridgeAt(Target->Get_Cell());
				}
			}
		}
		Owner = NULL;
		Target = NULL;
		OwnerHouse = NULL;
		Audio.End();
		ShouldPlayTickingSound = false;
	}
}

// FUNCTION: GAMEMD 0x004389B0
void BombClass::Disarm(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// A delayed cleanup must not clear an attachment installed later.
	if (Target && Target->AttachedBomb == this) {
#else
	if (Target != NULL) {
#endif
		Target->AttachedBomb = NULL;
		Target->BombVisible = false;
	}
	Harmless = true;
	Owner = NULL;
	Target = NULL;
	OwnerHouse = NULL;
	Audio.End();
	ShouldPlayTickingSound = false;
}

// FUNCTION: GAMEMD 0x004389F0
BOOL BombClass::Is_Death_Bomb(void) const
{
	return(DeathBomb);
}

// FUNCTION: GAMEMD 0x00438A00
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool BombClass::Detachable() const
{
	return !SourceWeapon || SourceWeapon->Ivan.Detachable;
}

bool BombClass::Manual() const
{
	if (Harmless || !OwnerHouse) return false;
	if (SourceWeapon) return DeathBomb ? SourceWeapon->Ivan.DeathManual : SourceWeapon->Ivan.TimeManual;
	return DeathBomb ? Rule->CanDetonateDeathBomb : Rule->CanDetonateTimeBomb;
}

void BombClass::Sell()
{
	if (SourceWeapon && !SourceWeapon->Ivan.OnSell) Disarm();
	else Detonate();
}

ShapeSet const *BombClass::Icon() const
{
	return SourceWeapon && SourceWeapon->Ivan.Image ? SourceWeapon->Ivan.Image : Rule->BOMBCURS_SHP;
}
#endif
int BombClass::Get_Current_Flicker_Frame(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int rate = SourceWeapon && SourceWeapon->Ivan.Rate >= 0 ? SourceWeapon->Ivan.Rate : Rule->IvanIconFlickerRate;
	return AresIvan::Icon(Icon() ? Icon()->Get_Count() : 0, DeathBomb != 0,
		DetonationFrame - PlantingFrame, rate, unsigned(::Frame) - unsigned(PlantingFrame));
#else
	if (DeathBomb == 1) return(12);
	int rate = Rule->IvanIconFlickerRate;
	int stage = (::Frame - PlantingFrame) / (Rule->IvanTimedDelay / 6);
	stage *= 2;
	if (::Frame % (rate * 2) >= rate) stage++;
	if (stage >= 12) stage = 11;
	return(stage);
#endif
}

// FUNCTION: GAMEMD 0x00438A70
bool BombClass::Time_To_Explode(void) const
{
	if (DeathBomb == 0 && ::Frame > DetonationFrame && !Harmless) return(true);
	return(false);
}

// FUNCTION: GAMEMD 0x00438A90
void BombClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	if (OwnerHouse != NULL) crc(OwnerHouse->Fetch_ID());
	if (Owner != NULL) crc(Owner->Fetch_ID());
	if (Target != NULL) crc(Target->Fetch_ID());
	crc(Harmless);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (SourceWeapon) crc(SourceWeapon->Fetch_ID());
	crc(DeathBomb); crc(DetonationFrame);
#endif
}

// FUNCTION: GAMEMD 0x00438B00
HRESULT STDMETHODCALLTYPE BombClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_BombClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x00438B40
HRESULT STDMETHODCALLTYPE BombClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) BombClass(NoInitClass());
		Audio.Init();
		ShouldPlayTickingSound = false;
		Swizzle_Pointer(&OwnerHouse);
		Swizzle_Pointer(&Owner);
		Swizzle_Pointer(&Target);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		Swizzle_Pointer(&SourceWeapon);
#endif
	}
	return(result);
}

// FUNCTION: GAMEMD 0x00438BD0
HRESULT STDMETHODCALLTYPE BombClass::Save(IStream * stream, BOOL cleardirty)
{
	return(BASECLASS::Save(stream, cleardirty));
}

// FUNCTION: GAMEMD 0x00438BF0
void BombListClass::Update(void)
{
	int i;
	for (i = Bombs.Count() - 1; i >= 0; i--) {
		BombClass * bomb = Bombs[i];
		if (bomb == NULL) {
			Bombs.Delete_Index(i);
		} else if (bomb->Target == NULL) {
			delete bomb;
			Bombs.Delete_Index(i);
		}
	}

	for (i = Bombs.Count() - 1; i >= 0; i--) {
		BombClass * bomb = Bombs[i];
		if (bomb->TickSound != -1) {
			if (bomb->Target->IsInLimbo) {
				bomb->Audio.Stop();
				bomb->ShouldPlayTickingSound = false;
			} else if (!bomb->ShouldPlayTickingSound) {
				Coord coord = bomb->Target->Position;
				VocClass::PlayAt(bomb->TickSound, coord, &bomb->Audio);
				bomb->ShouldPlayTickingSound = true;
			} else {
				Coord coord = bomb->Target->Position;
				FUN_00750D40(coord, &bomb->Audio);
			}
		}
	}

	if (UpdateDelay > 0) {
		UpdateDelay--;
		return;
	}
	UpdateDelay = 45;

	for (int k = Bombs.Count() - 1; k >= 0; k--) {
		BombClass * bomb = Bombs[k];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!bomb || !bomb->Target || bomb->Harmless || bomb->Target->AttachedBomb!=bomb) continue;
#endif
		bool wasvisible = bomb->Target->BombVisible;
		bool visible = false;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		using namespace GameExtensions::Battle;
		// Query once per bomb on the existing 46-tick visibility pass.
		// Only the native detector index can cover changing ranges and houses.
		const int mask=Enabled(YR_B_BOMB_MARKER) ? Reduce(BombQuery(*bomb,YR_B_BOMB_MARKER,0,-1),-1,15) : -1;
		if (bomb->Target->IsInLimbo || (!mask && !Session.MultiplayerObserver)) {
			visible=false;
		} else if ((mask>=0 && Session.MultiplayerObserver) || MarkerOwner(bomb->OwnerHouse,mask)) {
#else
		if (bomb->OwnerHouse->Is_Player_Control()) {
#endif
			visible = true;
		} else {
			for (int d = 0; d < Detectors.Count(); d++) {
				TechnoClass * detector = Detectors[d];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (!detector || !detector->IsActive || detector->IsInLimbo || detector->Strength<=0 ||
					!detector->TClass || !MarkerOwner(detector->House,mask)) continue;
				const int sight=detector->TClass->BombSight;
				if (sight<=0) continue;
				const Coord diff=mask<0 ? detector->Center_Coord()-bomb->Target->Center_Coord() :
					detector->Position-bomb->Target->Position;
				const double distance2=double(diff.X)*diff.X+double(diff.Y)*diff.Y+double(diff.Z)*diff.Z;
				const double radius=double(sight)*256;
				visible=mask<0 ? distance2<radius*radius : distance2<=radius*radius;
#else
				if (detector->Owner_HouseClass()->Is_Player_Control()) {
					Coord diff = detector->Center_Coord() - bomb->Target->Center_Coord();
					int dist = (int)fastmath::sqrt((double)diff.X * diff.X + (double)diff.Y * diff.Y + (double)diff.Z * diff.Z);
					if (dist < ((TechnoTypeClass *)detector->Techno_Type_Class())->BombSight << 8) {
						visible = true;
					}
				}
#endif
				if (visible) break;
			}
		}
		bomb->Target->BombVisible = visible;
		if (visible != wasvisible) {
			bomb->Target->IsToDisplay = true;
		}
	}
}

// FUNCTION: GAMEMD 0x00438E60
void BombListClass::FUN_00438E60(void)
{
}

// FUNCTION: GAMEMD 0x00438E70
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void BombListClass::Plant(TechnoClass * source, ObjectClass * target, WeaponTypeClass const *weapon)
#else
void BombListClass::Plant(TechnoClass * source, ObjectClass * target)
#endif
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (source != NULL) {
#else
	if (source != NULL && source->Fetch_RTTI() == RTTI_INFANTRY) {
#endif
		if (target != NULL && target->AttachedBomb == NULL) {
			BombClass * bomb = new BombClass;
			bomb->OwnerHouse = source->Owner_HouseClass();
			bomb->Owner = source;
			bomb->Target = target;
			bomb->PlantingFrame = ::Frame;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			bomb->SourceWeapon = weapon;
			auto const *settings = weapon ? &weapon->Ivan : nullptr;
			const int delay = settings && settings->Delay >= 0 ? settings->Delay : Rule->IvanTimedDelay;
			bomb->DetonationFrame = delay > INT_MAX - ::Frame ? INT_MAX : ::Frame + delay;
			bomb->DeathBomb = settings && (source->House->Is_Ally(target) ? settings->AlliedDeath : settings->Death);
			if (settings && settings->Tick != -2) bomb->TickSound = settings->Tick;
#else
			bomb->DetonationFrame = Rule->IvanTimedDelay + bomb->PlantingFrame;
			bomb->DeathBomb = false;
#endif
			target->AttachedBomb = bomb;
			Bombs.Add(bomb);
			UpdateDelay = 1;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			int sound = settings && settings->Attach != -2 ? settings->Attach : Rule->BombAttachSound;
			if (sound != -1 && source->House->Is_Player_Control()) {
				VocClass::PlayAt(sound, target->Position, NULL);
#else
			if (Rule->BombAttachSound != -1 && source->House->Is_Player_Control()) {
				Coord coord = target->Position;
				VocClass::PlayAt(Rule->BombAttachSound, coord, NULL);
#endif
			}
		}
	}
}

// FUNCTION: GAMEMD 0x00439030
void BombListClass::Add_Bomb(BombClass * bomb)
{
	Bombs.Add(bomb);
}

// FUNCTION: GAMEMD 0x00439080
void BombListClass::AddDetector(TechnoClass * detector)
{
	Detectors.Add(detector);
}

// FUNCTION: GAMEMD 0x004390D0
void BombListClass::RemoveDetector(TechnoClass * detector)
{
	Detectors.Delete(detector);
}

// FUNCTION: GAMEMD 0x00439110
void BombListClass::Clear(void)
{
	UpdateDelay = 45;
	Bombs.Delete_All();
	Detectors.Delete_All();
}

// FUNCTION: GAMEMD 0x00439150
void BombListClass::PointerGotInvalid(AbstractClass * target)
{
	Bombs.Delete((BombClass *)target);
	for (int index = 0; index < Bombs.Count(); index++) {
		BombClass * bomb = Bombs[index];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (bomb && bomb->SourceWeapon == target) bomb->SourceWeapon = nullptr;
		if (bomb && bomb->OwnerHouse == target) bomb->OwnerHouse = nullptr;
		if (bomb && bomb->Target == target) {
			// Full detach also happens on limbo. The unit can return after
			// Update() has freed this entry, so clear its back-link now.
			// Detonate already unlinked itself before dispatching damage.
			if (bomb->Harmless) bomb->Target = nullptr;
			else bomb->Disarm();
		}
#endif
		if (bomb != NULL && bomb->Owner == target) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (YR::Game::PassengerLimbo::Boarding(target)) continue;
#endif
			bomb->Owner = NULL;
		}
	}
}

// FUNCTION: GAMEMD 0x004391C0
HRESULT BombListClass::Save(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	HRESULT result = Write_Exact(stream, &UpdateDelay, sizeof(UpdateDelay));
	if (SUCCEEDED(result)) result = Save_Reference_Vector(stream, Bombs);
	if (SUCCEEDED(result)) result = Save_Reference_Vector(stream, Detectors);
	return result;
#else
	int count = Bombs.Count();
	HRESULT result = stream->Write(&count, sizeof(count), NULL);
	if (SUCCEEDED(result)) {
		for (int index = 0; index < count; index++) {
			result = stream->Write(&Bombs[index], sizeof(BombClass *), NULL);
			if (FAILED(result)) {
				return(result);
			}
		}
		count = Detectors.Count();
		result = stream->Write(&count, sizeof(count), NULL);
		if (SUCCEEDED(result)) {
			for (int index = 0; index < count; index++) {
				result = stream->Write(&Detectors[index], sizeof(TechnoClass *), NULL);
				if (FAILED(result)) {
					return(result);
				}
			}
		}
	}
	return(result);
#endif
}

// FUNCTION: GAMEMD 0x00439260
HRESULT BombListClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int remaining;
	HRESULT result = Read_Exact(stream, &remaining, sizeof(remaining));
	if (SUCCEEDED(result) && remaining < 0) result = STG_E_INVALIDHEADER;
	if (SUCCEEDED(result)) result = Load_Reference_Vector(stream, Bombs, true);
	if (SUCCEEDED(result)) result = Load_Reference_Vector(stream, Detectors, true);
	if (FAILED(result)) {
		Swizzler.Fail(result);
		Clear();
		return result;
	}
	UpdateDelay = remaining;
	return S_OK;
#else
	int count;
	int index;
	BombClass * bomb;
	TechnoClass * detector;
	HRESULT result = stream->Read(&count, sizeof(count), NULL);
	if (FAILED(result)) {
		return(result);
	}
	for (index = 0; index < count; index++) {
		result = stream->Read(&bomb, sizeof(bomb), NULL);
		if (FAILED(result)) {
			return(result);
		}
		Bombs.Add(bomb);
	}
	for (index = 0; index < count; index++) {
		Swizzle_Pointer(&Bombs[index]);
	}

	result = stream->Read(&count, sizeof(count), NULL);
	if (SUCCEEDED(result)) {
		for (int item = 0; item < count; item++) {
			result = stream->Read(&detector, sizeof(detector), NULL);
			if (FAILED(result)) {
				return(result);
			}
			Detectors.Add(detector);
		}
		for (index = 0; index < count; index++) {
			Swizzle_Pointer(&Detectors[index]);
		}
	}
	return(result);
#endif
}

// FUNCTION: GAMEMD 0x004393D0
int BombClass::Fetch_Object_Size(void) const
{
	return sizeof(BombClass);
}

// FUNCTION: GAMEMD 0x004393E0
RTTIType BombClass::Fetch_RTTI(void) const
{
	return RTTI_BOMB;
}

// SYNTHETIC: GAMEMD 0x004393F0
// ??_GBombClass@@UAEPAXI@Z
