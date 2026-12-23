// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "map_limits.h"
#include "bank_path.h"

namespace YR::BankPath {
// A missing bit means unknown or water. This index can reject dry
// chords, never authorize a move. No unit data or map pointers.
class DryIndex {
    static constexpr int Side=MapLimits::Pitch;
    std::array<std::uint64_t,Side*Side/64> dry{};
public:
    void Clear() { dry.fill(0); }
    void Set(int x,int y,bool water) {
        if (unsigned(x)>=Side || unsigned(y)>=Side) return;
        auto& word=dry[(y*Side+x)/64];
        const auto bit=std::uint64_t{1}<<(x&63);
        if (water) word&=~bit;
        else word|=bit;
    }
    bool Dry(int x,int y) const {
        return unsigned(x)<Side && unsigned(y)<Side &&
            (dry[(y*Side+x)/64] & (std::uint64_t{1}<<(x&63)));
    }
    // Unknown samples force the original live check, including radar bounds.
    bool AllDry(int x,int y,int dx,int dy,int span) const {
        for (int i=1;i<span;++i)
            if (!Dry(x+Offset(dx,i,span),y+Offset(dy,i,span))) return false;
        return true;
    }
    static int Offset(int delta,int i,int span) {
        return (delta*i+(delta<0 ? -span/2 : span/2))/span;
    }
};
inline DryIndex banks;

struct Rate {
    float speed{};
    int cost{};
    void Set(float value,bool hover) {
        speed=value;
        cost=hover && speed>0 ? 256 : Step(speed);
    }
    int Read(float live,bool hover) const {
        if (speed==live) return cost;
        return hover && live>0 ? 256 : Step(live);
    }
};
template<int Lands>
struct Rates {
    Rate amphibious[Lands]{}, hover[Lands]{};
};
template<int Lands> inline Rates<Lands> rates;
}
