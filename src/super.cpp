// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/achievement_combat.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/battle_orders.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_ui.h"
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/extension_sidebar.h"
#endif
#include "ilocos.h"
#include "rect.h"
#include "geometry.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/ares_drop.h"
#include "game/ares_firestorm.h"
#include "game/ares_sw.h"
#include "game/ares_powers.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/phase3_rules.h"
#include "game/extensions/yrpp_b2_build.h"
#include "game/extensions/b2_p5_access.h"
#include "game/engine_super.h"
#endif
#include "super.h"
#include "_map.h"
#include "_rules.h"
#include "_weapon.h"
#include "building.h"
#include "builtype.h"
#include "bullet.h"
#include "ccrand.h"
#include "cell.h"
#include "crc.h"
#include "data.h"
#include "globals.h"
#include "house.h"
#include "houstype.h"
#include "incdec.h"
#include "infantry.h"
#include "infatype.h"
#include "inline.h"
#include "ionblast.h"
#include "language\language.h"
#include "anim.h"
#include "mouse.h"
#include "notify.h"
#include "rules.h"
#include "sun.h"
#include "suprtype.h"
#include "swizzle.h"
#include "tracker.h"
#include "unit.h"
#include "vector.h"
#include "vox.h"
#include "weapon.h"
#include "stringtable.h"
#include "lightstorm.h"

Cell DAT_00B0C038[9];
extern wchar_t DAT_00887734[];

// SYNTHETIC: GAMEMD 0x006CABF0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x006CAC10 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x006CAC40 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x006CAC60 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x006CAC80 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x006CACA0 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x006CACC0 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x006CACE0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x006CAD20 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x006CAD50 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x006CAD80 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x006CADB0 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x006CADC0 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x006CADE0 SYMBOL
// _$E41

VoxType __fastcall Vox_From_Name(char const * name);

// FUNCTION: GAMEMD 0x006CAE00
void Init_006CAE00(void)
{
	DAT_00B0C038[0] = Cell(0, 0);
	DAT_00B0C038[1] = Cell(1, 0);
	DAT_00B0C038[2] = Cell(1, -1);
	DAT_00B0C038[3] = Cell(0, -1);
	DAT_00B0C038[4] = Cell(-1, -1);
	DAT_00B0C038[5] = Cell(-1, 0);
	DAT_00B0C038[6] = Cell(-1, 1);
	DAT_00B0C038[7] = Cell(0, 1);
	DAT_00B0C038[8] = Cell(1, 1);
}

// FUNCTION: GAMEMD 0x006CAEC0
SuperClass::SuperClass(void) :
	CustomChargeTime(-1),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ShotsFired(0), VirtualFrame(-1), VirtualLeft(0), NextAuto(0), NextDrain(0), DeliveryFrame(-1),
	DeliveryX(0), DeliveryY(0), WasGranted(false), Firing(false),
	EMPPulsePending(0), EMPPulseHolds(0), EMPPulseResume(false),
#endif
	Class(NULL),
	House(NULL),
	Control(0),
	BlinkState(false),
	BlinkTimer(0),
	SpecialSoundDuration(-1),
	NeedsBuilding(true),
	ChronoMapCoords(CELL_NONE),
	YR_RAW_LINK(Animation)(NULL),
	AnimationGotInvalid(false),
	IsPresent(false),
	IsOneTime(false),
	IsReady(false),
	IsSuspended(false),
	ChargeDrainState(SUSPENDED)
{
	UIName = DAT_00887734;
	SuperWeapons.Add(this);
}

// FUNCTION: GAMEMD 0x006CAF90
SuperClass::SuperClass(SuperWeaponTypeClass * type, HouseClass * owner) :
	CustomChargeTime(-1),
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ShotsFired(0), VirtualFrame(-1), VirtualLeft(0), NextAuto(0), NextDrain(0), DeliveryFrame(-1),
	DeliveryX(0), DeliveryY(0), WasGranted(false), Firing(false),
	EMPPulsePending(0), EMPPulseHolds(0), EMPPulseResume(false),
#endif
	Class(type),
	House(owner),
	Control(0),
	BlinkState(false),
	BlinkTimer(0),
	SpecialSoundDuration(-1),
	NeedsBuilding(true),
	ChronoMapCoords(CELL_NONE),
	YR_RAW_LINK(Animation)(NULL),
	AnimationGotInvalid(false),
	IsPresent(false),
	IsOneTime(false),
	IsReady(false),
	IsSuspended(false),
	ReadyFrame(-100),
	OldStage(-1),
	ChargeDrainState(SUSPENDED)
{
	Create_ID();
	SuperWeapons.Add(this);
	AbstractTypePtrTracker.Add(this);
	HousePtrTracker.Add(this);
}

// FUNCTION: GAMEMD 0x006CB120
// SuperClass::~SuperClass
SuperClass::~SuperClass(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (ObjectLinks::Unresolved(this)) {
		YR_RAW_LINK(Animation) = nullptr;
		ObjectLinks::Unregister(this);
	} else if (GameActive) AresPowers::CancelPulses(*this);
#endif
	DetachAnimation();
	ShowTimers.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::SupersChanged();
	GameExtensions::TimersChanged();
#endif
	SuperWeapons.Delete(this);
	AbstractTypePtrTracker.Delete(this);
	HousePtrTracker.Delete(this);
}

// FUNCTION: GAMEMD 0x006CB2E0
void SuperClass::DetachAnimation(void)
{
	if (Animation != NULL) {
		Animation->RemainingIterations = 0;
		Animation = NULL;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		AnimPtrTracker.Delete(this);
#endif
	}
	if (AnimationGotInvalid) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		AnimPtrTracker.Delete(this);
#endif
		AnimationGotInvalid = false;
	}
}

// FUNCTION: GAMEMD 0x006CB3A0
void SuperClass::CreateChronoAnim(Coord coords)
{
	DetachAnimation();
	AnimClass * anim = new AnimClass(Rule->ChronoPlacement, coords + Coord(0, 0, 5), 0, 1, (ShapeFlags_Type)0x600, 0, false);
	if (anim != NULL) {
		Animation = anim;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
		AnimPtrTracker.Add(this);
#endif
	}
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
struct PulseChargeGuard {
	SuperClass& sw;
	explicit PulseChargeGuard(SuperClass& value) : sw(value) {}
	~PulseChargeGuard() {
		if (sw.EMPPulseHolds>0 && sw.Control.Is_Active()) {
			sw.EMPPulseResume=true;sw.Control.Stop();
		}
	}
};
}
#endif
// FUNCTION: GAMEMD 0x006CB4D0
bool SuperClass::SetOnHold(bool on)
{
	if (IsPresent && !IsOneTime && on != IsSuspended && NeedsBuilding) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (on) AresSW::Stop(*this);
#endif
		if (!on && !Class->IsManualControl) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (EMPPulseHolds>0) EMPPulseResume=true; else
#endif
			Control.Start();
		} else {
			Control.Stop();
		}
		IsSuspended = on;
		return(true);
	}
	return(false);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
