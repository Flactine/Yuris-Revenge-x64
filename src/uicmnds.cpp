// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "ftimer.h"
#include "rect.h"
#include "geometry.h"
#include "cast.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/type_select.h"
#if defined(YR_X64_DX11)
#include "game/render_pointer.h"
#endif
#include "game/hotkey_settings.h"
#include "game/extensions/core_delivery.h"
#include "game/extensions/unit_runtime.h"
#include "game/extensions/rule_views.h"
#include "game/spawn.h"
#endif

extern bool AllowVoice;

// SYNTHETIC: GAMEMD 0x00730760 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00730780 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x007307B0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x007307D0 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x007307F0 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00730810 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00730830 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00730850 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00730890 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x007308C0 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x007308F0 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00730920 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00730930 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00730950 SYMBOL
// _$E41


#include "_keyboar.h"
#include "_rules.h"
#include "building.h"
#include "event.h"
#include "goptions.h"
#include "house.h"
#include "infantry.h"
#include "keyboard.h"
#include "msglist.h"
#include "object.h"
#include "queue.h"
#include "rules.h"
#include "session.h"
#include "techno.h"
#include "unit.h"
#include "unittype.h"
#include "vector.h"
#include "voc.h"
#include "_map.h"
#include "_tactica.h"
#include "display.h"
#include "mouse.h"
#include "tactical.h"
#include "scenario.h"
#include "cell.h"
#include <mmsystem.h>
#include <string.h>
#include <math.h>
#ifdef LoadString
#undef LoadString
#endif
#include "stringtable.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_b_native.h"
#include "game/extensions/type_match.h"
#include "game/extensions/yrpp_b2_widget.inc"
#include "game/extensions/client_presentation.h"
#include "game/extensions/yrpp_b2_share.inc"
#include "game/extensions/garrison_runtime.h"
#include "game/extensions/rules_session.h"
extern bool UserInputLocked;
#include "game/extensions/yrpp_b_commands.h"
#include "game/extensions/extension_sidebar.h"
#include "_surface.h"
#include "dsurface.h"
#include "game/extensions/techno_ref.h"
#include <vector>
#include <unordered_map>
#include "globals.h"
#endif

typedef DynamicVectorClass<TechnoClass *> TechnoList;
TechnoList * DAT_00B0FE6C;
extern HouseClass * PlayerPtr;
extern QueueClass<EventClass, 128> OutList;
int DAT_0084555C = -100;
bool Planning_Active(void);
void Planning_Refuse_No_Guard_Area(void);
int DAT_00845550 = -100;
int DAT_00845554 = -1;
void __fastcall Group_Reselect(int group);
void __fastcall FUN_006DA740(Tactical * tactical);

class PlanningNodeClass;
PlanningNodeClass * FUN_0063AC60(void);
void __fastcall FUN_00637D00(PlanningNodeClass * node);
void Planning_Begin(void);
void Planning_End(void);
void __fastcall Planning_Intro(bool a, bool b);
#include "beacon.h"
extern BeaconManagerClass BeaconManager;


// FUNCTION: GAMEMD 0x00730970
void FUN_00730970(void)
{
	if (DAT_00B0FE6C) {
		delete DAT_00B0FE6C;
		DAT_00B0FE6C = NULL;
	}
}

static inline bool Player_Owned(TechnoClass * techno)
{
	if (Session.Type == GAME_NORMAL) {
		return techno->House->IsPlayerControl;
	}
	return techno->House->Is_Player_Control();
}

// FUNCTION: GAMEMD 0x00730990
bool __fastcall Group_Is_All_Selected(int group)
{
	int count = Technos.Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = Technos[i];
		if (techno && !techno->IsInLimbo && Player_Owned(techno) && !techno->IsSelected && techno->Group == group - 1) {
			return false;
		}
	}
	return true;
}

// FUNCTION: GAMEMD 0x00730A10
int __fastcall FUN_00730A10(int group)
{
	int total = 0;
	int count = Technos.Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = Technos[i];
		if (techno && !techno->IsInLimbo && Player_Owned(techno) && techno->Group == group - 1) {
			total++;
		}
	}
	return total;
}

static int Command_Message_Color(void)
{
	int color = 3;
	if (PlayerPtr) {
		color = PlayerPtr->Scheme;
	}
	return color;
}

// FUNCTION: GAMEMD 0x00730A90
void __fastcall FUN_00730A90(wchar_t const * text, int timeout)
{
	if (timeout == -1) {
		timeout = 240;
	}
	Session.Messages.Add_Message(NULL, 0, text, Command_Message_Color(), TextPrintType(TPF_USE_GRAD_PAL | TPF_FULLSHADOW | TPF_6PT_GRAD), timeout, true);
}

// FUNCTION: GAMEMD 0x00730AD0
int Command_Message_Style(void)
{
	return TPF_USE_GRAD_PAL | TPF_FULLSHADOW | TPF_6PT_GRAD;
}

// FUNCTION: GAMEMD 0x00730AE0
int Command_Message_Time(void)
{
	return 240;
}


// FUNCTION: GAMEMD 0x00730AF0
void FUN_00730AF0(void)
{
	ObjectClass * object;
	bool played = false;
	if (CurrentObject.Count() <= 0) return;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const bool planningDeploy=Keyboard && Keyboard->Down(KN_D) && Planning_Active() &&
		GameExtensions::Units::WaypointDuration()>0;
#else
	constexpr bool planningDeploy=false;
#endif
	if (CurrentObject[0] != NULL) {
		BuildingClass * first = (BuildingClass *)CurrentObject[0];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (Is_Target_Building(first) && first->Has_Deploy_Occupants() && first->House->Is_Player_Control()) {
#else
		if (Is_Target_Building(first) && first->GetOccupantCount() > 0 && first->House->Is_Player_Control()) {
#endif
			object = CurrentObject[0];
			if (object && (object->AbstractFlags & 1) && ((TechnoClass *)object)->ClickedEvent(EventClass::DEPLOY)) {
				VocClass::PlayGlobal(Rule->DeploySound, 1.0f, 0x2000);
			}
			return;
		}
	}
	bool deployed = false;
	bool undeployed = false;
	int count = CurrentObject.Count();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::RuleViews::DeployGroup group(count);
	const bool needAll=planningDeploy || group.Active();
#else
	constexpr bool needAll=planningDeploy;
#endif
	for (int i = 0; i < count; i++) {
		object = CurrentObject[i];
		if (object) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Reuse the mixed-selection classification pass. A deployable
			// actor anywhere in the group reserves D for the map click.
			if (group.Active() && object->Is_Techno()) group.Include(object->Techno_Type_Class());
			if (planningDeploy && object->Is_Techno() &&
				GameExtensions::Units::CanPlanDeployment(*static_cast<TechnoClass*>(object))) return;
#endif
			if (object->RTTI == RTTI_INFANTRY && ((InfantryClass *)object)->FUN_005224E0()) {
				if (((InfantryClass *)object)->Is_Deploying()) {
					deployed = true;
				} else {
					undeployed = true;
				}
				if (deployed && undeployed && !needAll) break;
			} else if (object->RTTI == RTTI_UNIT && ((UnitClass *)object)->Class->IsSimpleDeployer) {
				if (((UnitClass *)object)->FUN_00746D90()) {
					deployed = true;
				} else {
					undeployed = true;
				}
				if (deployed && undeployed && !needAll) break;
			}
		}
	}
	for (int j = 0; j < count; j++) {
		object = CurrentObject[j];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Absorbed passengers live in Cargo, not in the garrison slots.
		// A reactor need not be able to move or fire to let its passengers out.
		if (object && object->RTTI == RTTI_BUILDING) {
			auto &site = *static_cast<BuildingClass *>(object);
			if (site.IsAbsorbAllowed() && !site.Class->Tunnel.ID && site.Cargo.Is_Something_Attached()) {
				if (site.House && site.House->Is_Player_Control() && site.Class->ToBuild == RTTI_NONE &&
					!site.Class->GapGenerator && site.WasOnline && !site.EMPLockRemaining && !site.BunkerLinkedItem &&
					site.CurrentMission != MISSION_CONSTRUCTION && site.CurrentMission != MISSION_DECONSTRUCTION &&
					site.ClickedEvent(EventClass::DEPLOY)) played = true;
				continue;
			}
		}
#endif
		if (object && (object->Can_Player_Move() || object->Can_Player_Fire()) && (object->AbstractFlags & 1)) {
			TechnoClass * techno = (TechnoClass *)object;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			const bool deployFire=object->RTTI==RTTI_BUILDING && techno->House->Is_Player_Control() &&
				GameExtensions::RuleViews::CanDeployFire(static_cast<BuildingClass*>(techno)->Class);
			if (techno->Can_Attack_Now() && (deployFire || GameExtensions::Core::CanDeploy(*techno) || techno->Can_Deploy_Now()) && !techno->Berzerk) {
				if (group.Active() && !group.Allows(techno->Techno_Type_Class())) continue;
#else
			if (techno->Can_Attack_Now() && techno->Can_Deploy_Now() && !techno->Berzerk) {
#endif
				InfantryClass * infantry = (object->RTTI == RTTI_INFANTRY) ? (InfantryClass *)object : NULL;
				UnitClass * unit = (object->RTTI == RTTI_UNIT) ? (UnitClass *)object : NULL;
				if (infantry && infantry->FUN_005224E0() && deployed && undeployed && infantry->Is_Deploying()) {
					continue;
				}
				if (unit && unit->Class->IsSimpleDeployer && deployed && undeployed && unit->FUN_00746D90()) {
					continue;
				}
				if (techno->ClickedEvent(EventClass::DEPLOY)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
					if (count == 1) techno->VoiceDeploy();
#endif
					played = true;
				}
			}
		}
	}
	if (played) {
		VocClass::PlayGlobal(Rule->DeploySound, 1.0f, 0x2000);
	}
}

// FUNCTION: GAMEMD 0x00730D60
void FUN_00730D60(void)
{
	if (Planning_Active()) {
		Planning_Refuse_No_Guard_Area();
		return;
	}
	if (CurrentObject.Count() > 0) {
		bool ok = true;
		int count = CurrentObject.Count();
		for (int i = 0; i < count; i++) {
			ObjectClass * object = CurrentObject[i];
			if (object && (object->AbstractFlags & 1)) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				TechnoClass * techno = (TechnoClass *)object;
				if (GameExtensions::Battle::SharedOrders::Local(techno)) {
					if (!techno->Player_Assign_Mission(MISSION_GUARD_AREA,techno->Get_Target_Cell_Ptr(),nullptr,nullptr)) return;
					continue;
				}
				if (!techno->House->Is_Player_Control() || techno->Berzerk || !techno->Can_Player_Move()) continue;
#endif
				if (object->Can_Player_Move() && object->Can_Player_Fire() && object->RTTI != RTTI_BUILDING) {
					ok = ((TechnoClass *)object)->Player_Assign_Mission(MISSION_GUARD_AREA, (AbstractClass *)object->Get_Target_Cell_Ptr(), NULL, NULL);
					if (!ok) {
						return;
					}
				} else if (object->RTTI == RTTI_UNIT) {
					if (As_Unit(object)->SlaveManager || As_Unit(object)->Class->Harvester) {
						ok = ((TechnoClass *)object)->Player_Assign_Mission(MISSION_GUARD_AREA, (AbstractClass *)object->Get_Target_Cell_Ptr(), NULL, NULL);
						if (!ok) {
							return;
						}
					}
				}
			}
		}
		if (ok) {
			VocClass::PlayGlobal(Rule->GuardSound, 1.0f, 0x2000);
		}
	}
}

