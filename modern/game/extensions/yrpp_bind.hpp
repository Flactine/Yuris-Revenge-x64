// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_services.hpp"
#include "settlement_api.h"
#include <cstring>

// Include yrpp_catalog.hpp for all declarations. Contract metadata stores
// no live providers. All lookups are explicit and only valid during connect.
namespace YRpp::Services {
enum class Role { Host, Extension, Settlement };
template<class T> struct Contract;
template<auto Field> struct Member;

namespace Detail {
using YRpp::Detail::CanPublish;
template<class T>
bool Compatible(const void* table,uint32_t bytes,bool publishing) noexcept {
    using C=Contract<T>;
    static_assert(std::is_standard_layout_v<T> && std::is_trivially_copyable_v<T>);
    if (!table || !bytes || bytes>sizeof(T)) return false;
    // Read only the advertised prefix. Some legacy tables start with a
    // function pointer, not a size. Never interpret the pointer as a length.
    if constexpr (C::sized) {
        if (bytes<sizeof(uint32_t)) return false;
        uint32_t actual{};
        std::memcpy(&actual,table,sizeof(actual));
        if (actual<bytes || (publishing && actual!=bytes)) return false;
    }
    if constexpr (C::versioned) {
        if (bytes<2*sizeof(uint32_t)) return false;
        uint32_t semantics{};
        std::memcpy(&semantics,static_cast<const unsigned char*>(table)+sizeof(uint32_t),sizeof(semantics));
        if (semantics!=1) return false;
    }
    return true;
}
template<class T>
const void* Lookup(const YR_ServicesV1* s,uint32_t bytes) noexcept {
    using C=Contract<T>;
    if constexpr (C::role==Role::Settlement) return nullptr;
    auto* result=YRpp::Detail::Query(s,C::id,C::version,bytes);
    return Compatible<T>(result,bytes,false)?result:nullptr;
}
} // namespace Detail

// Full table only. Always check the optional callbacks before calling.
template<class T>
const T* Find(const YR_ServicesV1* s) noexcept {
    return static_cast<const T*>(Detail::Lookup<T>(s,sizeof(T)));
}

// Request precisely the prefix through this slot. Return only the callback,
// not a pointer to a possibly truncated table. Clear on disconnect.
template<auto Field>
auto Callback(const YR_ServicesV1* s) noexcept {
    using M=Member<Field>;
    using F=typename M::Function;
    static_assert(std::is_pointer_v<F> && std::is_function_v<std::remove_pointer_t<F>>);
    F fn{};
    auto* p=Detail::Lookup<typename M::Table>(s,M::offset+sizeof(F));
    if (p) std::memcpy(&fn,static_cast<const unsigned char*>(p)+M::offset,sizeof(fn));
    return fn;
}

// The published object must remain immutable and alive through disconnect.
template<class T> requires (Contract<T>::role==Role::Extension)
bool Publish(const YR_ServicesV1* s,const T& table) noexcept {
    using C=Contract<T>;
    return Detail::Compatible<T>(&table,sizeof(T),true)
        && YRpp::Detail::Register(s,C::id,C::version,&table,sizeof(T));
}
template<class T> bool Publish(const YR_ServicesV1*,const T&&)=delete;

// Settlement is indexed per provider and aggregated by the host alone.
inline bool PublishSettlement(const YR_ServicesV1* s,const char* provider,
                              const YR_SettlementEventsV1& table) noexcept {
    constexpr size_t n=sizeof(YR_SETTLEMENT_PROVIDER_PREFIX)-1;
    if (!provider || std::strncmp(provider,YR_SETTLEMENT_PROVIDER_PREFIX,n)
        || !provider[n] || table.struct_size!=sizeof(table)
        || (!table.try_escape && !table.price_experience)) return false;
    return YRpp::Detail::Register(s,provider,1,&table,sizeof(table));
}
inline bool PublishSettlement(const YR_ServicesV1*,const char*,const YR_SettlementEventsV1&&)=delete;
} // namespace YRpp::Services
