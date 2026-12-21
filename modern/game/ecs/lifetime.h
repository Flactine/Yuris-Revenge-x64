// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_lifetime.h"
#include "game/ecs/components.h"

namespace YR::ECS {
// One opt-in index per system. Install before the first scenario. The engine
// clears object subscriptions before Clearing, but retains scenario observers.
template<auto& index> class Lifetime {
    static inline unsigned slot = 32;
    static inline bool active = false;

    static void Object(const Common::ObjectNotice& n) noexcept {
        if (!active) return;
        using Common::ObjectEvent;
        if (n.event == ObjectEvent::Removed || n.event == ObjectEvent::LeftWorld) {
            index.Erase(n.subject);
        } else {
            // Creation, entry and transfer only inspect the subject of the event.
            // Do not retain the borrowed object across engine mutations.
            try {
                if (const auto* object = Common::Resolve(n.subject).object)
                    index.Sync(n.subject, *object);
            } catch (...) {
                // A failed derived index must never offer partial results.
                active = false;
                index.Clear();
            }
        }
    }

    static void Scenario(const Common::ScenarioNotice& n) noexcept {
        using Common::ScenarioEvent;
        if (n.event == ScenarioEvent::LoadRejected) return;
        active = false;
        index.Clear();
        if (n.event != ScenarioEvent::Ready && n.event != ScenarioEvent::Restored) return;
        active = Common::ObserveSimulationObjects(slot, Object);
        if constexpr (requires { index.Rebuild(); }) {
            if (!active) return;
            try {
                index.Rebuild();
            } catch (...) {
                active = false;
                index.Clear();
            }
        }
    }

public:
    static bool Active() noexcept { return active; }
    static bool Install(unsigned priority) noexcept {
        if (slot != 32 || Common::Scenario().phase != Common::Phase::Idle ||
            !Common::ObserveScenario(priority, Scenario)) return false;
        slot = priority;
        return true;
    }
    static bool Uninstall() noexcept {
        if (slot == 32 || !Common::StopObservingScenario(slot, Scenario)) return false;
        Common::StopObservingSimulationObjects(slot, Object);
        active = false;
        index.Clear();
        slot = 32;
        return true;
    }
};
} // namespace YR::ECS