// FUNCTION: GAMEMD 0x00730EA0
void FUN_00730EA0(void)
{
	if (CurrentObject.Count() > 0) {
		int count = CurrentObject.Count();
		bool ok = true;
		for (int i = 0; i < count; i++) {
			ObjectClass * object = CurrentObject[i];
			#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A garrison can have controllable seats even if the building
			// itself has no weapon. Keep Stop distinct from shared Guard.
			if (object && object->Fetch_RTTI()==RTTI_BUILDING) {
				auto* site=static_cast<BuildingClass*>(object);
				if (GameExtensions::Garrison::Controls(*site,PlayerPtr) && GameExtensions::Garrison::Independent(*site)) {
					if (!site->Berzerk && !site->ClickedEvent(EventClass::IDLE)) return;
					continue;
				}
			}
			if (GameExtensions::Battle::SharedOrders::Local(object)) {
				if (!static_cast<TechnoClass*>(object)->Player_Assign_Mission(MISSION_GUARD,nullptr,nullptr,nullptr)) return;
				continue;
			}
#endif
			if (object && (object->AbstractFlags & 1) && (object->Can_Player_Move() || object->Can_Player_Fire())) {
				TechnoClass * techno = (TechnoClass *)object;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				if (techno->Berzerk) continue;
#endif
				ok = techno->ClickedEvent(6);
				if (!ok) {
					return;
				}
			}
		}
		if (ok) {
			VocClass::PlayGlobal(Rule->StopSound, 1.0f, 0x2000);
		}
	}
}

// FUNCTION: GAMEMD 0x00730F30
void FUN_00730F30(void)
{
	if (!Session.MultiplayerObserver && Rule->MaximumCheerRate + DAT_0084555C < ::Frame) {
		OutList.Add(EventClass(PlayerPtr->HeapID, (unsigned char)EventClass::ALL_CHEER));
		DAT_0084555C = ::Frame;
	}
}

// FUNCTION: GAMEMD 0x00730FE0
void FUN_00730FE0(void)
{
	if (CurrentObject.Count() > 0) {
		int count = CurrentObject.Count();
		bool ok = true;
		for (int i = 0; i < count; i++) {
			ObjectClass * object = CurrentObject[i];
			if (object && (object->AbstractFlags & 1) && object->Can_Player_Move()) {
				ok = ((TechnoClass *)object)->ClickedEvent(7);
				if (!ok) {
					return;
				}
			}
		}
		if (ok) {
			VocClass::PlayGlobal(Rule->ScatterSound, 1.0f, 0x2000);
		}
	}
}

// FUNCTION: GAMEMD 0x00731060
void __fastcall Group_Assign(int group)
{
	int count = Technos.Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = Technos[i];
		if (techno && Player_Owned(techno)) {
			if (techno->Group == group - 1) {
				techno->Group = -1;
			}
			if (techno->IsSelected) {
				techno->Group = group - 1;
			}
		}
	}
}

// FUNCTION: GAMEMD 0x007310D0
void __fastcall Group_Clear(int group)
{
	int count = Technos.Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = Technos[i];
		if (techno && Player_Owned(techno) && techno->Group == group - 1) {
			techno->Group = -1;
		}
	}
}

// FUNCTION: GAMEMD 0x00731130
bool __fastcall FUN_00731130(int group)
{
	for (int i = Technos.Count() - 1; i >= 0; i--) {
		TechnoClass * techno = Technos[i];
		if (techno && !techno->IsInLimbo && Player_Owned(techno)) {
			if (techno->Group == group - 1 && !techno->IsSelected) {
				return false;
			}
			if (techno->Group != group - 1 && techno->IsSelected) {
				return false;
			}
		}
	}
	return true;
}

