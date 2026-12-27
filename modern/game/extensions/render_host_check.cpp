// SPDX-License-Identifier: GPL-3.0-or-later
#include "render_host.h"
#include "yrpp_a_guard.h"
#include "game/engine_scenario.h"
#include "display/render_pass.h"
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <string>

using namespace GameExtensions;
using namespace YR::Display;
namespace N = YR::Common;
int Frame = 37;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #x); return 1; } } while (0)

namespace {
enum class Exposure { Normal, Short, Missing, IncorrectSize, WrongAbi, NullFunction };
Exposure exposure{};
int32_t __cdecl Publish(const YR_ServicesV1* api)
{
    if (exposure == Exposure::Missing) return 0;
    const auto* device = Rendering::Device();
    static YR_RenderPassV1 table;
    table = *Rendering::Passes();
    if (exposure == Exposure::IncorrectSize) --table.struct_size;
    if (exposure == Exposure::NullFunction) table.install = nullptr;
    const auto version = exposure == Exposure::WrongAbi ? 2 : 1;
    return api->publish(api->context, YR_RENDER_DEVICE_SERVICE, 1, device, sizeof(*device)) ||
        api->publish(api->context, YR_RENDER_PASS_SERVICE, version, &table,
            sizeof(table) - (exposure == Exposure::Short));
}

struct Probe {
    uint64_t handle{};
    int result{};
    unsigned calls{};
    bool protectedCall{};
};
int32_t __cdecl Callback(void* user, const YR_RenderFrameV1* frame, YR_RenderParametersV1* params)
{
    auto& probe = *static_cast<Probe*>(user);
    ++probe.calls;
    probe.protectedCall = frame->scenario == 41 && frame->tick == 37 && ReadOnlyScope::Active() &&
        !N::CommandsAllowed() && !Rendering::Lifecycle(Module::Stage::CanStop) &&
        !Rendering::Passes()->remove(probe.handle) && !params->words[5];
    params->words[5] = 7;
    if (probe.result < 0) throw 1;
    return probe.result;
}
}

