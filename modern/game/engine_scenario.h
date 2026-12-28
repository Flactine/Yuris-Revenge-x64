// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_scenario.h"
#include "ecs/world_lifetime.h"

namespace YR::Common::Engine {
using InputScope = Detail::InputScope;
using PresentationScope = Detail::PresentationScope;

class SimulationBatch {
    const Detail::BatchPhase prior = Detail::batch.phase;
public:
    SimulationBatch() noexcept {
        if (prior == Detail::BatchPhase::Outside) Detail::batch.phase = Detail::BatchPhase::Collecting;
    }
    ~SimulationBatch() { Detail::batch.phase = prior; }
    SimulationBatch(const SimulationBatch&) = delete;
};
inline bool CanClear() noexcept {
    return Detail::OnThread() && !(Detail::localAccess & Detail::Presentation) && !Detail::Dispatching() && Detail::batch.phase != Detail::BatchPhase::Draining;
}
inline bool CanSwitch() noexcept {
    return CanClear() && (Detail::phase == Phase::Idle || Detail::phase == Phase::Running);
}
inline bool CanSave() noexcept { return CanClear() && Detail::phase == Phase::Running && !Detail::deferredCount; }

inline void Notify(ScenarioEvent event) noexcept {
    if (!Detail::management.Empty()) Detail::management.Publish({event, Scenario()});
}

// Queue IDs are scoped to the outgoing simulation. A rejected load
// never retires it. Do not transmit process-local tracker registrations.
inline void (*discardCommands)() noexcept = nullptr;
inline void Retire() noexcept {
    ECS::RetireWorldViews();
    if (discardCommands) discardCommands();
    Detail::mapEvents.Clear();
    Detail::objects.Clear();
    Detail::batch.pending = 0;
    if (Detail::phase == Phase::Running) {
        Detail::current.phase = Phase::Clearing;
        Notify(ScenarioEvent::Clearing);
    }
    Detail::current = {Detail::current.generation};
}

// ReadScenario and map initialization call Clear_Scenario internally. These
// clears must neither retire the generation twice nor reopen queries.
class ClearingScope {
    const Phase prior = Detail::phase;
    const std::uint64_t stamp = Detail::current.generation;
public:
    ClearingScope() noexcept {
        if (prior == Phase::Running) Retire();
        Detail::current.phase = Phase::Clearing;
    }
    ~ClearingScope() {
        if (stamp == Detail::current.generation && Detail::phase == Phase::Clearing)
            Detail::current.phase = prior == Phase::Running ? Phase::Idle : prior;
    }
    ClearingScope(const ClearingScope&) = delete;
};

// Delete_All_Objects also runs outside Clear_Scenario (shutdown, map
// generation). It destroys the entire cell array after retiring the objects.
// Do not use ScenarioInit or GameActive to infer ownership of those cells.
class MapDisposal {
    static inline bool active = false;
    const bool prior = active;
public:
    MapDisposal() noexcept {
        if (!prior) ECS::RetireWorldViews();
        active = true;
    }
    ~MapDisposal() { active = prior; }
    MapDisposal(const MapDisposal&) = delete;
    MapDisposal& operator=(const MapDisposal&) = delete;
    static bool Active() noexcept { return active; }
};

class Transition {
    const Phase target;
    enum class Stage { Preflight, Started, Committed };
    Stage stage = Stage::Preflight;
    std::uint64_t stamp = Detail::current.generation;
    const Phase origin = Detail::phase;
public:
    explicit Transition(Phase next) noexcept : target(next) {}
    Transition(const Transition&) = delete;
    bool Begin(int gameMode) noexcept {
        if (stage != Stage::Preflight || stamp != Detail::current.generation || Detail::phase != origin) return false;
        Retire();
        stamp = Detail::current.generation + 1;
        Detail::current = {stamp, target, gameMode};
        stage = Stage::Started;
        return true;
    }
    void Commit() noexcept {
        if (stage != Stage::Started || stamp != Detail::current.generation || Detail::phase != target) return;
        stage = Stage::Committed;
        Detail::current.phase = Phase::Running;
        Notify(target == Phase::Loading ? ScenarioEvent::Restored : ScenarioEvent::Ready);
    }
    ~Transition() {
        if (stage == Stage::Committed || stamp != Detail::current.generation) return;
        const bool started = stage == Stage::Started;
        if (Detail::phase != (started ? target : origin)) return;
        if (started) Retire();
        if (target == Phase::Loading)
            Notify(started ? ScenarioEvent::RestoreFailed : ScenarioEvent::LoadRejected);
    }
};
} // namespace YR::Common::Engine
