// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>

namespace YR::Files {
// SetWindowTextW still converts through the active code page on an ANSI
// window. Register a Unicode top-level class for configured captions only.
// Keep the original class name for instance activation and launchers.
inline constexpr wchar_t WindowClass[] = L"Yuri's Revenge";
template<WNDPROC GameProc>
LRESULT CALLBACK TitledWindowProc(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_NCCREATE || msg == WM_GETTEXT || msg == WM_GETTEXTLENGTH || msg == WM_SETTEXT)
        return DefWindowProcW(hwnd, msg, w, l);
    return GameProc(hwnd, msg, w, l);
}
template<WNDPROC GameProc>
inline bool RegisterMain(const WNDCLASSA& native, const wchar_t* title) {
    if (!*title) return RegisterClassA(&native) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
    WNDCLASSW unicode{native.style, TitledWindowProc<GameProc>, native.cbClsExtra, native.cbWndExtra,
        native.hInstance, native.hIcon, native.hCursor, native.hbrBackground, nullptr, WindowClass};
    return RegisterClassW(&unicode) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}
inline HWND CreateMain(HINSTANCE instance, const wchar_t* title, DWORD extra, DWORD style, int width, int height) {
    if (*title) return CreateWindowExW(extra, WindowClass, title, style,
        0, 0, width, height, nullptr, nullptr, instance, nullptr);
    return CreateWindowExA(extra, "Yuri's Revenge", "Yuri's Revenge", style,
        0, 0, width, height, nullptr, nullptr, instance, nullptr);
}
} // namespace YR::Files
