// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>

namespace YR::Win {
using Open2 = decltype(&::CreateFile2);

inline Open2 FileApi() noexcept
{
    static const auto fn = reinterpret_cast<Open2>(
        GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "CreateFile2"));
    return fn;
}

// Preserve the original CreateFileW contract on down-level systems. Split
// only the combinations used by the engine. SQOS and unfamiliar attribute
// bits remain on the native W path rather than silently changing semantics.
inline HANDLE OpenWith(Open2 api, LPCWSTR path, DWORD access, DWORD sharing,
    LPSECURITY_ATTRIBUTES security, DWORD creation, DWORD flags, HANDLE model) noexcept
{
    constexpr DWORD attributes = FILE_ATTRIBUTE_NORMAL | FILE_ATTRIBUTE_TEMPORARY;
    constexpr DWORD options = FILE_FLAG_SEQUENTIAL_SCAN | FILE_FLAG_DELETE_ON_CLOSE |
        FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS;
    if (!api || (flags & ~(attributes | options)))
        return CreateFileW(path, access, sharing, security, creation, flags, model);
    CREATEFILE2_EXTENDED_PARAMETERS params{};
    params.dwSize = sizeof(params);
    params.dwFileAttributes = flags & attributes;
    params.dwFileFlags = flags & options;
    params.lpSecurityAttributes = security;
    params.hTemplateFile = model;
    // Never retry failures: CREATE_NEW and sharing violations are meaningful.
    return api(path, access, sharing, creation, &params);
}

inline HANDLE OpenFileW(LPCWSTR path, DWORD access, DWORD sharing,
    LPSECURITY_ATTRIBUTES security, DWORD creation, DWORD flags, HANDLE model) noexcept
{
    return OpenWith(FileApi(), path, access, sharing, security, creation, flags, model);
}
}
