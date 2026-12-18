// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>

namespace YR::Spawn {
// Keep the class icon and any existing per-window handles borrowed. Only
// icons loaded from the client's file are owned by the game window.
class ClientIcons {
    struct Icon {
        HICON owned = nullptr;
        HICON previous = nullptr;

        void Apply(HWND window, WPARAM slot, int width, int height)
        {
            if (owned) return;
            owned = static_cast<HICON>(LoadImageW(nullptr, L".\\Resources\\clienticon.ico",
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
    void Apply(HWND window, bool spawned)
    {
        if (!spawned) return;
        bigIcon.Apply(window, ICON_BIG, SM_CXICON, SM_CYICON);
        smallIcon.Apply(window, ICON_SMALL, SM_CXSMICON, SM_CYSMICON);
    }

    void Reset(HWND window)
    {
        smallIcon.Reset(window, ICON_SMALL);
        bigIcon.Reset(window, ICON_BIG);
    }
};
}
