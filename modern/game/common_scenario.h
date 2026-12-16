// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/runtime/observers.h"

extern int Frame;

namespace YR::Common {
namespace Detail {
inline Observers<ScenarioNotice> management;
}

struct MapNotice {
    int event;
    int actorId;
    int superIndex;
    ScenarioState state;
};
struct ObjectNotice;
namespace Detail {
inline Observers<ObjectNotice, true> objects;
inline Observers<MapNotice, true> mapEvents;
}

// Query capabilities without exposing access flags or granting privileges.
inline bool OnSimulationThread() noexcept { return Detail::OnThread(); }
inline bool DirectWritesAllowed() noexcept { return Detail::CanWriteDirectly(); }

inline ScenarioState Scenario() noexcept {
    if (!Detail::OnThread()) return {0, Phase::Idle, -1, 0};
    const auto& current = Detail::current;
    return {current.generation, current.phase, current.mode, ::Frame};
}

inline bool CommandsAllowed() noexcept {
    return Detail::OnThread() && !(Detail::localAccess & Detail::Presentation) &&
        Detail::phase == Phase::Running && !Detail::Dispatching();
}

inline bool ObserveSimulationMap(unsigned priority, Observer<MapNotice> observer) noexcept {
    return Detail::mapEvents.Add(priority, observer, true);
}
inline bool StopObservingSimulationMap(unsigned priority, Observer<MapNotice> observer) noexcept {
    return Detail::mapEvents.Remove(priority, observer, true);
}
inline bool ObserveMap(unsigned priority, Observer<MapNotice> observer) noexcept {
    return Detail::mapEvents.Add(priority, observer);
}
inline bool StopObservingMap(unsigned priority, Observer<MapNotice> observer) noexcept {
    return Detail::mapEvents.Remove(priority, observer);
}

inline bool ObserveScenario(unsigned priority, ScenarioObserver observer) noexcept {
    return Detail::management.Add(priority, observer);
}

inline bool StopObservingScenario(unsigned priority, ScenarioObserver observer) noexcept {
    return Detail::management.Remove(priority, observer);
}
} // namespace YR::Common
