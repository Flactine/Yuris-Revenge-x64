// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extensions/pause_info.h"
#include <windows.h>
#include <cwchar>

namespace YR::PauseFooter {
inline constexpr int About = 0x6710, Version = 0x6711, Help = 1685, Controls = 1313;
inline constexpr char Property[] = "YR.PauseInfo.About";

template<size_t N> inline bool Text(const wchar_t (&field)[N])
{
    return field[0] && std::wmemchr(field, 0, N);
}
inline bool Valid(const YR_PauseInfoV1* info)
{
    return info && info->struct_size >= sizeof(*info) && Text(info->title) &&
        Text(info->about) && Text(info->message) && Text(info->back);
}

inline HWND Button(HWND dialog)
{
    return static_cast<HWND>(GetPropA(dialog, Property));
}

// Use the stock dialog's final help line and button dimensions. Do not add
// the new button to the right column's count or alter its vertical spacing.
inline bool Position(HWND dialog, HWND label, HWND button)
{
    RECT area{}, hint{}, reference{}, units{6,4,116,0};
    const HWND help = GetDlgItem(dialog, Help);
    const HWND controls = GetDlgItem(dialog, Controls);
    if (!help || !controls || !GetClientRect(dialog,&area) || !GetWindowRect(help,&hint) ||
        !GetClientRect(controls,&reference) || !MapDialogRect(dialog,&units)) return false;
    MapWindowPoints(nullptr,dialog,reinterpret_cast<POINT*>(&hint),2);
    const LONG x = hint.left > units.left ? hint.left : units.left;
    const LONG y = hint.top - units.top - reference.bottom;
    const LONG right = x + units.right + units.left + reference.right;
    if (y < 0 || right > area.right || reference.bottom <= 0 || reference.right <= 0) return false;
    return MoveWindow(label,x,y,units.right,reference.bottom,FALSE) &&
        MoveWindow(button,right-reference.right,y,reference.right,reference.bottom,FALSE);
}

inline void Add(HWND dialog, const YR_PauseInfoV1* info)
{
    if (!Valid(info) || GetDlgItem(dialog,About) || GetDlgItem(dialog,Version) || Button(dialog)) return;
    auto instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtr(dialog,GWLP_HINSTANCE));
    constexpr DWORD style = WS_CHILD | WS_VISIBLE;
    HWND label = CreateWindowExA(0,"Static","",style | SS_CENTERIMAGE,0,0,1,1,dialog,
        reinterpret_cast<HMENU>(INT_PTR(Version)),instance,nullptr);
    HWND button = CreateWindowExA(0,"Button","",style | WS_TABSTOP | BS_OWNERDRAW,0,0,1,1,dialog,
        reinterpret_cast<HMENU>(INT_PTR(About)),instance,nullptr);
    if (!label || !button || !Position(dialog,label,button) || !SetPropA(dialog,Property,button)) {
        if (label) DestroyWindow(label);
        if (button) DestroyWindow(button);
    }
}

inline void Finish(HWND dialog, const YR_PauseInfoV1* info)
{
    HWND button = Button(dialog);
    if (!button) return;
    HWND label = GetDlgItem(dialog,Version);
    if (!Valid(info) || !label || !Position(dialog,label,button)) {
        RemovePropA(dialog,Property);
        ShowWindow(button,SW_HIDE);
        if (label) ShowWindow(label,SW_HIDE);
        return;
    }
    // OwnerDraw has now registered the controls and accepts Unicode text.
    SendMessageW(label,0x4b2,0,reinterpret_cast<LPARAM>(info->title));
    SendMessageW(button,0x4b2,0,reinterpret_cast<LPARAM>(info->about));
}

inline bool Click(HWND dialog, WPARAM command, LPARAM source)
{
    return LOWORD(command)==About && HIWORD(command)==BN_CLICKED && source &&
        reinterpret_cast<HWND>(source)==Button(dialog) && IsWindowEnabled(dialog);
}
}
