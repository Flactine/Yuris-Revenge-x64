// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <cstring>

namespace GameExtensions::RulePrefix {
template<class T,class Lookup>
T Query(Lookup lookup) {
    constexpr uint32_t header=2*sizeof(uint32_t);
    const auto* api=static_cast<const T*>(lookup(header));
    T result{};
    if (!api || api->struct_size<header || api->semantics!=1) return result;
    const auto bytes=api->struct_size<sizeof(T) ? api->struct_size : uint32_t(sizeof(T));
    const auto size=uint32_t(bytes-(bytes-header)%sizeof(void*));
    if (size>header && lookup(size)==api) std::memcpy(&result,api,size);
    return result;
}
}
