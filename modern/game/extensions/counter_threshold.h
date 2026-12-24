// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "counter_slots.h"

namespace GameExtensions::Counters {
inline bool Reached(const YR_CounterSlotsV1& slots,double total,double need,bool explicitTarget) noexcept {
    if (!(need>0)) return false;
    if (slots.struct_size>=sizeof(YR_ThresholdPolicyV1)) {
        const auto decide=reinterpret_cast<const YR_ThresholdPolicyV1&>(slots).reached;
        if (decide) try {
            const int result=decide(total,need,explicitTarget);
            if (unsigned(result)<=1) return result!=0;
        } catch (...) {}
    }
    return total>=need;
}
}
