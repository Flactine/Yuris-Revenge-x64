// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include "counter_policy.h"
namespace counter_capacity {
using Entries=std::map<std::string,YR_CounterValueV1,std::less<>>;
inline constexpr std::uint32_t limit=65536;

// A denied two-meter shot must give back its newly allocated first slot.
// Preserve pre-existing meters, including those at the exact table limit.
inline bool write(Entries& entries,const char* key,const YR_CounterValueV1& value,
                  bool shot,const std::string*& first) {
    const auto pos=entries.lower_bound(key);
    if (pos!=entries.end() && pos->first==key) {
        pos->second=value;
        return true;
    }
    if (entries.size()>=limit) return false;
    const auto added=entries.emplace_hint(pos,key,value);
    if (shot && !first) first=&added->first;
    return true;
}
inline void rollback(Entries& entries,const std::string*& first) {
    if (!first) return;
    const auto pos=entries.find(*first);
    first=nullptr;
    if (pos!=entries.end()) entries.erase(pos);
}
template<class Read> double current(Read read) {
    double value=0.;
    return read(value) && std::isfinite(value) ? (std::max)(0.,value) : 0.;
}
}
