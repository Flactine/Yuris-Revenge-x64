// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#define INCLUDE_COM
#include "always.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/campaign_refs.h"
#include "game/ecs/variable_clocks.h"
#endif
#include "globals.h"
#include "geometry.h"
#include "rect.h"
#include "trigger.h"
#include "ccrand.h"
#include "crc.h"
#include "house.h"
#include "houstype.h"
#include "scenario.h"
#include "sun.h"
#include "swizzle.h"
#include "taction.h"
#include "tevent.h"
#include "tracker.h"
#include "trigtype.h"
#include "vector.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "techno.h"
#include "game/engine_combat.h"
#endif

// SYNTHETIC: GAMEMD 0x00725D90 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x00725DC0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00725DE0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00725E00 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00725E20 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00725E40 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00725E60 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x00725EA0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00725ED0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00725F00 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00725F30 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00725F40 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00725F60 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00725F80 SYMBOL
// _$E41

// FUNCTION: GAMEMD 0x00725FA0
TriggerClass::TriggerClass(TriggerTypeClass * trigtype) :
	Class(trigtype),
	YR_RAW_LINK(LinkedTo)(NULL),
	House(NULL),
	IsToDelete(false),
	Timer(0),
	IsTripped(0),
	IsActive(true)
{
	AbstractTypePtrTracker.Add(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ObjectLinks::Register(this);
#else
	TriggerPtrTracker.Add(this);
#endif
	Triggers.Add(this);

	if (Class != NULL)
	{
		Reset_All_Timed_Events();
		if (!Class->Is_Enabled()) {
			IsActive = false;
		} else if (Scen->Difficulty == DIFF_EASY && !Class->IsEnabledOnEasy) {
			IsActive = false;
		} else if (Scen->Difficulty == DIFF_NORMAL && !Class->IsEnabledOnMedium) {
			IsActive = false;
		} else if (Scen->Difficulty == DIFF_HARD && !Class->IsEnabledOnHard) {
			IsActive = false;
		}
	}
}

// FUNCTION: GAMEMD 0x00726140
TriggerClass::~TriggerClass(void)
{
	Detach_This_From_All(this, true);
	Triggers.Delete(this);
	AbstractTypePtrTracker.Delete(this);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	ObjectLinks::Unregister(this);
#else
	TriggerPtrTracker.Delete(this);
#endif
}

// FUNCTION: GAMEMD 0x00726250
bool TriggerClass::Is_Cross_Horizontal(void) const
{
	if (LinkedTo != NULL) {
		return(Class->Is_Cross_Horizontal() || LinkedTo->Is_Cross_Horizontal());
	}
	return(Class->Is_Cross_Horizontal());
}

// FUNCTION: GAMEMD 0x00726290
bool TriggerClass::Is_Cross_Vertical(void) const
{
	if (LinkedTo != NULL) {
		return(Class->Is_Cross_Vertical() || LinkedTo->Is_Cross_Vertical());
	}
	return(Class->Is_Cross_Vertical());
}

// FUNCTION: GAMEMD 0x007262D0
bool TriggerClass::Is_Enters_Zone(void) const
{
	if (LinkedTo != NULL) {
		return(Class->Is_Enters_Zone() || LinkedTo->Class->Is_Enters_Zone());
	}
	return(Class->Is_Enters_Zone());
}

// FUNCTION: GAMEMD 0x00726310
bool TriggerClass::Is_Allow_Win(void) const
{
	if (LinkedTo != NULL) {
		return(Class->Is_Allow_Win() || LinkedTo->Class->Is_Allow_Win());
	}
	return(Class->Is_Allow_Win());
}

// FUNCTION: GAMEMD 0x00726350
bool TriggerClass::Is_Linked_To_Global(int global) const
{
	if (LinkedTo != NULL) {
		return(Class->Is_Linked_To_Global(global) || LinkedTo->Class->Is_Linked_To_Global(global));
	}
	return(Class->Is_Linked_To_Global(global));
}

// FUNCTION: GAMEMD 0x007263A0
void TriggerClass::Reset_Global_Linked_Timed_Events(int global)
{
	TriggerClass * tp = this;
	while (tp != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!tp->Class) { tp = tp->LinkedTo; continue; }
#endif
		if (tp->Class->Is_Linked_To_Global(global)) {
			tp->Reset_All_Timed_Events();
		}
		tp = tp->LinkedTo;
	}
}

