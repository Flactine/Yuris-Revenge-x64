// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_actions_api.h"

namespace GameExtensions::ActionChoices {
constexpr bool WakeDue(int frame,int period) noexcept {
    return period>0 && frame%period==0;
}
constexpr unsigned LossFlags(unsigned defaults,unsigned flags) noexcept {
    return (flags&YR_LOSS_REPLACE_FLAGS ? 0u : defaults) | (flags&15u);
}
// Count duplicates against the manager's existing scratch counts. Inspect
// only this carrier's configured bays, once per due replacement.
template<class Slots,class Counts>
int Missing(const Slots& slots,Counts& live,unsigned flags) noexcept {
    int selected=-1;
    for (int id:slots) {
        if (id==-1) break;
        auto& available=live.find(id)->second;
        if (available) { --available; continue; }
        selected=id;
        if (!(flags&YR_SPAWN_LAST_MISSING)) break;
    }
    return selected;
}
constexpr int LocalCommand(int key,bool debug) noexcept {
    if (key==YR_LOCAL_TOOL_SELECTED || key==YR_LOCAL_TOOL) return YR_LOCAL_TOOL;
    if (!debug) return 0;
    return key==YR_LOCAL_INSPECT_SELECTED ? YR_LOCAL_INSPECT : key;
}
}
