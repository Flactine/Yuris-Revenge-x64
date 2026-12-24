// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
class TechnoTypeClass;
class HouseClass;
class CCINIClass;
namespace NativeSave { struct PolicyBlock; struct PolicyHeader; }
namespace GameExtensions::BuildLimits {
bool Available();
void Clear();
void Reconcile(HouseClass&);
void Begin(CCINIClass* map, NativeSave::PolicyBlock* snapshot);
void Register(const TechnoTypeClass& type,int slot);
uint64_t Finalize();
void Measure(NativeSave::PolicyHeader& h);
void Capture(NativeSave::PolicyBlock& dest);
bool Blocked(const HouseClass& owner, const TechnoTypeClass& product, bool includeQueue);
}
