// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/common_lifetime.h"
#include "globals.h"

namespace YR::Common {
// Queries (Scenario, Resolve, counts) retain their typed, read-only results.
// Commands report acceptance separately from completion. Queued belongs to
// queue-backed commands only and does not predict the eventual outcome.
enum class CommandResult { InvalidReference, WrongPhase, ConditionFailed, Queued, Executed, QueueFull };

namespace Detail {
// Limbo alone does not prevent a transfer. Delayed deaths can still have
// positive strength and a valid registration after loss accounting.
inline bool AliveForCapture(const TechnoClass& object) noexcept {
    return object.IsActive && object.Strength > 0 && !object.DestructionSettled;
}
}

// Revalidate at execution even for a previously accepted request. Never
// dereference the subject after Captured, which can run legacy triggers.
[[nodiscard]] inline CommandResult Capture(TechnoRef subject, HouseClass& owner, bool announce = true) {
    if (!Detail::WriteAccess() || !CommandsAllowed()) return CommandResult::WrongPhase;
    const auto lookup = Resolve(subject);
    if (!lookup.object) return CommandResult::InvalidReference;
    if (!Detail::AliveForCapture(*lookup.object) || !lookup.object->House || !lookup.object->Techno_Type_Class())
        return CommandResult::ConditionFailed;
    // TargetTracker contains mutable engine instances. Only the synchronous
    // command boundary may upgrade the read-only borrow.
    return const_cast<TechnoClass*>(lookup.object)->Captured(&owner, announce)
        ? CommandResult::Executed : CommandResult::ConditionFailed;
}

// Persist only Remaining() in a consumer's own record. Restore with Reset
// after Frame and the new generation have committed. -1 means cancelled.
class FrameDeadline {
    std::optional<CDTimerClass<FrameTimerClass>> timer;
    std::uint64_t generation{};
public:
    // Replacing a live deadline by assignment would bypass the write gate.
    FrameDeadline& operator=(const FrameDeadline&) = delete;
    void Reset(int frames) noexcept {
        if (!Detail::CanWriteDirectly()) return;
        const auto state = Scenario();
        if (frames < 0 || state.phase != Phase::Running) { generation = 0; return; }
        timer.emplace(frames);
        generation = state.generation;
    }
    void Cancel() noexcept { if (Detail::CanWriteDirectly()) generation = 0; }
    bool Cancelled() const noexcept { return !Detail::OnThread() || !generation || !Scenario().Accepts(generation); }
    int Remaining() const noexcept { return Cancelled() ? -1 : timer->Value(); }
    bool Expired() const noexcept { return Remaining() == 0; }
};

namespace Detail {
struct DeferredCapture {
    TechnoRef subject;
    int houseIndex;
    int houseId;
    bool announce;
};
inline DeferredCapture captures[32]{};
}

// Only explicitly registered deterministic observers during simulation.
[[nodiscard]] inline CommandResult DeferCapture(TechnoRef subject, const HouseClass& owner, bool announce = true) {
    if (!Detail::WriteAccess() || Detail::phase != Phase::Running ||
        Detail::batch.phase != Detail::BatchPhase::Collecting || Detail::dispatch != Detail::Dispatch::Simulation)
        return CommandResult::WrongPhase;
    if (Detail::deferredCount == std::size(Detail::captures)) return CommandResult::QueueFull;
    const int index = owner.Fetch_Heap_ID();
    if (index < 0 || index >= Houses.Count() || Houses[index] != &owner)
        return CommandResult::InvalidReference;
    const auto* object = Resolve(subject).object;
    if (!object) return CommandResult::InvalidReference;
    if (!Detail::AliveForCapture(*object)) return CommandResult::ConditionFailed;
    Detail::captures[Detail::batch.pending++] = {subject, index, owner.Fetch_ID(), announce};
    return CommandResult::Queued;
}

// Notifications are borrowed for one callback. Local presentation may copy
// these values without resolving an object or returning data to simulation.
// A scenario has no subject. An object always has one, even after removal.
// Missing owner IDs are -1. No event infers an instigator from the owner.
struct NoticeStamp {
    std::uint64_t generation;
    int frame;
};
inline NoticeStamp Stamp(const ScenarioNotice& notice) noexcept {
    return {notice.state.generation, notice.state.frame};
}
inline NoticeStamp Stamp(const ObjectNotice& notice) noexcept {
    return {notice.subject.generation, notice.frame};
}

struct LocalObjectView {
    NoticeStamp stamp;
    ObjectEvent event;
    Coord position;
    TypeKey type;
    int ownerId;
};
[[nodiscard]] inline LocalObjectView ForLocalDisplay(const ObjectNotice& notice) noexcept {
    return {Stamp(notice), notice.event, notice.position, notice.type, notice.ownerId};
}
} // namespace YR::Common