struct WeedCharge {
	int amount{};
	double threshold{};
	bool timer{};
	int nearFrames{},farFrames{};
};
WeedCharge WeedRules(const SuperWeaponTypeClass* type)
{
	if (!type || type->UseChargeDrain) return {};
	const auto* binding=GameExtensions::Phase3Rules::Bound(type);
	if (!binding) return {};
	const auto* r=&binding->rule;
	if (!(r->present & YR_DELIVERY_USE_WEEDS) || !r->use_weeds) return {};
	const int amount=(r->present & YR_DELIVERY_AMOUNT) ? r->amount : (Rule ? Rule->WeedCapacity : 0);
	if (amount<=0) return {};
	return {amount,(r->present & YR_DELIVERY_READINESS) ? r->readiness : 0.9,
		(r->present & YR_DELIVERY_STORAGE_TIMER) && r->storage_timer,binding->nearFrames,binding->farFrames};
}
}
bool GameExtensions::Battle::AllowCharge(SuperClass& sw) noexcept { return !WeedRules(sw.Class).amount; }
#endif

// FUNCTION: GAMEMD 0x006CB560
bool SuperClass::Grant(bool oneTime, bool announce, bool onHold)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PulseChargeGuard pulseCharge(*this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Class->UseChargeDrain && Class->SW.Shots >= 0 && ShotsFired >= Class->SW.Shots) return false;
	if (!oneTime && !AresSW::Available(*this)) return false;