// FUNCTION: GAMEMD 0x007263D0
void TriggerClass::Reset_Local_Linked_Timed_Events(int local)
{
	TriggerClass * tp = this;
	while (tp != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (!tp->Class) { tp = tp->LinkedTo; continue; }
#endif
		if (tp->Class->Is_Linked_To_Local(local)) {
			tp->Reset_All_Timed_Events();
		}
		tp = tp->LinkedTo;
	}
}

// FUNCTION: GAMEMD 0x00726400
void TriggerClass::Reset_All_Timed_Events(void)
{
	int index = 0;
	TEventClass * event = Class->FirstEvent;
	while (event != NULL) {
		if (event->Event == TEVENT_TIME) {
			Timer = event->Data.Value * TICKS_PER_SECOND;
			Flag_Event_Untripped(index);
		}
		if (event->Event == TEVENT_RANDOM_TIME) {
			Timer = ((event->Data.Value/2) + Random_Pick(0, int(event->Data.Value))) * TICKS_PER_SECOND;
			Flag_Event_Untripped(index);
		}
		index++;
		event = event->Next;
	}
}

// FUNCTION: GAMEMD 0x007264C0
bool TriggerClass::Should_Spring(TEventType event, ObjectClass * object, bool forced, bool persistent, TechnoClass * source)
{
	if (!IsEnabled || Is_Marked_To_Delete()) {
		return(false);
	}

	bool all_sprung = true;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Class || !Class->House) return false;
	const auto *owner = forced ? nullptr : CampaignRefs::Owner(*Class);
	unsigned remembered = 0;
	bool hasSpyCondition = false;
#endif
	if (!forced) {
		TEventClass * tevent = Class->FirstEvent;
		int index = 0;
		while (tevent != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// A single entrant produces both identity signals. Match a pair
			// against that same entrant only on its first listed signal.
			auto incoming=event;
			const bool identity=(tevent->Event==53 || tevent->Event==54);
			if (identity && (event==53 || event==54)) {
				if (!hasSpyCondition && tevent->Event!=event) return false;
				hasSpyCondition=true;
				incoming=tevent->Event;
			}
			const bool transient=identity || tevent->Event==TEVENT_SPIED;
			if ((!transient && Is_Event_Tripped(index)) || tevent->operator()(incoming, owner, object, Timer, persistent, source)) {
#else
			if (Is_Event_Tripped(index) || tevent->operator()(event, HouseClass::FindByCountryIndex((HousesType)Class->House->HeapID), object, Timer, persistent, source)) {
#endif
				if (tevent->Get_Event_House() != NULL) {
					House = tevent->Get_Event_House();
				}
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
				// Ares distinguishes remembered conditions from repeating tags.
				if (tevent->Event >= 60 && tevent->Event <= 88) {
					if (index < 32 && tevent->Is_To_Flag_As_Tripped()) {
						Flag_Event_Tripped(index);
						remembered |= 1u << index;
					}
				} else
#endif
				if (persistent) {
					if (tevent->Is_Time_Based() && tevent->Is_To_Flag_As_Tripped()) {
						Flag_Event_Tripped(index);
					}
				}
			} else {
				all_sprung = false;
			}
			index++;
			tevent = tevent->Next;
		}
	}

	if (all_sprung && persistent) {
		Reset_All_Timed_Events();
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Start a fresh event chain on a repeating tag.
		if (forced) {
			int index = 0;
			for (auto *e = Class->FirstEvent; e && index < 32; e = e->Next, ++index)
				if (e->Event >= 60 && e->Event <= 88) remembered |= 1u << index;
		}
		IsTripped &= ~remembered;
#endif
	}

	return(all_sprung);
}

// FUNCTION: GAMEMD 0x007265C0
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
bool TriggerClass::Spring(ObjectClass * object, Cell cell, bool attachment)
#else
bool TriggerClass::Spring(ObjectClass * object, Cell cell)
#endif
{
	if (!IsEnabled || Is_Marked_To_Delete()) {
		return(false);
	}

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!Class || !Class->House) return false;
	auto *campaignOwner = CampaignRefs::Owner(*Class);
#endif
	bool done = false;
	TActionClass * taction = Class->FirstAction;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const YR::Common::Combat::Engine::EffectRecipient subject(taction && taction->Next ? object : nullptr);
#endif
	while (taction != NULL) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (taction->operator()(campaignOwner, object, this, cell, attachment)) {
#else
		if (taction->operator()(HouseClass::FindByCountryIndex((HousesType)Class->House->HeapID), object, this, cell)) {
#endif
			done = true;
		}
		taction = taction->Next;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Keep actions without a subject, even if an earlier one deleted it.
		if (taction && object && !(attachment ? subject.LiveRecipient(object) : subject.Matches(object)))
			object=nullptr;
#endif
	}

	return(done);
}