static inline void Cancel_Modes(void)
{
	Map.Power_Mode_Control(0);
	Map.Waypoint_Mode_Control(0, false);
	Map.Repair_Mode_Control(0);
	Map.Sell_Mode_Control(0);
	Map.Place_Beacon_Mode_Control(0);
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
namespace {
// Only a real KEY or KEY_RESULT may inspect a selection. No engine
// pointers leave the host. A separate cursor in each extension can keep
// references across key-downs; authority is checked again on every read.
struct KeyRead {
	bool message=true;
	bool choosing=true;
	bool open=false;
	std::unordered_map<const TechnoTypeClass*,int> ordinals;
};
thread_local KeyRead* keyRead=nullptr;
bool ReadingKey() noexcept {
	return keyRead && keyRead->open && GameExtensions::Battle::InCallback();
}
int32_t __cdecl SelectedAt(uint32_t i,YR_BSelectionV1* out) noexcept {
	if (!ReadingKey() || !out || i>=unsigned(CurrentObject.Count())) return 0;
	auto* obj=CurrentObject[i];
	if (!obj || !obj->Is_Techno()) return 0;
	auto* t=static_cast<TechnoClass*>(obj);
	if (!t->House || !t->TClass || !Player_Owned(t)) return 0;
	auto ref=GameExtensions::TechnoRefs::Make(*t);
	if (!ref.registration) return 0;
	*out={ref,t->TClass->Fetch_Heap_ID()};
	return 1;
}
// Explicit KEY requests only. DisplayClass::Next_Object restarts at the
// first layer on each call. Continue from the last slot instead, so one
// complete cycle visits each displayed candidate at most once. No list
// survives the callback or needs capture, theater or load invalidation.
int32_t __cdecl NextOwned(uint64_t* cursor,YR_BSelectionV1* out) noexcept {
	if (!ReadingKey() || !keyRead->choosing || !cursor || !out) return 0;
	constexpr LayerType layers[]={LAYER_GROUND,LAYER_AIR,LAYER_TOP};
	for (uint64_t layer=*cursor>>32;layer<3;++layer) {
		const auto& objects=DisplayClass::Layer[layers[layer]];
		for (uint32_t i=uint32_t(*cursor);i<unsigned(objects.Count());++i) {
			*cursor=(layer<<32)|(i+1u);
			auto* obj=objects[i];
			if (!obj || !obj->Is_Techno()) continue;
			auto* t=static_cast<TechnoClass*>(obj);
			if (!t->House || !t->TClass || !t->IsActive || !Player_Owned(t) ||
				!t->Is_Players_Army() || !t->CanBeSelectedNow() || t->IsBeingWarpedOut()) continue;
			const auto ref=GameExtensions::TechnoRefs::Make(*t);
			if (!ref.registration) continue;
			*out={ref,t->TClass->Fetch_Heap_ID()};
			return 1;
		}
		*cursor=(layer+1)<<32;
	}
	return 0;
}
const TechnoClass* KeyCandidate(const YR_TechnoRefV1* ref) noexcept {
	if (!ReadingKey() || !keyRead->choosing || !ref) return nullptr;
	const TechnoClass* t=nullptr;
	if (GameExtensions::TechnoRefs::ResolveRef(ref,YR_TECHNO_ANY_TYPE,t)!=YR_TECHNO_OK ||
		!t->House || !t->TClass || !t->IsActive || t->Strength<=0 || t->IsInLimbo ||
		!Player_Owned(const_cast<TechnoClass*>(t)) || !t->Is_Players_Army() ||
		!t->CanBeSelectedNow() || t->IsBeingWarpedOut()) return nullptr;
	return t;
}
int32_t __cdecl Harvesting(const YR_TechnoRefV1* ref) noexcept {
	const auto* t=KeyCandidate(ref);
	return t ? int(GameExtensions::HarvestingNow(*t)) : -1;
}
int32_t __cdecl SelectionTraits(const YR_TechnoRefV1* ref) noexcept {
	const auto* t=KeyCandidate(ref);
	if (!t) return -1;
	const bool miner=t->TClass->Enslaves || (t->Fetch_RTTI()==RTTI_UNIT &&
		static_cast<const UnitTypeClass*>(t->TClass)->Harvester);
	int flags=(miner ? YR_B_DEFAULT_HARVESTER : 0) | (t->IsMindControlled() ? YR_B_CONTROLLED : 0) |
		(t->MindControlledByAUnit ? YR_B_PERMANENT : 0);
	if (CompositeSurface && TacticalMap) {
		const auto rect=CompositeSurface->Get_Rect();
		const auto pixel=TacticalMap->Coord_To_Pixel_Absolute(t->Get_Coord());
		const int64_t x=int64_t(pixel.X)-TacticalMap->TacPixelX;
		const int64_t y=int64_t(pixel.Y)-TacticalMap->TacPixelY;
		if (x>=0 && x<=rect.Width && y>=0 && y<=rect.Height) flags|=YR_B_ON_SCREEN;
	}
	return flags;
}
int32_t __cdecl DescribeKey(const YR_TechnoRefV1* ref,int ordinal,YR_BSelectionInfoV1* out) noexcept {
	if (!ReadingKey() || !ref || unsigned(ordinal)>1 || !out || out->struct_size<sizeof(*out)) return 0;
	const TechnoClass* t=nullptr;
	if (GameExtensions::TechnoRefs::ResolveRef(ref,YR_TECHNO_ANY_TYPE,t)!=YR_TECHNO_OK ||
		!t->TClass || !t->House || t->Strength<=0 || t->IsInLimbo ||
		!Player_Owned(const_cast<TechnoClass*>(t))) return 0;
	const auto* type=t->TClass;
	int order=-1;
	if (ordinal) try {
		// Only on an explicit tie-break request. The native unified array
		// has no inverse index. Build it once per key, never once per unit.
		auto& index=keyRead->ordinals;
		if (index.empty()) {
			index.reserve(TechnoTypes.Count());
			for (int i=0;i<TechnoTypes.Count();++i) index.emplace(TechnoTypes[i],i);
		}
		auto it=index.find(type);
		if (it==index.end() || unsigned(it->second)>=unsigned(TechnoTypes.Count()) ||
			TechnoTypes[it->second]!=type) return 0;
		order=it->second;
	} catch (...) { return 0; }
	*out={sizeof(*out),int(t->Fetch_RTTI()),type->Fetch_Heap_ID(),type->Cost,type->Cost_Of(t->House),
		order,int(t->IsSelected),int(t->CanBeSelectedNow() && !t->IsBeingWarpedOut()),
		type->Name(),type->Selection_Group(),reinterpret_cast<const uint16_t*>(t->Full_Name())};
	return 1;
}
const uint16_t* __cdecl LocalizedKey(const char* key) noexcept {
	if (!ReadingKey() || !StringTable::IsLoaded || !key || !*key || strnlen(key,64)>=64 ||
		!strncmp(key,"NOSTR:",6)) return nullptr;
	try {
		const auto* text=StringTable::LoadString(key,nullptr,__FILE__,__LINE__);
		return text && *text && wcsncmp(text,L"MISSING:",8)
			? reinterpret_cast<const uint16_t*>(text) : nullptr;
	} catch (...) { return nullptr; }
}
int32_t __cdecl LocalSummary(const uint16_t* line,uint32_t length,int ticks) noexcept {
	if (!ReadingKey() || !keyRead->message || !line ||
		!length || length>=128 || ticks<1 || ticks>3600) return 0;
	wchar_t copy[128]{};
	static_assert(sizeof(wchar_t)==sizeof(*line));
	std::memcpy(copy,line,length*sizeof(*line));
	keyRead->message=false;
	FUN_00730A90(copy,ticks);
	return 1;
}
}
bool GameExtensions::Battle::SidebarWheel(bool up,int x,int y) noexcept
{
	if (!PlayerPtr || !Enabled(YR_B_SIDEBAR_WHEEL)) return true;
	auto e=Native(YR_B_SIDEBAR_WHEEL,1,PlayerPtr);
	e.kind=int(up);
	e.position={x,y,0};
	return Reduce(e,0,1)!=0;
}
void GameExtensions::Battle::Widget::Release(int x,int y,int button) noexcept
{
	if (button!=1 || !Enabled(YR_B_WIDGET_PICK) ||
		!Allowed(OfflineSession(),Planning_Active(),Session.MultiplayerObserver,
			!UserInputLocked && TacticalMap && PlayerPtr && !PlayerPtr->IsDefeated)) return;
	const auto ref=Pick(PlayerPtr,x,y,button);
	if (!ref.registration) return;
	auto resolve=[&]() -> TechnoClass* {
		const TechnoClass* p=nullptr;
		if (TechnoRefs::ResolveRef(&ref,YR_TECHNO_ANY_TYPE,p)!=YR_TECHNO_OK ||
			!p->TClass || !p->IsActive || p->IsInLimbo || p->Strength<=0 ||
			p->House!=PlayerPtr || p->IsBeingWarpedOut()) return nullptr;
		auto* target=const_cast<TechnoClass*>(p);
		return Player_Owned(target) ? target : nullptr;
	};
	auto* target=resolve();
	if (!target) return;
	const bool sole=target->IsSelected && CurrentObject.Count()==1;
	const bool selectable=target->CanBeSelectedNow();
	const int mode=GameExtensions::Client::Visual(YR_UI_WIDGET,0,2,sole,selectable);
	if (mode!=1 && selectable && !sole) {
		Cancel_Modes();
		FUN_006DA740(TacticalMap);
		target=resolve();
		if (!target) return;
		if (target->CanBeSelectedNow() && target->Select()) {
			TechnoClass::Reset_Action_Line_Timer();
			Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
			return;
		}
		target=resolve();
	}
	if (mode!=2 && target && TacticalMap) TacticalMap->Set_Tactical_Position(target->PositionCoord);
}

bool GameExtensions::Battle::LocalKey(uint32_t key,uint32_t modifiers) noexcept
{
	if (TacticalMap && PlayerPtr && key && Enabled(YR_B_VIEW) &&
		(Session.MultiplayerObserver || PlayerPtr->IsDefeated)) {
		auto e=Native(YR_B_VIEW,0,PlayerPtr);
		e.data.input={key,modifiers,0,nullptr};
		return Reduce(e,0,1)!=0;
	}
	if (KeyHeld(key)) return true;
	if (keyRead || !Enabled(YR_B_KEY) || !TacticalMap || !PlayerPtr || PlayerPtr->IsDefeated ||
		Session.MultiplayerObserver || !key || unsigned(CurrentObject.Count())>4096) return false;
	try {
		// Only unbound key-downs with listeners. Snapshot exactly the selected
		// entries, never the techno list. The returned subset can include
		// surviving objects from an earlier key-down (cycling across types).
		std::vector<YR_BSelectionV1> snapshot;
		snapshot.reserve(CurrentObject.Count());
		for (int i=0;i<CurrentObject.Count();++i) {
			auto* p=CurrentObject[i];
			if (!p || !p->Is_Techno()) return false;
			auto* actor=static_cast<TechnoClass*>(p);
			if (!actor->House || !actor->TClass || !Player_Owned(actor)) return false;
			auto ref=TechnoRefs::Make(*actor);
			if (!ref.registration) return false;
			snapshot.push_back({ref,actor->TClass->Fetch_Heap_ID()});
		}
		auto event=Native(YR_B_KEY,0,PlayerPtr);
		event.type_index=int32_t(sizeof(YR_BInputV1));
		event.data.input={key,modifiers,uint32_t(snapshot.size()),snapshot.data(),LocalSummary,DescribeKey,SelectedAt,NextOwned,Harvesting,SelectionTraits,LocalizedKey};
		KeyRead ctx;
		struct Reset { ~Reset() { keyRead=nullptr; } } reset;
		keyRead=&ctx;
		ctx.open=true;
		auto result=Decide(event);
		ctx.open=false;
		if (!result.value) return false;
		const auto finish=[&](bool accepted) {
			if (Enabled(YR_B_KEY_RESULT)) {
				ctx.choosing=false;
				auto post=Native(YR_B_KEY_RESULT,accepted,PlayerPtr);
				post.kind=result.value;
				post.data.input={key,modifiers,uint32_t(CurrentObject.Count()),nullptr,LocalSummary,DescribeKey,SelectedAt};
				ctx.open=true;
				Reduce(post,0,1);
				ctx.open=false;
			}
			return accepted;
		};
		if (result.value==YR_B_SELECTION_MISS) {
			Cancel_Modes();
			if (Rule && Rule->SystemError!=-1) VocClass::PlayGlobal(Rule->SystemError,1.0f,0x2000);
			return finish(true);
		}
		if (result.value==YR_B_CLEAR_SELECTION) {
			FUN_006DA740(TacticalMap);
			TechnoClass::Reset_Action_Line_Timer();
			return finish(true);
		}
		if (!result.count) return finish(true);
		// Validate the entire bounded response before touching selection.
		// Native Select can fire triggers, so re-resolve each ref at use.
		std::vector<YR_TechnoRefV1> chosen(result.selection,result.selection+result.count);
		const bool focus=result.value==YR_B_FOCUS_SELECTION;
		const bool group=result.value==YR_B_SELECT_GROUP;
		auto eligible=[&](const YR_TechnoRefV1& ref) -> TechnoClass* {
			const TechnoClass* p=nullptr;
			if (TechnoRefs::ResolveRef(&ref,YR_TECHNO_ANY_TYPE,p)!=YR_TECHNO_OK ||
				!p->House || !p->TClass || !p->IsActive || p->Strength<=0 || p->IsInLimbo ||
				((focus || group) && !p->Is_Players_Army()) ||
				!p->CanBeSelectedNow() || p->IsBeingWarpedOut()) return nullptr;
			auto* t=const_cast<TechnoClass*>(p);
			return Player_Owned(t) ? t : nullptr;
		};
		for (const auto& ref:chosen) if (!eligible(ref)) return finish(false);
		if (focus || group) Cancel_Modes();
		const bool same=chosen.size()==1 && snapshot.size()==1 &&
			chosen[0].registration==snapshot[0].object.registration;
		if (result.value==YR_B_REPLACE && same) return finish(true);
		if (result.value==YR_B_REPLACE || group || (focus && !same)) FUN_006DA740(TacticalMap);
		const bool voice=AllowVoice;
		bool selected=false;
		for (const auto& ref:chosen) {
			auto* p=eligible(ref);
			if (!p) continue;
			if (result.value==YR_B_REMOVE_SELECTION) {
				if (p->IsSelected) p->Unselect();
			} else if (!p->IsSelected) {
				const bool ok=p->Select();
				if (group && ok) {
					selected=true;
					AllowVoice=false;
				}
			}
		}
		if (group) AllowVoice=voice;
		TechnoClass::Reset_Action_Line_Timer();
		if (group) {
			Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
			return finish(selected && CurrentObject.Count()>0);
		}
		if (focus) {
			auto* target=eligible(chosen.front());
			if (!target || !target->IsSelected || CurrentObject.Count()!=1 || CurrentObject[0]!=target)
				return finish(false);
			Map.Center_Map();
			Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
		}
		return finish(true);
	} catch (...) { return false; }
}
#endif

// FUNCTION: GAMEMD 0x007311C0
void __fastcall FUN_007311C0(int group)
{
	Cancel_Modes();
	if (timeGetTime() - DAT_00845550 < 800 && group == DAT_00845554 && FUN_00731130(group)) {
		Group_Reselect(group);
		return;
	}
	DAT_00845550 = timeGetTime();
	DAT_00845554 = group;
	FUN_006DA740(TacticalMap);
	AllowVoice = true;
	for (int i = 0; i < Technos.Count(); i++) {
		TechnoClass * techno = Technos[i];
		if (techno && !techno->IsInLimbo && techno->Group == group - 1 && Player_Owned(techno) && !techno->IsSelected) {
			techno->Select();
			techno->RadarFlashTimer = Rule->RadarCombatFlashTime;
			AllowVoice = false;
		}
	}
	AllowVoice = true;
	TechnoClass::Reset_Action_Line_Timer();
}

// FUNCTION: GAMEMD 0x007313A0
void __fastcall Group_Reselect(int group)
{
	Cancel_Modes();
	if (CurrentObject.Count()) {
		if (!CurrentObject[0]->Is_Foot() || ((FootClass *)CurrentObject[0])->Group != group - 1) {
			FUN_006DA740(TacticalMap);
		}
	}
	for (int i = 0; i < Technos.Count(); i++) {
		TechnoClass * techno = Technos[i];
		if (techno && !techno->IsInLimbo && techno->Group == group - 1 && Player_Owned(techno) && !techno->IsSelected) {
			techno->Select();
			AllowVoice = false;
		}
	}
	Map.Center_Map();
	Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
	AllowVoice = true;
}

// FUNCTION: GAMEMD 0x007314C0
void __fastcall Group_Select_Members(int group)
{
	Cancel_Modes();
	AllowVoice = true;
	for (int i = 0; i < Technos.Count(); i++) {
		TechnoClass * techno = Technos[i];
		if (techno && !techno->IsInLimbo && techno->Group == group - 1 && Player_Owned(techno) && !techno->IsSelected) {
			techno->Select();
			AllowVoice = false;
		}
	}
	AllowVoice = true;
}

// FUNCTION: GAMEMD 0x007315A0
void FUN_007315A0(void)
{
	Coord yard = COORD_NONE;
	Coord other = COORD_NONE;
	int i = PlayerPtr->Buildings.Count() - 1;
	if (i >= 0) {
		for (; i >= 0; i--) {
			BuildingClass * building = PlayerPtr->Buildings[i];
			if (building && !building->IsInLimbo) {
				if (building->Class->IsConstructionYard) {
					yard = building->Center_Coord();
					if (building->IsLeader) {
						break;
					}
				} else if (other == COORD_NONE) {
					other = building->Center_Coord();
				}
			}
		}
		if (!(other == COORD_NONE && yard == COORD_NONE)) {
			goto place;
		}
	}
	if (PlayerPtr->CurUnits) {
		for (int j = Units.Count() - 1; j >= 0; j--) {
			UnitClass * unit = Units[j];
			if (unit && !unit->IsInLimbo && unit->House->Is_Player_Control()) {
				if (Rule->BaseUnit.Is_In_List(unit->Class)) {
					yard = unit->Center_Coord();
					break;
				}
			}
		}
	}
place:
	Coord base = PlayerPtr->FUN_0050DF30();
	if (!(base == COORD_NONE) && !(base == CELL_CENTER_COORD)) {
		other = base;
	}
	if (!(yard == COORD_NONE)) {
		TacticalMap->Set_Tactical_Position(yard);
	} else if (!(other == COORD_NONE)) {
		TacticalMap->Set_Tactical_Position(other);
	}
	if (Map.PendingObject) {
		Map.Set_Cursor_Pos(CELL_NONE);
	}
	Map.Set_To_Follow(NULL);
	Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
}

// FUNCTION: GAMEMD 0x00731840
void __fastcall FUN_00731840(int house)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	// The alliance hotkey shares this entry point with diplomacy checkboxes.
	if (YR::Spawn::Cooperative()) return;
#endif
	if (Session.Type != GAME_NORMAL && !Scen->Special.IsAllianceFixed && Rule->AlliesAllowed && Rule->AllyChangeAllowed) {
		OutList.Add(EventClass(PlayerPtr->HeapID, (unsigned char)EventClass::ALLY, house));
	}
}