#endif
	if (!IsPresent) {
		IsPresent = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::SupersChanged();
#endif
		IsOneTime = oneTime;
		BlinkState = false;
		bool charged = false;
		UIName = Class->UIName;
		if (!oneTime) SetOnHold(false);
		if (Class->ShowTimer && !House->Class->IsMultiplayPassive
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			&& !WeedRules(Class).amount
#endif
		) {
			ShowTimers.Add(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			GameExtensions::TimersChanged();
#endif
		}
		if (Class->IsManualControl) {
			OldStage = -1;
			Control = (CustomChargeTime == -1) ? Class->RechargeTime : CustomChargeTime;
			Control.Stop();
		} else {
			charged = StopPreclickAnim(announce && !onHold);
		}
		if (onHold) SetOnHold(true);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!WasGranted) AresSW::Notify(*this, AresSW::Detected);
		if (IsOneTime || (!ShotsFired && Class->SW.Initial) ||
			(GameExtensions::IsSaveAction(*Class) && House->Is_Human_Player())) Forced_Charge(announce);
		else if (Class->SW.Virtual && VirtualFrame >= 0 && !Class->UseChargeDrain) {
			int left = VirtualLeft - (Frame - VirtualFrame);
			if (left <= 0) Forced_Charge(announce);
			else Control = left;
		}
		VirtualFrame = -1;
		WasGranted = true;
#else
		if (IsOneTime) Forced_Charge(announce);
#endif
		return(charged);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006CB7B0
bool SuperClass::Lose(bool committedPulse)
{
	if (IsPresent) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!committedPulse) AresPowers::CancelPulses(*this);
		YR::Common::SuperWeapons::Engine::CancelSelection(*this);
		if (Class->SW.Virtual && !IsOneTime && !Class->UseChargeDrain) {
			VirtualFrame = Frame;
			VirtualLeft = IsReady ? 0 : Control.Value();
		}
		if (ChargeDrainState == FIRESTORM_ON) {
			IsOneTime = false;
			AresSW::Stop(*this);
		}
#endif
		IsReady = false;
		IsPresent = false;
		ShowTimers.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		GameExtensions::SupersChanged();
		GameExtensions::TimersChanged();
#endif
		return(true);
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006CB820
void SuperClass::SetReadiness(bool ready)
{
	IsReady = ready;
}

static inline int Charge_Time(SuperClass const * super)
{
	return((super->CustomChargeTime != -1) ? super->CustomChargeTime : super->Class->RechargeTime);
}

// FUNCTION: GAMEMD 0x006CB830
bool SuperClass::StopPreclickAnim(bool isPlayer)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PulseChargeGuard pulseCharge(*this);
#endif
	DetachAnimation();
	if (IsPresent && !IsReady && (!Is_Suspended() || Class->PreClick)) {
		OldStage = -1;
		Control.Start();
		Control = GetRechargeTime();
		if (Class->UseChargeDrain) ChargeDrainState = CHARGING;
		return(1);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x006CB920
bool SuperClass::Discharged(bool player, Cell const & cell)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool consumed = IsOneTime;
	const bool fired=AresSW::Fire(*this, cell, player);
	return fired && consumed && !IsPresent;
#else
	if (Class->UseChargeDrain) {
		if (House->Is_Human_Player()) {
			if (ChargeDrainState == FIRESTORM_ON) {
				ChargeDrainState = READY;
				Control = Charge_Time(this) - Control.Value() / Rule->ChargeToDrainRatio;
				return(false);
			}
			if (ChargeDrainState == READY) {
				ChargeDrainState = FIRESTORM_ON;
				Control = (Charge_Time(this) - Control.Value()) * Rule->ChargeToDrainRatio;
				Launch(cell, player);
				return(false);
			}
		} else {
			if (!House->FirestormDefenseActivated) {
				Launch(cell, player);
			}
		}
		return(false);
	}

	if (!(Control.Is_Active() && IsPresent && IsReady)) {
		if (!Class->PostClick) return(false);
	}
	if (Class->Type == SUPER_LIGHTNING_STORM && LightningStorm::HasDeferment()) {
		if (player) LightningStorm::PrintMessage();
		return(false);
	}
	if (Class->Type == SUPER_PSYCHIC_DOMINATOR && PsyDom::Active()) {
		if (player) PsyDom::PrintMessage();
		return(false);
	}
	Launch(cell, player);
	if (!Class->PostClick) IsReady = false;
	if (IsOneTime) {
		IsOneTime = false;
		return(Lose(true));
	}
	if (Class->IsManualControl) {
		Control = Charge_Time(this);
		OldStage = -1;
		Control.Stop();
		return(false);
	}
	if (!Class->PreClick && !Class->PostClick) {
		StopPreclickAnim(player);
	}
	return(false);
#endif
}

// FUNCTION: GAMEMD 0x006CBCA0
bool SuperClass::AI(bool player)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (EMPPulseHolds>0) { if (Control.Is_Active()) EMPPulseResume=true; Control.Stop(); return false; }
	if (AresSW::Tick(*this)) return true;
#endif
	if (SpecialSoundDuration > 0) SpecialSoundDuration--;
	if (SpecialSoundDuration == 0) {
		SpecialSoundDuration = -1;
		VocClass::PlayAt(Class->SpecialSound, *(Coord *)SpecialSoundLocation, NULL);
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (Animation && (unsigned(Map.IsTargettingMode) >= unsigned(House->SuperWeapon.Count()) ||
		House->SuperWeapon[Map.IsTargettingMode]->Class->Type != SUPER_CHRONO_WARP)) {
#else
	if (Map.IsTargettingMode != 4 && Animation != NULL) {
#endif
		Animation->Invisible = true;
		Animation->StartSoundAudioController.End();
	}
	if (IsPresent && (!IsReady || Class->UseChargeDrain) && !Is_Suspended()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->UseChargeDrain) {
			if (ChargeDrainState == READY) return false;
			if (ChargeDrainState == FIRESTORM_ON && !Control.Value()) {
				AresSW::Stop(*this);
				return true;
			}
		}
#endif
		if (!Control.Is_Active()) {
			if (OldStage != -1) {
				OldStage = -1;
				return(true);
			}
		} else {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			if (const auto cost=WeedRules(Class); cost.amount && House) {
				const float stored=House->Weed.Get_Total_Amount();
			const auto* policy=GameExtensions::Pipeline::Get();
			if (stored < cost.amount) {
				const int delay=stored >= cost.amount*cost.threshold ? cost.nearFrames : cost.farFrames;
				Control=GameExtensions::Pipeline::Charge(policy,1,House->HeapID,Class->HeapID,cost.amount,delay,stored);
					const int stage=Anim_Stage();
					if (stage==OldStage) return false;
					OldStage=stage;
					return true;
				}
				// The native harvester can deposit into any of the four storage
				// slots. Debit only on the transition to ready, in slot order.
			if (GameExtensions::Pipeline::Charge(policy,2,House->HeapID,Class->HeapID,cost.amount,0,stored) ||
				!GameExtensions::Pipeline::Debit(House->Weed,float(cost.amount))) return false;
				Control=0;
			if (policy && policy->choose)
				GameExtensions::Pipeline::Charge(policy,3,House->HeapID,Class->HeapID,cost.amount,0,House->Weed.Get_Total_Amount());
			}
#endif
			if (Control == 0) {
				if (Class->UseChargeDrain) {
					if (ChargeDrainState == FIRESTORM_ON) {
						ChargeDrainState = CHARGING;
						Control = (CustomChargeTime == -1) ? Class->RechargeTime : CustomChargeTime;
					} else {
						ChargeDrainState = READY;
						IsReady = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						if (player) AresSW::Notify(*this, AresSW::Ready);
#endif
					}
					return(true);
				}
				IsReady = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (player && !AresSW::Notify(*this, AresSW::Ready)) {
					switch (Class->Type) {
#else
				if (player) {
					switch (Class->Type) {
#endif
					case SUPER_MULTI_MISSILE:
						VoxClass::Play("EVA_NuclearMissileReady");
						break;
					case SUPER_IRON_CURTAIN:
						VoxClass::Play("EVA_IronCurtainReady");
						break;
					case SUPER_FORCE_SHIELD:
						VoxClass::Play("EVA_ForceShieldReady");
						break;
					case SUPER_LIGHTNING_STORM:
						VoxClass::Play("EVA_LightningStormReady");
						break;
					case SUPER_PSYCHIC_DOMINATOR:
						VoxClass::Play("EVA_PsychicDominatorReady");
						break;
					case SUPER_CHRONO_SPHERE:
						VoxClass::Play("EVA_ChronosphereReady");
						break;
					case SUPER_PARA_DROP:
					case SUPER_AMER_PARA_DROP:
						VoxClass::Play("EVA_ReinforcementsReady");
						break;
					case SUPER_SPY_PLANE:
						VoxClass::Play("EVA_SpyPlaneReady");
						break;
					case SUPER_GENETIC_CONVERTER:
						VoxClass::Play("EVA_GeneticMutatorReady");
						break;
					case SUPER_PSYCHIC_REVEAL:
						VoxClass::Play("EVA_PsychicRevealReady");
						break;
					default:
						break;
			}
				}
				ReadyFrame = Frame;
				return(true);
			} else {
				if (Anim_Stage() != OldStage) {
					OldStage = Anim_Stage();
					return(true);
				}
			}
		}
	}
	return(false);
}

// FUNCTION: GAMEMD 0x006CBEE0
int SuperClass::Anim_Stage(void) const
{
	if (IsPresent) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (const auto cost=WeedRules(Class); cost.amount && House) {
			if (IsReady) return ANIMATION_STAGES;
			if (!cost.timer) return 0;
			const double stored=House->Weed.Get_Total_Amount();
			return stored>=cost.amount ? ANIMATION_STAGES : int(stored*double(ANIMATION_STAGES)/cost.amount);
		}
		if (Class->UseChargeDrain) {
			if (ChargeDrainState == READY || Charge_Time(this) <= 0) return ANIMATION_STAGES;
			if (ChargeDrainState == FIRESTORM_ON)
				return int(double(ANIMATION_STAGES) * Control.Value() / AresFirestorm::Duration(*this));
		}
#endif
		int stage;
		if (Class->UseChargeDrain) {
			if (ChargeDrainState == FIRESTORM_ON) {
				stage = static_cast<double>(ANIMATION_STAGES) * (1 - double(Charge_Time(this) * Rule->ChargeToDrainRatio - Control.Value()) / (Charge_Time(this) * Rule->ChargeToDrainRatio));
			} else {
				stage = static_cast<double>(ANIMATION_STAGES) * (double(Charge_Time(this) - Control.Value()) / Charge_Time(this));
			}
		} else {
			if (IsReady) {
				return(ANIMATION_STAGES);
			}
			stage = static_cast<double>(ANIMATION_STAGES) * (double(Charge_Time(this) - Control.Value()) / Charge_Time(this));
		}
		stage = MIN(stage, ANIMATION_STAGES-1);
		return(stage);
	}
	return(0);
}

// FUNCTION: GAMEMD 0x006CC070
void SuperClass::Impatient_Click(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	AresSW::Notify(*this, !AresSW::Affordable(*this) ? AresSW::NoFunds :
		Class->SW.UseAI && !AresSW::ConstraintsMet(*this) ? AresSW::CannotFire : AresSW::Impatient);
#endif
}

// FUNCTION: GAMEMD 0x006CC080
void SuperClass::Forced_Charge(bool player)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PulseChargeGuard pulseCharge(*this);
#endif
	if (IsPresent) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->UseChargeDrain) {
			if (ChargeDrainState == FIRESTORM_ON) {
				Control = AresFirestorm::Duration(*this);
				return;
			}
			ChargeDrainState = READY;
		}
#endif
		IsReady = true;
		int time = (CustomChargeTime == -1) ? Class->RechargeTime : CustomChargeTime;
		int remaining = time - int(time * 1.0f);
		if (remaining == 0) IsReady = true;
		Control.Start();
		Control = remaining;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (player && !AresSW::Notify(*this, AresSW::Ready)) {
			switch (Class->Type) {
#else
		if (player) {
			switch (Class->Type) {
#endif
			case SUPER_MULTI_MISSILE:
				VoxClass::Play("EVA_NuclearMissileReady");
				break;
			case SUPER_IRON_CURTAIN:
				VoxClass::Play("EVA_IronCurtainReady");
				break;
			case SUPER_FORCE_SHIELD:
				VoxClass::Play("EVA_ForceShieldReady");
				break;
			case SUPER_LIGHTNING_STORM:
				VoxClass::Play("EVA_LightningStormReady");
				break;
			case SUPER_PSYCHIC_DOMINATOR:
				VoxClass::Play("EVA_PsychicDominatorReady");
				break;
			case SUPER_CHRONO_SPHERE:
				VoxClass::Play("EVA_ChronosphereReady");
				break;
			case SUPER_PARA_DROP:
			case SUPER_AMER_PARA_DROP:
				VoxClass::Play("EVA_ReinforcementsReady");
				break;
			case SUPER_SPY_PLANE:
				VoxClass::Play("EVA_SpyPlaneReady");
				break;
			case SUPER_GENETIC_CONVERTER:
				VoxClass::Play("EVA_GeneticMutatorReady");
				break;
			case SUPER_PSYCHIC_REVEAL:
				VoxClass::Play("EVA_PsychicRevealReady");
				break;
			default:
				break;
			}
		}
		ReadyFrame = Frame;
		if (Class->UseChargeDrain) ChargeDrainState = READY;
	}
}

// FUNCTION: GAMEMD 0x006CC1E0
void SuperClass::SetCharge(int percentage)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PulseChargeGuard pulseCharge(*this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (WeedRules(Class).amount) return;
#endif
	if (IsPresent && percentage >= 0 && percentage <= 100) {
		int time = (CustomChargeTime == -1) ? Class->RechargeTime : CustomChargeTime;
		int remaining = time - int(time * (percentage * 0.01f));
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Class->UseChargeDrain) {
			if (ChargeDrainState == FIRESTORM_ON) {
				Control = int(AresFirestorm::Duration(*this) * (percentage * 0.01));
				if (!Control.Value()) AresSW::Stop(*this);
				return;
			}
			ChargeDrainState = remaining == 0 ? READY : CHARGING;
		}
		IsReady = remaining == 0;
#else
		if (remaining == 0) IsReady = true;
#endif
		Control.Start();
		Control = remaining;
	}
}

