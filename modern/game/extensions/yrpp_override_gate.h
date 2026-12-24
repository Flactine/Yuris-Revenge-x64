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
    if (ReadOnlyScope::Active() || !(early ? OfflineSession() : RulesActive())) return false;
    const auto* cfg=YR::Spawn::Current();
    return !cfg || B2::LauncherAllowed(cfg->mode==YR::Spawn::Mode::Network,
        cfg->replayFile[0]!=0,cfg->recordReplay,cfg->mode==YR::Spawn::Mode::Load);
}
}
