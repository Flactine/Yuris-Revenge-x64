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

// On the first numbered save after start/load the directory is the only
// authoritative high-water mark. Enumerate matching basenames once, not
// 1000 separate probes per save. A race is rejected by Publish(false).
inline HRESULT NextNetworkNumber(const char* pattern, int& number)
{
    std::wstring path;
    const auto result = FilePath(pattern,path);
    if (FAILED(result)) return result;
    WIN32_FIND_DATAW data{};
    const auto handle = FindFirstFileW(path.c_str(),&data);
    if (handle == INVALID_HANDLE_VALUE) {
        const auto error = GetLastError();
        if (error != ERROR_FILE_NOT_FOUND) return HRESULT_FROM_WIN32(error);
        number = 0;
        return S_OK;
    }
    int next = 0;
    do {
        const auto* name = data.cFileName;
        if (wcslen(name)!=12 || _wcsnicmp(name,L"SVGM_",5) || _wcsicmp(name+8,L".NET") ||
            name[5]<L'0' || name[5]>L'9' || name[6]<L'0' || name[6]>L'9' ||
            name[7]<L'0' || name[7]>L'9') continue;
        const int index = (name[5]-L'0')*100 + (name[6]-L'0')*10 + name[7]-L'0';
        if (index>=next) next=index+1;
    } while (FindNextFileW(handle,&data));
    const auto error = GetLastError();
    FindClose(handle);
    if (error != ERROR_NO_MORE_FILES) return HRESULT_FROM_WIN32(error);
    number = next;
    return S_OK;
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
    HRESULT Publish(bool replace=true) {
        if (temporary.empty()) return E_UNEXPECTED;
        if (!MoveFileExW(temporary.c_str(), target.c_str(), (replace ? MOVEFILE_REPLACE_EXISTING : 0) | MOVEFILE_WRITE_THROUGH))
            return HRESULT_FROM_WIN32(GetLastError());
        temporary.clear();
        return S_OK;
    }
};
}