// FUNCTION: GAMEMD 0x006CC260
int SuperClass::GetRechargeTime(void)
{
	if (CustomChargeTime != -1) {
		return(CustomChargeTime);
	}
	return(Class->RechargeTime);
}

// FUNCTION: GAMEMD 0x006CC280
void SuperClass::SetRechargeTime(int time)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PulseChargeGuard pulseCharge(*this);
#endif
	CustomChargeTime = time;
}

// FUNCTION: GAMEMD 0x006CC290
void SuperClass::ResetRechargeTime(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PulseChargeGuard pulseCharge(*this);
#endif
	CustomChargeTime = -1;
}

// FUNCTION: GAMEMD 0x006CC2A0
bool SuperClass::Is_Powered(void) const
{
	return(Class->IsPowered);
}


// FUNCTION: GAMEMD 0x006CC2B0
wchar_t const * SuperClass::NameReadiness(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	int index = Is_Suspended() ? 0 : Class->UseChargeDrain && ChargeDrainState == FIRESTORM_ON ? 3 :
		IsReady ? 1 : Class->UseChargeDrain && ChargeDrainState == CHARGING ? 2 : 4;
	auto label = Class->SW.Overlay[index];
	if (*label) return StringTable::LoadString(label, NULL, __FILE__, __LINE__);
	if (index == 1 && Class->Type == SUPER_HUNTER_SEEKER)
		return StringTable::LoadString("TXT_RELEASE", NULL, __FILE__, __LINE__);
#endif
	if (!Is_Suspended()) {
		if (Class->UseChargeDrain) {
			switch (ChargeDrainState) {
				case CHARGING:
#line 919 "D:\\ra2mdpost\\Super.CPP"
					return(StringTable::LoadString("TXT_CHARGING", NULL, __FILE__, __LINE__));
				case READY:
#line 922 "D:\\ra2mdpost\\Super.CPP"
					return(StringTable::LoadString("TXT_READY", NULL, __FILE__, __LINE__));
				case FIRESTORM_ON:
#line 925 "D:\\ra2mdpost\\Super.CPP"
					return(StringTable::LoadString("TXT_FIRESTORM_ON", NULL, __FILE__, __LINE__));
				default:
					return(NULL);
			}
		}
		if (IsReady) {
#line 944 "D:\\ra2mdpost\\Super.CPP"
			return(StringTable::LoadString("TXT_READY", NULL, __FILE__, __LINE__));
		}
		return(NULL);
	}
#line 950 "D:\\ra2mdpost\\Super.CPP"
	return(StringTable::LoadString("TXT_HOLD", NULL, __FILE__, __LINE__));
}

