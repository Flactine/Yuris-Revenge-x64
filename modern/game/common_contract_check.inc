// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/common_contract.h"

namespace CommonContractChecks {
using namespace YR::Common;
unsigned trace;
bool valid;
unsigned transfers;
unsigned phases;

void OnScenario(const ScenarioNotice& notice) noexcept {
    const auto stamp = Stamp(notice);
    valid &= !CommandsAllowed() && stamp.frame == Frame && stamp.generation == Scenario().generation;
    if (notice.event == ScenarioEvent::LoadRejected) phases = phases * 10 + 1;
    else if (notice.event == ScenarioEvent::Clearing) phases = phases * 10 + 2;
    else if (notice.event == ScenarioEvent::Ready) phases = phases * 10 + 3;
    else valid = false;
}

void Last(const ObjectNotice& notice) noexcept {
    trace = trace * 10 + (notice.event == ObjectEvent::Created ? 4 : 3);
    valid &= !CommandsAllowed();
}
void Replacement(const ObjectNotice&) noexcept {
    trace = trace * 10 + 2;
    valid &= !CommandsAllowed();
}
void RemovedSlot(const ObjectNotice&) noexcept { valid = false; }
void NestedMap(const MapNotice& notice) noexcept {
    trace = trace * 10 + 5;
    valid &= notice.state.Accepts(Scenario().generation) && !CommandsAllowed() &&
        !YR::Common::Engine::CanSwitch() && StopObservingMap(2, NestedMap);
}

void First(const ObjectNotice& outer) noexcept {
    trace = trace * 10 + 1;
    const auto view = ForLocalDisplay(outer);
    valid &= view.stamp.frame == Frame && view.stamp.generation == Scenario().generation &&
        view.event == ObjectEvent::Created && view.ownerId == outer.ownerId && !CommandsAllowed();
    valid &= StopObservingObjects(0, First) && StopObservingObjects(1, RemovedSlot) &&
        ObserveObjects(1, Replacement);
    auto nested = outer;
    nested.event = ObjectEvent::EnteredWorld;
    YR::Common::Detail::objects.Publish(nested);
    YR::Common::Detail::mapEvents.Publish({75, -1, -1, Scenario()});
    valid &= outer.event == ObjectEvent::Created && !CommandsAllowed();
}

void OnTransfer(const ObjectNotice& notice) noexcept {
    if (notice.event != ObjectEvent::OwnerChanged) return;
    ++transfers;
    const auto* object = Resolve(notice.subject).object;
    valid &= object && object->House &&
        Capture(notice.subject, *object->House, false) == CommandResult::WrongPhase;
}

struct Vehicle final : UnitClass {
    bool In_Air() const override { return false; }
    void Assign_Destination(AbstractClass*, bool) override {}
    void Assign_Target(AbstractClass*) override {}
    void QueueMission(MissionType, bool) override {}
};
}

