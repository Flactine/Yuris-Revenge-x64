// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_plans.h"

namespace GameExtensions::B2 {
constexpr bool LauncherAllowed(bool network,bool replayPath,bool localPlayback) {
    return !network && (!replayPath || localPlayback);
}
// Tail already checks the published extent. Check the provider's own
// header through the embedded prefix before consulting any callback.
template<class T>
const T* Checked(const T* table) {
    if (!table) return nullptr;
    const auto& root=[](const T& p)->const auto& {
        if constexpr (requires { p.base.semantics; }) return p.base;
        else return p.base.base;
    }(*table);
    return root.struct_size>=sizeof(T) && root.semantics==1 ? table : nullptr;
}
}
