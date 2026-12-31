// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "file_names.h"
#include <windows.h>

namespace YR::Files {
// MIX lookup takes the first hit. Scan each configured prefix once at
// startup, then mount the bounded 00..99 set in descending priority.
template<class Mount, class Probe>
void MountSeries(const char* pattern, bool verify, Mount mount, Probe probe) {
    char name[64];
    Series(name, pattern, "??");
    const size_t prefix = std::strlen(name) - 6;
    WIN32_FIND_DATAA entry{};
    HANDLE handle = FindFirstFileA(name, &entry);
    bool present[100]{};
    bool complete = false;
    if (handle != INVALID_HANDLE_VALUE) {
        do {
            const char* file = entry.cFileName;
            if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || std::strlen(file) != prefix + 6 ||
                _strnicmp(file, name, prefix) || _stricmp(file + prefix + 2, ".MIX")) continue;
            const unsigned tens = file[prefix] - '0', ones = file[prefix+1] - '0';
            if (tens < 10 && ones < 10) present[tens*10 + ones] = true;
        } while (FindNextFileA(handle, &entry));
        complete = GetLastError() == ERROR_NO_MORE_FILES;
        FindClose(handle);
    } else if (GetLastError() == ERROR_FILE_NOT_FOUND) {
        return;
    }
    for (int n = 99; n >= 0; --n) {
        if (!present[n] && complete) continue;
        Numbered(name, pattern, unsigned(n));
        if ((!verify && present[n]) || probe(name)) mount(name);
    }
}

template<class Mount, class Probe, class SelectClient>
void MountExpansions(const Startup& selection, const char* client, Mount mount, Probe probe, SelectClient select) {
    const auto* md = Bootstrap::Specs[YR_NAME_EXPAND].original;
    const auto* custom = selection.Has(YR_NAME_EXPAND) ? selection.Get(YR_NAME_EXPAND) : client;
    const bool alternate = custom && _stricmp(custom, md);
    if (alternate) MountSeries(custom, false, mount, probe);
    // Keep the legacy client's availability check before MD archives enter
    // the search chain. Only the explicit startup policy may recheck later.
    if (client) select();
    if (!alternate || selection.AllowDefault(YR_NAME_EXPAND)) MountSeries(md, true, mount, probe);
}
} // namespace YR::Files
