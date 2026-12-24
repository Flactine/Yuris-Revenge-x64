// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

class CCINIClass;
class ScriptTypeClass;
class TechnoTypeClass;
namespace NativeSave { struct PolicyBlock; struct PolicyHeader; }

namespace GameExtensions::ScriptLists {
void Clear();
void Configure(CCINIClass* map, NativeSave::PolicyBlock* snapshot);
void Measure(NativeSave::PolicyHeader& h);
void Capture(NativeSave::PolicyBlock& dest);
bool Matches(const NativeSave::PolicyBlock& saved);
uint64_t Digest() noexcept;
int Count(int list);
ScriptTypeClass* At(int list, int index);
int TargetCount(int list);
const TechnoTypeClass* TargetAt(int list, int slot);
// First matching slot. Repeated declarations don't multiply live candidates.
int TargetSlot(int list, const TechnoTypeClass* type);
}
