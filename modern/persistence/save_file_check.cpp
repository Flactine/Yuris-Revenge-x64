// SPDX-License-Identifier: GPL-3.0-or-later
#include "save_file.h"
#include <cstdio>
#include <cstdlib>

void Check(bool ok) { if (!ok) { std::puts("save publication failed"); std::exit(1); } }
void Write(const wchar_t *path, char value) {
    HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    Check(file != INVALID_HANDLE_VALUE);
    DWORD count; Check(WriteFile(file, &value, 1, &count, nullptr) && count == 1); CloseHandle(file);
}
char Read(const wchar_t *path) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    Check(file != INVALID_HANDLE_VALUE);
    char value; DWORD count; Check(ReadFile(file, &value, 1, &count, nullptr) && count == 1); CloseHandle(file); return value;
}
int main() {
    static_assert(sizeof(void*) == 8);
    wchar_t root[MAX_PATH], directory[MAX_PATH];
    const DWORD length = GetTempPathW(MAX_PATH, root);
    Check(length && length < MAX_PATH && GetTempFileNameW(root, L"YRT", 0, directory));
    Check(DeleteFileW(directory) && CreateDirectoryW(directory, nullptr));
    const std::wstring path = std::wstring(directory) + L"\\\u5b58\u6863" + std::wstring(90, L'x') + L".sav";
    const auto filename = YR::Unicode::Utf8(path);
    std::wstring target, temporary;
    Check(NativeSave::FilePath(filename.c_str(), target) == S_OK && target == path);
    Write(target.c_str(), 'A');
    {
        NativeSave::PendingFile pending; Check(pending.Prepare(filename.c_str()) == S_OK);
        temporary = pending.Path(); Write(pending.Path(), 'B');
    }
    Check(Read(target.c_str()) == 'A' && GetFileAttributesW(temporary.c_str()) == INVALID_FILE_ATTRIBUTES);
    {
        NativeSave::PendingFile pending; Check(pending.Prepare(filename.c_str()) == S_OK);
        Write(pending.Path(), 'C'); Check(pending.Publish() == S_OK);
    }
    Check(Read(target.c_str()) == 'C');
    {
        NativeSave::PendingFile pending; Check(pending.Prepare(filename.c_str()) == S_OK);
        temporary = pending.Path(); Write(pending.Path(), 'D');
        HANDLE locked = CreateFileW(target.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        Check(locked != INVALID_HANDLE_VALUE && FAILED(pending.Publish())); CloseHandle(locked);
    }
    Check(Read(target.c_str()) == 'C' && GetFileAttributesW(temporary.c_str()) == INVALID_FILE_ATTRIBUTES);
    Check(FAILED(NativeSave::FilePath(nullptr, temporary)) && FAILED(NativeSave::FilePath("", temporary)));
    Check(DeleteFileW(target.c_str()) && RemoveDirectoryW(directory));
    std::puts("x64 save publication: abort, locked destination, replacement and long paths passed");
}
