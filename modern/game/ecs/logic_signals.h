// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/extensions/yrpp_b.h"
#include "scenario.h"
#include "tag.h"
#include "tevent.h"
#include "trigger.h"
#include "trigtype.h"

namespace YR::ECS {
// Only LogicClass's periodic notifications use this admission rule. A direct
// or forced Spring, map entry, team departure etc. always enters native code.
struct LogicSignals final {
    enum class Work { None, First, All };
    static void Bind(const DynamicVectorClass<TagTypeClass*>& definitions);
    static void Run();

    static Work Select(const TagClass& tag) {
        const auto* trigger = tag.Trigger;
        if (!tag.Class || tag.IsCurrentlySprung || tag.IsToDie || !trigger) return Work::None;
        // A sibling can act even if the head is disabled. A condition in an
        // AND chain may also latch on a notification that did not fire it.
        if (trigger->LinkedTo) return Work::All;
        if (!trigger->Is_Enabled() || trigger->Is_Marked_To_Delete() ||
            !trigger->Class || !trigger->Class->House) return Work::None;
        const auto* condition = trigger->Class->FirstEvent;
        if (!condition || condition->Next) return Work::All;
        // Only native cases that return solely from the current state in
        // TEventClass::operator(), independently of the incoming signal.
        switch (condition->Event) {
        case TEVENT_TIME: case TEVENT_RANDOM_TIME:
        case TEVENT_GAME_TIME: case TEVENT_MISSION_TIMER_EXPIRED:
        case TEVENT_GLOBAL_SET: case TEVENT_GLOBAL_CLEAR:
        case TEVENT_LOCAL_SET: case TEVENT_LOCAL_CLEAR:
        case TEVENT_AMBIENT_LESS_THAN: case TEVENT_AMBIENT_GREATER_THAN:
            break;
        default:
            return Work::All;
        }
        // An extension may read the incoming code or override a pending
        // timer. Recheck per tag because another tag may change services.
        if (GameExtensions::Battle::Enabled(YR_B_CONDITION)) return Work::All;
        if ((condition->Event == TEVENT_TIME || condition->Event == TEVENT_RANDOM_TIME) &&
            trigger->First_Timer_Pending()) return Work::None;
        return Work::First;
    }

    // A true return consumes this tag's periodic work for the frame.
    // False delegates to the full, ordered list (including its early exits).
    static bool Poll(TagClass& tag, const ScenarioClass& scene) {
        const auto work = Select(tag);
        if (work == Work::All) return false;
        if (work == Work::First) tag.Spring(First(scene));
        return true;
    }

    static TEventType First(const ScenarioClass& scene) {
        if (scene.IsCrateBeenPickedUp) return TEVENT_PICKUP_CRATE_ANY;
        if (scene.IsGlobalChanged) return TEVENT_GLOBAL_SET;
        if (scene.IsAmbientLightChanged) return TEVENT_AMBIENT_LESS_THAN;
        return TEVENT_TIME;
    }
};
}
