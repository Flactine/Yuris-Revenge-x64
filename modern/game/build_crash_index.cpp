// SPDX-License-Identifier: GPL-3.0-or-later
// Build host only. DIA is shipped with Visual Studio, never loaded by the game.
#define NOMINMAX
#include "../crash_index.h"
#include <dia2.h>
#include <wrl/client.h>
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {
using Microsoft::WRL::ComPtr;
using namespace CrashIndex;

void Check(HRESULT hr)
{
    if (FAILED(hr)) throw hr;
}

struct Text {
    BSTR data{};
    ~Text() { SysFreeString(data); }
    std::string Name(bool file) const {
        if (!data) return {};
        const wchar_t* begin = data;
        if (file) {
            for (auto p = data; *p; ++p)
                if (*p == L'/' || *p == L'\\') begin = p + 1;
        }
        char text[1024]{};
        if (!WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, begin, -1, text, sizeof(text), nullptr, nullptr) ||
            std::strpbrk(text, "\\\r\n") || std::strstr(text, ":/")) return {};
        return text;
    }
};

struct Index {
    std::vector<Function> functions;
    std::vector<Line> lines;
    std::vector<File> files;
    std::string strings;
    std::unordered_map<std::string, DWORD> names;
    std::unordered_map<DWORD, WORD> sources;

    DWORD Intern(const std::string& name) {
        auto [it, added] = names.emplace(name, DWORD(strings.size()));
        if (added) strings.append(name).push_back(0);
        return it->second;
    }

    WORD Source(IDiaLineNumber* line) {
        DWORD id{};
        if (line->get_sourceFileId(&id) != S_OK) return USHRT_MAX;
        if (const auto it = sources.find(id); it != sources.end()) return it->second;
        ComPtr<IDiaSourceFile> src;
        Text path;
        if (line->get_sourceFile(&src) != S_OK || src->get_fileName(&path.data) != S_OK) return USHRT_MAX;
        auto name = path.Name(true);
        if (name.empty() || files.size() >= USHRT_MAX) return USHRT_MAX;
        File file{Intern(name)};
        const auto slot = WORD(files.size());
        files.push_back(file);
        sources.emplace(id, slot);
        return slot;
    }

    void Add(IDiaSession* session, IDiaSymbol* fn) {
        DWORD start{};
        ULONGLONG length{};
        Text name;
        if (fn->get_relativeVirtualAddress(&start) != S_OK || !start ||
            fn->get_length(&length) != S_OK || !length || length > MAXDWORD - start ||
            fn->get_name(&name.data) != S_OK) return;
        auto text = name.Name(false);
        if (text.empty()) return;
        functions.push_back({start, DWORD(length), Intern(text)});
        ComPtr<IDiaEnumLineNumbers> locations;
        if (session->findLinesByRVA(start, DWORD(length), &locations) != S_OK) return;
        ComPtr<IDiaLineNumber> row;
        ULONG count{};
        while (locations->Next(1, &row, &count) == S_OK) {
            DWORD at{}, size{}, number{};
            if (row->get_relativeVirtualAddress(&at) != S_OK || at < start || at - start >= length ||
                row->get_length(&size) != S_OK || !size || size > USHRT_MAX ||
                row->get_lineNumber(&number) != S_OK || !number || number >= 0xf00000) continue;
            const auto slot = Source(row.Get());
            if (slot != USHRT_MAX) lines.push_back({at, WORD(size), slot, number});
        }
    }