// FUNCTION: GAMEMD 0x007318F0
void FUN_007318F0(void)
{
	if (CurrentObject.Count()) {
		if (!PlayerPtr->IsDefeated && CurrentObject[0]->Owner_HouseClass() != PlayerPtr && CurrentObject[0]->Owner_HouseClass()->IsHuman) {
			FUN_00731840(CurrentObject[0]->Owner());
		}
	}
}

// FUNCTION: GAMEMD 0x00731A10
void Delete_Command(void)
{
	PlanningNodeClass * node = FUN_0063AC60();
	if (node) {
		FUN_00637D00(node);
	} else {
		BeaconManager.DeleteBeacon(-1, -1);
	}
}

// FUNCTION: GAMEMD 0x00731A30
void Command_Beacon(void)
{
	if (!Session.MultiplayerObserver) {
		Map.Place_Beacon_Mode_Control(-1);
	}
}

// FUNCTION: GAMEMD 0x00731A50
void __fastcall Command_Planning_Mode_On(bool flag)
{
	if (!Session.MultiplayerObserver) {
		Planning_Begin();
		Planning_Intro(flag, true);
	}
}

// FUNCTION: GAMEMD 0x00731A70
void __fastcall Command_Planning_Mode_Off(bool flag)
{
	Planning_End();
	if (!Session.MultiplayerObserver) {
		Planning_Intro(flag, false);
	}
}