// FUNCTION: GAMEMD 0x006CC360
char SuperClass::CanFire(void) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (IsPresent && GameExtensions::Battle::SuperBlocked(*this)) return false;
	if (IsPresent && GameExtensions::IsSaveAction(*Class) && House->Is_Human_Player())
		return !Is_Suspended() && (!Class->SW.Auto || Class->SW.Manual) && AresSW::Affordable(*this);
	if (!IsPresent || !AresSW::Affordable(*this) || (Class->SW.Auto && !Class->SW.Manual) ||
		DeliveryFrame >= 0 || (ChargeDrainState == FIRESTORM_ON ? Class->SWUnstoppable :
			(Class->SW.UseAI && !AresSW::ConstraintsMet(*this)))) return false;
	if (Class->Type == SUPER_FIRESTORM) return IsPresent && !Is_Suspended() &&
		((ChargeDrainState == READY && !House->FirestormDefenseActivated) ||
		 (ChargeDrainState == FIRESTORM_ON && !Class->SWUnstoppable));
#endif
	if (!Is_Suspended()) {
		if (Class->UseChargeDrain) {
			bool b = ChargeDrainState != CHARGING;
			return(b);
		} else {
			return(IsReady);
		}
	}
	return(false);
}

#include "aircraft.h"
#include "airctype.h"
#include "cast.h"
#include "combat.h"
#include "ion.h"
#include "loco.h"
#include "parasite.h"
#include "piggyback.h"
#include "revent.h"
#include "velocity.h"
#include "voc.h"

#include "session.h"
void __fastcall FUN_0053AE50(HouseClass * owner, Cell cell);
int __fastcall Create_Paradrop_Planes(HouseClass * house, int air, int number, MissionType mission, AbstractClass * tarcom, AbstractClass * navcom, int passenger, int passengers);
int __fastcall Create_Spy_Planes(HouseClass * house, int air, int number, MissionType mission, AbstractClass * tarcom, AbstractClass * navcom);

static inline void Ready_Voice(char const * name)
{
	Map.IsTargettingMode = SUPER_NONE;
	VoxClass::SilenceIndex(Vox_From_Name(name));
}

// FUNCTION: GAMEMD 0x006CC390
void SuperClass::Launch(Cell const & cell, bool player)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    const GameExtensions::AchievementCombat::Curtain achievementCurtain(
        Class && Class->Type==SUPER_IRON_CURTAIN && Is_Ready() && GameExtensions::AchievementCombat::Local(House));
