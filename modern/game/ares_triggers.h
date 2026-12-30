// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
class HouseClass;
class TechnoClass;
class TechnoTypeClass;
class ObjectClass;
class TriggerClass;
class TEventClass;
class WeaponTypeClass;
class Cell;

namespace AresTriggers {
void AddPower(HouseClass &owner, int amount);
void Super(HouseClass &owner, int superIndex, Cell location, bool active);
void Reverse(TechnoClass &building, TechnoTypeClass const &original);
void Pair(TechnoClass &subject, int specific, HouseClass *actor, TechnoClass *source);
void DamageEvent(ObjectClass &subject, int event, HouseClass *actor, TechnoClass *source);
int Count(HouseClass const &owner, TechnoTypeClass const &type);
void Track(HouseClass &owner, TechnoTypeClass const &type, int delta);
bool Event(TEventClass &entry, int raised, HouseClass const *owner, ObjectClass const *object,
    HouseClass const *parameter, TechnoClass *source);
bool Action(int action, int value, int extra, ObjectClass *subject, TriggerClass *trigger);
bool Abduct(TechnoClass &victim, TechnoClass &abductor, WeaponTypeClass const &weapon, bool temporal);
}
