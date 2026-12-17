// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace NativeSave {
class AutoSaveJob;
bool StartAutoSave(AutoSaveJob& job, const char* name, const wchar_t* label);
void WaitForAutoSave(bool notify = true);
}
