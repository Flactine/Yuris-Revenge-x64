// SPDX-License-Identifier: GPL-3.0-or-later
#include "game/extensions/simulation_bridge.h"
#include "game/extensions/techno_ref.h"
#include "game/engine_commands.h"
#include <thread>

namespace SimulationBridgeCheck {
namespace Native = YR::Common;
namespace Bridge = GameExtensions::SimulationBridge;
struct Vehicle final : UnitClass {
    int calls{};
    bool Captured(HouseClass* owner, bool announce) override {
        ++calls;
        return owner == House && !announce;
    }
};
struct Probe {
    YR_TechnoRefV1 ref;
    int slot, id;
    uint64_t previous{};
    int local{}, authorized{};
    bool collecting{};
};
static Probe* probe;

void __cdecl Unexpected(void*, uint64_t) { Verify(false,"unexpected simulation entry"); }

void __cdecl Authorized(void* context, uint64_t token)
{
    auto& p = *static_cast<Probe*>(context);
    const auto* api = Bridge::Service();
    int32_t out = 999;
    const auto before = Scen->RandomNumber.Diagnostic_State_Hash();
    Verify(token && token != p.previous && !Bridge::Invoke(Unexpected,nullptr) &&
        api->random_range(p.previous,0,9,&out) == YR_SIM_DENIED &&
        api->defer_capture(p.previous,&p.ref,p.slot,p.id,0) == YR_SIM_DENIED,
        "simulation callback denies stale tokens and re-entry");
    {
        Native::Engine::InputScope input;
        Verify(api->random_range(token,0,9,&out) == YR_SIM_DENIED, "input cannot sample");
    }
    {
        Native::Engine::PresentationScope ui;
        Verify(api->defer_capture(token,&p.ref,p.slot,p.id,0) == YR_SIM_DENIED, "UI cannot enqueue");
    }
    std::thread worker([&] {
        Verify(api->random_range(token,0,9,&out) == YR_SIM_DENIED, "worker cannot sample");
    });
    worker.join();
    Scen->RandomNumber.unknown_00 = true;
    Verify(api->random_range(token,1,8,&out) == YR_SIM_REJECTED, "disabled random stream rejects requests");
    Scen->RandomNumber.unknown_00 = false;
    Verify(api->random_range(token,0,9,nullptr) == YR_SIM_BAD_ARGUMENT &&
        api->random_range(token,5,4,&out) == YR_SIM_BAD_ARGUMENT &&
        api->random_range(token,INT32_MIN,INT32_MAX,&out) == YR_SIM_BAD_ARGUMENT &&
        api->random_range(token,0,INT32_MAX,&out) == YR_SIM_BAD_ARGUMENT && out == 999 &&
        api->random_range(token,-4,-4,&out) == YR_SIM_SAMPLED && out == -4 &&
        Scen->RandomNumber.Diagnostic_State_Hash() == before,
        "denied, invalid and constant random ranges consume nothing");
    auto expected = Scen->RandomNumber;
    const auto sample = expected(-10,40);
    Verify(api->random_range(token,-10,40,&out) == YR_SIM_SAMPLED && out == sample &&
        Scen->RandomNumber.Diagnostic_State_Hash() == expected.Diagnostic_State_Hash(),
        "simulation draws exactly once from the saved scenario stream");
    auto stale = p.ref;
    ++stale.registration;
    Verify(api->defer_capture(token,&p.ref,p.slot,p.id,2) == YR_SIM_BAD_ARGUMENT &&
        api->defer_capture(token,&p.ref,p.slot,p.id+1,0) == YR_SIM_EXPIRED &&
        api->defer_capture(token,&stale,p.slot,p.id,0) == YR_SIM_EXPIRED &&
        api->defer_capture(token,&p.ref,p.slot,p.id,0) == YR_SIM_QUEUED,
        "simulation validates identities and queues only the live request");
    p.previous = token;
    ++p.authorized;
}

void OnSimulation(const Native::MapNotice&) noexcept
{
    Verify(Bridge::Invoke(Authorized,probe) == probe->collecting, "only a collecting batch issues tokens");
    Verify(Bridge::Service()->defer_capture(probe->previous,&probe->ref,probe->slot,probe->id,0) == YR_SIM_DENIED,
        "authorization expires before returning to the observer");
}

void OnLocal(const Native::MapNotice&) noexcept
{
    Verify(!Bridge::Invoke(Unexpected,nullptr), "local observer cannot issue simulation tokens");
    ++probe->local;
}
}

static void CheckSimulationBridge(HouseClass& player)
{
    using namespace SimulationBridgeCheck;
    const auto* api = Bridge::Service();
    Verify(api->struct_size == sizeof(*api) && !Bridge::Invoke(Unexpected,nullptr),
        "simulation ABI grants no ambient permissions");
    Native::Engine::Transition start(Native::Phase::Initializing);
    Verify(start.Begin(GAME_NORMAL), "start simulation bridge fixture");
    start.Commit();
    const auto original = Scen->RandomNumber;
    Scen->RandomNumber = Random2Class(123);
    UnitTypeClass type("SIM_TEST");
    Vehicle actor;
    actor.Class = &type;
    actor.House = &player;
    actor.IsActive = true;
    actor.Strength = 55;
    Probe state{GameExtensions::TechnoRefs::Make(actor),player.Fetch_Heap_ID(),player.Fetch_ID()};
    probe = &state;
    Verify(Native::ObserveSimulationMap(31,OnSimulation) && Native::ObserveMap(31,OnLocal),
        "install test-only map observers");
    const auto publish = [&] { Native::Detail::mapEvents.Publish({75,state.id,-1,Native::Scenario()}); };
    publish();
    {
        Native::Engine::SimulationBatch batch;
        state.collecting = true;
        publish();
        Verify(!actor.calls && !Native::Engine::CanSave() && Native::Engine::DrainCaptures() == 1 &&
            actor.calls == 1 && !Native::Engine::DrainCaptures() && Native::Engine::CanSave(),
            "native batch executes the queued request once");
        publish();
        actor.DestructionSettled = true;
        Verify(!Native::Engine::DrainCaptures() && actor.calls == 1 && Native::Engine::CanSave() &&
            state.local == 3 && state.authorized == 2, "drain rechecks targets after settlement");
    }
    Native::Engine::Retire();
    probe = nullptr;
    actor.DestructionSettled = false;
    actor.Class = nullptr;
    actor.House = nullptr;
    Scen->RandomNumber = original;
}