#endif
	switch (Class->Type) {
		case SUPER_CHRONO_SPHERE:
			if (Is_Ready()) {
				ChronoMapCoords = cell;
				Coord coord = Map[cell].Center_Coord();
				if (Map[cell].IsUnderBridge) {
					coord.Z += BRIDGE_LEPTON_HEIGHT;
				}
				CreateChronoAnim(coord + Coord(0, 0, 5));
				if (player) {
					Map.IsTargettingMode = SUPER_CHRONO_WARP;
					return;
				}
				if (Animation != NULL) {
					Animation->Invisible = true;
					Animation->StartSoundAudioController.Stop();
					return;
				}
			}
			break;

		case SUPER_CHRONO_WARP: {
			RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, ChronoMapCoords);
			RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, cell);
			Coord to = Map[cell].Center_Coord();
			Coord from = Map[ChronoMapCoords].Center_Coord();
			if (Map[cell].IsUnderBridge) {
				to.Z += BRIDGE_LEPTON_HEIGHT;
			}
			if (Map[ChronoMapCoords].IsUnderBridge) {
				from.Z += BRIDGE_LEPTON_HEIGHT;
			}
			DetachAnimation();
			new AnimClass(Rule->ChronoBlastDest, to + Coord(0, 0, 5), 0, 1, (ShapeFlags_Type)0x600, 0, false);
			new AnimClass(Rule->ChronoBlast, from + Coord(0, 0, 5), 0, 1, (ShapeFlags_Type)0x600, 0, false);
			for (int index = 0; index < 9; index++) {
				Cell const & offset = DAT_00B0C038[index];
				ObjectClass * object;
				if (Map[ChronoMapCoords + offset].IsUnderBridge) {
					object = Map[ChronoMapCoords + offset].Cell_Bridge_Occupier();
				} else {
					object = Map[ChronoMapCoords + offset].Cell_Occupier();
				}
				while (object != NULL) {
					if (object->Is_Foot() && !object->In_Air()) {
					FootClass * foot = (FootClass *)object;
					if (foot->ParasiteEatingMe != NULL && foot->ParasiteEatingMe->Techno_Type_Class()->Naval && foot->ParasiteEatingMe->ParasiteImUsing != NULL) {
						foot->ParasiteEatingMe->ParasiteImUsing->SuppressionTimer = 500;
						foot->ParasiteEatingMe->ParasiteImUsing->ExitUnit();
					}
					bool bunkered = false;
					if (foot->Fetch_RTTI() == RTTI_UNIT) {
						BuildingClass * bunker = (BuildingClass *)As_Unit(foot)->Contact_With_Whom();
						if (bunker != NULL && bunker->Fetch_RTTI() == RTTI_BUILDING && bunker->Class->IsWeaponsFactory) {
							if (Map[As_Unit(foot)->Get_Coord()].Cell_Building() == bunker) {
								bunkered = true;
							}
						}
					}
					if (foot->Techno_Type_Class()->Organic && !foot->Techno_Type_Class()->Teleporter && !foot->In_Air()) {
						int damage = foot->Techno_Type_Class()->MaxStrength;
						foot->Take_Damage(damage, 0, Rule->C4Warhead, NULL, true, false, House);
					} else if (!foot->IsIronCurtained() && !foot->IsImmobilized && !foot->IsBeingWarpedOut() && !foot->IsWarpingIn() && !bunkered) {
					if (foot->BunkerLinkedItem != NULL && foot->BunkerLinkedItem->Fetch_RTTI() == RTTI_BUILDING) {
						As_Building(foot->BunkerLinkedItem)->ClearBunker();
					}
					IPiggybackPtr piggy(foot->Locomotion);
					ILocomotionPtr teleport(CLSID_TeleportLocomotion);
					UnitClass * unit = As_Unit(foot);
					Coord dest = Map[offset + cell].Center_Coord();
					if (Map[dest].IsUnderBridge) {
						dest.Z += BRIDGE_LEPTON_HEIGHT;
					}
					if (unit != NULL) {
						foot->Locomotion->Mark_All_Occupation_Bits(0);
						foot->Locomotion->Force_Track(-1, dest);
						foot->Clear_Occupy_Bit(dest);
						foot->IsOccupyingCell = true;
					}
					teleport->Link_To_Object(foot);
					piggy = IPiggybackPtr(teleport);
					if (piggy != NULL) {
						piggy->Begin_Piggyback(foot->Locomotion);
						foot->Locomotion = teleport;
					}
					Coord delta = foot->Center_Coord() - Map[ChronoMapCoords].Center_Coord();
					if (unit == NULL) {
						dest = Map[cell].Center_Coord() + delta;
						if (Map[dest].IsUnderBridge) {
							dest.Z += BRIDGE_LEPTON_HEIGHT;
						}
					}
					foot->IsImmobilized = true;
					foot->ChronoDestCoords = dest;
					foot->SendToEachLink(RADIO_OVER_OUT);
					foot->ChronoWarpedByHouse = House;
					foot->Assign_Destination(&Map[offset + cell], true);
					}
					}
					object = object->Next;
				}
			}
			if (!Session.MultiplayerObserver) {
				VoxClass::Play("EVA_ChronosphereActivated");
			}
			if (player) {
				Ready_Voice("EVA_ChronosphereReady");
				return;
			}
			break;
		}

		case SUPER_LIGHTNING_STORM:
			if (Is_Ready()) {
				IonStormClass::Ion_Storm_Begin(Rule->LightningStormDuration, Rule->LightningDeferment, cell, House);
				if (!Session.MultiplayerObserver) {
					VoxClass::Play("EVA_LightningStormCreated");
				}
				if (player) {
					Ready_Voice("EVA_LightningStormReady");
					return;
				}
			}
			break;

		case SUPER_PSYCHIC_DOMINATOR:
			if (Is_Ready()) {
				RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, cell);
				FUN_0053AE50(House, cell);
				if (!Session.MultiplayerObserver) {
					VoxClass::Play("EVA_PsychicDominatorActivated");
				}
				VocClass::PlayIndexAtPos(Rule->PsychicDominatorActivateSound, Map[cell].Center_Coord(), 0);
				if (player) {
					Ready_Voice("EVA_PsychicDominatorReady");
					return;
				}
			}
			break;

		case SUPER_IRON_CURTAIN:
			if (Is_Ready()) {
				Coord coord = Map[cell].Center_Coord();
				if (Map[cell].IsUnderBridge) {
					coord.Z += BRIDGE_LEPTON_HEIGHT;
				}
				new AnimClass(Rule->IronCurtainInvokeAnim, coord + Coord(0, 0, 5), 0, 1, (ShapeFlags_Type)0x600, 0, false);
				if (!Session.MultiplayerObserver) {
					VoxClass::Play("EVA_IronCurtainActivated");
				}
				RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, cell);
				for (int index = 0; index < 9; index++) {
					Cell const & offset = DAT_00B0C038[index];
					ObjectClass * object;
					if (Map[cell + offset].IsUnderBridge) {
						object = Map[cell + offset].Cell_Bridge_Occupier();
					} else {
						object = Map[cell + offset].Cell_Occupier();
					}
					while (object != NULL) {
						FootClass * foot = As_Foot(object);
						if (foot == NULL || !foot->IsImmobilized) {
							object->IronCurtain(Rule->IronCurtainDuration, House, false);
						}
						object = object->Next;
					}
				}
				if (player) {
					Ready_Voice("EVA_IronCurtainReady");
					return;
				}
			}
			break;

		case SUPER_FORCE_SHIELD:
			if (Is_Ready()) {
				Coord coord = Map[cell].Center_Coord();
				if (Map[cell].IsUnderBridge) {
					coord.Z += BRIDGE_LEPTON_HEIGHT;
				}
				new AnimClass(Rule->ForceShieldInvokeAnim, coord + Coord(0, 0, 5), 0, 1, (ShapeFlags_Type)0x600, 0, false);
				SpecialSoundDuration = Rule->ForceShieldDuration - Rule->ForceShieldPlayFadeSoundTime;
				*(Coord *)SpecialSoundLocation = coord;
				if (Class->StartSound != -1) {
					VocClass::PlayAt(Class->StartSound, coord, NULL);
				}
				House->CreatePowerOutage(Rule->ForceShieldBlackoutDuration);
				Coord center = Map[cell].Center_Coord();
				int radius = Rule->ForceShieldRadius * 256;
				if (center != COORD_NONE && center != CELL_CENTER_COORD) {
					for (int index = Buildings.Count() - 1; index >= 0; index--) {
						BuildingClass * building = Buildings[index];
						if (building->House->Is_Ally(House)) {
							if (Distance(center, building->Center_Coord()) < radius) {
								building->IronCurtain(Rule->ForceShieldDuration, House, true);
							}
						}
					}
				}
				if (player) {
					Ready_Voice("EVA_ForceShieldReady");
					return;
				}
			}
			break;

		case SUPER_PARA_DROP:
			if (Is_Ready()) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
				AircraftType plane = AircraftTypeClass::From_Name("PDPLANE");
