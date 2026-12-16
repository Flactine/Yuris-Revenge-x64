// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/common_contract.h"
#include "game/common_combat.h"
#include "game/common_orders.h"
#include "game/common_space.h"
#include "game/common_coverage.h"
#include "game/common_house_sync.h"
#include "tracker.h"
#include "goptions.h"

namespace CommonRuntimeChecks {
using namespace YR::Common;
namespace Runtime = YR::Common::Detail;
TechnoRef target;
HouseClass *firstOwner, *nextOwner;
unsigned trace, maps;
TEventClass* condition;
bool valid, fill;

unsigned readyCount, localCount, rejectedCount;
void Management(const ScenarioNotice&) noexcept;
void Registered(const MapNotice&) noexcept {}
void Unexpected(const ScenarioNotice&) noexcept { valid = false; }
void Probe() noexcept {
    ++localCount;
    valid &= !ObserveScenario(27, Unexpected) && !StopObservingScenario(26, Management) &&
        !StopObservingSimulationMap(26, Registered) && !ObserveSimulationMap(27, Registered);
}
void NestedSimulation(const ObjectNotice&) noexcept {
    // Entered through LocalMap, so a simulation slot cannot regain write access.
    Probe();
}
void LocalObject(const ObjectNotice&) noexcept { Probe(); }
void LocalMap(const MapNotice&) noexcept {
    Probe();
    Runtime::objects.Publish({ObjectEvent::Created, {}, Frame, {}, -1, {}, {}});
}
void Management(const ScenarioNotice& notice) noexcept {
    if (notice.event == ScenarioEvent::Ready || notice.event == ScenarioEvent::Restored) {
        ++readyCount;
        valid &= !CommandsAllowed() && !Runtime::CanWriteDirectly();
        {
            Runtime::PresentationScope rendering;
            valid &= !ObserveSimulationMap(27, Registered) && !ObserveObjects(27, LocalObject);
        }
        valid &= ObserveSimulationMap(26, Registered) && ObserveMap(26, LocalMap) &&
            ObserveObjects(26, LocalObject) && ObserveSimulationObjects(26, NestedSimulation);
        Runtime::mapEvents.Publish({0, -1, -1, Scenario()});
        valid &= StopObservingSimulationObjects(26, NestedSimulation) &&
            StopObservingObjects(26, LocalObject) && StopObservingMap(26, LocalMap) &&
            StopObservingSimulationMap(26, Registered) && ObserveSimulationMap(26, Registered);
    } else if (notice.event == ScenarioEvent::LoadRejected) {
        ++rejectedCount;
        valid &= !StopObservingSimulationMap(26, Registered) && !ObserveSimulationMap(27, Registered) &&
            !ObserveScenario(27, Unexpected) && !StopObservingScenario(26, Management);
    }
}

void Local(const MapNotice&) noexcept {
    valid &= DeferCapture(target, *nextOwner) == CommandResult::WrongPhase;
}
void Transfer(const ObjectNotice& notice) noexcept {
    if (notice.event == ObjectEvent::Created && condition) {
        valid &= AresTriggers::Event(*condition, 75, nextOwner, nullptr, nullptr, nullptr);
    }
    if (notice.event != ObjectEvent::OwnerChanged) return;
    trace = 10 * trace + (notice.ownerId == nextOwner->Fetch_ID() ? 1 : 2);
    valid &= DeferCapture(target, *firstOwner) == CommandResult::WrongPhase &&
        Engine::DrainCaptures() == 0;
}
void Schedule(const MapNotice& notice) noexcept {
    if (fill) {
        for (unsigned i = 0; i < std::size(Runtime::captures); ++i)
            valid &= DeferCapture(target, *nextOwner, false) == CommandResult::Queued;
        valid &= DeferCapture(target, *nextOwner) == CommandResult::QueueFull;
        return;
    }
    ++maps;
    valid &= notice.event == 75 && notice.actorId == nextOwner->Fetch_ID() &&
        nextOwner->AuxiliaryPower == 17 && !CommandsAllowed();
    Runtime::objects.Publish({ObjectEvent::Created, target, Frame, {}, -1, {}, {}});
    valid &= condition && AresTriggers::Event(*condition, 75, nextOwner, nullptr, nullptr, nullptr) &&
        !AresTriggers::Event(*condition, 75, firstOwner, nullptr, nullptr, nullptr);
    valid &= DeferCapture(target, *nextOwner, false) == CommandResult::Queued &&
        DeferCapture(target, *firstOwner, false) == CommandResult::Queued &&
        Engine::DrainCaptures() == 0;
}
}

