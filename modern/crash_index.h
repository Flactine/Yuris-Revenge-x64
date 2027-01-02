// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <windows.h>
#include <cstdint>
#include <cstring>

// Shared by the build tool and the crash reader. All RVAs are relative to
// one linked image. No absolute paths, symbols for data, or source contents.
namespace CrashIndex {
inline constexpr wchar_t Resource[] = L"YR_CRASH_INDEX";
inline constexpr DWORD Version = 0x31524959; // YIR1
struct Identity { DWORD signature; GUID guid; DWORD age; };
struct Header {
    DWORD version;
    Identity pdb;
    DWORD functions, lines, files, bytes;
};
struct Function { DWORD start, size, name; };
struct Line { DWORD start; WORD size, file; DWORD number; };
struct File { DWORD name; };
struct Site {
    const char* function{};
    DWORD displacement{};
    const char* file{};
    DWORD line{};
};

inline bool Identify(HMODULE module, Identity& id)
{
    const auto base = reinterpret_cast<ULONG_PTR>(module);
    const auto read = [base](DWORD rva, void* data, SIZE_T length) {
        return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(base + rva),
                                 data, length, nullptr) != FALSE;
    };
    IMAGE_DOS_HEADER dos{};
    IMAGE_NT_HEADERS64 nt{};
    if (!base || !read(0, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE ||
        dos.e_lfanew < 0 || dos.e_lfanew > 1024 * 1024 || !read(dos.e_lfanew, &nt, sizeof(nt)) ||
        nt.Signature != IMAGE_NT_SIGNATURE || nt.OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt.OptionalHeader.NumberOfRvaAndSizes <= IMAGE_DIRECTORY_ENTRY_DEBUG) return false;
    const auto& dir = nt.OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    const auto size = nt.OptionalHeader.SizeOfImage;
    if (dir.VirtualAddress >= size || dir.Size > size - dir.VirtualAddress) return false;
    for (DWORD i = 0; i < dir.Size / sizeof(IMAGE_DEBUG_DIRECTORY) && i < 16; ++i) {
        IMAGE_DEBUG_DIRECTORY entry{};
        if (read(dir.VirtualAddress + i * sizeof(entry), &entry, sizeof(entry)) &&
            entry.Type == IMAGE_DEBUG_TYPE_CODEVIEW && entry.SizeOfData >= sizeof(id) &&
            entry.AddressOfRawData < size && sizeof(id) <= size - entry.AddressOfRawData &&
            read(entry.AddressOfRawData, &id, sizeof(id)) && id.signature == 0x53445352) return true;
    }
    return false;
}

// Never guess the nearest symbol across padding, data or a discarded range.
template<class T>
const T* Find(const T* rows, DWORD count, DWORD rva)
{
    DWORD first = 0;
    while (first < count) {
        const DWORD mid = first + (count - first) / 2;
        if (rows[mid].start <= rva) first = mid + 1;
        else count = mid;
    }
    if (!first) return nullptr;
    auto& row = rows[first - 1];
    return rva - row.start < row.size ? &row : nullptr;
}

inline Site Lookup(const Header* h, DWORD size, const Identity& id, DWORD rva)
{
    Site result{};
    if (!h || size < sizeof(Header) || h->version != Version || std::memcmp(&h->pdb, &id, sizeof(id)) ||
        sizeof(Header) + sizeof(Function) * h->functions + sizeof(Line) * h->lines +
        sizeof(File) * h->files + h->bytes != size) return result;
    const auto* functions = reinterpret_cast<const Function*>(h + 1);
    const auto* lines = reinterpret_cast<const Line*>(functions + h->functions);
    const auto* files = reinterpret_cast<const File*>(lines + h->lines);
    const auto* strings = reinterpret_cast<const char*>(files + h->files);
    const auto text = [&](DWORD at) -> const char* {
        if (at >= h->bytes || !strings[at]) return nullptr;
        const auto n = h->bytes - at;
        return std::memchr(strings + at, 0, n < 1024 ? n : 1024) ? strings + at : nullptr;
    };
    const auto* fn = Find(functions, h->functions, rva);
    if (!fn || !(result.function = text(fn->name))) return {};
    result.displacement = rva - fn->start;
    const auto* line = Find(lines, h->lines, rva);
    if (line && line->start >= fn->start && line->file < h->files && line->number) {
        const auto& file = files[line->file];
        result.file = text(file.name);
        result.line = line->number;
    }
    return result;
}

inline Site Resolve(HMODULE module, DWORD rva)
{
    const auto resource = FindResourceW(module, Resource, MAKEINTRESOURCEW(10));
    Identity id{};
    if (!resource || !Identify(module, id)) return {};
    const auto* data = static_cast<const Header*>(LockResource(LoadResource(module, resource)));
    return Lookup(data, SizeofResource(module, resource), id, rva);
}
} // namespace CrashIndex
