// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
class CCINIClass;
class HouseClass;
class CRCEngine;
namespace NativeSave { struct PolicyBlock; struct PolicyHeader; }

namespace GameExtensions::AIConditions {
// Stored with AITriggerTypeClass. No pointers, temporary INI data or DLL state.
// root: 0 untouched, -1 invalid, -2 native primary condition with tech bounds,
// positive values are one-based indices into the scenario's compiled graph.
struct Binding { int root, minimum, maximum; };
int RawLevel(const char* token);
bool Available();
bool Valid(const Binding& gate);
int Evaluate(const Binding& gate,const HouseClass& owner,const HouseClass* enemy);
void Checksum(const Binding& gate,CRCEngine& crc);
uint64_t Configure(CCINIClass* map,NativeSave::PolicyBlock* snapshot);
void Clear();
void Measure(NativeSave::PolicyHeader& h);
void Capture(NativeSave::PolicyBlock& dest);
bool Matches(const NativeSave::PolicyBlock& block);
}