static void CheckCommonRuntime(HouseClass& owner)
{
    using namespace CommonRuntimeChecks;
    using namespace YR::Common;
    valid = true;
    readyCount = localCount = rejectedCount = 0;
    Check(ObserveScenario(26, Management), "install scenario subscription probe");
    Engine::Transition start(Phase::Initializing);
    start.Begin(GAME_NORMAL);
    start.Commit();
    const int frame = Frame, speed = Options.GameSpeed;
    static_assert(!std::is_assignable_v<FrameDeadline&, FrameDeadline>);
    FrameDeadline deadline;
    deadline.Reset(0);
    Check(deadline.Expired(), "zero frame deadline expires immediately");
    deadline.Reset(5);
    Options.GameSpeed = 2;
    Check(deadline.Remaining() == 5, "paused frame ignores game speed");
    Frame += 2;
    Options.GameSpeed = speed;
    const int remaining = deadline.Remaining();
    {
        Runtime::InputScope input;
        Engine::Transition restore(Phase::Loading);
        restore.Begin(GAME_NORMAL);
        Frame = frame;
        restore.Commit();
        Check(valid && readyCount == 2 && localCount == 6 &&
            !StopObservingSimulationMap(26, Registered) && !ObserveSimulationObjects(27, NestedSimulation),
            "input restore installs map and object listeners only during setup");
    }
    { Engine::Transition rejectedLoad(Phase::Loading); }
    Check(valid && readyCount == 2 && localCount == 6 && rejectedCount == 1 &&
        StopObservingSimulationMap(26, Registered) && StopObservingScenario(26, Management),
        "commit permits subscriptions, nested local callbacks and rejected loads cannot change them");
    Check(remaining == 3 && deadline.Cancelled(), "restore invalidates old deadline");
    deadline.Reset(remaining);
    {
        struct TimerProbe { FrameDeadline& deadline; int expected; };
        Runtime::Observers<TimerProbe> local;
        local.Add(0, +[](const TimerProbe& p) noexcept {
            p.deadline.Cancel();
            Check(p.deadline.Remaining() == p.expected, "local callback cannot cancel logic deadline");
            p.deadline.Reset(0);
            Check(p.deadline.Remaining() == p.expected, "local callback cannot restart logic deadline");
        });
        local.Publish({deadline, remaining});
    }
    Frame += 3;
    Check(deadline.Expired(), "restored remaining time uses restored frame");
    deadline.Cancel();
    Check(deadline.Remaining() == -1 && !deadline.Expired(), "cancel is distinct from expiry");
    Frame = frame;

    HouseTypeClass country("CR_ACTOR");
    SuperWeaponTypeClass sw("CR_POWER");
    HouseClass actor(&country);
    actor.IsHuman = true;
    UnitTypeClass type("CR_CAR");
    CommonContractChecks::Vehicle car;
    car.Class = &type;
    car.Set_Owner(&owner);
    owner.Tracking_Add(&car);
    target = Reference(car);
    firstOwner = &owner;
    nextOwner = &actor;
    valid = true;
    trace = maps = 0;
    fill = false;
    const auto key = TypeKey::From(type);
    CellClass tile;
    tile.IsMapped = tile.IsVisible = true;
    tile.OccupierPtr = &car;
    const auto mission = car.CurrentMission;
    const int health = car.Strength;
    car.CurrentMission = MISSION_WAIT;
    car.Strength = 17;
    const bool settled = car.DestructionSettled;
    car.DestructionSettled = true;
    Check(Orders::Settled(car) && HouseSync::TechnoWord(car) != 0,
        "simulation thread reads settlement and sync state");
    bool blockedSettlement = false, blockedSync = false;
    bool rejected = false;
    std::thread worker([&] {
        blockedSettlement = !Orders::Settled(car);
        CRCEngine crc;
        const auto empty = crc();
        HouseSync::AddPower(crc, owner);
        blockedSync = crc() == empty && !HouseSync::TechnoWord(car);
        rejected = !Engine::CanSwitch() && !Engine::CanSave() && !CommandsAllowed() && Scenario().phase == Phase::Idle &&
            !Reference(car).registration && !Resolve(target).object &&
            !Owned(owner, key) && !Combat::ReadHealth(car).current &&
            Orders::Read(car).current == MISSION_NONE && !Orders::Accepts(car, MISSION_MOVE) &&
            !Coverage::Revealed(tile) && !Coverage::First(tile) &&
            !Space::Passable(tile, SPEED_WINGED) && !Space::LandingClear(tile, SPEED_WINGED, false) &&
            Capture(target, actor) == CommandResult::WrongPhase && !ObserveMap(0, Local);
    });
    worker.join();
    car.DestructionSettled = settled;
    car.CurrentMission = mission;
    car.Strength = health;
    tile.OccupierPtr = nullptr;
    Check(blockedSettlement, "worker cannot inspect destruction settlement");
    Check(blockedSync, "worker cannot sample live power or unit checksums");
    Check(rejected, "worker cannot read simulation state or write");
    {
        Runtime::PresentationScope display;
        Check(!CommandsAllowed() && Resolve(target).object == &car &&
            Capture(target, actor) == CommandResult::WrongPhase, "render is read-only");
    }
    {
        Runtime::InputScope input;
        Check(Capture(target, actor) == CommandResult::WrongPhase, "input cannot capture directly");
    }
    Check(ObserveMap(0, Local) && ObserveSimulationMap(0, Schedule) &&
        ObserveSimulationObjects(0, Transfer) &&
        DeferCapture(target, actor) == CommandResult::WrongPhase, "only simulation observers may defer");

    CCINIClass ini;
    char row[96];
    sprintf(row, "%d,Runtime,CR_TRIG", int(VOLATILE));
    ini.Put_String("Tags", "CR_TAG", row);
    ini.Put_String("Triggers", "CR_TRIG", "CR_ACTOR,<none>,Runtime,0,1,1,1,0");
    sprintf(row, "1,75,0,%d", int(sw.HeapID));
    ini.Put_String("Events", "CR_TRIG", row);
    sprintf(row, "1,146,11,%d,0,0,0,0,17", int(country.House));
    ini.Put_String("Actions", "CR_TRIG", row);
    TagTypeClass tagType("CR_TAG");
    const bool loaded = tagType.Read_INI(ini) && tagType.FirstTrigger &&
        tagType.FirstTrigger->Read_INI(ini) && tagType.FirstTrigger->FirstAction;
    Check(loaded, "runtime map tag loads");
    Engine::SimulationBatch batch;
    if (loaded) {
        condition = tagType.FirstTrigger->FirstEvent;
        TagClass tag(&tagType);
        auto* trigger = tag.Trigger;
        actor.HouseTags.Add(&tag);
        AresTriggers::Super(actor, sw.HeapID, CELL_NONE, true);
        AresTriggers::Super(actor, sw.HeapID, CELL_NONE, true);
        Check(valid && maps == 1 && !Engine::CanSave() && !trace && car.House == &owner && actor.AuxiliaryPower == 17,
            "volatile tag runs legacy action before one notice and defers both captures");
        Check(Engine::DrainCaptures() == 2 && trace == 12 && valid && car.House == &owner &&
            !Engine::DrainCaptures() && Engine::CanSave(), "FIFO transfers and no recursive enqueue");
        condition = nullptr;
        actor.HouseTags.Delete(&tag);
        ObjectsToDelete.Delete(&tag);
        ObjectsToDelete.Delete(trigger);
        tag.Unlink(trigger);
        delete trigger;
    }
    fill = true;
    {
        CommonContractChecks::Vehicle temporary;
        target = Reference(temporary);
        Runtime::mapEvents.Publish({75, actor.Fetch_ID(), sw.HeapID, Scenario()});
    }
    Check(valid && Runtime::deferredCount == std::size(Runtime::captures) &&
        !Engine::DrainCaptures() && !Runtime::deferredCount, "bounded queue discards expired subjects");
    {
        CommonContractChecks::Vehicle victim;
        victim.Class = &type;
        victim.Set_Owner(&owner);
        victim.Strength = 50;
        owner.Tracking_Add(&victim);
        target = Reference(victim);
        const auto previousLosses = owner.UnitsLost;
        const auto previousTransfers = trace;
        static CommandResult result;
        Runtime::Observers<MapNotice, true> events;
        events.Add(0, +[](const MapNotice&) noexcept {
            result = DeferCapture(target, *nextOwner, false);
        }, true);
        const MapNotice notice{75, actor.Fetch_ID(), sw.HeapID, Scenario()};
        events.Publish(notice);
        Check(result == CommandResult::Queued && Runtime::deferredCount == 1,
            "living limbo subject accepts a transfer");
        victim.Strength = 0;
        victim.RegisterDestruction(nullptr);
        Check(victim.DestructionSettled && owner.UnitsLost == previousLosses + 1 &&
            !Engine::DrainCaptures() && !Runtime::deferredCount && victim.House == &owner &&
            trace == previousTransfers && owner.UnitsLost == previousLosses + 1,
            "death before drain keeps one loss and no transfer");
        victim.Strength = 50;
        events.Publish(notice);
        Check(result == CommandResult::ConditionFailed && !Runtime::deferredCount &&
            Capture(target, actor, false) == CommandResult::ConditionFailed && victim.House == &owner,
            "settled death rejects new transfers even with positive strength");
        victim.House->Tracking_Remove(&victim);
        victim.Class = nullptr;
        owner.UnitsLost = previousLosses;
    }
    target = Reference(car);
    Runtime::mapEvents.Publish({75, actor.Fetch_ID(), sw.HeapID, Scenario()});
    Engine::Retire();
    Check(valid && !Runtime::deferredCount && Runtime::mapEvents.Empty() && car.House == &owner,
        "retirement cancels live requests and listeners");
    car.House->Tracking_Remove(&car);
    car.Class = nullptr;
    firstOwner = nextOwner = nullptr;
}
