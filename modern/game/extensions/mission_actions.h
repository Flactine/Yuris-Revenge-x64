// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
class TActionClass;
namespace NativeSave { struct PolicyBlock; }

namespace GameExtensions::MissionActions {
bool Available();
void Clear();
void Configure(uint32_t version, const NativeSave::PolicyBlock* snapshot);
void Capture(NativeSave::PolicyBlock& dest);
void Execute(const TActionClass& entry);
// Borrowed until the next render or clear. Null selects native formatting.
const wchar_t* TimerText(int seconds);
bool SavePending();
bool RequestSuperSave();
void CancelSuperSave();
bool TakeSave(wchar_t (&label)[128]);
}
