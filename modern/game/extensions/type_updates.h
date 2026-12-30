// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a.h"

namespace GameExtensions::Modules {
// Capture-only bindings stay on the ownership event. Never schedule them
// in the per-object AI phase unless another component needs a tick.
inline bool typeTicksActive{};
void TickTypeComponents(TechnoClass&) noexcept;
namespace TypeUpdates {
enum class Result { Unchanged, Converted, Retired };
Result ApplyBoundTransitions(TechnoClass&, const HouseClass*, const TechnoTypeClass*,
    const TransitionBinding*) noexcept;
}
}
