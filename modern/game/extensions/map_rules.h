// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
class CCINIClass;
class ScenarioClass;
namespace NativeSave { struct PolicyBlock; }

namespace GameExtensions::MapRules {
bool Active() noexcept;
bool Event(int id, int value, const char* text);
bool Action(int id, int value, int p3, int p4, int p5, int p6);
bool Script(int id, int argument);
bool Get(bool global, int index, int& value);
int NamedIndex(bool global,const char* key);
bool Set(bool global, int index, int value);
// Host-only view. Slots are fixed from Configure until MapRules::Clear.
const int32_t* TimerVariable(bool global, int index);
bool SetFlag(bool global, int index, bool value, bool& previous);
void ReadFlags(ScenarioClass& scenario, const CCINIClass& ini, bool global);
void Configure(CCINIClass* map);
void Clear();
void StoreGlobals();
void RestoreGlobals();
void ResetCampaign();
uint64_t Digest() noexcept;
uint32_t SyncWord() noexcept;
void Capture(NativeSave::PolicyBlock& dest);
}
