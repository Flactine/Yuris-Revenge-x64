// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include <shellapi.h>
#include <string>
#include "../unicode_text.h"

namespace YR::Spawn {
inline std::wstring explicitIcon;

// Decode arguments once at startup. The legacy parser uppercases its input,
// so keep the icon path out of argv and preserve quoted Unicode names.
template<size_t N>
inline int WindowArguments(const wchar_t* command, char* (&argv)[N], std::string (&buffer)[N],
    std::wstring& icon)
{
    icon.clear();
    int count = 0, used = 1;
    auto** args = CommandLineToArgvW(command,&count);
    if (!args) return 0;
    for (int i=1; i<count; ++i) {
        if (!_wcsicmp(args[i],L"-Icon")) {
            if (i+1<count && args[i+1][0]!=L'-') icon=args[++i];
        } else if (used<int(N)) {
            buffer[used]=YR::Unicode::Utf8(args[i]);
            argv[used]=buffer[used].data();
            ++used;
        }
    }
    LocalFree(args);
    return used;
}

// Keep the class icon and any existing per-window handles borrowed. Only
// icons loaded from the client's file are owned by the game window.
class ClientIcons {
    struct Icon {
        HICON owned = nullptr;
        HICON previous = nullptr;

        void Apply(HWND window, WPARAM slot, int width, int height, const wchar_t* path)
        {
            if (owned) return;
            owned = static_cast<HICON>(LoadImageW(nullptr, path,
                IMAGE_ICON, GetSystemMetrics(width), GetSystemMetrics(height), LR_LOADFROMFILE));
            if (owned) {
                previous = reinterpret_cast<HICON>(SendMessageW(window, WM_SETICON, slot,
                    reinterpret_cast<LPARAM>(owned)));
            }
        }

        void Reset(HWND window, WPARAM slot)
        {
            if (!owned) return;
            if (SendMessageW(window, WM_GETICON, slot, 0) == reinterpret_cast<LRESULT>(owned))
                SendMessageW(window, WM_SETICON, slot, reinterpret_cast<LPARAM>(previous));
            DestroyIcon(owned);
            owned = previous = nullptr;
        }
    };
    Icon bigIcon, smallIcon;

public:
    void Apply(HWND window, bool spawned, const wchar_t* custom=nullptr)
    {
        const auto apply = [&](const wchar_t* path) {
            bigIcon.Apply(window, ICON_BIG, SM_CXICON, SM_CYICON, path);
            smallIcon.Apply(window, ICON_SMALL, SM_CXSMICON, SM_CYSMICON, path);
        };
        if (custom && *custom) apply(custom);
        if (spawned && (!bigIcon.owned || !smallIcon.owned)) apply(L".\\Resources\\clienticon.ico");
    }

    void Reset(HWND window)
    {
        smallIcon.Reset(window, ICON_SMALL);
        bigIcon.Reset(window, ICON_BIG);
    }
};
}
