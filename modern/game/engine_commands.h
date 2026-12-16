// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/engine_scenario.h"
#include "game/common_contract.h"

namespace YR::Common::Engine {
// Only visit submitted requests once per logic batch. Each capture can
// invalidate later references. No allocation, retained pointers or retry.
inline unsigned DrainCaptures() {
    if (!Detail::WriteAccess() || !CommandsAllowed() || Detail::batch.phase == Detail::BatchPhase::Draining || !Detail::deferredCount) return 0;
    struct DrainScope {
        const Detail::BatchPhase prior = Detail::batch.phase;
        DrainScope() noexcept { Detail::batch.phase = Detail::BatchPhase::Draining; }
        ~DrainScope() { Detail::batch.pending = 0; Detail::batch.phase = prior; }
    } drain;
    unsigned executed = 0;
    for (unsigned i = 0; i < Detail::deferredCount; ++i) {
        const auto request = Detail::captures[i];
        if (request.houseIndex >= Houses.Count()) continue;
        auto* owner = Houses[request.houseIndex];
        if (owner && owner->Fetch_ID() == request.houseId &&
            Capture(request.subject, *owner, request.announce) == CommandResult::Executed) ++executed;
    }
    return executed;
}
}
