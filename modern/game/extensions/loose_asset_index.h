// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "unicode_text.h"
#include <atomic>
#include <memory>
#include <set>
class CCINIClass;
namespace GameExtensions::LooseAssets {
void MountArchives();
void Configure(CCINIClass&,bool first);
struct Less {
    using is_transparent=void;
    bool operator()(std::wstring_view a,std::wstring_view b) const {
        return CompareStringOrdinal(a.data(),int(a.size()),b.data(),int(b.size()),TRUE)==CSTR_LESS_THAN;
    }
};
struct Index {
    std::wstring directory;
    std::set<std::wstring,Less> names;
    bool blocks(const char* name) const {
        if (!name || !*name || directory.empty()) return false;
        wchar_t local[MAX_PATH];
        std::wstring longPath;
        const wchar_t* input=local;
        if (!YR::Unicode::Decode(name,-1,local,MAX_PATH)) {
            if (GetLastError()!=ERROR_INSUFFICIENT_BUFFER) return false;
            longPath=YR::Unicode::Wide(name);
            input=longPath.c_str();
        }
        const std::wstring_view path(input);
        const auto base=path.substr(path.find_last_of(L"\\/:")+1);
        if (base.empty() || !names.contains(base)) return false;
        // A matching basename can be in an alternate working directory.
        // Resolve only listed candidates, using the same decoding as Open.
        wchar_t resolved[MAX_PATH];
        auto n=GetFullPathNameW(input,MAX_PATH,resolved,nullptr);
        std::wstring full;
        const wchar_t* result=resolved;
        if (n>=MAX_PATH) {
            if (n>32768) return false;
            full.resize(n);
            n=GetFullPathNameW(input,n,full.data(),nullptr);
            if (n>=full.size()) return false;
            result=full.c_str();
        }
        return n==directory.size()+base.size() &&
            CompareStringOrdinal(result,int(directory.size()),directory.data(),int(directory.size()),TRUE)==CSTR_EQUAL;
    }
};
// Async audio reads must not retain DLL callbacks across unload. Publish an
// immutable host-owned snapshot only on a change of the global rule layer.
inline std::atomic<bool> active{};
inline std::atomic<std::shared_ptr<const Index>> current;
inline void Publish(std::shared_ptr<const Index> next={})
{
    const bool enabled=next && !next->names.empty();
    current.store(enabled ? std::move(next) : nullptr);
    active.store(enabled);
}
inline bool Blocked(const char* name) noexcept
{
    if (!active.load(std::memory_order_relaxed)) return false;
    auto index=current.load();
    try { return index && index->blocks(name); } catch (...) { return false; }
}
}