// FUNCTION: GAMEMD 0x00726630
TriggerClass * Find_Or_Make(TriggerTypeClass * trigtype)
{
	if (trigtype == NULL) return(NULL);

	for (int index = 0; index < Triggers.Count(); index++) {
		if (trigtype == Triggers[index]->Class) {
			return(Triggers[index]);
		}
	}

	TriggerClass * trig = new TriggerClass(trigtype);
	return(trig);
}

// FUNCTION: GAMEMD 0x00726690
void TriggerClass::Detach(AbstractClass const * target, bool all)
{
	if (Class == target) {
		Class = NULL;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		YR::ECS::VariableClocks::Invalidate();
#endif
	}
	if (LinkedTo == target) {
		LinkedTo = LinkedTo->LinkedTo;
	}
	if (House == target) {
		House = NULL;
	}
}

// FUNCTION: GAMEMD 0x007266C0
void TriggerClass::Flag_Event_Tripped(int event)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(event) < 32) IsTripped |= (1u << event);
#else
	IsTripped |= (1 << event);
#endif
}

// FUNCTION: GAMEMD 0x007266E0
void TriggerClass::Flag_Event_Untripped(int event)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (unsigned(event) < 32) IsTripped &= ~(1u << event);
#else
	IsTripped &= ~(1 << event);
#endif
}

// FUNCTION: GAMEMD 0x00726700
bool TriggerClass::Is_Event_Tripped(int event)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	return unsigned(event) < 32 && (IsTripped & (1u << event)) != 0;
#else
	return((IsTripped & (1 << event)) != 0);
#endif
}

// FUNCTION: GAMEMD 0x00726720
void TriggerClass::Mark_To_Delete(void)
{
	IsToDelete = true;
	ObjectsToDelete.Add(this);
}

// FUNCTION: GAMEMD 0x00726780
bool TriggerClass::Is_Marked_To_Delete(void) const
{
	return(IsToDelete);
}

// FUNCTION: GAMEMD 0x00726790
void TriggerClass::Compute_CRC(CRCEngine & crc) const
{
	BASECLASS::Compute_CRC(crc);

	crc(Class->Fetch_ID());
	if (LinkedTo != NULL) crc(LinkedTo->Fetch_ID());

	crc(IsToDelete);
	crc(IsActive);

	crc((int)Timer);
	crc(IsTripped);
}

// FUNCTION: GAMEMD 0x00726820
HRESULT STDMETHODCALLTYPE TriggerClass::GetClassID(CLSID * retval)
{
	if (retval == NULL) return(E_POINTER);
	*retval = CLSID_TriggerClass;
	return(S_OK);
}

// FUNCTION: GAMEMD 0x00726860
HRESULT STDMETHODCALLTYPE TriggerClass::Load(IStream * stream)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::ECS::VariableClocks::Invalidate();
#endif
	HRESULT result = BASECLASS::Load(stream);
	if (SUCCEEDED(result)) {
		new (this) TriggerClass(NoInitClass());

		Swizzle_Pointer(&Class);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ObjectLinks::Restoring(this);
#endif
		Swizzle_Pointer(&YR_RAW_LINK(LinkedTo));
		Swizzle_Pointer(&House);

		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x007268D0
HRESULT STDMETHODCALLTYPE TriggerClass::Save(IStream * stream, BOOL cleardirty)
{
	HRESULT result = BASECLASS::Save(stream, cleardirty);
	if (SUCCEEDED(result)) {
		result = S_OK;
	}
	return(result);
}

// FUNCTION: GAMEMD 0x007268F0
void TriggerClass::Enable(void)
{
	IsActive = true;
	Reset_All_Timed_Events();
}

// FUNCTION: GAMEMD 0x00726900
void TriggerClass::Disable(void)
{
	IsActive = false;
}

// FUNCTION: GAMEMD 0x00726910
HouseClass * TriggerClass::Get_House(void) const
{
	return(House);
}

// FUNCTION: GAMEMD 0x00726920
void TriggerClass::Set_House(HouseClass * house)
{
	House = house;
}

// FUNCTION: GAMEMD 0x00726930
// TriggerClass::Fetch_Object_Size

// FUNCTION: GAMEMD 0x00726940
// TriggerClass::Fetch_RTTI

// SYNTHETIC: GAMEMD 0x00726950
// ??_GTriggerClass@@UAEPAXI@Z
