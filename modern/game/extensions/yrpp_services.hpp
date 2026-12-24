// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "extension.h"
#include "ini_keys.h"
#include <type_traits>

namespace YRpp {
// The registry itself is borrowed only during connect. The resulting
// service/function pointers may be used until disconnect on the game thread.
inline bool CanQuery(const YR_ServicesV1* registry) noexcept {
    return registry && registry->struct_size>=offsetof(YR_ServicesV1,find)+sizeof(registry->find)
        && registry->abi_version==YR_SERVICES_ABI_V1 && registry->find;
}

namespace Detail {
// Both the flat API and the generated catalogue borrow the same registry.
// A failed registry call never yields a usable pointer.
inline const void* Query(const YR_ServicesV1* s,const char* id,uint32_t version,uint32_t bytes) noexcept {
    if (!CanQuery(s) || !id || !*id || !version || !bytes) return nullptr;
    try { return s->find(s->context,id,version,bytes); }
    catch (...) { return nullptr; }
}
inline bool CanPublish(const YR_ServicesV1* s) noexcept {
    return s && s->struct_size>=offsetof(YR_ServicesV1,publish)+sizeof(s->publish)
        && s->abi_version==YR_SERVICES_ABI_V1 && s->publish;
}
inline bool Register(const YR_ServicesV1* s,const char* id,uint32_t version,const void* data,uint32_t bytes) noexcept {
    if (!CanPublish(s) || !id || !*id || !version || !data || !bytes)
        return false;
    try { return s->publish(s->context,id,version,data,bytes)==0; }
    catch (...) { return false; }
}
} // namespace Detail

// For flat v1 prefixes with a leading size. For an appended callback pass
// its complete prefix size, and always check that the callback exists.
template<class Table>
const Table* FindV1(const YR_ServicesV1* registry,const char* id,uint32_t bytes=sizeof(Table)) noexcept {
    static_assert(std::is_standard_layout_v<Table> && offsetof(Table,struct_size)==0);
    if (bytes<sizeof(uint32_t) || bytes>sizeof(Table)) return nullptr;
    const auto* table=static_cast<const Table*>(Detail::Query(registry,id,1,bytes));
    return table && table->struct_size>=bytes ? table : nullptr;
}

inline YR_ListEntriesV1 IniKeys(const YR_ServicesV1* registry) noexcept {
    const auto* api=FindV1<YR_IniKeysV1>(registry,YR_INI_KEYS_SERVICE);
    return api ? api->keys : nullptr;
}
} // namespace YRpp
