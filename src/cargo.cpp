// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include <math.h>
#include "geometry.h"
#include "rect.h"

// SYNTHETIC: GAMEMD 0x00473190 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x004731C0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x004731E0 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00473200 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00473220 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00473240 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00473260 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x004732A0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x004732D0 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00473300 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00473330 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00473340 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00473360 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x00473380 SYMBOL
// _$E41

#include "cargo.h"
#include "foot.h"
#include "techtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/passenger_limbo.h"
#include "game/ares_hijack.h"
#include "game/extensions/reactor_power.h"
#include "game/extensions/observation_runtime.h"
#include "game/extensions/slot_runtime.h"
#include "game/extensions/rules_session.h"
#include "game/extensions/service_lookup.h"
#include "building.h"
#include "builtype.h"
#include "house.h"

FootClass * CargoClass::Detach_Operator(TechnoTypeClass const &host)
{
	if (!CargoHold || !AresHijack::RequiresOperator(host)) return nullptr;
	if (host.AnyOperator) return Detach_Object();
	// Driver loss only. The cached presence bit cannot identify the seat.
	// Splice the first eligible operator without reordering the rest.
	if (!OperatorPresent) return nullptr;
	FootClass *previous = nullptr, *item = CargoHold;
	for (unsigned left = Quantity; item && left; --left) {
		if (item->Techno_Type_Class() && AresHijack::IsOperator(host,*item->Techno_Type_Class())) {
			if (!previous) return Detach_Object();
			previous->Next = item->Next;
			item->Next = nullptr;
			--Quantity;
			RosterChanged(item);
			return item;
		}
		previous = item;
		item = item->Next && item->Next->Is_Foot() ? static_cast<FootClass *>(item->Next) : nullptr;
	}
	return nullptr;
}

// Closed seats do not run their own AI. Use the host logic pass for both
// open and closed seats, without submitting hidden riders to full logic.
void CargoClass::Reload_Passengers(TechnoClass& host)
{
	if (!host.Is_Foot() || !host.IsActive || host.Strength <= 0 || host.DestructionSettled) return;
	bool eligible = false;
	auto* rider = CargoHold;
	for (unsigned left = Quantity; rider && left; --left) {
		if (rider->Can_Reload_In_Transport()) {
			// Cache only type eligibility, never fullness, owner or timer state.
			eligible = true;
			if (rider->IsInLimbo && rider->Transporter == &host && rider->IsActive &&
				rider->Strength > 0 && !rider->DestructionSettled && rider->ReloadTimer == 0) {
				const int before = rider->Ammo;
				// The carrier's movement must not pause a seated unit's reload.
				rider->TechnoClass::Reload();
				if (rider->Ammo != before && rider->Ammo < rider->Techno_Type_Class()->MaxAmmo &&
					rider->ReloadTimer == 0) rider->ReloadTimer = 1; // may unload later this tick
			}
		}
		rider = rider->Next && rider->Next->Is_Foot() ? static_cast<FootClass*>(rider->Next) : nullptr;
	}
	ReloadersPresent = eligible;
}

void CargoClass::RosterChanged(FootClass const* single)
{
	InvalidatePassengerTypes();
	auto* host = ObjectLinks::EmbeddedChanged(this, offsetof(TechnoClass, Cargo));
	if (host && host->Is_Techno()) {
		GameExtensions::Counters::Slots::Roster(*static_cast<TechnoClass*>(host));
		GameExtensions::ObservationPassengers(*static_cast<TechnoClass*>(host));
	}
	if (!host || !GameExtensions::RulesActive() || host->RTTI != RTTI_BUILDING) return;
	auto* site = static_cast<BuildingClass*>(host);
	if (!site->Class || !site->Class->InfantryAbsorb || !site->House || !site->IsAbsorbAllowed()) return;
	const auto* api = GameExtensions::Lookup<YR_ReactorPowerV1>(YR_REACTOR_POWER_SERVICE, 1);
	if (!api || !api->power || !api->active || !api->active(api->state)) return;
	// Also invalidate the final removed custom slot when native extra power
	// is zero. Bulk transfers invalidate once without walking either roster.
	if (single) {
		if (single->RTTI != RTTI_INFANTRY) return;
		const auto* type = single->Techno_Type_Class();
		if (type && api->power(api->state, type->Name()) < 0) return;
	}
	site->House->RecalcPower = true;
}

bool CargoClass::TransferTo(CargoClass & destination)
{
	if (!CargoHold || destination.CargoHold) return false;
	destination.CargoHold = CargoHold;
	destination.Quantity = Quantity;
	CargoHold = nullptr;
	Quantity = 0;
	RosterChanged();
	destination.RosterChanged();
	return true;
}
#endif

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
// _Create_Group builds a reversed chain of freshly created, limboed members.
// Count and initialize that chain once, without re-attaching each passenger.
void CargoClass::Attach_Team(FootClass &transport, FootClass *head)
{
	if (!head) return;
	auto const *type = transport.Techno_Type_Class();
	const bool gunner = type->Gunner && !Quantity;
	FootClass *tail = head;
	for (;;) {
		tail->IsInPlayfield = true;
		tail->Transporter = &transport;
		tail->Keep_Hidden_Update(TechnoClass::HiddenRole::Passenger);
		if (type->OpenTopped) transport.EnteredOpenTopped(tail);
		++Quantity;
		if (!tail->Next) break;
		tail = static_cast<FootClass *>(tail->Next);
	}
	tail->Next = CargoHold;
	CargoHold = head;
	RosterChanged();
	if (gunner) transport.ReceiveGunner(tail);
	transport.Sync_Passengers();
}
#endif