static void CheckCommonContract()
{
    using namespace CommonContractChecks;
    using namespace YR::Common;
    namespace Lifecycle = YR::Common::Detail;
    static_assert(CommandResult::Queued != CommandResult::Executed);
    Engine::Transition start(Phase::Initializing);
    start.Begin(GAME_NORMAL);
    Check(!Engine::CanSave() && !Engine::CanSwitch() && Engine::CanClear(),
        "initialization only permits internal clearing");
    HouseTypeClass source("CC_FROM"), destination("CC_TO");
    HouseClass from(&source), to(&destination);
    from.IsHuman = to.IsHuman = true;
    Check(Capture({}, to) == CommandResult::WrongPhase && !ObserveObjects(0, First),
        "initialization rejects commands and object listeners");
    start.Commit();
    trace = transfers = 0;
    valid = true;
    Check(ObserveMap(2, NestedMap) && !ObserveObjects(0, nullptr) && !ObserveObjects(32, First) &&
        ObserveObjects(31, Last) && ObserveObjects(1, RemovedSlot) && ObserveObjects(0, First) &&
        !ObserveObjects(0, First) && !StopObservingObjects(0, Last), "fixed typed slots reject conflicts");
    BuildingTypeClass tunnel("CC_TUNNEL");
    BuildingClass site(&tunnel, &from);
    Check(valid && trace == 12354 && CommandsAllowed() && !StopObservingObjects(0, First) &&
        StopObservingObjects(1, Replacement) && StopObservingObjects(31, Last),
        "nested replacement, outer order and command access restored");
    Check(ObserveObjects(0, OnTransfer), "observe capture outcomes");
    tunnel.Tunnel.ID = 1;
    const auto ref = Reference(site);
    Check(Capture({}, to) == CommandResult::InvalidReference &&
        Capture(ref, to, false) == CommandResult::ConditionFailed && site.House == &from && !transfers,
        "real tunnel capture refusal is distinct from invalid reference and silent");
    tunnel.Tunnel.ID = 0;
    UnitTypeClass type("CC_CAR");
    Vehicle vehicle;
    vehicle.Class = &type;
    vehicle.Set_Owner(&from);
    from.Tracking_Add(&vehicle);
    const auto vehicleRef = Reference(vehicle);
    vehicle.Strength = 0;
    Check(Capture(vehicleRef, to, false) == CommandResult::ConditionFailed && !transfers,
        "zero health closes capture before settlement");
    vehicle.Strength = 50;
    vehicle.IsActive = false;
    Check(Capture(vehicleRef, to, false) == CommandResult::ConditionFailed && !transfers,
        "pending removal closes capture while registered");
    vehicle.IsActive = true;
    Check(Capture(Reference(vehicle), to, false) == CommandResult::Executed &&
        vehicle.House == &to && transfers == 1 && valid && CommandsAllowed(),
        "capture executes once and nested notification rejects commands");
    vehicle.House->Tracking_Remove(&vehicle);
    vehicle.Class = nullptr;
    phases = 0;
    Check(ObserveScenario(31, OnScenario), "register management listener");
    const auto views = YR::ECS::WorldLifetime();
    { Engine::Transition rejected(Phase::Loading); }
    Check(YR::ECS::WorldLifetime() == views, "preflight rejection preserves presentation data");
    Check(Resolve(ref).object == &site && CommandsAllowed() && phases == 1,
        "preflight rejection preserves live reference");
    Engine::Transition restart(Phase::Initializing);
    restart.Begin(GAME_NORMAL);
    restart.Commit();
    Check(YR::ECS::WorldLifetime() != views, "restart retires the old presentation");
    Check(!StopObservingObjects(0, OnTransfer) && Capture(ref, to) == CommandResult::InvalidReference,
        "restart clears listeners and rejects an old reference even with the object still registered");
    Check(StopObservingScenario(31, OnScenario) && valid && phases == 123,
        "read-only management listener spans rejection, clearing and restart");
    const auto late = Reference(site);
    FrameDeadline deadline;
    deadline.Reset(12);
    Check(ObserveMap(2, NestedMap) && ObserveObjects(0, OnTransfer) && !deadline.Cancelled(),
        "arm both observer banks and a deadline before loading");
    std::uint64_t partialView{};
    {
        Engine::Transition failed(Phase::Loading);
        failed.Begin(GAME_NORMAL);
        partialView = YR::ECS::WorldLifetime();
        {
            Engine::ClearingScope inner;
            Engine::ClearingScope nested;
            Check(Scenario().phase == Phase::Clearing && !Resolve(late).object && deadline.Cancelled() &&
                !Engine::CanSave() && !Engine::CanSwitch() && Engine::CanClear(),
                "nested teardown blocks old references and timers");
        }
        Check(Scenario().phase == Phase::Loading && !CommandsAllowed() &&
            !Engine::CanSave() && !Engine::CanSwitch(), "inner clears resume loading");
    }
    Check(YR::ECS::WorldLifetime() != partialView, "failed restore retires the partial presentation");
    Check(Scenario().phase == Phase::Idle && Scenario().mode == -1 && !Engine::CanSave() &&
        Engine::CanSwitch() && Lifecycle::mapEvents.Empty() && Lifecycle::objects.Empty(),
        "failed restore retires listeners and allows retry without saving partial state");
    {
        Engine::Transition obsolete(Phase::Loading);
        obsolete.Begin(GAME_NORMAL);
        Engine::Transition replacement(Phase::Initializing);
        replacement.Begin(GAME_NORMAL);
        obsolete.Commit();
        Check(Scenario().phase == Phase::Initializing, "late commit cannot publish a newer scenario");
        replacement.Commit();
    }
    Check(CommandsAllowed() && Resolve(Reference(site)).object == &site && deadline.Cancelled() &&
        Capture(late, to) == CommandResult::InvalidReference, "late rollback cannot retire a replacement");
    phases = 0;
    Check(ObserveScenario(31, OnScenario), "observe late preflight and clear");
    TechnoRef current;
    {
        Engine::Transition stale(Phase::Loading);
        Engine::ClearingScope oldClear;
        Engine::Transition newer(Phase::Initializing);
        newer.Begin(GAME_NORMAL);
        newer.Commit();
        current = Reference(site);
        Check(!stale.Begin(GAME_NORMAL), "obsolete preflight cannot start over a replacement");
    }
    Check(StopObservingScenario(31, OnScenario) && valid && phases == 23 &&
        Resolve(current).object == &site && Engine::CanSave() && Engine::CanSwitch(),
        "old clear and preflight cannot close or notify a replacement");
    Engine::ClearingScope clear;
}
