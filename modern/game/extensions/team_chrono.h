// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdint.h>

class CCINIClass;
class TeamClass;
class SuperClass;

namespace GameExtensions::TeamChrono {
bool Available();
void Configure(CCINIClass* map, int32_t& sphere, int32_t& warp, bool restoring);
void Clear();
bool Step(TeamClass& team, int argument);

// Scoped to the synchronous second command of script 10104. A different
// house, source or warp must still obey its original SW.PostDependent.
namespace Detail {
inline const SuperClass* source{};
inline const SuperClass* destination{};
}
}