bool DAT_00B0FE58;
bool DAT_00B0FE64;
namespace Unsorted { int NavCycleMode; }

// FUNCTION: GAMEMD 0x00731A90
bool FUN_00731A90(void)
{
	return Planning_Active();
}

static inline bool All_Selected_Can_Attack_Move(void)
{
	int count = CurrentObject.Count();
	for (int i = 0; i < count; i++) {
		ObjectClass * object = CurrentObject[i];
		if (object && object->Is_Techno()) {
			if (!((TechnoClass *)object)->CanAttackOnTheMove()) {
				return false;
			}
		}
	}
	return true;
}

// FUNCTION: GAMEMD 0x00731AA0
bool FUN_00731AA0(void)
{
	return All_Selected_Can_Attack_Move();
}

// FUNCTION: GAMEMD 0x00731AF0
void FUN_00731AF0(void)
{
	if (CurrentObject.Count() == 0) {
		FUN_00730A90(StringTable::LoadString("MSG:NothingSelected", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x358), -1);
		DAT_00B0FE58 = true;
		return;
	}
	if (!All_Selected_Can_Attack_Move()) {
		FUN_00730A90(StringTable::LoadString("MSG:AttackMoveUnsupported", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x35e), -1);
		return;
	}
	DAT_00B0FE58 = true;
}

// FUNCTION: GAMEMD 0x00731BE0
void FUN_00731BE0(void)
{
	DAT_00B0FE58 = false;
}

// FUNCTION: GAMEMD 0x00731BF0
bool FUN_00731BF0(void)
{
	if (DAT_00B0FE58) {
		return true;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (YR::Input::Attack_Move_Held()) return All_Selected_Can_Attack_Move();
	return false;
#else
	bool a = Keyboard->Down(Options.KeyForceAttack1) || Keyboard->Down(Options.KeyForceAttack2);
	bool b = Keyboard->Down(Options.KeySelect1) || Keyboard->Down(Options.KeySelect2);
	if (a && b) {
		int count = CurrentObject.Count();
		for (int i = 0; i < count; i++) {
			ObjectClass * object = CurrentObject[i];
			if (object && object->Is_Techno()) {
				if (!((TechnoClass *)object)->CanAttackOnTheMove()) {
					return false;
				}
			}
		}
		return true;
	}
	return false;
#endif
}

// FUNCTION: GAMEMD 0x00731CB0
int FUN_00731CB0(void)
{
	return 0x47;
}

// FUNCTION: GAMEMD 0x00731CC0
int FUN_00731CC0(void)
{
	return 0x16;
}

// FUNCTION: GAMEMD 0x00731CD0
int FUN_00731CD0(void)
{
	return Map.Get_Mouse_Start_Frame((MouseType)0x4d, false);
}

// FUNCTION: GAMEMD 0x00731CE0
int FUN_00731CE0(void)
{
	return Map.Get_Mouse_Start_Frame((MouseType)0x4c, false);
}

// FUNCTION: GAMEMD 0x00731CF0
void FUN_00731CF0(void)
{
	DAT_00B0FE58 = false;
}

// FUNCTION: GAMEMD 0x00731D00
void __fastcall SetNavCycleMode(int mode)
{
	Unsorted::NavCycleMode = mode;
	DAT_00B0FE58 = false;
}

// FUNCTION: GAMEMD 0x00731D10
wchar_t * __fastcall FUN_00731D10(wchar_t * buffer)
{
	if (CurrentObject.Count() == 0) {
		return wcscpy(buffer, StringTable::LoadString("MSG:NothingSelected", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x3f1));
	}
	if (DAT_00B0FE64) {
		return wcscpy(buffer, StringTable::LoadString("MSG:SelAcrossMap", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x3f3));
	}
	return wcscpy(buffer, StringTable::LoadString("MSG:SelAcrossScreen", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x3f5));
}


extern bool DAT_00B0FE64;
unsigned char __fastcall Is_Techno(ObjectClass * object);
bool __fastcall Is_Owned_Active(TechnoClass * techno, int unused);
bool __fastcall Is_Selectable_Combatant(TechnoClass * techno, int unused);
bool __fastcall FUN_006DA770(Tactical * tactical);
extern Tactical * TacticalMap;

// FUNCTION: GAMEMD 0x00731D90
void __fastcall FUN_00731D90(wchar_t * buffer, wchar_t const * name)
{
	wchar_t upper[100];
	if (DAT_00B0FE6C->Count() && name) {
		wcscpy(upper, name);
		_wcsupr(upper);
		int count = CurrentObject.Count();
		if (count == 0) {
			swprintf(buffer, StringTable::LoadString("MSG:NoUnitsSel", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x408), upper);
			return;
		}
		int total = 0;
		for (int i = 0; i < count; i++) {
			ObjectClass * object = CurrentObject[i];
			if (object && object->Is_Techno()) {
				HouseClass * house = ((TechnoClass *)object)->House;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				auto const *type = object->Techno_Type_Class();
				total += (type->FakeOf ? type->FakeOf : type)->Cost_Of(house);
#else
				total += object->Class_Of()->Cost_Of(house);
#endif
			}
		}
		swprintf(buffer, StringTable::LoadString("MSG:UnitsWorth", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x41c), count, upper, total);
		return;
	}
	wcscpy(buffer, StringTable::LoadString("MSG:NavEmpty", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x3fe));
}

// FUNCTION: GAMEMD 0x00731EB0
TechnoList * __fastcall Collect_Technos(bool (__fastcall * test)(TechnoClass *, int), int arg)
{
	TechnoList * result = new TechnoList;
	int count = Technos.Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = Technos[i];
		if (test(techno, arg)) {
			result->Add(techno);
		}
	}
	return result;
}

#if defined(YR_X64_DX11)
template<class Test, class Arg>
static TechnoList* Collect_Presented_Units(Test test, Arg arg)
{
	struct Selection {
		TechnoList* list;
		Test test;
		Arg arg;
	} selection{new TechnoList, test, arg};
	if (!YR::Display::Visit_Presented_Technos(&selection, [](void* state, TechnoClass* item) {
		auto& query = *static_cast<Selection*>(state);
		return !query.test(item, query.arg) || query.list->Add(item);
	})) selection.list->Clear();
	return selection.list;
}
#endif

// FUNCTION: GAMEMD 0x00731F70
TechnoList * __fastcall Collect_Visible(bool (__fastcall * test)(TechnoClass *, int), int arg)
{
#if defined(YR_X64_DX11)
	return Collect_Presented_Units(test, arg);
#else
	TechnoList * result = new TechnoList;
	int count = TacticalMap->Selectable_Count();
	for (int i = 0; i < count; i++) {
		ObjectClass * object = TacticalMap->Selectable_Object(i);
		if (object && object->Is_Techno() && test((TechnoClass *)object, arg)) {
			result->Add((TechnoClass *)object);
		}
	}
	return result;
#endif
}

// FUNCTION: GAMEMD 0x00732050
TechnoList * Collect_Selected(void)
{
	TechnoList * result = new TechnoList;
	int count = CurrentObject.Count();
	for (int i = 0; i < count; i++) {
		ObjectClass * object = CurrentObject[i];
		if (object && object->Is_Techno()) {
			result->Add((TechnoClass *)object);
		}
	}
	return result;
}

// FUNCTION: GAMEMD 0x00732110
void __fastcall For_Each(TechnoList * list, void (__fastcall * fn)(TechnoClass *, int), int arg)
{
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		fn((*list)[i], arg);
	}
}

// FUNCTION: GAMEMD 0x00732140
void __fastcall For_Each_If(TechnoList * list, bool (__fastcall * test)(TechnoClass *, int), void (__fastcall * fn)(TechnoClass *, int), int test_arg, int fn_arg)
{
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = (*list)[i];
		if (test(techno, test_arg)) {
			fn(techno, fn_arg);
		}
	}
}

// FUNCTION: GAMEMD 0x00732190
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
template<typename Predicate, typename Context>
static bool All_Of(TechnoList * list, Predicate test, Context arg)
#else
bool __fastcall All_Of(TechnoList * list, bool (__fastcall * test)(TechnoClass *, int), int arg)
#endif
{
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		if (!test((*list)[i], arg)) {
			return false;
		}
	}
	return true;
}

// FUNCTION: GAMEMD 0x007321D0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
template<typename Context>
static bool Any_Of(TechnoList * list, bool (__fastcall * test)(TechnoClass *, Context), Context arg)
#else
bool __fastcall Any_Of(TechnoList * list, bool (__fastcall * test)(TechnoClass *, int), int arg)
#endif
{
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		if (test((*list)[i], arg)) {
			return true;
		}
	}
	return false;
}

// FUNCTION: GAMEMD 0x00732210
int __fastcall Find_Name(DynamicVectorClass<char const *> * list, char const * name)
{
	for (int i = 0; i < list->Count(); i++) {
		if (strcmp(name, (*list)[i]) == 0) {
			return i;
		}
	}
	return -1;
}

