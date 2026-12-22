// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "instance_state.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <share.h>

namespace AresDebug { inline bool Logging = false; }

namespace YR::DebugLog {
// One stream per game directory. Do not keep debug.log open across calls:
// the CnCNet results writer also needs exclusive write access to this file.
inline bool enabled = false;
inline bool initialized = false;
inline unsigned matches = 0;
inline wchar_t path[MAX_PATH]{};
inline SRWLOCK lock = SRWLOCK_INIT;
inline void (*flushAudio)() = nullptr;

struct Guard {
    DWORD error = GetLastError();
    Guard() { AcquireSRWLockExclusive(&lock); }
    ~Guard() { ReleaseSRWLockExclusive(&lock); SetLastError(error); }
    Guard(const Guard&) = delete;
};

inline bool Rotate()
{
    DWORD attrs = GetFileAttributesW(path);
    if (attrs == INVALID_FILE_ATTRIBUTES) return GetLastError() == ERROR_FILE_NOT_FOUND;
    if (attrs & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) return false;
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &info)) return false;
    FILETIME local{};
    SYSTEMTIME t{};
    if (!FileTimeToLocalFileTime(&info.ftCreationTime,&local) || !FileTimeToSystemTime(&local,&t)) return false;
    // The first line is authoritative even when NTFS reuses creation times.
    if (auto* old = _wfsopen(path,L"rb",_SH_DENYWR)) {
        char line[96]{};
        SYSTEMTIME saved{};
        if (fgets(line,sizeof(line),old) && sscanf_s(line,"[YR x64 %4hu-%2hu-%2hu %2hu:%2hu:%2hu",
            &saved.wYear,&saved.wMonth,&saved.wDay,&saved.wHour,&saved.wMinute,&saved.wSecond)==6 &&
            SystemTimeToFileTime(&saved,&local)) t=saved;
        fclose(old);
    }
    // Moving the old file preserves its exact bytes, including client results.
    // Never replace an existing archive or truncate on a failed rotation.
    for (unsigned i=0; i<1000; ++i) {
        wchar_t archive[MAX_PATH], suffix[16]{};
        if (i) swprintf_s(suffix,L"-%03u",i);
        if (_snwprintf_s(archive,_TRUNCATE,L"%.*ls-%04u%02u%02u-%02u%02u%02u%ls.log",
                int(wcslen(path))-4,path,t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,suffix)<0) return false;
        if (MoveFileW(path,archive)) return true;
        const auto error=GetLastError();
        if (error!=ERROR_ALREADY_EXISTS && error!=ERROR_FILE_EXISTS) return false;
    }
    return false;
}

inline bool StartFile()
{
    if (!*path) {
        wchar_t name[64]=L"Debug\\debug.log";
        if (YR::Spawn::secondaryInstance)
            swprintf_s(name,L"Debug\\debug.%lu.log",GetCurrentProcessId());
        const DWORD size=GetFullPathNameW(name,MAX_PATH,path,nullptr);
        if (!size || size>=MAX_PATH-24) { *path=0; return false; }
    }
    wchar_t directory[MAX_PATH];
    wcscpy_s(directory,path);
    *wcsrchr(directory,L'\\')=0;
    if (!CreateDirectoryW(directory,nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return false;
    const DWORD attrs=GetFileAttributesW(directory);
    if (!(attrs&FILE_ATTRIBUTE_DIRECTORY) || (attrs&FILE_ATTRIBUTE_REPARSE_POINT) || !Rotate()) return false;
    FILE* file=nullptr;
    if (_wfopen_s(&file,path,L"wbx")) return false;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    fprintf(file,"[YR x64 %04u-%02u-%02u %02u:%02u:%02u] pid=%lu\n",
            t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,GetCurrentProcessId());
    initialized=fclose(file)==0;
    return initialized;
}

inline bool Start()
{
    Guard guard;
    if (!initialized && !StartFile()) return false;
    enabled=true;
    return true;
}

// A block is opened only for actual output, never for each frame.
// In legacy mode callers keep their own file and header conventions.
struct Section {
    FILE* stream{};
    DWORD error{};
    bool locked{};
    Section() = default;
    Section(const Section&) = delete;
    FILE* Open(const char* title, bool manual=false)
    {
        if (!enabled && !manual) return nullptr;
        error=GetLastError();
        AcquireSRWLockExclusive(&lock);
        locked=true;
        if ((initialized || (manual && StartFile())) &&
            !(GetFileAttributesW(path)&FILE_ATTRIBUTE_REPARSE_POINT))
            stream=_wfsopen(path,L"ab",_SH_DENYWR);
        if (stream && title) fprintf(stream,"\n[%s]\n",title);
        if (!stream) Close();
        return stream;
    }
    bool Close()
    {
        bool ok=true;
        if (stream) {
            const bool failed=ferror(stream)!=0;
            ok=fclose(stream)==0 && !failed;
            stream=nullptr;
        }
        if (locked) {
            locked=false;
            ReleaseSRWLockExclusive(&lock);
            SetLastError(error);
        }
        return ok;
    }
    ~Section() { Close(); }
};

template<class... T> inline void Write(const char* format,T... values)
{
    Section block;
    if (auto* file=block.Open(nullptr)) {
        SYSTEMTIME t{};
        GetLocalTime(&t);
        fprintf(file,"[%02u:%02u:%02u.%03u] ",t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
        fprintf(file,format,values...);
        fputc('\n',file);
    }
}
inline void Message(const char* text)
{
    if (enabled && text) {
        auto length=std::strlen(text);
        while (length && (text[length-1]=='\r' || text[length-1]=='\n')) --length;
        Write("%.*s",int(length),text);
    }
    OutputDebugStringA(text);
}
inline void Message(const wchar_t* text)
{
    if (enabled && text) {
        char utf8[4096];
        if (WideCharToMultiByte(CP_UTF8,0,text,-1,utf8,sizeof utf8,nullptr,nullptr)) Write("%s",utf8);
    }
    OutputDebugStringW(text);
}

inline void BeginMatch(const char* kind,const char* name)
{
    if (!enabled) return;
    if (matches) {
        Guard guard;
        if (!StartFile()) OutputDebugStringA("Cannot rotate Debug\\debug.log; keeping previous log.\n");
    }
    Write("match=%u type=%s scenario=%s",++matches,kind,name ? name : "(unknown)");
}
} // namespace YR::DebugLog
