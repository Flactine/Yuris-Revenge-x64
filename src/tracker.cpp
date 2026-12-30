// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).

#include "always.h"
#include "geometry.h"

#include "tracker.h"

#include "object.h"
#include "_logic.h"
#include "_map.h"
#include "_rules.h"
#include "_tactica.h"
#include "abstract.h"
#include "aircraft.h"
#include "building.h"
#include "infantry.h"
#include "partsys.h"
#include "rules.h"
#include "tactical.h"
#include "unit.h"
#include "vector.h"

#include <typeinfo>

// SYNTHETIC: GAMEMD 0x007250C0 SYMBOL
// _$E2
// SYNTHETIC: GAMEMD 0x007250F0 SYMBOL
// _$E5
// SYNTHETIC: GAMEMD 0x00725110 SYMBOL
// _$E8
// SYNTHETIC: GAMEMD 0x00725130 SYMBOL
// _$E11
// SYNTHETIC: GAMEMD 0x00725150 SYMBOL
// _$E14
// SYNTHETIC: GAMEMD 0x00725170 SYMBOL
// _$E17
// SYNTHETIC: GAMEMD 0x00725190 SYMBOL
// _$E20
// SYNTHETIC: GAMEMD 0x007251D0 SYMBOL
// _$E23
// SYNTHETIC: GAMEMD 0x00725200 SYMBOL
// _$E26
// SYNTHETIC: GAMEMD 0x00725230 SYMBOL
// _$E29
// SYNTHETIC: GAMEMD 0x00725260 SYMBOL
// _$E32
// SYNTHETIC: GAMEMD 0x00725270 SYMBOL
// _$E35
// SYNTHETIC: GAMEMD 0x00725290 SYMBOL
// _$E38
// SYNTHETIC: GAMEMD 0x007252B0 SYMBOL
// _$E41
// SYNTHETIC: GAMEMD 0x007252D0 SYMBOL
// _$E128
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
DynamicVectorClass<AbstractClass *> ObjectPtrTracker;
#endif

// SYNTHETIC: GAMEMD 0x00725310 SYMBOL
// _$E126

// SYNTHETIC: GAMEMD 0x00725350 SYMBOL
// _$E133
DynamicVectorClass<AbstractClass *> AbstractTypePtrTracker;

// SYNTHETIC: GAMEMD 0x00725390 SYMBOL
// _$E131

// SYNTHETIC: GAMEMD 0x007253D0 SYMBOL
// _$E138
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
DynamicVectorClass<AbstractClass *> TagPtrTracker;
#endif

// SYNTHETIC: GAMEMD 0x00725410 SYMBOL
// _$E136

// SYNTHETIC: GAMEMD 0x00725450 SYMBOL
// _$E143
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
DynamicVectorClass<AbstractClass *> TriggerPtrTracker;
#endif

// SYNTHETIC: GAMEMD 0x00725490 SYMBOL
// _$E141

// SYNTHETIC: GAMEMD 0x007254D0 SYMBOL
// _$E148
DynamicVectorClass<AbstractClass *> AnimPtrTracker;

// SYNTHETIC: GAMEMD 0x00725510 SYMBOL
// _$E146

// SYNTHETIC: GAMEMD 0x00725550 SYMBOL
// _$E153
DynamicVectorClass<AbstractClass *> FactoryPtrTracker;

// SYNTHETIC: GAMEMD 0x00725590 SYMBOL
// _$E151

// SYNTHETIC: GAMEMD 0x007255D0 SYMBOL
// _$E158
DynamicVectorClass<AbstractClass *> EventActionPtrTracker;

// SYNTHETIC: GAMEMD 0x00725610 SYMBOL
// _$E156

// SYNTHETIC: GAMEMD 0x00725650 SYMBOL
// _$E163
DynamicVectorClass<AbstractClass *> WaypointPathPtrTracker;

// SYNTHETIC: GAMEMD 0x00725690 SYMBOL
// _$E161

// SYNTHETIC: GAMEMD 0x007256D0 SYMBOL
// _$E168
DynamicVectorClass<AbstractClass *> TeamPtrTracker;

// SYNTHETIC: GAMEMD 0x00725710 SYMBOL
// _$E166

// SYNTHETIC: GAMEMD 0x00725750 SYMBOL
// _$E173
DynamicVectorClass<AbstractClass *> HousePtrTracker;

// SYNTHETIC: GAMEMD 0x00725790 SYMBOL
// _$E171

// SYNTHETIC: GAMEMD 0x007257D0 SYMBOL
// _$E178
DynamicVectorClass<AbstractClass *> NeuronPtrTracker;

// SYNTHETIC: GAMEMD 0x00725810 SYMBOL
// _$E176

// SYNTHETIC: GAMEMD 0x00725850 SYMBOL
// _$E183
DynamicVectorClass<AbstractClass *> ObjectsToDelete;

// SYNTHETIC: GAMEMD 0x00725890 SYMBOL
// _$E181

#include "bomblist.h"
#include "disklaser.h"
#include "foot.h"
#include "kamikaze.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/object_links.inc"
#endif

void __fastcall Detach_From_Command_List(AbstractClass * target);

