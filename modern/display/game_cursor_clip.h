// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "window_viewport.h"

namespace WindowPresentation {

inline bool Cancels_Game_Pointer(UINT message, WPARAM param)
{
    return message == WM_KILLFOCUS || message == WM_CANCELMODE ||
        (message == WM_ACTIVATE && LOWORD(param) == WA_INACTIVE) ||
        (message == WM_ACTIVATEAPP && !param) ||
        ((message == WM_KEYDOWN || message == WM_SYSKEYDOWN) && (param == VK_LWIN || param == VK_RWIN));
}

struct DesktopCursor {
    // Called on the window thread. The shell can take the foreground before
    // WM_ACTIVATEAPP arrives, and Win shortcuts need not change apps at all.
    static bool Owns_Input(HWND window)
    {
        return window && GetForegroundWindow() == window && GetFocus() == window
            && !((GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) & 0x8000);
    }

    static bool Active(HWND window)
    {
        return Owns_Input(window) && IsWindowVisible(window) && IsWindowEnabled(window) && !IsIconic(window);
    }

    static bool Client_Bounds(HWND window, RECT& client)
    {
        POINT origin{};
        return GetClientRect(window, &client) && ClientToScreen(window, &origin)
            && OffsetRect(&client, origin.x, origin.y);
    }

    static bool Get_Clip(RECT& rect) { return GetClipCursor(&rect) != FALSE; }

    static bool Set_Clip(RECT* rect)
    {
        if (!rect) return ClipCursor(nullptr) != FALSE;
        // A partially offscreen viewport can be wider than the desktop.
        // Remember the effective bounds for the ownership check on release.
        const LONG left = GetSystemMetrics(SM_XVIRTUALSCREEN);
        const LONG top = GetSystemMetrics(SM_YVIRTUALSCREEN);
        const RECT desktop{left, top, left + GetSystemMetrics(SM_CXVIRTUALSCREEN),
            top + GetSystemMetrics(SM_CYVIRTUALSCREEN)};
        return IntersectRect(rect, rect, &desktop) && ClipCursor(rect);
    }
};

// The HWND thread owns this state. ClipCursor affects the entire input desktop,
// so never clear a restriction a different foreground window has since installed.
template<class Platform>
class BasicGameCursorClip {
public:
    void Release()
    {
        if (!owner_) return;
        RECT current{};
        if (!Platform::Get_Clip(current)) return;
        if (EqualRect(&current, &bounds_) && !Platform::Set_Clip(nullptr)) return;
        owner_ = nullptr;
    }

    void Update(HWND window, SIZE logical, bool gameplay)
    {
        RECT client{};
        if (!gameplay || !window || moving_ || menu_ || !Platform::Active(window)
            || !Platform::Client_Bounds(window, client)) {
            Release();
            return;
        }

        RECT bounds = Fit_Viewport({client.right - client.left, client.bottom - client.top}, logical);
        if (IsRectEmpty(&bounds)) {
            Release();
            return;
        }
        OffsetRect(&bounds, client.left, client.top);
        if (owner_ == window && EqualRect(&bounds, &bounds_)) return;
        if (!Platform::Set_Clip(&bounds)) {
            Release();
            return;
        }
        owner_ = window;
        bounds_ = bounds;
    }

    // Release before focus changes and modal loops run. A true result asks
    // the caller to re-evaluate gameplay and the new client geometry.
    bool On_Message(HWND window, UINT message, WPARAM param)
    {
        if (owner_ && owner_ != window) return false;
        switch (message) {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            if (!Cancels_Game_Pointer(message, param)) return false;
            break;
        case WM_KEYUP:
        case WM_SYSKEYUP: return param == VK_LWIN || param == VK_RWIN;
        case WM_ENTERSIZEMOVE: moving_ = true; break;
        case WM_EXITSIZEMOVE: moving_ = false; return true;
        case WM_ENTERMENULOOP: menu_ = true; break;
        case WM_EXITMENULOOP: menu_ = false; return true;
        case WM_ACTIVATE: if (LOWORD(param) != WA_INACTIVE) return true; break;
        case WM_ACTIVATEAPP:
        case WM_SHOWWINDOW:
        case WM_ENABLE: if (param) return true; break;
        case WM_SIZE: if (param != SIZE_MINIMIZED) return true; break;
        case WM_MOVE:
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
        case WM_SETFOCUS: return true;
        case WM_DESTROY:
        case WM_NCDESTROY: moving_ = menu_ = false; break;
        case WM_KILLFOCUS: break;
        default: return false;
        }
        Release();
        return false;
    }

private:
    HWND owner_{};
    RECT bounds_{};
    bool moving_{};
    bool menu_{};
};

using GameCursorClip = BasicGameCursorClip<DesktopCursor>;

void Update_Game_Cursor_Clip(HWND window, bool captured, bool refresh = true);

} // namespace WindowPresentation
