// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class HouseClass;
class ObjectClass;
class TEventClass;

namespace GameExtensions::MapEvents {
inline constexpr int ShieldBroken=600;
inline constexpr int EffectAttached=606;
constexpr bool Ownership(int id) { return id == 601 || id == 602; }
constexpr bool Entry(int id) { return id == 604 || id == 605; }
bool Available();
bool Evaluate(TEventClass& event, const HouseClass* owner, const ObjectClass* entrant);
}
