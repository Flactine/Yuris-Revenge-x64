// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/common_lifetime.h"
#include <chrono>

namespace ScenarioLifecycleChecks {
using namespace YR::Common;

// Test-only, opt-in. Index is dispatch order. Keep the complete value payload
// (including old/new owners and position), never a borrowed object pointer.
struct Trace {
    struct Row { unsigned number, occurrence; ObjectNotice notice; LookupStatus status; };
    std::array<Row, 16> rows{};
    unsigned counts[16]{};
    unsigned size{};
    void Append(const ObjectNotice& n) {
        unsigned number = 0;
        switch (n.event) {
        case ObjectEvent::Created: number = 9; break;
        case ObjectEvent::EnteredWorld: number = 10; break;
        case ObjectEvent::LeftWorld: number = 11; break;
        case ObjectEvent::OwnerChanged: number = 12; break;
        case ObjectEvent::Removed: number = 15; break;
        }
        if (!number || size >= rows.size() || n.frame != Frame)
            Check(false, "bounded object lifecycle trace");
        if (number && size < rows.size())
            rows[size++] = {number, ++counts[number], n, Resolve(n.subject).status};
    }
};
Trace trace;
void Record(const ObjectNotice& n) noexcept { trace.Append(n); }

TechnoRef priorSubject;
unsigned clears, ready, restored;
void CheckTransition(const ScenarioNotice& n) noexcept
{
    if (n.event == ScenarioEvent::Clearing) {
        ++clears;
        Check(Resolve(priorSubject).status == LookupStatus::WrongPhase &&
            !StopObservingObjects(29, Record), "N02 sees closed handles and retired subscriptions");
        return;
    }
    if (n.event == ScenarioEvent::Ready) ++ready;
    else if (n.event == ScenarioEvent::Restored) ++restored;
    else { Check(false, "unexpected transition notice"); return; }
    auto current = priorSubject;
    current.generation = n.state.generation;
    Check(Resolve(priorSubject).status == LookupStatus::Expired &&
        Resolve(current).status == LookupStatus::Found, "N01/N05 expose only current registration");
    Clear_Scenario();
    Check(!Start_Scenario("API_REENTRY.MAP", false, CAMPAIGN_NONE) && Scenario().Accepts(current.generation),
        "read-only callback rejects scenario clear and restart");
}

void CheckGenerations()
{
    using YR::Common::Engine::Transition;
    Transition start(Phase::Initializing);
    start.Begin(GAME_NORMAL);
    UnitClass unit;
    Check(!Reference(unit).generation, "initialization hides registered subjects");
    start.Commit();
    trace = {};
    clears = ready = restored = 0;
    Check(ObserveScenario(29, CheckTransition), "observe scenario replacements");
    // Hold the same tracker entry to force an exact ID, kind and address collision.
    auto replace = [&](Phase phase) {
        const auto old = Reference(unit);
        priorSubject = old;
        Check(old.generation && ObserveObjects(29, Record), "attach per-generation observer");
        Transition next(phase);
        next.Begin(GAME_NORMAL);
        Check(Resolve(old).status == LookupStatus::WrongPhase && !Reference(unit).generation &&
            !ObserveObjects(29, Record), "close queries and registration during transition");
        { UnitClass transient; }
        next.Commit();
        const auto current = Reference(unit);
        Check(current.id == old.id && Resolve(old).status == LookupStatus::Expired &&
            Resolve(current).object == &unit && !StopObservingObjects(29, Record) && !trace.size,
            "same-ID restart or restore rejects old handle and drops old subscription");
    };
    replace(Phase::Initializing);
    replace(Phase::Loading);
    replace(Phase::Loading);
    Check(StopObservingScenario(29, CheckTransition) && clears == 3 && ready == 1 && restored == 2,
        "restart and two loads each retire once, loads never replay Ready");
    const auto old = Reference(unit);
    Check(ObserveObjects(29, Record), "attach before failed switch");
    {
        Transition failed(Phase::Loading);
        failed.Begin(GAME_NORMAL);
        YR::Common::Engine::ClearingScope clear;
        UnitClass partial;
    }
    Check(Scenario().phase == Phase::Idle && Resolve(old).status == LookupStatus::WrongPhase &&
        !StopObservingObjects(29, Record) && !trace.size, "failed switch closes partial state");
    Transition retry(Phase::Loading);
    retry.Begin(GAME_NORMAL);
    retry.Commit();
    Check(Resolve(old).status == LookupStatus::Expired && Reference(unit).generation,
        "retry resolves only new handles");
}

void CheckLegacyAction(HouseClass& owner)
{
    // Keep the original action 32 tag match and virtual damage call. Substitute
    // synchronous deletion for combat effects which need a tactical map.
    struct Victim final : UnitClass {
        ResultType Take_Damage(int&, int, const WarheadTypeClass*, TechnoClass*, bool, bool, HouseClass*) override {
            Tag = nullptr;
            delete this;
            return RESULT_DESTROYED;
        }
    };
    TriggerClass trigger(nullptr);
    TagClass tag;
    tag.Trigger = &trigger;
    TActionClass action;
    action.Action = TActionType(32);
    trace = {};
    Check(ObserveObjects(29, Record), "observe legacy action");
    auto* victim = new Victim;
    victim->Tag = &tag;
    victim->Strength = 1;
    victim->IsActive = true;
    victim->IsDown = true;
    victim->IsInLimbo = false;
    const auto ref = Reference(*victim);
    YR::Common::Engine::WorldChange pending(*victim, ObjectEvent::LeftWorld);
    Check(action(&owner, victim, &trigger, CELL_NONE), "legacy action removes tagged subject");
    pending.Commit();
    tag.Trigger = nullptr;
    Check(Resolve(ref).status == LookupStatus::NotRegistered && trace.size == 3 &&
        trace.rows[0].number == 9 && trace.rows[1].number == 11 && trace.rows[2].number == 15 &&
        trace.rows[1].notice.subject.id == ref.id && trace.rows[2].notice.subject.id == ref.id &&
        trace.rows[1].status == LookupStatus::Found && trace.rows[2].status == LookupStatus::NotRegistered,
        "outer operation cannot publish a second exit for the deleted subject");
    Check(StopObservingObjects(29, Record), "detach legacy action trace");
}

void CompareProduction()
{
    HouseTypeClass country("API_REPLAY_H");
    struct Order final : BuildingTypeClass {
        Order() : BuildingTypeClass("API_REPLAY") {}
        int Cost_Of(HouseClass*) const override { return 100; }
    } type;
    const auto key = TypeKey::From(type);
    const auto rng = Scen->RandomNumber;
    const int id = Scen->UniqueID;
    const int frame = Frame;
    const bool active = GameActive;
    auto replay = [&](bool listen) {
        trace = {};
        Scen->RandomNumber = Random2Class(151021967);
        Scen->UniqueID = id; // previous pass has already destroyed factory and product
        Frame = frame;
        HouseClass owner(&country);
        owner.IsHuman = true;
        GameActive = true;
        const auto begin = std::chrono::steady_clock::now();
        bool ok = !listen || ObserveObjects(29, Record);
        CRCEngine crc;
        {
            FactoryClass factory;
            const bool created = factory.Set(type, owner, false);
            ok &= created;
            if (created) factory.Compute_CRC(crc);
            const int held = owner.BQuantity.Peek(key.id);
            ok &= held == 1 && Owned(owner, key) == held && Active(owner, key) == owner.ABQuantity.Peek(key.id) &&
                Produced(owner, key) == owner.PBQuantity.Peek(key.id);
            crc(held);
            ++Frame;
            ok &= factory.Abandon();
            const int after = owner.BQuantity.Peek(key.id);
            ok &= !after && Owned(owner, key) == after;
            crc(after);
        }
        if (listen) ok &= StopObservingObjects(29, Record);
        const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - begin).count();
        GameActive = active;
        Check(ok, "factory order and cancellation agree with legacy counters");
        std::printf("Lifecycle replay listener=%d elapsed_ns=%lld trace_bytes=%zu\n", int(listen), ns, sizeof(trace));
        return std::array<std::uint64_t, 4>{std::uint64_t(Frame), std::uint64_t(crc()),
            Scen->RandomNumber.Diagnostic_State_Hash(), std::uint64_t(Scen->UniqueID)};
    };
    const auto baseline = replay(false);
    Check(!trace.size, "disabled trace has no entries");
    const auto observed = replay(true);
    Check(baseline == observed && trace.size == 2 && trace.counts[9] == 1 && trace.counts[15] == 1 &&
        trace.rows[0].notice.frame == frame && trace.rows[1].notice.frame == frame + 1 &&
        trace.rows[1].notice.reason == RemovalReason::FactoryAbandoned,
        "same commands, frames, factory checksum, RNG state and ID consumption");
    Frame = frame;
    Scen->RandomNumber = rng;
}

void Run(HouseClass& owner)
{
    CheckGenerations();
    CheckLegacyAction(owner);
    CompareProduction();
    YR::Common::Engine::ClearingScope clear;
}
}
