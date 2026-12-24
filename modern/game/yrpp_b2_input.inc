// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>

namespace YR::Input {
inline wchar_t DecodeLayoutByte(unsigned char value, UINT page) noexcept {
    if (value < 128 || !page) return value;
    const char byte = static_cast<char>(value);
    wchar_t ch{};
    if (MultiByteToWideChar(page, MB_ERR_INVALID_CHARS, &byte, 1, &ch, 1) != 1) return value;
    return ch;
}

// Legacy ANSI windows supply a byte in WM_CHAR. Do not reinterpret IME
// results, Unicode controls, or the keyboard's synthetic command codes.
inline wchar_t LayoutCharacter(unsigned value) noexcept {
    if (value < 128 || value > 255) return static_cast<wchar_t>(value);
    const auto lang = LOWORD(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(0)));
    DWORD page = 0;
    if (!GetLocaleInfoW(MAKELCID(lang, SORT_DEFAULT), LOCALE_IDEFAULTANSICODEPAGE | LOCALE_RETURN_NUMBER,
        reinterpret_cast<wchar_t*>(&page), sizeof(page)/sizeof(wchar_t))) return static_cast<wchar_t>(value);
    return DecodeLayoutByte(static_cast<unsigned char>(value),page);
}
}
