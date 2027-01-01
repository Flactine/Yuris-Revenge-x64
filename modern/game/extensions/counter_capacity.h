// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>
#include "counter_policy.h"
namespace counter_capacity {
using Entries=std::map<std::string,YR_CounterValueV1,std::less<>>;
inline constexpr std::uint32_t limit=65536;

// The map keeps iterators stable across insertions. Reverse order also
// handles multiple writes to a key first created by the current edit.
struct Writes {
    struct Undo { Entries::iterator row; YR_CounterValueV1 before; int role; bool added; };
    static constexpr unsigned local=8; // magazine, dock, wakeup, clock and one debit
    Undo first[local];
    std::vector<Undo> overflow;
    size_t count=0;
    bool active=false;
    Undo& slot(size_t index) { return index<local ? first[index] : overflow[index-local]; }
    void finish() { count=0; active=false; }
    template<class Book,class Track>
    void cancel(Book book,Track track) {
        while (count) {
            const auto& u=slot(--count);
            track(u.role,u.row->first.c_str(),u.row->second.extra,u.before.extra);
            if (u.added) book(u.role).erase(u.row);
            else u.row->second=u.before;
        }
        finish();
    }
};
inline bool write(Entries& entries,const char* key,const YR_CounterValueV1& value,
                  int role,Writes* writes,int32_t* previous=nullptr) {
    const auto pos=entries.lower_bound(key);
    const bool add=pos==entries.end() || pos->first!=key;
    if (add && entries.size()>=limit) return false;
    // Allocate undo storage before mutating either ledger.
    if (writes && writes->active && writes->count>=Writes::local+writes->overflow.size())
        writes->overflow.emplace_back();
    const auto row=add ? entries.emplace_hint(pos,key,YR_CounterValueV1{}) : pos;
    if (previous) *previous=row->second.extra;
    if (writes && writes->active) {
        writes->slot(writes->count++)={row,row->second,role,add};
    }
    row->second=value;
    return true;
}
template<class Read> double current(Read read) {
    double value=0.;
    return read(value) && std::isfinite(value) ? (std::max)(0.,value) : 0.;
}
}
