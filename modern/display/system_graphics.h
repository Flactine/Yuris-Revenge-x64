// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include <cwchar>

namespace YR::Display {

// Optional graphics runtimes may be absent in a VM. Resolve only the selected
// backend, using an absolute system path even on unpatched Windows 7. The
// caller caches the entry for the process lifetime, including device resets.
template<class Entry>
Entry System_Graphics_Entry(const wchar_t* name, const char* symbol) noexcept
{
    wchar_t path[MAX_PATH];
    const UINT n = GetSystemDirectoryW(path, MAX_PATH);
    if (!n || n + 1 + std::wcslen(name) >= MAX_PATH) return nullptr;
    path[n] = L'\\';
    if (wcscpy_s(path + n + 1, MAX_PATH - n - 1, name)) return nullptr;
    const auto module = LoadLibraryW(path);
    if (!module) return nullptr;
    const auto proc = GetProcAddress(module, symbol);
    if (!proc) FreeLibrary(module);
    return reinterpret_cast<Entry>(proc);
}

} // namespace YR::Display
