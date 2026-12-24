// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "geometry.h"
#include "mission.h"
#include "foot.h"
#include "game/common_contract.h"

namespace YR::Common::Orders {
struct State {
    MissionType current, queued, suspended;
    MissionType Effective() const { return current == MISSION_NONE ? queued : current; }
};
inline State Read(const MissionClass& actor) {
    if (!YR::Common::Detail::OnThread()) return {MISSION_NONE, MISSION_NONE, MISSION_NONE};
    return {actor.CurrentMission, actor.MissionQueue, actor.SuspendedMission};
}
// An unrelated, cancellable countdown is still orderable. Settlement,
// even with one hit point left, closes both mission and input paths.
inline bool Settled(const MissionClass& actor) {
    return Detail::OnThread() && actor.Is_Techno() && static_cast<const TechnoClass&>(actor).DestructionSettled;
}
inline bool Accepts(const MissionClass& actor, MissionType request) {
    if (!YR::Common::Detail::OnThread()) return false;
    return !Settled(actor) && actor.CurrentMission != MISSION_DECONSTRUCTION &&
        !(actor.CurrentMission == MISSION_WAIT && request == MISSION_GUARD);
}
inline bool CanOrder(const TechnoClass& actor) {
    if (!YR::Common::Detail::OnThread()) return false;
    return Detail::AliveForCapture(actor) && !actor.IsInLimbo && actor.House && actor.TClass;
}
enum class Slot { Target, Destination };
inline CommandResult Assign(TechnoRef ref, TechnoRef target, Slot slot) {
    if (!Detail::WriteAccess() || !CommandsAllowed()) return CommandResult::WrongPhase;
    auto* actor = const_cast<TechnoClass*>(Resolve(ref).object);
    auto* next = const_cast<TechnoClass*>(Resolve(target).object);
    if (!actor || !next) return CommandResult::InvalidReference;
    const bool destination = slot == Slot::Destination;
    if ((!destination && slot != Slot::Target) || actor == next || !CanOrder(*actor) || !CanOrder(*next) || (destination && !actor->Is_Foot()))
        return CommandResult::ConditionFailed;
    if (destination && static_cast<const FootClass*>(actor)->Movement_Blocked(true))
        return CommandResult::ConditionFailed;
    if (destination) actor->Assign_Destination(next, true);
    else actor->Assign_Target(next);
    const auto* live = Resolve(ref).object;
    if (!live || !Resolve(target).object) return CommandResult::InvalidReference;
    const auto* assigned = destination ? static_cast<const FootClass&>(*live).NavCom : live->TarCom;
    return assigned == next ? CommandResult::Executed : CommandResult::ConditionFailed;
}
inline CommandResult Request(TechnoRef ref, MissionType mission, bool start) {
    if (!Detail::WriteAccess() || !CommandsAllowed()) return CommandResult::WrongPhase;
    auto* actor = const_cast<TechnoClass*>(Resolve(ref).object);
    if (!actor) return CommandResult::InvalidReference;
    if (!CanOrder(*actor) || mission < MISSION_FIRST || mission >= MISSION_COUNT || !Accepts(*actor, mission))
        return CommandResult::ConditionFailed;
    if (mission==MISSION_MOVE && actor->Is_Foot() && static_cast<const FootClass*>(actor)->Movement_Blocked(true))
        return CommandResult::ConditionFailed;
    actor->QueueMission(mission, start);
    const auto* live = Resolve(ref).object;
    if (!live) return CommandResult::InvalidReference;
    if (live->MissionQueue == mission) return CommandResult::Queued;
    return live->CurrentMission == mission ? CommandResult::Executed : CommandResult::ConditionFailed;
}
} // namespace YR::Common::Orders
