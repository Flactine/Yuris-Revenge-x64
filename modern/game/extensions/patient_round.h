// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b3_plans.h"
#include <bit>
namespace GameExtensions::Units {
// One hive has at most 64 worker slots. Round-local counts, no object
// references or saved reservations. At most half full, no heap or erases.
struct PatientRound {
    struct Entry { uint32_t id,count; };
    Entry entries[128]{};
    static unsigned PopSlot(uint64_t& mask) {
        const auto slot=std::countr_zero(mask);
        mask&=mask-1;
        return slot;
    }
    Entry& Find(uint32_t id) {
        unsigned slot=(id*2654435761u)>>25;
        // Probe only collisions in the fixed table, not the assignment list.
        while (entries[slot].count && entries[slot].id!=id) slot=(slot+1)&127;
        return entries[slot];
    }
    void Assign(uint32_t id) {
        auto& e=Find(id);
        e.id=id;
        ++e.count;
    }
    YR_PatientV1 Fact(uint32_t id,int strength,int maximum,int dx,int dy) {
        return {Find(id).count,id,double(strength)/maximum,
            uint64_t(int64_t(dx)*dx)+uint64_t(int64_t(dy)*dy)};
    }
};
}
