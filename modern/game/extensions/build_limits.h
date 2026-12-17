// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
class TechnoTypeClass;
class HouseClass;
class CCINIClass;
namespace NativeSave { struct PolicyBlock; }
namespace GameExtensions::BuildLimits {
bool Available();
void Clear();
void Begin(CCINIClass* map, NativeSave::PolicyBlock* snapshot);
void Register(const TechnoTypeClass& type,int slot);
uint64_t Finalize();
void Capture(NativeSave::PolicyBlock& dest);
bool Blocked(const HouseClass& owner, const TechnoTypeClass& product, bool includeQueue);
}
