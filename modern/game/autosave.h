// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace NativeSave {
// The game thread captures metadata and publishes only after a successful
// slot replacement. The worker receives only the job's private staging file.
struct AutoSaveCheckpoint {
    virtual ~AutoSaveCheckpoint() = default;
    virtual void Copy(const wchar_t* path) noexcept = 0;
    virtual void Publish() noexcept = 0;
};

class AutoSaveJob;
bool StartAutoSave(AutoSaveJob& job, const char* name, const wchar_t* label);
void WaitForAutoSave(bool notify = true);
}
