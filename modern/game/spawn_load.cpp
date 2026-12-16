// SPDX-License-Identifier: GPL-3.0-or-later
#include "always.h"
#include "game/spawn_save.h"
#include "../unicode_text.h"
#include "geometry.h"
#include "loaddlg.h"
#include "globals.h"
#include "goptions.h"

namespace YR::Spawn {
bool CheckSaveDirectory(const Config& config, bool create)
{
    return CheckClientDirectory(config.savedGameDir, create);
}

bool CheckClientDirectory(const char* directory, bool create)
{
    // ParseConfig has already excluded absolute, device and parent paths.
    // Walk prefixes before creating children so a junction cannot redirect
    // a nested client path outside the game. Never scan directory entries.
    auto path = Unicode::Wide(directory);
    if (path.empty()) return false;
    for (size_t start = 0;;) {
        const auto end = path.find(L'\\', start);
        if (end != path.npos) path[end] = L'\0';
        DWORD attrs = GetFileAttributesW(path.c_str());
        if (attrs == INVALID_FILE_ATTRIBUTES) {
            const DWORD error = GetLastError();
            if (error != ERROR_FILE_NOT_FOUND && error != ERROR_PATH_NOT_FOUND) return false;
            if (!create) return true;
            if (!CreateDirectoryW(path.c_str(), nullptr) && GetLastError() != ERROR_ALREADY_EXISTS)
                return false;
            attrs = GetFileAttributesW(path.c_str());
        }
        if (!(attrs & FILE_ATTRIBUTE_DIRECTORY) || (attrs & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
        if (end == path.npos) return true;
        path[end] = L'\\';
        start = end + 1;
    }
}

bool LoadSaved(const Config& config)
{
    // Saved missions and skirmishes both arrive with a dummy spawnmap.ini.
    // The native loader obtains the actual game type from the same storage
    // handle as the version, layout and compressed scenario.
    if (!LoadOptionsClass().Load_File(config.saveGame))
        return Fail(L"Unable to load the .SAV file from [Settings] SavedGameDir. Select a local campaign or skirmish save from this x64 build.");

    Options.GameSpeed = config.gameSpeed;
    Session.Options.GameSpeed = config.gameSpeed;
    return true;
}
}