static inline TechnoList * Collect_Owned_Visible(void)
{
#if defined(YR_X64_DX11)
	return Collect_Presented_Units(Is_Owned_Active, 0);
#else
	TechnoList * list = new TechnoList;
	int count = TacticalMap->Selectable_Count();
	for (int i = 0; i < count; ++i) {
		ObjectClass * object = TacticalMap->Selectable_Object(i);
		if (Is_Techno(object)) {
			TechnoClass * item = (TechnoClass *)object;
			if (Is_Owned_Active(item, 0)) {
				list->Add(item);
			}
		}
	}
	return list;
#endif
}

static bool __fastcall Combatant_Selection_Test(TechnoClass * techno, int unused)
{
	bool selectable = techno->Fetch_RTTI() != RTTI_BUILDING && techno->Techno_Type_Class()->IsSelectableCombatant &&
		techno->CanBeSelectedNow();
	bool selected = techno->IsSelected;
	return selectable && !selected;
}

static void __fastcall Select_Combatant(TechnoClass * techno, int arg)
{
	if (Is_Selectable_Combatant(techno, arg)) {
		techno->Select();
	}
}

// FUNCTION: GAMEMD 0x00732280
void __fastcall FUN_00732280(bool clear)
{
	wchar_t text[256];
	if (Session.MultiplayerObserver) {
		return;
	}
	FUN_006DA770(TacticalMap);
	if (Unsorted::NavCycleMode != 1) {
		DAT_00B0FE64 = false;
	}

	TechnoList * list;
	if (DAT_00B0FE64) {
		list = Collect_Technos(Is_Owned_Active, 0);
	} else {
		list = Collect_Owned_Visible();
		if (!Any_Of(list, Combatant_Selection_Test, 0)) {
			DAT_00B0FE64 = true;
		}
		if (DAT_00B0FE64) {
			delete list;
			list = Collect_Technos(Is_Owned_Active, 0);
		}
	}
	if (clear) {
		FUN_006DA740(TacticalMap);
	}
	For_Each(list, Select_Combatant, 0);
	FUN_00731D10(text);
	FUN_00730A90(text, 240);
	delete list;
	Unsorted::NavCycleMode = 1;
	DAT_00B0FE58 = false;
}

// FUNCTION: GAMEMD 0x00732580
bool __fastcall Is_Owned_Active(TechnoClass * techno, int unused)
{
	bool active = techno && techno->IsActive;
	bool owned = false;
	if (active) {
		if (Session.Type == GAME_NORMAL) {
			owned = techno->House->IsPlayerControl;
		} else {
			owned = techno->House->Is_Player_Control();
		}
	}
	return active && owned;
}

// FUNCTION: GAMEMD 0x007325C0
bool __fastcall Is_Selectable_Combatant(TechnoClass * techno, int unused)
{
	return techno->Fetch_RTTI() != RTTI_BUILDING && techno->Techno_Type_Class()->IsSelectableCombatant && techno->CanBeSelectedNow();
}

bool __fastcall Is_Player_Alive_Unit_Of(TechnoClass * techno, char const * name);

typedef bool (__fastcall *NamedUnitTest)(TechnoClass *, char const *);

static inline TechnoList * Collect_Visible_Named_Units(NamedUnitTest test, char const * name)
{
#if defined(YR_X64_DX11)
	return Collect_Presented_Units(test, name);
#else
	TechnoList * list = new TechnoList(0, NULL);
	int count = TacticalMap->Selectable_Count();
	for (int i = 0; i < count; i++) {
		ObjectClass * object = TacticalMap->Selectable_Object(i);
		if (object && object->Is_Techno()) {
			TechnoClass * item = (TechnoClass *)object;
			if (test(item, name)) {
				list->Add(item);
			}
		}
	}
	return list;
#endif
}

static inline TechnoList * Collect_Named_Units(NamedUnitTest test, char const * name)
{
	TechnoList * list = new TechnoList(0, NULL);
	int count = Technos.Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = Technos[i];
		if (test(techno, name)) {
			list->Add(techno);
		}
	}
	return list;
}

// FUNCTION: GAMEMD 0x00732600
void __fastcall Unselect_Units_Of_Type(char const * name)
{
	NamedUnitTest test = Is_Player_Alive_Unit_Of;
	TechnoList * list;
	if (DAT_00B0FE64) {
		list = Collect_Named_Units(test, name);
	} else {
		list = Collect_Visible_Named_Units(test, name);
	}
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		(*list)[i]->Unselect();
	}
	delete list;
}

// FUNCTION: GAMEMD 0x00732770
bool __fastcall Is_Player_Alive_Unit_Of(TechnoClass * techno, char const * name)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return techno && techno->IsActive && Player_Owned(techno) && !_stricmp(techno->Selection_Group(), name);
#else
	return techno && techno->IsActive && Player_Owned(techno) && techno->Is_Type_Named(name);
#endif
}

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
namespace Unsorted { bool TypeSelecting; }
unsigned TypeSelectKeyTime;
#endif
void __fastcall FUN_00732950(void);

typedef DynamicVectorClass<char const *> NameList;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
static NameList * Collect_Type_Names(GameExtensions::Battle::ModeSelection*);
#endif
NameList * FUN_00732D10(void);
bool __fastcall Is_Named_Selectable(TechnoClass * techno, NameList * names);

namespace Game { void __fastcall UICommands_TypeSelect_7327D0(char const * name); }

// FUNCTION: GAMEMD 0x007327D0
void __fastcall Game::UICommands_TypeSelect_7327D0(char const * name)
{
	bool feedback = AllowVoice;
	AllowVoice = false;
	NamedUnitTest test = Is_Player_Alive_Unit_Of;
	TechnoList * list;
	if (DAT_00B0FE64) {
		list = Collect_Named_Units(test, name);
	} else {
		list = Collect_Visible_Named_Units(test, name);
	}
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		(*list)[i]->Select();
	}
	delete list;
	AllowVoice = feedback;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// Reuse the native visible prefix for the availability test. Remember
// the first accepted item so that a successful query is never reissued.
static int First_Type_Match(TechnoList* list,NameList* names,GameExtensions::Battle::ModeSelection& modes)
{
	const int count=list->Count();
	for (int i=0;i<count;++i) {
		auto* t=(*list)[i];
		if (!t->IsSelected && Is_Named_Selectable(t,names) && modes.Accept(t))
			return i;
	}
	return -1;
}
#else
static bool __fastcall Named_Selection_Test(TechnoClass * techno, int context)
{
	bool selectable = Is_Named_Selectable(techno, (NameList *)context);
	bool selected = techno->IsSelected;
	return selectable && !selected;
}
#endif