    void Read(IDiaSession* session) {
        ComPtr<IDiaSymbol> global;
        Check(session->get_globalScope(&global));
        ComPtr<IDiaEnumSymbols> units;
        Check(global->findChildren(SymTagCompiland, nullptr, nsNone, &units));
        ComPtr<IDiaSymbol> unit;
        ULONG count{};
        while (units->Next(1, &unit, &count) == S_OK) {
            ComPtr<IDiaEnumSymbols> list;
            if (unit->findChildren(SymTagFunction, nullptr, nsNone, &list) != S_OK) continue;
            ComPtr<IDiaSymbol> fn;
            while (list->Next(1, &fn, &count) == S_OK) Add(session, fn.Get());
        }
        if (functions.empty() || lines.empty()) throw std::runtime_error("missing private functions or line data");
        // ICF can map multiple functions to the same instructions. Use one
        // consistent representative, just as an address lookup in the PDB does.
        const auto order = [](const auto& a, const auto& b) { return a.start < b.start; };
        const auto same = [](const auto& a, const auto& b) { return a.start == b.start; };
        std::stable_sort(functions.begin(), functions.end(), order);
        functions.erase(std::unique(functions.begin(), functions.end(), same), functions.end());
        std::stable_sort(lines.begin(), lines.end(), order);
        lines.erase(std::unique(lines.begin(), lines.end(), same), lines.end());
    }

    void Embed(const wchar_t* image, Identity id) {
        Header header{Version, id, DWORD(functions.size()), DWORD(lines.size()), DWORD(files.size()), DWORD(strings.size())};
        std::vector<BYTE> buffer;
        auto add = [&](const void* ptr, size_t n) {
            auto data = static_cast<const BYTE*>(ptr);
            buffer.insert(buffer.end(), data, data + n);
        };
        add(&header, sizeof(header));
        add(functions.data(), functions.size() * sizeof(Function));
        add(lines.data(), lines.size() * sizeof(Line));
        add(files.data(), files.size() * sizeof(File));
        add(strings.data(), strings.size());
        if (buffer.size() > MAXDWORD) throw std::runtime_error("index too large");
        HANDLE update = BeginUpdateResourceW(image, FALSE);
        if (!update) throw std::runtime_error("cannot open image for resource update");
        const BOOL written = UpdateResourceW(update, MAKEINTRESOURCEW(10), Resource, 0, buffer.data(), DWORD(buffer.size()));
        if (!EndUpdateResourceW(update, !written) || !written) throw std::runtime_error("resource update failed");
        auto module = LoadLibraryExW(image, nullptr, DONT_RESOLVE_DLL_REFERENCES);
        if (!module || !Resolve(module, functions.front().start).function)
            throw std::runtime_error("embedded lookup failed");
        FreeLibrary(module);
        std::printf("Crash index: %u functions, %u locations, %u files, %zu bytes\n",
                    header.functions, header.lines, header.files, buffer.size());
    }
};
}

int wmain(int argc, wchar_t** argv)
{
    if (argc != 5) return 2;
    if (_wcsicmp(argv[4], L"Release") && _wcsicmp(argv[4], L"RelWithDebInfo")) return 0;
    try {
        Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        auto dll = LoadLibraryExW(argv[1], nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
        auto factory = dll ? reinterpret_cast<decltype(&DllGetClassObject)>(GetProcAddress(dll, "DllGetClassObject")) : nullptr;
        if (!factory) throw std::runtime_error("DIA SDK unavailable");
        ComPtr<IClassFactory> creator;
        Check(factory(__uuidof(DiaSource), IID_PPV_ARGS(&creator)));
        ComPtr<IDiaDataSource> data;
        Check(creator->CreateInstance(nullptr, IID_PPV_ARGS(&data)));
        Identity id{};
        auto module = LoadLibraryExW(argv[2], nullptr, DONT_RESOLVE_DLL_REFERENCES);
        if (!module || !Identify(module, id)) throw std::runtime_error("missing image PDB identity");
        FreeLibrary(module);
        Check(data->loadAndValidateDataFromPdb(argv[3], &id.guid, 0, id.age));
        ComPtr<IDiaSession> session;
        Check(data->openSession(&session));
        Index index;
        index.Read(session.Get());
        index.Embed(argv[2], id);
        return 0;
    } catch (HRESULT hr) {
        std::fprintf(stderr, "Crash index: DIA error %08lX\n", hr);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Crash index: %s (Win32 %lu)\n", e.what(), GetLastError());
    }
    return 1;
}
