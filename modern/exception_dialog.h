// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>

namespace ExceptionReport::Fatal {

// One fault per process. All paths and register data survive worker timeouts.
struct Snapshot {
    EXCEPTION_RECORD record{};
    CONTEXT context{};
    DWORD threadId{};
    SYSTEMTIME prompted{};
    wchar_t debug[MAX_PATH]{};
    wchar_t report[MAX_PATH]{};
    wchar_t log[MAX_PATH]{};
    wchar_t folder[MAX_PATH]{};
    bool chinese{};
    DWORD reportError{}, logError{};
};

DWORD SaveSnapshot(Snapshot& snapshot);
void Prompt(Snapshot& snapshot);

// The offline fixture drives the native controls before the modal window is
// shown and substitutes the folder opener. Never populated from game data.
struct DialogHost {
    void (*pageReady)(HWND, const Snapshot&){};
    bool (*openFolder)(const wchar_t*){};
};
inline DialogHost host;
inline constexpr int Body = 101;
inline constexpr int OpenDebug = 102;

} // namespace ExceptionReport::Fatal