// FUNCTION: GAMEMD 0x004733A0
void CargoClass::Attach(FootClass * object)
{
	if (object == NULL) return;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	YR::Game::PassengerLimbo::Enter(*object);
	// Only the incoming chain needs a tail and a count. The existing roster
	// already has an exact size, even when boarding one passenger at a time.
	unsigned added = 1;
	auto* tail = object;
	while (tail->Next && tail->Next->Is_Foot()) {
		tail = static_cast<FootClass*>(tail->Next);
		++added;
	}
	tail->Next = CargoHold;
	CargoHold = object;
	Quantity += added;
	RosterChanged(added == 1 ? object : nullptr);
#else
	object->Limbo();

	ObjectClass * o = NULL;
	if (object->Next && object->Next->Is_Foot()) {
		o = object->Next;
		while (o != NULL) {
			if (o->Next == NULL) break;
			if (!o->Next->Is_Foot()) {
				o = NULL;
				break;
			}
			o = o->Next;
			if (o == NULL) break;
		}
	}
	if (o != NULL) {
		o->Next = CargoHold;
	} else {
		object->Next = CargoHold;
	}

	CargoHold = object;
	Quantity = 0;
	object = CargoHold;
	while (object != NULL) {
		Quantity++;
		if (object->Next == (void*)NULL) break;
		if (!object->Next->Is_Foot()) break;
		object = (FootClass *)(ObjectClass *)object->Next;
	}
#endif
}

// FUNCTION: GAMEMD 0x00473430
FootClass * CargoClass::Detach_Object(void)
{
	FootClass * unit = Attached_Object();

	if (unit != NULL) {
		CargoHold = (FootClass *)(ObjectClass *)unit->Next;
		unit->Next = 0;
		Quantity--;
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Publish both the new head and size before passenger effects run.
		// A callback may transfer another passenger or release this host.
		RosterChanged(unit);
#endif
	}
	return unit;
}

// FUNCTION: GAMEMD 0x00473450
FootClass * CargoClass::Attached_Object(void) const
{
	if (Is_Something_Attached()) {
		return(CargoHold);
	}
	return(NULL);
}

// FUNCTION: GAMEMD 0x00473460
int CargoClass::GetTotalSize(void) const
{
	int count = Quantity;
	FootClass * object = CargoHold;
	int total = 0;
	if (object != NULL) {
		FootClass * o = Is_Something_Attached() ? CargoHold : NULL;
		if (o != NULL) {
			int i = 0;
			while (i < count && o != NULL) {
				total = (int)((double)total + o->Techno_Type_Class()->Size);
				o = (FootClass *)(ObjectClass *)o->Next;
				i++;
			}
		}
	}
	return total;
}

// FUNCTION: GAMEMD 0x004734B0
void CargoClass::Detach(FootClass * object)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (!object || !CargoHold) return;
	if (CargoHold == object) {
		Detach_Object();
		return;
	}
	// Only the hold may splice a passenger's Next. Find the predecessor
	// once in this singly linked roster, including when removing the tail.
	auto* previous = CargoHold;
	for (unsigned left = Quantity; left > 1 && previous->Next; --left) {
		if (previous->Next == object) {
			previous->Next = object->Next;
			object->Next = nullptr;
			--Quantity;
			RosterChanged(object);
			return;
		}
		previous = static_cast<FootClass*>(previous->Next);
	}
#else
	if (object != NULL && CargoHold != NULL) {
		if (CargoHold == object) {
			CargoHold = (FootClass *)CargoHold->Next;
			Quantity--;
		} else {
			FootClass * o = CargoHold;
			if (o->Next != NULL) {
				while (o->Next != NULL && object != o->Next) {
					o = (FootClass *)o->Next;
					if (o->Next == NULL) return;
				}
				o->Next = o->Next->Next;
				Quantity--;
			}
		}
	}
#endif
}

// FUNCTION: GAMEMD 0x00473500
int CargoClass::IndexOf(ObjectClass const * object) const
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	const ObjectClass* entry = CargoHold;
	for (unsigned index = 0; index < Quantity && entry; ++index) {
		if (entry == object) return static_cast<int>(index + 1);
		entry = entry->Next;
	}
	return 0;
#else
	ObjectClass * o = CargoHold;
	int index = 0;
	while (o != NULL) {
		index++;
		if (o == object) break;
		ObjectClass * next = o->Next;
		if (next != NULL) {
			if (!(next->AbstractFlags & 4)) { o = NULL; break; }
			o = next;
		}
		if (o == NULL) break;
	}
	if (o == NULL) index = 0;
	return index;
#endif
}
