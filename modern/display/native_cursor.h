// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>

namespace WindowPresentation {
// The original cursor group is optional in the rebuilt executable. Both
// handles are shared. ShowCursor changes visibility, not the current image.
inline HCURSOR Game_Pointer(HINSTANCE instance) noexcept
{
    if (instance) {
        if (auto cursor = LoadCursorW(instance, MAKEINTRESOURCEW(104))) return cursor;
    }
    return LoadCursor(nullptr, IDC_ARROW);
}

inline void Restore_Menu_Pointer(HWND owner) noexcept
{
    // Menu transitions can happen under a stationary cursor, before either
    // the parent or an owner-drawn child receives WM_SETCURSOR.
    const auto cursor = owner ? reinterpret_cast<HCURSOR>(GetClassLongPtrW(owner, GCLP_HCURSOR)) : nullptr;
    if (auto image = cursor ? cursor : Game_Pointer(nullptr)) SetCursor(image);
}
} // namespace WindowPresentation