// FUNCTION: GAMEMD 0x007258D0
void Detach_This_From_All(AbstractClass const * target, bool all)
{
	int index = 0;
	RTTIType rtti = target->RTTI;

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
	if (all && rtti==RTTI_LIGHTSOURCE) {
        ObjectLinks::Dispatch(target, true);
        return;
    }
	if (all && rtti==RTTI_CELL) {
		ObjectLinks::WallRemoved(*static_cast<const CellClass*>(target));
		return;
	}
#endif
	if (Map.PendingObjectPtr == target) {
		Map.PendingObjectPtr = NULL;
	}

	if (Map.PendingObject == target) {
		Map.PendingObject = NULL;
		Map.Set_Cursor_Shape(NULL);
	}

	if (rtti == RTTI_PARTICLESYSTEM && target == GasSystem) {
		GasSystem = NULL;
	}

	if (rtti == RTTI_HOUSE) {
		for (index = 0; index < HousePtrTracker.Count(); index++) {
			HousePtrTracker[index]->Detach(target, all);
		}
		Logic.Detach(target, all);
		return;
	}

	if (rtti == RTTI_ANIM) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		// Ordinary endpoints first, then this animation's subscribed slots.
		ObjectLinks::Dispatch(target, all);
        ObjectLinks::DispatchDisks(target);
#else
		for (index = 0; index < AnimPtrTracker.Count(); index++) {
			AnimPtrTracker[index]->Detach(target, all);
		}
#endif
		return;
	}

	if (target->Is_Object()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ObjectLinks::Dispatch(target, all);
		if (all && rtti == RTTI_BULLET) {
			auto* bullet = static_cast<BulletClass*>(const_cast<AbstractClass*>(target));
			if (bullet->Class && bullet->Class->Scalable) BulletClass::ScalableBullets.Delete(bullet);
		}
#else
		for (index = 0; index < ObjectPtrTracker.Count(); index++) {
			ObjectPtrTracker[index]->Detach(target, all);
		}
#endif
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		if (all) BombListInstance.PointerGotInvalid((AbstractClass *)target);
#else
		BombListInstance.PointerGotInvalid((AbstractClass *)target);
#endif
		KamikazeInstance.Remove((AbstractClass *)target);
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
		ObjectLinks::DispatchDisks(target);
#else
		for (index = DiskLasers.Count() - 1; index >= 0; index--) {
			DiskLasers[index]->PointerGotInvalid((AbstractClass *)target);
		}
#endif
		if (rtti == RTTI_INFANTRY || rtti == RTTI_UNIT || rtti == RTTI_AIRCRAFT) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			// Temporary hiding is not destruction: cloaked aircraft stay indexed.
			if (all) AircraftTracker.FUN_00413490((AbstractClass *)target);
#else
			AircraftTracker.FUN_00413490((AbstractClass *)target);
#endif
		}
		Detach_From_Command_List((AbstractClass *)target);
		if (TacticalMap != NULL) {
			TacticalMap->Detach(target, true);
		}
		Logic.Detach(target, all);
		return;
	}

	if (target->As_AbstractTypeClass() != NULL) {
		for (index = 0; index < AbstractTypePtrTracker.Count(); index++) {
			AbstractTypePtrTracker[index]->Detach(target, all);
		}
		Rule->Detach(target, all);
		return;
	}

	switch (rtti)
	{
		case RTTI_TAG:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			ObjectLinks::Dispatch(target, all);
#else
			for (index = 0; index < TagPtrTracker.Count(); index++) {
				TagPtrTracker[index]->Detach(target, all);
			}
#endif
			Map.Detach(target, true);
			Logic.Detach(target, all);
			break;

		case RTTI_TRIGGER:
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
			ObjectLinks::Dispatch(target, all);
#else
			for (index = 0; index < TriggerPtrTracker.Count(); index++) {
				TriggerPtrTracker[index]->Detach(target, all);
			}
#endif
			break;

		case RTTI_FACTORY:
			for (index = 0; index < FactoryPtrTracker.Count(); index++) {
				FactoryPtrTracker[index]->Detach(target, all);
			}
			Map.Detach(target, true);
			break;

		case RTTI_EVENT:
		case RTTI_ACTION:
			for (index = 0; index < EventActionPtrTracker.Count(); index++) {
				EventActionPtrTracker[index]->Detach(target, all);
			}
			break;

		case RTTI_WAYPOINT:
			for (index = 0; index < WaypointPathPtrTracker.Count(); index++) {
				WaypointPathPtrTracker[index]->Detach(target, all);
			}
			break;

		case RTTI_TEAM:
			for (index = 0; index < TeamPtrTracker.Count(); index++) {
				TeamPtrTracker[index]->Detach(target, all);
			}
			break;

		case RTTI_NEURON:
			for (index = 0; index < NeuronPtrTracker.Count(); index++) {
				NeuronPtrTracker[index]->Detach(target, all);
			}
			break;
	}
}

// FUNCTION: GAMEMD 0x00725C70
void Process_Deferred_Deletion(void)
{
	int index = 0;
	while (index < ObjectsToDelete.Count()) {
		AbstractClass *obj = ObjectsToDelete[index];
		if (obj->Is_Inactive()) {
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
            // Disk retirement is idempotent. Consume its sole queue entry
            // directly and leave the destructor no outstanding ticket.
            if (DiskLasers.Count() && obj->RTTI == RTTI_DISKLASER &&
                static_cast<DiskLaserClass*>(obj)->Delay == DiskLaserClass::Queued) {
                ObjectsToDelete.Delete_Index(index);
                static_cast<DiskLaserClass*>(obj)->Delay = -1;
            } else
#endif
			while (true) {
				if (!ObjectsToDelete.Delete(obj)) {
					break;
				}
			}
			if (obj->Release()) {
				if (typeid(BuildingClass) == typeid(*obj)
				 || typeid(UnitClass) == typeid(*obj)
				 || typeid(InfantryClass) == typeid(*obj)
				 || typeid(AircraftClass) == typeid(*obj)) {
					((ObjectClass *)obj)->IsActive = true;
				}
				delete obj;
			}
		} else {
			++index;
		}
	}
}
