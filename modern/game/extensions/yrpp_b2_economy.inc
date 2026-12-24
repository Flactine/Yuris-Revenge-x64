// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b_native.h"
#include <cfloat>

namespace GameExtensions::Battle::Economy {
inline int Query(int kind,int index,int type,int original=0,
                 const HouseClass* owner=nullptr,const AbstractClass* actor=nullptr) noexcept {
    const bool storage=kind==YR_B_ECON_STORAGE;
    const int initial=storage ? original : 0;
    if (index<0 || !Enabled(YR_B_ECONOMY)) return initial;
    auto event=Native(YR_B_ECONOMY,initial,owner,actor);
    event.kind=kind;
    event.type_index=index;
    event.instance=type;
    if (kind==YR_B_ECON_REPAIR) event.position.x=original;
    return Reduce(event,0,storage ? 3 : 1);
}

inline int Repair(int raw,int strength,int step,double fraction,int fallback) noexcept {
    if (step<=0 || raw<0 || strength<=0 || !(fraction>=0.)) return fallback;
    const double steps=strength>step ? double(strength)/step : 1.;
    const double cost=raw/steps*fraction;
    return cost>=0. && cost<=INT32_MAX ? (cost<1. ? 1 : int(cost)) : fallback;
}

inline int RepairQuote(int index,int type,int raw,int strength,int step,double fraction,int fallback) noexcept {
    const int initial=Repair(raw,strength,step,fraction,fallback);
    if (!Enabled(YR_B_UNIT_RULE)) return initial;
    auto e=Native(YR_B_UNIT_RULE,initial);
    e.kind=YR_B_RULE_REPAIR;
    e.type_index=index;
    e.instance=type;
    e.data.unit_rule={1,INT32_MAX,raw,strength,double(step),fraction};
    return Reduce(e,1,INT32_MAX);
}

// StorageClass computes the balance in float. A slot conversion must
// preserve the represented credit value, including fractional bails.
// On failure leave BOTH arguments untouched so the original deposit runs once.
inline bool Convert(int& slot,float& amount,int target,int from,int to,float multiplier=1.f) noexcept {
    if (unsigned(slot)>3 || unsigned(target)>3 || target==slot ||
        !(amount>0.f) || from<=0 || to<=0) return false;
    const double value=double(amount)*from;
    if (!(value<=INT32_MAX)) return false;
    const float converted=float(value/to);
    if (!(converted>0.f) || converted*to!=amount*from ||
        (to*multiplier)*converted!=(from*multiplier)*amount) return false;
    slot=target;
    amount=converted;
    return true;
}

inline int Radius(int scan,int distance,int cellWidth) noexcept {
    if (scan<1 || distance<1 || cellWidth<1) return 0;
    // ScanForTiberium uses an exclusive upper bound. Include one cell
    // for the offset of the miner within its current tile.
    const int64_t limit=int64_t(distance)/cellWidth+2;
    return limit<scan ? int(limit) : scan;
}
inline bool Nearer(int candidate,int previous) noexcept {
    return candidate>=0 && candidate<previous;
}
}
