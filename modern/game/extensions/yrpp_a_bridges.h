// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <map>
#include <vector>

namespace GameExtensions::Modules {
// Derived only. Each native insert contributes its index once, in native
// order. Passability is read from the connection, never duplicated.
class BridgeLookup {
    using Rows=std::map<int,std::vector<int>>;
    Rows vertical,horizontal;
    const void* source{};
    int indexed{};
public:
    void Reset(const void* connections=nullptr) noexcept {
        source=connections;
        indexed=0;
        vertical.clear();
        horizontal.clear();
    }
    template<class List> void Appended(const List& connections) noexcept {
        if (source!=&connections || indexed+1!=connections.Count()) return;
        const auto& c=connections[indexed];
        try {
            if (!c.Type) {
                if (c.From.X==c.To.X) vertical[c.From.X].push_back(indexed);
                else horizontal[c.From.Y].push_back(indexed);
            }
            ++indexed;
        } catch (...) { Reset(); }
    }
    template<class List> bool Find(const List& connections,int x,int y,int distance,int start,int& out) const noexcept {
        if (source!=&connections || indexed!=connections.Count() || unsigned(distance)>16 || start<0) return false;
        int first=indexed;
        // At most 33 nearby axis keys per direction. Search only the suffix
        // starting at the caller's cursor, retaining the lowest matching ID.
        auto search=[&](const Rows& rows,int axis,int along,bool v) {
            for (auto line=rows.lower_bound(axis-distance);line!=rows.end() && line->first<=axis+distance;++line) {
                const auto& ids=line->second;
                for (auto p=std::lower_bound(ids.begin(),ids.end(),start);p!=ids.end() && *p<first;++p) {
                    const auto& c=connections[*p];
                    if (along>=(v?c.From.Y:c.From.X) && along<=(v?c.To.Y:c.To.X)) {
                        first=*p;
                        break;
                    }
                }
            }
        };
        search(vertical,x,y,true);
        if (first!=start) search(horizontal,y,x,false);
        out=first==indexed ? -1 : first;
        return true;
    }
};
inline BridgeLookup bridges;
}
