// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Copyright 2025 Electronic Arts Inc.; 2026 OpenTS contributors
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once

class AbstractClass;
template<class T> class DynamicVectorClass;

void Detach_This_From_All(AbstractClass const * target, bool all = true);
void Process_Deferred_Deletion(void);

#if defined(YR_MODERN_BUILD) && defined(_WIN64)
class CellClass;
namespace ObjectLinks {
void RetireCellEffects(const CellClass& cell);
}
#endif

#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
extern DynamicVectorClass<AbstractClass *> ObjectPtrTracker;
#endif
extern DynamicVectorClass<AbstractClass *> AbstractTypePtrTracker;
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
extern DynamicVectorClass<AbstractClass *> TagPtrTracker;
#endif
#if !defined(YR_MODERN_BUILD) || !defined(_WIN64)
extern DynamicVectorClass<AbstractClass *> TriggerPtrTracker;
#endif
extern DynamicVectorClass<AbstractClass *> AnimPtrTracker;
extern DynamicVectorClass<AbstractClass *> FactoryPtrTracker;
extern DynamicVectorClass<AbstractClass *> EventActionPtrTracker;
extern DynamicVectorClass<AbstractClass *> WaypointPathPtrTracker;
extern DynamicVectorClass<AbstractClass *> TeamPtrTracker;
extern DynamicVectorClass<AbstractClass *> HousePtrTracker;
extern DynamicVectorClass<AbstractClass *> NeuronPtrTracker;

extern DynamicVectorClass<AbstractClass *> ObjectsToDelete;