int wmain(int argc, wchar_t** argv)
{
    CHECK(argc == 4);
    const auto* pass = Rendering::Passes();
    const auto* device = Rendering::Device();
    YR_RenderDeviceInfoV1 info{};
    CHECK(!device->read(nullptr) && !device->read(&info));
    info.struct_size = sizeof(info);
    CHECK(device->read(&info) && !info.generation && !info.capabilities);
    RenderDevicePublication live;
    {
        RenderDevicePublication previous;
        previous.Publish(true, false);
        live.Publish(true, true);
        CHECK(previous.Generation() != live.Generation());
    }
    CHECK(device->read(&info) && info.generation == live.Generation() && (info.capabilities & YR_RENDER_WARP));
    N::Detail::current = {41, N::Phase::Running, 0};
    RenderSubmission submission{};
    submission.frame = {sizeof(YR_RenderFrameV1), 37, 0, info};
    Module module(nullptr, nullptr, Publish, nullptr, nullptr, Rendering::Lifecycle);
    for (auto mode : {Exposure::Missing, Exposure::WrongAbi, Exposure::Short, Exposure::IncorrectSize, Exposure::NullFunction}) {
        exposure = mode;
        CHECK(!module.Load(argv[1]) && !prepareWorldPasses);
        module.Stop();
    }
    exposure = Exposure::Normal;
    CHECK(module.Load(argv[3]) && !prepareWorldPasses); // Connect rolled back.
    CHECK(!module.Load(argv[1]) && prepareWorldPasses);
    prepareWorldPasses(submission);
    CHECK(submission.count == 1 && submission.frame.scenario == 41 && requestedRenderInputs == RenderInputMask);
    auto first = submission.passes[0].program;
    CHECK(first && first->active && !first->dxbc.empty() && pass->status(first->handle) == YR_RENDER_PENDING);
    CHECK(std::bit_cast<float>(submission.passes[0].parameters.words[0]) == 0.5f);
    CHECK(!pass->install(nullptr) && !pass->remove(0) && pass->status(0) == YR_RENDER_UNKNOWN);
    module.Stop();
    CHECK(!prepareWorldPasses && !requestedRenderInputs && !first->active && !GetModuleHandleW(argv[1]));
    CHECK(!pass->remove(first->handle) && pass->status(first->handle) == YR_RENDER_UNKNOWN);
    for (const bool reverse : {false, true}) {
        CHECK(!_wputenv_s(L"YR_X64_EXTENSION", argv[reverse ? 2 : 1]));
        CHECK(!_wputenv_s(L"YR_X64_EXTENSIONS", argv[reverse ? 1 : 2]));
        module.Load_Configured();
        CHECK(prepareWorldPasses);
        submission.Clear();
        prepareWorldPasses(submission);
        CHECK(submission.count == 2);
        const auto& a = submission.passes[0].program;
        const auto& b = submission.passes[1].program;
        // Handles follow connection order, dispatch order follows provider keys.
        CHECK((a->handle > b->handle) == reverse);
        CHECK((a->cacheSlot > b->cacheSlot) == reverse && a->cacheSlot != b->cacheSlot);
        CHECK(pass->remove(a->handle) == 1 && !a->active && b->active);
        CHECK(!pass->remove(a->handle) && requestedRenderInputs == RenderInputMask);
        module.Stop();
        CHECK(!prepareWorldPasses && !b->active && !GetModuleHandleW(argv[2]));
    }
    // Opt-in interoperability test for an independently built, trusted
    // world shader. Neither the engine nor this fixture links its library.
    if (const auto* path = _wgetenv(L"YR_TEST_RENDER_PEER"); path && *path) {
        const std::wstring peerName(path);
        const auto* peer = peerName.c_str();
        for (const bool reverse : {false, true}) {
            CHECK(!_wputenv_s(L"YR_X64_EXTENSION", reverse ? peer : argv[1]));
            CHECK(!_wputenv_s(L"YR_X64_EXTENSIONS", reverse ? argv[1] : peer));
            module.Load_Configured();
            CHECK(prepareWorldPasses);
            RenderSubmission paired{};
            paired.frame = {sizeof(YR_RenderFrameV1), 37, 0, info, 640, 480, 0, 0, 512, 448};
            prepareWorldPasses(paired);
            CHECK(paired.count == 2);
            auto a = paired.passes[0].program, b = paired.passes[1].program;
            CHECK(a->active && b->active && a->handle != b->handle && a->cacheSlot != b->cacheSlot);
            module.Stop();
            CHECK(!prepareWorldPasses && !requestedRenderInputs && !a->active && !b->active);
            CHECK(!GetModuleHandleW(peer) && !GetModuleHandleW(argv[1]));
        }
        std::puts("External pass: both load orders, prepare, revocation and unload passed.");
    }
    // Reload from the copy after both providers have actually been unloaded.
    Probe probe{};
    auto copy = first->dxbc;
    YR_RenderPassDescV1 desc{sizeof(desc), uint32_t(copy.size()), copy.data(), 91, Callback, &probe};
    CHECK(!pass->install(&desc));
    using Stage = Module::Stage;
    CHECK(Rendering::Lifecycle(Stage::Connecting));
    --desc.struct_size;
    CHECK(!pass->install(&desc));
    ++desc.struct_size;
    desc.byte_count = YR_RENDER_MAX_DXBC_BYTES + 1;
    CHECK(!pass->install(&desc));
    desc.byte_count = uint32_t(copy.size()) - 1;
    CHECK(!pass->install(&desc));
    ++desc.byte_count;
    copy[0] ^= 1;
    CHECK(!pass->install(&desc));
    copy[0] ^= 1;
    desc.reserved = 1;
    CHECK(!pass->install(&desc));
    desc.reserved = 0;
    desc.inputs = YR_RENDER_DX11;
    CHECK(!pass->install(&desc) && !requestedRenderInputs);
    desc.inputs = YR_RENDER_SHADOWED_LIGHT | YR_RENDER_LOCAL_LIGHT;
    CHECK(!pass->install(&desc) && !requestedRenderInputs);
    desc.inputs = YR_RENDER_SHADOWED_LIGHT | YR_RENDER_SURFACES;
    CHECK(!pass->install(&desc) && !requestedRenderInputs);
    desc.inputs = RenderInputMask;
    const auto occupied = +[](const N::ScenarioNotice&) noexcept {};
    CHECK(N::ObserveScenario(27, occupied));
    CHECK(!pass->install(&desc) && !prepareWorldPasses && !requestedRenderInputs);
    CHECK(N::StopObservingScenario(27, occupied));
    probe.handle = pass->install(&desc);
    CHECK(requestedRenderInputs == RenderInputMask);
    CHECK(probe.handle && !pass->install(&desc));
    {
        N::Engine::PresentationScope locked;
        CHECK(!Rendering::Lifecycle(Stage::CanStop) && !pass->remove(probe.handle));
    }
    CHECK(Rendering::Lifecycle(Stage::Connected));
    CHECK(Rendering::Lifecycle(Stage::Connecting) && !pass->install(&desc)); // Duplicate key.
    CHECK(Rendering::Lifecycle(Stage::Connected));
    copy[0] ^= 1; // Not retained.
    submission.Clear();
    N::Detail::current.phase = N::Phase::Loading;
    prepareWorldPasses(submission);
    CHECK(!submission.count && !probe.calls);
    N::Detail::current.phase = N::Phase::Running;
    std::thread worker([&] {
        if (device->read(&info) || pass->remove(probe.handle) || pass->status(probe.handle) ||
            pass->install(&desc) || prepareWorldPasses) std::abort();
    });
    worker.join();
    for (int result : {0, -1, 1}) {
        probe.result = result;
        prepareWorldPasses(submission);
        CHECK(probe.protectedCall && !ReadOnlyScope::Active() && N::CommandsAllowed());
        CHECK(submission.count == (result == 1));
        if (!result) CHECK(pass->status(probe.handle) == YR_RENDER_SKIPPED);
        if (result < 0) CHECK(pass->status(probe.handle) == YR_RENDER_CALLBACK_FAILURE);
    }
    CHECK(probe.calls == 3 && submission.passes[0].program->dxbc == first->dxbc);
    CHECK(submission.passes[0].parameters.words[5] == 7);
    CHECK(renderScenario == 41);
    { N::Engine::Transition rejected(N::Phase::Loading); }
    CHECK(renderScenario == 41);
    {
        N::Engine::Transition next(N::Phase::Loading);
        CHECK(next.Begin(0) && !renderScenario);
        next.Commit();
    }
    CHECK(!renderScenario);
    submission.Clear();
    prepareWorldPasses(submission);
    CHECK(submission.count == 1 && submission.frame.scenario == 42 && renderScenario == 42);
    CHECK(Rendering::Lifecycle(Stage::Stopping) && !prepareWorldPasses && !requestedRenderInputs);
    CHECK(!submission.passes[0].program->active && Rendering::Lifecycle(Stage::Disconnected));
    CHECK(!renderScenario && N::Detail::management.Empty());
    // Fill the registry with zero-parameter passes, then reuse the released
    // slot under a new key. A new module must never inherit the prior handle.
    copy = first->dxbc;
    desc.bytecode = copy.data();
    desc.prepare = nullptr;
    desc.user = nullptr;
    std::array<uint64_t,YR_RENDER_MAX_PASSES> handles{};
    for (unsigned i=0; i<handles.size(); ++i) {
        desc.inputs = i == 1 ? YR_RENDER_TILE_GEOMETRY : YR_RENDER_BUILDING_HEIGHT;
        desc.key = 100u - i;
        CHECK(Rendering::Lifecycle(Stage::Connecting));
        handles[i] = pass->install(&desc);
        CHECK(handles[i] && Rendering::Lifecycle(Stage::Connected));
    }
    desc.key = 200;
    CHECK(Rendering::Lifecycle(Stage::Connecting) && !pass->install(&desc));
    CHECK(Rendering::Lifecycle(Stage::Connected));
    CHECK(pass->remove(handles[1]) && requestedRenderInputs == YR_RENDER_BUILDING_HEIGHT);
    CHECK(Rendering::Lifecycle(Stage::Connecting));
    const auto replacement = pass->install(&desc);
    CHECK(replacement && replacement != handles[1] && Rendering::Lifecycle(Stage::Connected));
    submission.Clear();
    prepareWorldPasses(submission);
    CHECK(submission.count == handles.size() && submission.passes.back().program->cacheSlot == 1);
    CHECK(submission.passes.back().program->handle == replacement && !pass->remove(handles[1]));
    CHECK(!submission.passes[0].parameters.words[5]);
    for (auto& item : submission.passes) CHECK(pass->remove(item.program->handle));
    CHECK(!renderScenario && !prepareWorldPasses && N::Detail::management.Empty());
    CHECK(Rendering::Lifecycle(Stage::Stopping) && !requestedRenderInputs);
    CHECK(Rendering::Lifecycle(Stage::Disconnected));
    return 0;
}
