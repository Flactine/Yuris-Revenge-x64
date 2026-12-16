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

void CargoClass::RosterChanged()
{
	InvalidateOperator();
	ObjectLinks::EmbeddedChanged(this, offsetof(TechnoClass, Cargo));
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
		if (type->OpenTopped) transport.EnteredOpenTopped(tail);
		++Quantity;
		if (!tail->Next) break;
		tail = static_cast<FootClass *>(tail->Next);
	}
	tail->Next = CargoHold;
	CargoHold = head;
	RosterChanged();
	if (gunner) transport.ReceiveGunner(tail);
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
	RosterChanged();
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
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		RosterChanged();
#endif
		Quantity--;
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
			RosterChanged();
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
