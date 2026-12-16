// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <thread>
#include <cstdio>
#include <source_location>
#include <cstdint>

namespace YR::Common {
// Runtime only. All access is synchronous on the simulation thread.
enum class Phase { Idle, Initializing, Running, Loading, Clearing };
struct ScenarioState {
    std::uint64_t generation;
    Phase phase;
    int mode;
    int frame;
    bool Accepts(std::uint64_t stamp) const noexcept {
        return phase == Phase::Running && stamp == generation;
    }
};

enum class ScenarioEvent { Ready, Clearing, Restored, LoadRejected, RestoreFailed };
struct ScenarioNotice {
    ScenarioEvent event;
    ScenarioState state;
};
// Module subscriptions survive retirement. Ready and Restored follow commit,
// Clearing precedes teardown. Rejection keeps the current state, a failed
// restore reports Idle. None of these events has an object source.
template<class Notice> using Observer = void (*)(const Notice&) noexcept;
using ScenarioObserver = Observer<ScenarioNotice>;

namespace Detail {
// The native game runs simulation on the startup thread. Background loads
// and display workers may consume copied values only, never live state.
inline const auto simulationThread = std::this_thread::get_id();
inline bool OnThread() noexcept { return simulationThread == std::this_thread::get_id(); }
// A nested local scope can only add restrictions until it unwinds.
enum LocalAccess : unsigned { Input = 1, Presentation = 2 };
inline thread_local unsigned localAccess{};
inline thread_local std::uint64_t inputPass{};
template<LocalAccess restriction> struct LocalScope {
    const unsigned prior = localAccess;
    LocalScope() noexcept {
        if constexpr (restriction == Input) if (!(prior & Input)) ++inputPass;
        localAccess |= restriction;
    }
    ~LocalScope() { localAccess = prior; }
    LocalScope(const LocalScope&) = delete;
};
using InputScope = LocalScope<Input>;
using PresentationScope = LocalScope<Presentation>;
inline bool WriteAccess(std::source_location where = std::source_location::current()) noexcept {
    if (OnThread() && !localAccess) return true;
#ifdef _DEBUG
    std::fprintf(stderr, "Common API write denied at %s:%u (%s)\n",
        where.file_name(), where.line(), where.function_name());
#else
    (void)where;
#endif
    return false;
}
enum class Dispatch { None, ReadOnly, Setup, Simulation };
enum class BatchPhase { Outside, Collecting, Draining };
struct Identity {
    std::uint64_t generation{};
    Phase phase = Phase::Idle;
    int mode = -1;
};
inline Identity current;
inline constexpr const Phase& phase = current.phase;
inline Dispatch dispatch{};
struct CommandBatch {
    BatchPhase phase = BatchPhase::Outside;
    unsigned pending{};
};
inline CommandBatch batch;
inline constexpr const unsigned& deferredCount = batch.pending;
inline bool Dispatching() noexcept { return dispatch != Dispatch::None; }
// Rules and frame deadlines are written directly, outside notification dispatch.
inline bool CanWriteDirectly(std::source_location where = std::source_location::current()) noexcept {
    return WriteAccess(where) && !Dispatching();
}
}
}
