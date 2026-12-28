// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "capmgr.h"
#include "game/engine_combat.h"
#include "game/engine_lifetime.h"
#include "globals.h"

namespace YR::Common::Engine {
// A temporary capture releases the victim back to its old owner before the
// final transfer. Keep the selection snapshot local to this particular handoff.
class ControlReplacement {
    TechnoClass& target;
    Combat::Engine::Identity identity;
    bool selected;

    bool Live() const {
        return identity.Matches(&target) && target.IsActive && !target.IsInLimbo && target.Strength > 0;
    }
public:
    explicit ControlReplacement(TechnoClass& object)
        : target(object), identity(&object), selected(object.IsSelected) {}

    bool Release() const {
        auto* previous = target.MindControlledBy;
        if (!previous) return true;
        if (!previous->CaptureManager || !previous->CaptureManager->FreeUnit(&target)) return false;
        return Live() && !target.MindControlledBy;
    }

    bool Capture(HouseClass* owner) const {
        if (!owner || (target.House != owner && !target.Captured(owner, true))) return false;
        if (!Live() || target.House != owner) return false;
        // Rejoin the local selection list without a new command, voice or TEVENT_SELECTED.
        if (selected && owner == PlayerPtr && !target.IsSelected) target.ObjectClass::Select();
        return true;
    }
};
}