#endif
				CellClass * cellptr = &Map[cell];
				if (cellptr != NULL && cellptr != &InvalidCell) {
					if (cellptr->Is_Tile_Water()) {
						Cell nearby = Map.Nearby_Location(cell, SPEED_FOOT);
						if (nearby != CELL_NONE) {
							CellClass * newcell = &Map[nearby];
							if (newcell != NULL && newcell != &InvalidCell && !newcell->Is_Tile_Water()) {
								cellptr = newcell;
							}
						}
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					AresDrop::Send(*House, *cellptr, false);
#else
					if (House->ActLike == 0) {
						if (Rule->AllyParaDropInf.Count() == Rule->AllyParaDropNum.Count()) {
							for (int index = 0; index < Rule->AllyParaDropInf.Count(); index++) {
								int infantry = Rule->AllyParaDropInf[index]->HeapID;
								if (plane != -1 && infantry != -1) {
									Create_Paradrop_Planes(House, plane, 1, MISSION_PARADROP_APPROACH, cellptr, NULL, infantry, Rule->AllyParaDropNum[index]);
								}
							}
						}
						if (player) {
							Ready_Voice("EVA_ReinforcementsReady");
							return;
						}
					} else if (House->ActLike == 2) {
						if (Rule->YuriParaDropInf.Count() == Rule->YuriParaDropNum.Count()) {
							for (int index = 0; index < Rule->YuriParaDropInf.Count(); index++) {
								int infantry = Rule->YuriParaDropInf[index]->HeapID;
								if (plane != -1 && infantry != -1) {
									Create_Paradrop_Planes(House, plane, 1, MISSION_PARADROP_APPROACH, cellptr, NULL, infantry, Rule->YuriParaDropNum[index]);
								}
							}
						}
					} else {
						for (int index = 0; index < Rule->SovParaDropInf.Count(); index++) {
							int infantry = Rule->SovParaDropInf[index]->HeapID;
							if (plane != -1 && infantry != -1) {
								Create_Paradrop_Planes(House, plane, 1, MISSION_PARADROP_APPROACH, cellptr, NULL, infantry, Rule->SovParaDropNum[index]);
							}
						}
					}
#endif
				}
				if (player) {
					Ready_Voice("EVA_ReinforcementsReady");
					return;
				}
			}
			break;

		case SUPER_AMER_PARA_DROP:
			if (Is_Ready()) {
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
				AircraftType plane = AircraftTypeClass::From_Name("PDPLANE");
#endif
				CellClass * cellptr = &Map[cell];
				if (cellptr != NULL && cellptr != &InvalidCell) {
					if (cellptr->Is_Tile_Water()) {
						Cell nearby = Map.Nearby_Location(cell, SPEED_FOOT);
						if (nearby != CELL_NONE) {
							CellClass * newcell = &Map[nearby];
							if (newcell != NULL && newcell != &InvalidCell && !newcell->Is_Tile_Water()) {
								cellptr = newcell;
							}
						}
					}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					AresDrop::Send(*House, *cellptr, true);
#else
					if (Rule->AmerParaDropInf.Count() == Rule->AmerParaDropNum.Count()) {
						for (int index = 0; index < Rule->AmerParaDropInf.Count(); index++) {
							int infantry = Rule->AmerParaDropInf[index]->HeapID;
							if (plane != -1 && infantry != -1) {
								Create_Paradrop_Planes(House, plane, 1, MISSION_PARADROP_APPROACH, cellptr, NULL, infantry, Rule->AmerParaDropNum[index]);
							}
						}
					}
#endif
				}
				if (player) {
					Ready_Voice("EVA_ReinforcementsReady");
				}
			}
			break;

		case SUPER_SPY_PLANE:
			if (Is_Ready()) {
				AircraftType plane = AircraftTypeClass::From_Name("SPYP");
				CellClass * cellptr = &Map[cell];
				if (cellptr != NULL && cellptr != &InvalidCell) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (plane != -1 && Class->SpyPlaneCount > 0) {
						Create_Spy_Planes(House, plane, Class->SpyPlaneCount, MISSION_SPYPLANE_APPROACH, cellptr, NULL);
					}
#else
					if (Rule->AllyParaDropInf.Count() == Rule->AllyParaDropNum.Count()) {
						for (int index = 0; index < Rule->AllyParaDropInf.Count(); index++) {
							if (plane != -1) {
								Create_Spy_Planes(House, plane, 1, MISSION_SPYPLANE_APPROACH, cellptr, NULL);
							}
						}
					}
#endif
				}
				if (player) {
					Ready_Voice("EVA_SpyPlaneReady");
				}
			}
			break;

		case SUPER_PSYCHIC_REVEAL:
			if (Is_Ready()) {
				CellClass * cellptr = &Map[cell];
				Coord coord = cellptr->Center_Coord();
				Map.RevealArea2(&coord, Rule->PsychicRevealRadius, House, false, false, false, false, false);
				Map.RevealArea2(&coord, Rule->PsychicRevealRadius, House, false, false, false, false, true);
				VocClass::PlayIndexAtPos(Rule->PsychicRevealActivateSound, cellptr->Center_Coord(), 0);
				if (player) {
					Ready_Voice("EVA_PsychicRevealReady");
				}
			}
			break;

		case SUPER_GENETIC_CONVERTER:
			if (Is_Ready()) {
				Coord coord = Map[cell].Center_Coord();
				if (Map[cell].IsUnderBridge) {
					coord.Z += BRIDGE_LEPTON_HEIGHT;
				}
				new AnimClass(Rule->IonBlast, coord + Coord(0, 0, 5), 0, 1, (ShapeFlags_Type)0x600, 0, false);
				if (!Session.MultiplayerObserver) {
					VoxClass::Play("EVA_GeneticMutatorActivated");
				}
				VocClass::PlayIndexAtPos(Rule->GeneticMutatorActivateSound, coord, 0);
				RadarEventClass::Create(RADAREVENT_SUPERWEAPON_ACTIVATED, cell);
				if (Rule->MutateExplosion) {
					Explosion_Damage(coord, 10000, NULL, Rule->MutateExplosionWarhead, false, House);
				} else {
					for (int index = 0; index < 9; index++) {
						Cell const & offset = DAT_00B0C038[index];
						ObjectClass * object = Map[cell + offset].IsUnderBridge ? Map[cell + offset].BridgeOccupierPtr : Map[cell + offset].OccupierPtr;
						while (object != NULL) {
							ObjectClass * next = object->Next;
							InfantryClass * infantry = As_Infantry(object);
							if (infantry != NULL) {
								int damage = infantry->Techno_Type_Class()->MaxStrength;
								infantry->Take_Damage(damage, 0, Rule->MutateWarhead, NULL, true, false, House);
							}
							object = next;
						}
					}
				}
				if (player) {
					Ready_Voice("EVA_GeneticMutatorReady");
				}
			}
			break;

		case SUPER_MULTI_MISSILE:
			if (Is_Ready()) {
				if (Is_One_Time()) {
					Cell target = cell;
					Coord start = target.As_Coord();
					start.Z = Map.Get_Height_GL(start);
					if (Map[target].IsUnderBridge) {
						start.Z += BRIDGE_LEPTON_HEIGHT;
					}
					WeaponTypeClass * wtype = Weapons[WeaponTypeClass::From_Name("NukePayload")];
					CellClass * cellptr = &Map[start];
					Coord sound = start;
					Coord launch(start.X, start.Y, start.Z + 20000);
					BulletTypeClass const * btype = wtype->Bullet;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					BulletClass * bullet = Create_Bullet(btype, cellptr, NULL, wtype->Attack, wtype->WarheadPtr, wtype->MaxSpeed, wtype->IsBright);
					if (!bullet) break;
#else
					BulletClass * bullet = Create_Bullet(btype, cellptr, NULL, wtype->Attack, wtype->WarheadPtr, wtype->MaxSpeed, false);
#endif
					bullet->Set_Weapon_Type(wtype);
					HouseClass::PsiWarn(House, cellptr, bullet, "PSIWARN");
					if (bullet != NULL) {
						TVelocity3D<double> velocity(Dir256(DIR_N), Dir256(DIR_N), -100.0);
						bullet->Unlimbo(launch, velocity);
						if (!Session.MultiplayerObserver) {
							VoxClass::Play("EVA_NuclearMissileLaunched");
						}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
						const int activation = Class->ActivationSound == -2 ? Rule->DigSound : Class->ActivationSound;
						if (activation >= 0) VocClass::PlayIndexAtPos(activation, sound, 0);
#else
						VocClass::PlayIndexAtPos(Rule->DigSound, sound, 0);
#endif
					}
					if (player) {
						Ready_Voice("EVA_NuclearMissileReady");
					}
					House->Production_Status_Changed();
				} else {
					for (int index = 0; index < BuildingTypes.Count(); index++) {
						BuildingTypeClass const * btype = BuildingTypes[index];
						if (btype->IsNukeSilo && (btype->SuperWeapon == Class->HeapID || btype->SuperWeapon2 == Class->HeapID)) {
							BuildingClass * launchsite = House->Find_Building(StructType(index));
							if (launchsite) {
								Cell target = cell;
								Coord start = target.As_Coord();
								start.Z = Map.Get_Height_GL(start);
								Coord sound = start;
								launchsite->QueueMission(MISSION_MISSILE, false);
								launchsite->Commence();
								House->NukeDest = cell;
								launchsite->LastSuperWeaponIndex = Class->Type;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
								const int activation = Class->ActivationSound == -2 ? Rule->DigSound : Class->ActivationSound;
								if (activation >= 0) VocClass::PlayIndexAtPos(activation, sound, 0);
#else
								VocClass::PlayIndexAtPos(Rule->DigSound, sound, 0);
#endif
								if (!Session.MultiplayerObserver) {
									VoxClass::Play("EVA_NuclearMissileLaunched");
								}
							}
							break;
						}
					}
					if (player) {
						Ready_Voice("EVA_NuclearMissileReady");
					}
					House->Production_Status_Changed();
				}
			}
			break;
	}
}

