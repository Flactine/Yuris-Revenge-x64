// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>

namespace YR::Cpu {
inline bool MultipleProcessors() noexcept
{
    DWORD_PTR mask{}, system{};
    return GetProcessAffinityMask(GetCurrentProcess(), &mask, &system) && (mask & (mask - 1));
}

// Read only on a save, load or screenshot request. No per-frame polling.
inline bool AllowWorker(const wchar_t* serialOverride) noexcept
{
    wchar_t value[2]{};
    if (GetEnvironmentVariableW(serialOverride, value, 2) == 1 && value[0] == L'1') return false;
    return MultipleProcessors();
}
}
