// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>

namespace YR::Spawn {
enum class InstanceResult { Ready, AlreadyRunning, Error };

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