// FUNCTION: GAMEMD 0x00732950
void __fastcall FUN_00732950(void)
{
	wchar_t text[256];
	if (Session.MultiplayerObserver) {
		return;
	}
	FUN_006DA770(TacticalMap);
	if (Unsorted::NavCycleMode != 2) {
		DAT_00B0FE64 = false;
	}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	GameExtensions::Battle::ModeSelection modes;
	NameList * names=Collect_Type_Names(&modes);
	int accepted=-1;
#else
	NameList * names = FUN_00732D10();
#endif
	TechnoList * list;
	if (DAT_00B0FE64) {
		list = Collect_Technos(Is_Owned_Active, 0);
	} else {
		list = Collect_Owned_Visible();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		accepted=First_Type_Match(list,names,modes);
		if (accepted<0) {
#else
		if (!Any_Of(list, Named_Selection_Test, (int)names)) {
#endif
			DAT_00B0FE64 = true;
		}
		if (DAT_00B0FE64) {
			delete list;
			list = Collect_Technos(Is_Owned_Active, 0);
		}
	}
	int count = list->Count();
	for (int i = 0; i < count; ++i) {
		TechnoClass * techno = (*list)[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (i==accepted || (i>accepted && !techno->IsSelected && Is_Named_Selectable(techno,names) &&
			modes.Accept(techno))) {
#else
		if (Is_Named_Selectable(techno, names)) {
#endif
			techno->Select();
		}
	}
	FUN_00731D10(text);
	FUN_00730A90(text, 240);
	Unsorted::NavCycleMode = 2;
	DAT_00B0FE58 = false;
	delete names;
	delete list;
}

// FUNCTION: GAMEMD 0x00732C30
bool __fastcall Is_Named_Selectable(TechnoClass * techno, DynamicVectorClass<char const *> * names)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	auto *group = techno->Selection_Group();
#endif
	int count = names->Count();
	for (int i = 0; i < count; i++) {
		char const * name = (*names)[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		bool matches_name = !_stricmp(group, name);
#else
		bool matches_name = techno->Is_Type_Named(name);
#endif
		if (matches_name) {
			bool selectable_now = techno->CanBeSelectedNow();
			if (selectable_now) {
				return true;
			}
			if (techno && techno->Fetch_RTTI() == RTTI_BUILDING) {
				TechnoTypeClass const * type = techno->Techno_Type_Class();
				bool can_undeploy = type->UndeploysInto != NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// The old IDMatches hook bypassed only IsVehicle during a
				// type command. Keep native techno checks and final Select.
				if (!can_undeploy && GameExtensions::RuleViews::BuildingTypeSelectable())
					return techno->TechnoClass::CanBeSelectedNow();
#endif
				if (can_undeploy) {
					return true;
				}
			}
		}
	}
	return false;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void YR::Input::ProcessTypeSelect(int input)
{
	const auto vk = static_cast<unsigned char>(input);
	if (!(input & WWKEY_RLS_BIT)) {
		typeSelect.Press(vk, timeGetTime());
	} else if (typeSelect.Release(vk, timeGetTime())) {
		FUN_00732950();
		// Selection indicators need a refresh, not a rebuild of the tactical map.
		Map.Flag_To_Redraw(GS_REDRAW_DIRTY);
	}
}

bool IsTypeSelecting(void)
{
	return YR::Input::typeSelect.key != 0;
}
#else
// FUNCTION: GAMEMD 0x00732CA0
void Type_Select_Key_Down(void)
{
	if (!Unsorted::TypeSelecting) {
		Unsorted::TypeSelecting = true;
		TypeSelectKeyTime = timeGetTime();
	}
}

// FUNCTION: GAMEMD 0x00732CC0
void Type_Select_Key_Up(void)
{
	if (Unsorted::TypeSelecting) {
		Unsorted::TypeSelecting = false;
		if (abs((int)(timeGetTime() - TypeSelectKeyTime)) <= 500) {
			FUN_00732950();
			Map.Flag_To_Redraw(GS_REDRAW_TACTICAL);
		}
	}
}

// FUNCTION: GAMEMD 0x00732D00
bool IsTypeSelecting(void)
{
	return Unsorted::TypeSelecting;
}
#endif

typedef DynamicVectorClass<char const *> NameList;

static inline bool Add_Name(NameList * list, char const * name)
{
	int index = -1;
	for (int i = 0; i < list->Count(); i++) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!_stricmp(name, (*list)[i])) {
			index = i;
#else
		if (strcmp(name, (*list)[i]) == 0) {
			index = i;
#endif
			break;
		}
	}
	if (index == -1) {
		list->Add((char *)name);
		return true;
	}
	return false;
}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
void __fastcall Modern_Type_Select_Visible(TechnoClass * primary, char const * name, char const * deploys_into, char const * undeploys_into)
{
	if (Session.MultiplayerObserver) return;
	FUN_006DA770(TacticalMap);
	NameList * names = new NameList(0, NULL);
	if (name) Add_Name(names, name);
	if (deploys_into) Add_Name(names, deploys_into);
	if (undeploys_into) Add_Name(names, undeploys_into);
	TechnoList * list = Collect_Owned_Visible();
	bool feedback = AllowVoice;
	AllowVoice = false;
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = (*list)[i];
		if (Is_Named_Selectable(techno, names) && GameExtensions::Battle::TypeMatch(primary,techno)) techno->Select();
	}
	AllowVoice = feedback;
	delete list;
	delete names;
}
#endif

// FUNCTION: GAMEMD 0x00732D10
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
NameList * FUN_00732D10(void) { return Collect_Type_Names(nullptr); }
static NameList * Collect_Type_Names(GameExtensions::Battle::ModeSelection* modes)
#else
NameList * FUN_00732D10(void)
#endif
{
	NameList * list = new NameList(0, NULL);
	int count = CurrentObject.Count();
	for (int i = 0; i < count; i++) {
		ObjectClass * object = CurrentObject[i];
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		auto *type = object->Techno_Type_Class();
		if (!type) continue;
		if (modes && type->Gunner && object->Is_Techno()) modes->Add(static_cast<TechnoClass*>(object));
		Add_Name(list, object->Selection_Group());
		// Different members of the same group may have distinct deployment pairs.
		if (Rule->TypeSelectUseDeploy) {
			if (type->DeploysInto) Add_Name(list, type->DeploysInto->Selection_Group());
			if (type->UndeploysInto) Add_Name(list, type->UndeploysInto->Selection_Group());
		}
#else
		if (Add_Name(list, object->Class_Of()->IniName)) {
			if (object->Techno_Type_Class()->DeploysInto) {
				Add_Name(list, object->Techno_Type_Class()->DeploysInto->IniName);
			}
			if (object->Techno_Type_Class()->UndeploysInto) {
				Add_Name(list, object->Techno_Type_Class()->UndeploysInto->IniName);
			}
		}
#endif
	}
	return list;
}

// FUNCTION: GAMEMD 0x00732FF0
void __fastcall For_Each_Of_Type(char const * name, void (__fastcall * fn)(ObjectClass *, int), int arg)
{
	NamedUnitTest test = Is_Player_Alive_Unit_Of;
	TechnoList * list;
	if (DAT_00B0FE64) {
		list = Collect_Named_Units(test, name);
	} else {
		list = Collect_Visible_Named_Units(test, name);
	}
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		fn((*list)[i], arg);
	}
	delete list;
}

// FUNCTION: GAMEMD 0x00733160
void __fastcall Detach_From_Command_List(AbstractClass * object)
{
	if (DAT_00B0FE6C) {
		for (int i = DAT_00B0FE6C->Count() - 1; i >= 0; --i) {
			if ((*DAT_00B0FE6C)[i] == object) {
				DAT_00B0FE6C->Delete_Index(i);
				return;
			}
		}
	}
}

bool __fastcall FUN_007335F0(TechnoClass * techno, int unused);

// FUNCTION: GAMEMD 0x007331B0
void Refresh_Type_Select_List(void)
{
	FUN_00730970();
	TechnoList * list = Collect_Selected();
	DAT_00B0FE6C = list;
	if (list->Count() == 0) {
		if (list) {
			delete list;
		}
		DAT_00B0FE6C = NULL;
		list = Collect_Visible(FUN_007335F0, 0);
		DAT_00B0FE6C = list;
	}
}

int DAT_00845558 = -100;

int DAT_00845560 = -1;
int DAT_00845564 = -1;
int __fastcall FUN_007336A0(int value);
wchar_t const * __fastcall FUN_00733640(int status);
int __fastcall FUN_00733990(int value);
wchar_t const * __fastcall FUN_00733930(int level);

// FUNCTION: GAMEMD 0x00733380
void __fastcall FUN_00733380(bool redraw)
{
	wchar_t text[256];
	if (Session.MultiplayerObserver) return;
	int status;
	if (Unsorted::NavCycleMode != 3) {
		Refresh_Type_Select_List();
		FUN_006DA740(TacticalMap);
		status = 0;
	} else {
		status = FUN_007336A0(DAT_00845560);
		if (redraw) FUN_006DA740(TacticalMap);
	}
	TechnoList * list = DAT_00B0FE6C;
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = (*list)[i];
		if (techno->GetHealthStatus() == status) techno->Select();
	}
	wchar_t const * name = FUN_00733640(status);
	SmartPtr<TechnoList> all(Collect_Selected());
	int selected = all->Count();
	for (int j = 0; j < selected; j++) {
		TechnoClass * techno = (*all)[j];
		if (techno->GetHealthStatus() != status) {
			name = StringTable::LoadString("MSG:Mixed", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x62f);
			break;
		}
	}
	delete all;
	FUN_00731D90(text, name);
	FUN_00730A90(text, 240);
	DAT_00845560 = status;
	int remaining = DAT_00B0FE6C->Count();
	Unsorted::NavCycleMode = 0;
	if (remaining) Unsorted::NavCycleMode = 3;
	DAT_00B0FE58 = false;
}

extern wchar_t DAT_00887734[];

// FUNCTION: GAMEMD 0x007335F0
bool __fastcall FUN_007335F0(TechnoClass * techno, int unused)
{
	return(techno && techno->IsActive && Player_Owned(techno) && techno->Fetch_RTTI() != RTTI_BUILDING);
}

// FUNCTION: GAMEMD 0x00733640
wchar_t const * __fastcall FUN_00733640(int status)
{
	if (status == 0) {
		return StringTable::LoadString("MSG:Critical", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x644);
	}
	if (status == 1) {
		return StringTable::LoadString("MSG:HeavilyDamaged", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x646);
	}
	if (status == 2) {
		return StringTable::LoadString("MSG:Healthy", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x648);
	}
	return DAT_00887734;
}

// FUNCTION: GAMEMD 0x007336A0
int __fastcall FUN_007336A0(int value)
{
	if (value == -1) {
		return 0;
	}
	if (value == 0) {
		return 1;
	}
	return value == 1 ? 2 : 0;
}

