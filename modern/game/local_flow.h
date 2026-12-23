// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

namespace YR::Navigation {
// Reverse integration in a strip. Each forward edge advances one row
// towards the goal, so a single pass is sufficient (no heap or flood).
// Costs are in thousandths, including the FORWARD facing surcharge.
struct LocalFlow {
    static constexpr int Depth=64, Radius=4, Threshold=4;
    static constexpr unsigned Infinite=65535;
    static_assert(Depth*1008 < Infinite);
    struct Key {
        std::uint64_t generation;
        int frame, house, speed, zone, height, x, y, facing;
        bool operator==(const Key&) const = default;
    };
    struct Demand {
        Key key{};
        std::uint64_t origins{};
        int count{};
    };
    struct Node {
        std::uint16_t cost;
        std::int8_t step;
        bool direct;
    };
    static constexpr Node Missing{Infinite,0,false};
    Demand demand[16]{};
    Key active{};
    bool ready=false;
    int built=0;
    Node rows[Depth+1][2*Radius+3]{};

    // At most one field per frame. Hash collisions can only delay adoption.
    bool Request(const Key& k, int depth, int offset) {
        if (depth<1 || depth>Depth || offset < -Radius || offset>Radius ||
            offset < -depth || offset>depth) return false;
        if (ready && active.frame==k.frame)
            return active==k;
        const unsigned slot=(unsigned(k.x)*13u+unsigned(k.y)*7u+unsigned(k.house)) & 15;
        auto& d=demand[slot];
        if (d.key!=k) d={k,0,0};
        const auto bit=std::uint64_t{1} << ((depth*17u+unsigned(offset))&63);
        if (d.origins&bit) return false;
        d.origins|=bit;
        if (++d.count<Threshold) return false;
        active=k;
        ready=true;
        built=0;
        rows[0][Radius+1]={0,0,true};
        return true;
    }
    const Node& At(int depth,int offset) const {
        if (!ready || depth<0 || depth>built || offset < -Radius || offset>Radius ||
            offset < -depth || offset>depth) return Missing;
        return rows[depth][Radius+1+offset];
    }

    // The two sentinel cells close the strip. Never read an unbuilt row.
    // open() reads static terrain only. Occupancy belongs to the requester.
    template<class Open>
    int Extend(int depth, const unsigned (&edge)[3], Open open) {
        if (!ready || depth>Depth) return 0;
        int sampled=0;
        while (built<depth) {
            const int n=++built;
            const int w=n<Radius ? n : Radius;
            auto* prev=&rows[n-1][Radius+1];
            auto* row=&rows[n][Radius+1];
            row[-w-1]=row[w+1]=Missing;
            for (int t=-w; t<=w; ++t) {
                row[t]=Missing;
                ++sampled;
                if (!open(n,t)) continue;
                const int toward=(t<0)-(t>0);
                const auto cost=[&](int s) {
                    const int u=t+s;
                    if (u<=-n || u>=n) return Infinite;
                    return unsigned(prev[u].cost)+edge[s+1];
                };
                int best=toward;
                unsigned value=cost(best);
                for (int s=-1;s<=1;++s) {
                    const unsigned v=cost(s);
                    if (v<value) { value=v; best=s; }
                }
                if (value<Infinite)
                    row[t]={std::uint16_t(value),std::int8_t(best),
                            best==toward && prev[t+best].direct};
            }
        }
        return sampled;
    }
};
inline LocalFlow flow;
}
