// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <windows.h>
#include "../unicode_text.h"
#include <string>
#include <vector>
#include <new>

namespace NativeSave {
inline HRESULT FilePath(const char *name, std::wstring &path)
{
    if (!name || !*name) return E_INVALIDARG;
    int size = YR::Unicode::Decode(name, -1, nullptr, 0);
    if (!size || size > 32767) return E_INVALIDARG;
    try {
        std::vector<wchar_t> text(size);
        if (!YR::Unicode::Decode(name, -1, text.data(), size)) return HRESULT_FROM_WIN32(GetLastError());
        path.assign(text.data());
        return S_OK;
    } catch (const std::bad_alloc &) { return E_OUTOFMEMORY; }
}

class PendingFile {
    std::wstring target;
    std::wstring temporary;
public:
    PendingFile() = default;
    PendingFile(const PendingFile &) = delete;
    PendingFile &operator=(const PendingFile &) = delete;
    ~PendingFile() { if (!temporary.empty()) DeleteFileW(temporary.c_str()); }
    const wchar_t *Target() const { return target.c_str(); }
    const wchar_t *Path() const { return temporary.c_str(); }
    HRESULT Prepare(const char *name) {
        if (!temporary.empty()) return E_UNEXPECTED;
        std::wstring input;
        HRESULT result = FilePath(name, input);
        if (FAILED(result)) return result;
        try {
            DWORD count = GetFullPathNameW(input.c_str(), 0, nullptr, nullptr);
            if (!count) return HRESULT_FROM_WIN32(GetLastError());
            std::vector<wchar_t> absolute(count);
            DWORD length = GetFullPathNameW(input.c_str(), count, absolute.data(), nullptr);
            if (!length || length >= count) return E_INVALIDARG;
            target.assign(absolute.data());
            auto slash = target.find_last_of(L"\\/");
            if (slash == std::wstring::npos) return E_INVALIDARG;
            std::wstring directory = target.substr(0, slash + 1);
            wchar_t path[MAX_PATH];
            if (!GetTempFileNameW(directory.c_str(), L"YRS", 0, path)) return HRESULT_FROM_WIN32(GetLastError());
            try { temporary.assign(path); }
            catch (...) { DeleteFileW(path); throw; }
            return S_OK;
        } catch (const std::bad_alloc &) { return E_OUTOFMEMORY; }
    }
    HRESULT Publish() {
        if (temporary.empty()) return E_UNEXPECTED;
        if (!MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            return HRESULT_FROM_WIN32(GetLastError());
        temporary.clear();
        return S_OK;
    }
};
}
