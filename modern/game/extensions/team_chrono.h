// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

class CCINIClass;
class TeamClass;
class HouseClass;
class Cell;
class SuperClass;

namespace GameExtensions::TeamChrono {
bool Available();
void Configure(CCINIClass* map, int32_t& sphere, int32_t& warp, bool restoring);
void Clear();
bool Step(TeamClass& team, int argument);

// Resolve loaded indices against this house on every order. No borrowed
// object survives the synchronous selection/activation pair.
bool ScriptPair(HouseClass& owner,SuperClass*& source,SuperClass*& warp);
bool IssuePair(SuperClass& source,SuperClass& warp,const Cell& from,const Cell& to);

// Scripts 56, 57 and 10104 supply both cells. Suppress interactive targeting
// only for that source. Expose the override only during the second order.
namespace Detail {
inline const SuperClass* source{};
inline const SuperClass* destination{};
}
}
