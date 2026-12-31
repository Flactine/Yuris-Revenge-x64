// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "bootstrap.h"
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace GameExtensions::Discovery {

class Image {
    const unsigned char* bytes;
    size_t length;
    IMAGE_FILE_HEADER file{};
    IMAGE_OPTIONAL_HEADER64 optional{};
    size_t sections{};

    template<class T> bool Read(size_t offset, T& value) const {
        if (offset > length || sizeof(T) > length - offset) return false;
        std::memcpy(&value, bytes + offset, sizeof(T));
        return true;
    }
    size_t Offset(uint64_t rva, size_t count, bool code = false) const {
        if (rva > UINT32_MAX) return length;
        if (!code && rva < optional.SizeOfHeaders && count <= optional.SizeOfHeaders - rva)
            return rva <= length && count <= length - size_t(rva) ? size_t(rva) : length;
        for (unsigned i = 0; i < file.NumberOfSections; ++i) {
            IMAGE_SECTION_HEADER section{};
            if (!Read(sections + i * sizeof(section), section)) return length;
            if (rva < section.VirtualAddress) continue;
            const auto delta = rva - section.VirtualAddress;
            if (delta >= section.SizeOfRawData || count > section.SizeOfRawData - delta ||
                (code && !(section.Characteristics & IMAGE_SCN_MEM_EXECUTE))) continue;
            const uint64_t offset = uint64_t(section.PointerToRawData) + delta;
            if (offset <= length && count <= length - size_t(offset)) return size_t(offset);
        }
        return length;
    }
    template<class T> bool Rva(uint64_t address, T& value) const {
        return Read(Offset(address, sizeof(T)), value);
    }
public:
    Image(const void* data, size_t size) : bytes(static_cast<const unsigned char*>(data)), length(size) {}
    template<size_t N> bool HasExport(const char (&query)[N]) {
        IMAGE_DOS_HEADER dos{};
        DWORD signature{};
        if (!Read(0, dos) || dos.e_magic != IMAGE_DOS_SIGNATURE || dos.e_lfanew < LONG(sizeof(dos))) return false;
        const auto nt = size_t(dos.e_lfanew);
        if (!Read(nt, signature) || signature != IMAGE_NT_SIGNATURE || !Read(nt + sizeof(signature), file) ||
            file.Machine != IMAGE_FILE_MACHINE_AMD64 || !(file.Characteristics & IMAGE_FILE_DLL) ||
            !file.NumberOfSections || file.NumberOfSections > 96 || file.SizeOfOptionalHeader < sizeof(optional)) return false;
        const auto opt = nt + sizeof(signature) + sizeof(file);
        sections = opt + file.SizeOfOptionalHeader;
        if (!Read(opt, optional) || optional.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
            !optional.NumberOfRvaAndSizes || optional.SizeOfHeaders > length ||
            sections > length || size_t(file.NumberOfSections) * sizeof(IMAGE_SECTION_HEADER) > length - sections) return false;
        const auto& directory = optional.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
        IMAGE_EXPORT_DIRECTORY exports{};
        if (!directory.VirtualAddress || directory.Size < sizeof(exports) ||
            !Rva(directory.VirtualAddress, exports) || !exports.NumberOfNames || !exports.NumberOfFunctions ||
            !exports.AddressOfNames || !exports.AddressOfNameOrdinals || !exports.AddressOfFunctions ||
            Offset(exports.AddressOfNames, size_t(exports.NumberOfNames) * sizeof(DWORD)) == length ||
            Offset(exports.AddressOfNameOrdinals, size_t(exports.NumberOfNames) * sizeof(WORD)) == length ||
            Offset(exports.AddressOfFunctions, size_t(exports.NumberOfFunctions) * sizeof(DWORD)) == length) return false;
        uint64_t first = 0, end = exports.NumberOfNames;
        while (first < end) {
            const auto middle = first + (end - first) / 2;
            DWORD name{};
            if (!Rva(uint64_t(exports.AddressOfNames) + middle * sizeof(DWORD), name)) return false;
            int compare = 0;
            for (size_t i = 0; i < sizeof(query); ++i) {
                unsigned char ch{};
                if (!Rva(uint64_t(name) + i, ch)) return false;
                compare = int(ch) - int(static_cast<unsigned char>(query[i]));
                if (compare || !ch) break;
            }
            if (compare < 0) { first = middle + 1; continue; }
            if (compare > 0) { end = middle; continue; }
            WORD ordinal{};
            DWORD function{};
            if (!Rva(uint64_t(exports.AddressOfNameOrdinals) + middle * sizeof(WORD), ordinal) ||
                ordinal >= exports.NumberOfFunctions ||
                !Rva(uint64_t(exports.AddressOfFunctions) + uint64_t(ordinal) * sizeof(DWORD), function) || !function) return false;
            if (function >= directory.VirtualAddress &&
                uint64_t(function) < uint64_t(directory.VirtualAddress) + directory.Size) return false;
            return Offset(function, 1, true) != length;
        }
        return false;
    }
    bool IsExtension() { return HasExport(YR_EXTENSION_QUERY_EXPORT); }
};

inline bool IsExtension(const wchar_t* path, bool* startup = nullptr)
{
    if (startup) *startup = false;
    struct Mapping {
        HANDLE file = INVALID_HANDLE_VALUE, mapping = nullptr;
        void* view = nullptr;
        ~Mapping() {
            if (view) UnmapViewOfFile(view);
            if (mapping) CloseHandle(mapping);
            if (file != INVALID_HANDLE_VALUE) CloseHandle(file);
        }
    } mapped;
    mapped.file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    LARGE_INTEGER size{};
    if (mapped.file == INVALID_HANDLE_VALUE || !GetFileSizeEx(mapped.file, &size) ||
        size.QuadPart < sizeof(IMAGE_DOS_HEADER) || uint64_t(size.QuadPart) > SIZE_MAX) return false;
    mapped.mapping = CreateFileMappingW(mapped.file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (!mapped.mapping) return false;
    mapped.view = MapViewOfFile(mapped.mapping, FILE_MAP_READ, 0, 0, 0);
    if (!mapped.view) return false;
    Image image(mapped.view, size_t(size.QuadPart));
    if (startup) *startup = image.HasExport(YR_BOOTSTRAP_QUERY_EXPORT);
    return image.IsExtension();
}

inline const char* BesideExecutable(std::vector<std::wstring>& paths,
                                    std::vector<std::wstring>* startup = nullptr)
{
    std::wstring executable(512, L'\0');
    for (;;) {
        const auto size = GetModuleFileNameW(nullptr, executable.data(), DWORD(executable.size()));
        if (!size) return "Could not locate the native executable for extension discovery";
        if (size < executable.size()) { executable.resize(size); break; }
        if (executable.size() >= 32768) return "Native executable path is too long for extension discovery";
        executable.resize((std::min)(executable.size() * 2, size_t(32768)));
    }
    const auto slash = executable.find_last_of(L"\\/");
    if (slash == std::wstring::npos || executable.size() < 3 || executable[1] != L':' ||
        GetDriveTypeW(executable.substr(0, 3).c_str()) == DRIVE_REMOTE)
        return "Automatic native extension discovery requires a local executable directory";
    const auto directory = executable.substr(0, slash + 1);
    if (directory.find(L';') != std::wstring::npos) return "Automatic native extension paths cannot contain semicolons";
    WIN32_FIND_DATAW item{};
    const auto search = FindFirstFileW((directory + L"*.dll").c_str(), &item);
    if (search == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND ? nullptr : "Could not enumerate native extension candidates";
    struct Search { HANDLE handle; ~Search() { FindClose(handle); } } owner{search};
    do {
        if (item.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) continue;
        auto path = directory + item.cFileName;
        bool early = false;
        const bool normal = IsExtension(path.c_str(), startup ? &early : nullptr);
        if (early) startup->push_back(path);
        if (normal) paths.push_back(std::move(path));
    } while (FindNextFileW(search, &item));
    if (GetLastError() != ERROR_NO_MORE_FILES) return "Could not finish native extension discovery";
    const auto less = [](const auto& a, const auto& b) {
        const auto order = CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE);
        return order == CSTR_EQUAL ? a < b : order == CSTR_LESS_THAN;
    };
    std::sort(paths.begin(), paths.end(), less);
    if (startup) std::sort(startup->begin(), startup->end(), less);
    return nullptr;
}
} // namespace GameExtensions::Discovery
