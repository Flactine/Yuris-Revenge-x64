// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_a_guard.h"
#include "service_lookup.h"
#include "rules_session.h"
#include "yrpp_b2_gate.h"
#include "game/spawn.h"

namespace GameExtensions {
// The rules revision is not installed yet during early configuration.
inline bool OverrideAllowed(bool early) noexcept {
    return !ReadOnlyScope::Active() && (early ? LocalRulesSession() : RulesActive());
}
}
