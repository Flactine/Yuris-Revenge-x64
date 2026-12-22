// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include <cwchar>
#include "instance_state.h"

namespace YR::Spawn {
enum class InstanceResult { Ready, AlreadyRunning, Error };

// Identify the actual working directory, even when reached via an alias.
// No waits: the handle keeps the primary output name reserved until exit.
class OutputOwner {
    HANDLE marker{};
public:
    OutputOwner()=default;
    OutputOwner(const OutputOwner&)=delete;
    OutputOwner& operator=(const OutputOwner&)=delete;
    ~OutputOwner() { if (marker) CloseHandle(marker); }
    bool Claim(const wchar_t* folder=L".") noexcept {
        if (marker) return true;
        const auto dir=CreateFileW(folder,FILE_READ_ATTRIBUTES,
            FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS,nullptr);
        if (dir==INVALID_HANDLE_VALUE) return false;
        BY_HANDLE_FILE_INFORMATION info{};
        const bool ok=GetFileInformationByHandle(dir,&info)!=FALSE;
        CloseHandle(dir);
        if (!ok) return false;
        wchar_t name[96];
        swprintf_s(name,L"YR.x64.outputs.%08lX.%08lX.%08lX",info.dwVolumeSerialNumber,
            info.nFileIndexHigh,info.nFileIndexLow);
        const auto handle=CreateMutexW(nullptr,FALSE,name);
        if (!handle) return false;
        if (GetLastError()==ERROR_ALREADY_EXISTS) {
            CloseHandle(handle);
            return false;
        }
        marker=handle;
        return true;
    }
};
inline OutputOwner gameOutputs;

// The caller owns successful handles until Prog_End. Explicit multi-instance
// launches must neither acquire the game lock nor wait on another game's
// compatibility mutex. A skipped check leaves both handles null.
inline InstanceResult ClaimInstance(bool skip, HANDLE& app, HANDLE& autoplay,
    const wchar_t* appName, const wchar_t* autoplayName) noexcept
{
    if (skip) return InstanceResult::Ready;
    HANDLE instance = CreateMutexW(nullptr, FALSE, appName);
    if (!instance) return InstanceResult::Error;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(instance);
        return InstanceResult::AlreadyRunning;
    }

    // Keep the legacy AutoPlay marker, without retrying a failed creation
    // forever. An existing marker may belong to a running AutoPlay launcher.
    HANDLE marker = CreateMutexW(nullptr, FALSE, autoplayName);
    if (!marker) {
        CloseHandle(instance);
        return InstanceResult::Error;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        const auto wait = WaitForSingleObject(marker, 30000);
        if (wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED) ReleaseMutex(marker);
    }
    app = instance;
    autoplay = marker;
    return InstanceResult::Ready;
}

constexpr DWORD_PTR FirstAllowedProcessor(DWORD_PTR mask) noexcept
{
    return mask & (~mask + 1);
}

inline bool ApplyAffinity(bool single) noexcept
{
    if (!single) return true;
    const auto process = GetCurrentProcess();
    DWORD_PTR allowed{}, system{};
    if (!GetProcessAffinityMask(process, &allowed, &system) || !allowed) return false;
    // CPU 0 may be excluded by a parent launcher or a job object.
    const auto first = FirstAllowedProcessor(allowed);
    return first == allowed || SetProcessAffinityMask(process, first) != FALSE;
}
}
