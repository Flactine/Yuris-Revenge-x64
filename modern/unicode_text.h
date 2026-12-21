// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include "windows_file.h"
#include <string>
#include <string_view>

namespace YR::Unicode {
// CnCNet and current editors write UTF-8. Fall back only on invalid input,
// never when an otherwise valid string does not fit its destination.
inline int Decode(const char* bytes, int length, wchar_t* out, int capacity)
{
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes, length, out, capacity);
    if (!n && GetLastError() == ERROR_NO_UNICODE_TRANSLATION)
        n = MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, bytes, length, out, capacity);
    return n;
}

inline std::wstring Wide(std::string_view bytes)
{
    if (bytes.empty() || bytes.size() > INT_MAX) return {};
    std::wstring result(bytes.size(), L'\0');
    result.resize(Decode(bytes.data(), int(bytes.size()), result.data(), int(result.size())));
    return result;
}

inline std::string Utf8(std::wstring_view text)
{
    if (text.empty() || text.size() > INT_MAX / 3) return {};
    std::string out(text.size() * 3, '\0');
    out.resize(WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text.data(), int(text.size()),
        out.data(), int(out.size()), nullptr, nullptr));
    return out;
}

// Local configuration only. Decode a BOM before splitting lines or paths.
inline std::wstring DecodeIni(std::string_view bytes)
{
    if (bytes.starts_with("\xff\xfe")) {
        bytes.remove_prefix(2);
        if (bytes.size() % 2) return {};
        std::wstring text(bytes.size()/2, L'\0');
        if (!bytes.empty()) memcpy(text.data(), bytes.data(), bytes.size());
        return text;
    }
    if (bytes.starts_with("\xef\xbb\xbf")) bytes.remove_prefix(3);
    return Wide(bytes);
}

inline HANDLE Open(const char* name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES sa,
    DWORD creation, DWORD flags, HANDLE model)
{
    wchar_t path[MAX_PATH];
    if (Decode(name, -1, path, MAX_PATH))
        return YR::Win::OpenFileW(path, access, share, sa, creation, flags, model);
    if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) return INVALID_HANDLE_VALUE;
    const auto full = Wide(name);
    return YR::Win::OpenFileW(full.c_str(), access, share, sa, creation, flags, model);
}
}
