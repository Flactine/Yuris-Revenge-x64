// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>

namespace WindowData {

template<class Pointer>
Pointer Read_Pointer(HWND window, int index)
{
    return reinterpret_cast<Pointer>(GetWindowLongPtr(window, index));
}

template<class Pointer>
LONG_PTR Write_Pointer(HWND window, int index, Pointer pointer)
{
    return SetWindowLongPtr(window, index, reinterpret_cast<LONG_PTR>(pointer));
}

inline bool Restore_Window_Proc(HWND window, WNDPROC replacement, WNDPROC original)
{
    const auto current = Read_Pointer<WNDPROC>(window, GWLP_WNDPROC);
    if (current == original) return true;
    return current == replacement && Write_Pointer(window, GWLP_WNDPROC, original) != 0;
}

#if defined(_WIN64)
// USER32 is already loaded by the window subsystem. Older desktops use
// system-DPI non-client metrics and have no per-dialog DPI policy.
struct DpiApi {
    decltype(&::GetDpiForWindow) get{};
    decltype(&::AdjustWindowRectExForDpi) adjust{};
    decltype(&::SetDialogDpiChangeBehavior) dialog{};

    UINT Dpi(HWND window) const noexcept { return get ? get(window) : 96u; }
    bool Adjust(HWND window, UINT dpi, RECT& bounds) const noexcept {
        if (!dpi) return false;
        const DWORD style=GetWindowLongW(window,GWL_STYLE);
        const DWORD ex=GetWindowLongW(window,GWL_EXSTYLE);
        const BOOL menu=GetMenu(window)!=nullptr;
        if (get && adjust) return adjust(&bounds,style,menu,ex,dpi)!=FALSE;
        return AdjustWindowRectEx(&bounds,style,menu,ex)!=FALSE;
    }
};

inline const DpiApi& DpiFunctions() noexcept
{
    static const auto api=[] {
        const auto dll=GetModuleHandleW(L"user32.dll");
        return DpiApi{
            reinterpret_cast<decltype(DpiApi::get)>(GetProcAddress(dll,"GetDpiForWindow")),
            reinterpret_cast<decltype(DpiApi::adjust)>(GetProcAddress(dll,"AdjustWindowRectExForDpi")),
            reinterpret_cast<decltype(DpiApi::dialog)>(GetProcAddress(dll,"SetDialogDpiChangeBehavior"))};
    }();
    return api;
}

inline bool Adjust_Frame(HWND window, UINT dpi, RECT& bounds)
{
    return DpiFunctions().Adjust(window,dpi,bounds);
}

// WM_GETDPISCALEDSIZE includes any pending user resize. Only the non-client
// frame changes with monitor DPI. Game pixels keep their physical dimensions.
inline bool Scale_Window_Frame(HWND window, UINT dpi, SIZE& pending)
{
    RECT oldFrame{}, newFrame{};
    if (!Adjust_Frame(window, DpiFunctions().Dpi(window), oldFrame)
        || !Adjust_Frame(window, dpi, newFrame)) return false;

    pending.cx += (newFrame.right - newFrame.left) - (oldFrame.right - oldFrame.left);
    pending.cy += (newFrame.bottom - newFrame.top) - (oldFrame.bottom - oldFrame.top);
    return true;
}
#endif

// Desktop fullscreen retains the selected logical resolution. Use the entire
// monitor (including the taskbar), without a mode switch or topmost window.
inline bool Cover_Monitor(HWND window, const RECT* suggested = nullptr)
{
    if (!window) return false;
    const HMONITOR display = suggested ? MonitorFromRect(suggested, MONITOR_DEFAULTTONEAREST)
        : MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    if (!GetMonitorInfoW(display, &monitor)) return false;
    const RECT& bounds = monitor.rcMonitor;
    RECT current{};
    if (GetWindowRect(window, &current) && EqualRect(&current, &bounds)) return true;
    return SetWindowPos(window, nullptr, bounds.left, bounds.top, bounds.right - bounds.left,
        bounds.bottom - bounds.top, SWP_NOACTIVATE | SWP_NOZORDER) != 0;
}

inline bool Resize_Centered(HWND window, int clientWidth, int clientHeight)
{
    RECT bounds{0, 0, clientWidth, clientHeight};
#if defined(_WIN64)
    if (!Adjust_Frame(window, DpiFunctions().Dpi(window), bounds)) return false;
#else
    if (!AdjustWindowRectEx(&bounds, GetWindowLongW(window, GWL_STYLE),
        GetMenu(window) != nullptr, GetWindowLongW(window, GWL_EXSTYLE))) {
        return false;
    }
#endif

    const LONG width = bounds.right - bounds.left;
    const LONG height = bounds.bottom - bounds.top;
    MONITORINFO monitor{};
    monitor.cbSize = sizeof(monitor);
    const HMONITOR display = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    const UINT flags = SWP_NOACTIVATE | SWP_NOZORDER;
    if (!GetMonitorInfoW(display, &monitor)) {
        return SetWindowPos(window, nullptr, 0, 0, width, height, flags | SWP_NOMOVE) != 0;
    }

    const RECT &work = monitor.rcWork;
    const LONG spareWidth = work.right - work.left - width;
    const LONG spareHeight = work.bottom - work.top - height;
    // Keep the title bar within the work area even if the window exceeds it.
    const LONG x = work.left + (spareWidth > 0 ? spareWidth / 2 : 0);
    const LONG y = work.top + (spareHeight > 0 ? spareHeight / 2 : 0);
    return SetWindowPos(window, nullptr, x, y, width, height, flags) != 0;
}

inline bool Update_Activation(HWND window, HWND mainWindow, WPARAM activation, int readyToQuit, bool& focused)
{
    const bool active = activation != 0;
    if (!mainWindow || window != mainWindow || readyToQuit || focused == active) return false;
    focused = active;
    return true;
}

} // namespace WindowData
