// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
class HouseClass;
class ObjectClass;
class TEventClass;

namespace GameExtensions::MapEvents {
constexpr bool Ownership(int id) { return id == 601 || id == 602; }
constexpr bool Entry(int id) { return id == 604 || id == 605; }
bool Available();
bool Evaluate(TEventClass& event, const HouseClass* owner, const ObjectClass* entrant);
}