// FUNCTION: GAMEMD 0x007336C0
void __fastcall FUN_007336C0(bool redraw)
{
	wchar_t text[256];
	if (Session.MultiplayerObserver) return;
	int status;
	if (Unsorted::NavCycleMode != 4) {
		Refresh_Type_Select_List();
		FUN_006DA740(TacticalMap);
		status = 0;
	} else {
		status = FUN_00733990(DAT_00845564);
		if (redraw) FUN_006DA740(TacticalMap);
	}
	TechnoList * list = DAT_00B0FE6C;
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = (*list)[i];
		if (techno->Veterancy.Remaining_Levels() == status) techno->Select();
	}
	wchar_t const * name = FUN_00733930(status);
	SmartPtr<TechnoList> all(Collect_Selected());
	int selected = all->Count();
	for (int j = 0; j < selected; j++) {
		TechnoClass * techno = (*all)[j];
		if (techno->Veterancy.Remaining_Levels() != status) {
			name = StringTable::LoadString("MSG:Mixed", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x67a);
			break;
		}
	}
	delete all;
	FUN_00731D90(text, name);
	FUN_00730A90(text, 240);
	DAT_00845564 = status;
	int remaining = DAT_00B0FE6C->Count();
	Unsorted::NavCycleMode = 0;
	if (remaining) Unsorted::NavCycleMode = 4;
	DAT_00B0FE58 = false;
}

// FUNCTION: GAMEMD 0x00733930
wchar_t const * __fastcall FUN_00733930(int level)
{
	if (level == 0) {
		return StringTable::LoadString("MSG:Elite", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x68e);
	}
	if (level == 1) {
		return StringTable::LoadString("MSG:Veteran", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x690);
	}
	if (level == 2) {
		return StringTable::LoadString("MSG:LittleExperience", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x692);
	}
	return DAT_00887734;
}

// FUNCTION: GAMEMD 0x00733990
int __fastcall FUN_00733990(int value)
{
	if (value == -1) {
		return 0;
	}
	if (value == 0) {
		return 1;
	}
	return value == 1 ? 2 : 0;
}

int DAT_00B0FE70;
char DAT_00B0FD70[100];
char * __fastcall Pick_Type_By_Cost(TechnoList * items, char const * preferred, int limit, int * best);
int __fastcall FUN_00733C60(TechnoClass * techno, char const * name);

// FUNCTION: GAMEMD 0x007339B0
void __fastcall FUN_007339B0(bool redraw)
{
	wchar_t text[256];
	if (Session.MultiplayerObserver) return;
	int cost;
	char * type;
	if (Unsorted::NavCycleMode != 5) {
		Refresh_Type_Select_List();
		FUN_006DA740(TacticalMap);
		type = Pick_Type_By_Cost(DAT_00B0FE6C, NULL, INT_MAX, &cost);
	} else {
		type = Pick_Type_By_Cost(DAT_00B0FE6C, DAT_00B0FD70, DAT_00B0FE70, &cost);
		if (redraw) FUN_006DA740(TacticalMap);
	}
	TechnoList * list = DAT_00B0FE6C;
	int count = list->Count();
	for (int i = 0; i < count; i++) {
		TechnoClass * techno = (*list)[i];
		if (FUN_00733C60(techno, type)) techno->Select();
	}
	wchar_t const * name = NULL;
	SmartPtr<TechnoList> all(Collect_Selected());
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!All_Of(all, FUN_00733C60, type)) {
#else
	if (!All_Of(all, (bool (__fastcall *)(TechnoClass *, int))FUN_00733C60, (int)type)) {
#endif
		name = StringTable::LoadString("MSG:Mixed", NULL, "D:\\ra2mdpost\\UICmnds.cpp", 0x6c3);
	}
	if (!name && CurrentObject.Count() > 0) {
		name = CurrentObject[0]->Class_Of()->UIName;
	}
	FUN_00731D90(text, name);
	FUN_00730A90(text, 240);
	DAT_00B0FE70 = cost;
	strcpy(DAT_00B0FD70, type);
	if (type) delete [] type;
	int remaining = all->Count();
	Unsorted::NavCycleMode = 0;
	if (remaining) Unsorted::NavCycleMode = 5;
	DAT_00B0FE58 = false;
	delete all;
}

// FUNCTION: GAMEMD 0x00733C60
int __fastcall FUN_00733C60(TechnoClass * techno, char const * name)
{
	char const * id = techno->Class_Of()->IniName;
	if (name && strcmp(id, name) == 0 && techno->CanBeSelectedNow()) {
		return true;
	}
	return false;
}

// FUNCTION: GAMEMD 0x00733CD0
NameList * __fastcall Collect_Type_Names(TechnoList * objects)
{
	NameList * list = new NameList(0, NULL);
	int count = objects->Count();
	for (int i = 0; i < count; i++) {
		char const * name = (*objects)[i]->Class_Of()->Name();
		if (Find_Name(list, name) == -1) {
			list->Add(name);
		}
	}
	return list;
}

typedef DynamicVectorClass<int> IntList;

// FUNCTION: GAMEMD 0x00733E10
char * __fastcall Pick_Type_By_Cost(TechnoList * items, char const * preferred, int limit, int * best)
{
	IntList * totals;
	NameList * names = Collect_Type_Names(items);
	int i;
	int j;
	int count;
	totals = new IntList;
	int namecount = names->Count();
	for (int n = namecount; n > 0; n--) {
		totals->Add(0);
	}
	count = items->Count();
	for (i = 0; i < count; i++) {
		TechnoClass * item = (*items)[i];
		char const * name = item->Class_Of()->Name();
		int found = Find_Name(names, name);
		HouseClass * key = item->House;
		int old = (*totals)[found];
		int cost = item->Class_Of()->Cost_Of(key);
		(*totals)[found] = old + cost;
	}
	*best = 0;
	int pick = -1;
	if (preferred) {
		for (j = 0; j < namecount; j++) {
			if (strcmp(preferred, (*names)[j]) && (*totals)[j] < limit && (*totals)[j] > *best) {
				*best = (*totals)[j];
				pick = j;
			}
		}
	}
	if (!preferred || *best == 0) {
		int max = 0;
		int idx = -1;
		for (j = 0; j < namecount; j++) {
			if ((*totals)[j] > max) {
				max = (*totals)[j];
				idx = j;
			}
		}
		*best = max;
		pick = idx;
	}
	char const * chosen = preferred;
	if (pick != -1) {
		chosen = (*names)[pick];
	}
	char * result = new char[100];
	if (chosen) {
		strcpy(result, chosen);
	}
	delete names;
	delete totals;
	return(result);
}

Cell Recall_Radar_Event_Cell(void);
Cell Recall_Previous_Radar_Event_Cell(void);

// FUNCTION: GAMEMD 0x00734120
void FUN_00734120(void)
{
	Cell cell;
	if (timeGetTime() - DAT_00845558 < 1600) {
		cell = Recall_Previous_Radar_Event_Cell();
	} else {
		cell = Recall_Radar_Event_Cell();
	}
	DAT_00845558 = timeGetTime();
	if (cell != CELL_NONE) {
		Coord coord(cell);
		int lift = Map[coord].Height * CELL_LEPTON_W / 2;
		coord -= Coord(lift, lift, 0);
		TacticalMap->Set_Tactical_Position(coord);
		if (Map.PendingObject) {
			Map.Set_Cursor_Pos(CELL_NONE);
		}
	}
}

// FUNCTION: GAMEMD 0x00734210
void FUN_00734210(void)
{
	DAT_00845550 = timeGetTime() - 0x641;
	DAT_00845554 = -1;
	DAT_00845558 = timeGetTime() - 0x641;
	DAT_0084555C = -100;
}

BuildingClass * DAT_00B0FE5C;
BuildingClass * DAT_00B0FE60;

// FUNCTION: GAMEMD 0x00734250
void __fastcall FUN_00734250(BuildingClass * building)
{
	if (building->Class->BuildCat == 5) {
		DAT_00B0FE60 = building;
	} else {
		DAT_00B0FE5C = building;
	}
}

// FUNCTION: GAMEMD 0x00734270
void TechnoClass::ClearSidebarTabObject(void)
{
	if (this == NULL) {
		DAT_00B0FE5C = NULL;
		DAT_00B0FE60 = NULL;
	} else if (this == (TechnoClass *)DAT_00B0FE5C) {
		DAT_00B0FE5C = NULL;
	} else if (this == (TechnoClass *)DAT_00B0FE60) {
		DAT_00B0FE60 = NULL;
	}
}

// FUNCTION: GAMEMD 0x007342A0
BuildingClass * FUN_007342A0(void)
{
	return DAT_00B0FE5C;
}

// FUNCTION: GAMEMD 0x007342B0
BuildingClass * FUN_007342B0(void)
{
	return DAT_00B0FE60;
}

// FUNCTION: GAMEMD 0x007342C0
unsigned char __fastcall Is_Techno(ObjectClass * object)
{
	if (!object) {
		return 0;
	}
	unsigned char flag = object->AbstractFlags & 1;
	return flag;
}

// TEMPLATE: GAMEMD 0x007342D0
// ??0?$DynamicVectorClass@PAVTechnoClass@@@@QAE@IPBQAVTechnoClass@@@Z

// TEMPLATE: GAMEMD 0x00734330
// ??0?$DynamicVectorClass@PBD@@QAE@IPBQBD@Z
// TEMPLATE: GAMEMD 0x00734390
// ?Add@?$DynamicVectorClass@PBD@@QAE_NABQBD@Z

// TEMPLATE: GAMEMD 0x007343E0
// ??0?$VectorClass@PBD@@QAE@HPBQBD@Z