// FUNCTION: GAMEMD 0x006CDE80
void __stdcall FUN_006CDE80(int, int)
{
}

// FUNCTION: GAMEMD 0x006CDE90
bool SuperClass::ShouldDrawProgress(void) const
{
	if (Class->UseChargeDrain) return(true);
	return(!IsReady);
}

// FUNCTION: GAMEMD 0x006CDEB0
HRESULT STDMETHODCALLTYPE SuperClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_SuperWeaponClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x006CDEF0
HRESULT STDMETHODCALLTYPE SuperClass::Load(IStream * stream)
{
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) SuperClass(NoInitClass());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ObjectLinks::RestoreAnimationWatch(this, Animation != nullptr);
		Firing = false;
		if (EMPPulsePending<0 || EMPPulseHolds<0 || EMPPulsePending>65536 || EMPPulseHolds>65536)
			return STG_E_INVALIDHEADER;
#else
		if (Animation != NULL) AnimPtrTracker.Add(this);
#endif
		Swizzle_Pointer(&Class);
		Swizzle_Pointer(&House);
		Swizzle_Pointer(&YR_RAW_LINK(Animation));
		BlinkTimer = 0;
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x006CDFD0
HRESULT STDMETHODCALLTYPE SuperClass::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x006CDFF0
void SuperClass::Detach(AbstractClass const * target, bool all)
{
	if (target == House) House = NULL;
	if (target == Class) Class = NULL;
	if (target == Animation) {
		Animation = NULL;
		AnimationGotInvalid = true;
	}
}

// FUNCTION: GAMEMD 0x006CE020
void SuperClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);
	crc(IsPresent);
	crc(IsOneTime);
	crc(IsReady);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	crc(ShotsFired); crc(VirtualFrame); crc(VirtualLeft); crc(NextAuto); crc(NextDrain);
	crc(DeliveryFrame); crc(DeliveryX); crc(DeliveryY); crc(WasGranted);
	crc(EMPPulsePending);crc(EMPPulseHolds);crc(EMPPulseResume);
#endif
	crc(OldStage);
	crc(ChargeDrainState);
	crc(NeedsBuilding);
	crc(AnimationGotInvalid);
	if (Animation != NULL) {
		crc(Animation->RemainingIterations);
		crc(Animation->Fetch_ID());
	}
}

// FUNCTION: GAMEMD 0x006CE0B0
void SuperClass::Reset(void)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	PulseChargeGuard pulseCharge(*this);
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Common::SuperWeapons::Engine::CancelSelection(*this);
	if (Class->UseChargeDrain) {
		AresSW::Stop(*this);
		ChargeDrainState = CHARGING;
	}
#endif
	DetachAnimation();
	IsReady = false;
	OldStage = -1;
	bool active = Control.Is_Active();
	Control = GetRechargeTime();
	if (!active) Control.Stop();
}

// FUNCTION: GAMEMD 0x006CE1A0
bool SuperClass::ShouldFlashTab(void) const
{
	if (Is_Suspended()) goto done;
	if (Class->UseChargeDrain) {
		if (ChargeDrainState == CHARGING) goto done;
	} else {
		if (!IsReady) goto done;
	}
	{
		int duration = Class->FlashSidebarTabFrames;
		if (duration == -1) return(true);
		if (duration != 0 && ReadyFrame + duration > Frame) return(true);
	}
done:
	return(false);
}

// FUNCTION: GAMEMD 0x006CE1F0
// SuperClass::What_Am_I
// FUNCTION: GAMEMD 0x006CE200
// SuperClass::Fetch_RTTI
// FUNCTION: GAMEMD 0x006CE210
// SuperClass::Fetch_Object_Size

// SYNTHETIC: GAMEMD 0x006CE220
// ??_GSuperClass@@UAEPAXI@Z

// TEMPLATE: GAMEMD 0x006CE240
// ??H?$TPoint3D@H@@QBE?BV0@ABV0@@Z
// TEMPLATE: GAMEMD 0x006CE280
// ?Stop@?$CDTimerClass@VFrameTimerClass@@@@QAEXXZ
// TEMPLATE: GAMEMD 0x006CE2C0
// ?Start@?$CDTimerClass@VFrameTimerClass@@@@QAEXXZ
// TEMPLATE: GAMEMD 0x006CE2D0
// ?Delete@?$DynamicVectorClass@PAVAbstractClass@@@@QAE_NABQAVAbstractClass@@@Z
// TEMPLATE: GAMEMD 0x006CE320
// ?Delete_Index@?$DynamicVectorClass@PAVSuperClass@@@@QAE_NH@Z

// TEMPLATE: GAMEMD 0x006CE270
// ?_AddRef@?$_com_ptr_t@V?$_com_IIID@UILocomotion@@$1?_GUID_070f3290_9841_11d1_b709_00a024ddafd1@@3U__s_GUID@@A@@@@AAEXXZ
