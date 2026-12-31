// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstddef>
#include <windows.h>

namespace ExceptionReport {

// Diagnostic snapshots only. No game objects or persistent save fields are owned.
struct GameContext {
    bool available = false;
    bool inMatch = false;
    int frame = 0;
    int session = -1;
    unsigned seed = 0;
    DWORD mainThread = 0;
    wchar_t map[MAX_PATH]{};
    bool chinese = false;
    wchar_t log[MAX_PATH]{}; // Only a log started by this process.
};

struct SaveResult {
    wchar_t archive[MAX_PATH]{};
    wchar_t latest[MAX_PATH]{};
    DWORD archiveError = ERROR_SUCCESS;
    DWORD latestError = ERROR_SUCCESS;
};

// Text is UTF-8 without BOM. Save writes a BOM to both disk copies.
void Format(char* destination, std::size_t capacity, const EXCEPTION_POINTERS* exception,
            const GameContext* game = nullptr);
SaveResult Save(const char* text, const wchar_t* directory = L".");

// Capture the game data root before a file picker or an extension can change CWD.
void RememberGameDirectory();

// Only for the first fatal exception, immediately before process termination.
// Save the basic text before running optional DbgHelp work on a separate stack.
void SaveFatal(char* buffer, std::size_t capacity, const EXCEPTION_POINTERS* exception,
               const GameContext& game);

} // namespace ExceptionReport
