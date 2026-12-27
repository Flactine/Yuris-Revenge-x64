// SPDX-License-Identifier: GPL-3.0-or-later
#include "render_host.h"
#include "yrpp_a_guard.h"
#include "game/common_scenario.h"
#include "display/render_pass.h"
#include <bit>
#include <cstring>
#include <utility>

namespace GameExtensions::Rendering {
namespace {
using namespace YR::Display;
namespace N = YR::Common;

struct Subscription {
    std::uint64_t key{};
    std::shared_ptr<RenderProgram> program;
    YR_PrepareRenderV1 prepare{};
    void* user{};
};
struct Registry {
    std::array<Subscription, YR_RENDER_MAX_PASSES> slots;
    unsigned count{}, occupied{};
    bool connecting{}, installed{}, busy{};
};
thread_local Registry registry;
std::uint64_t nextHandle{}; // Simulation thread only. Never recycle on module reload.

// Bound the container before handing a copy to the driver. The DLL is trusted
// native code. This is a format check, not an interpreter or a DXBC sandbox.
bool ComputeContainer(const unsigned char* bytes, std::uint32_t size) noexcept
{
    if (!bytes || size < 44 || size > YR_RENDER_MAX_DXBC_BYTES || std::memcmp(bytes, "DXBC", 4)) return false;
    const auto word = [bytes](std::uint32_t offset) {
        std::uint32_t result;
        std::memcpy(&result, bytes + offset, sizeof(result));
        return result;
    };
    const auto chunks = word(28);
    if (word(24) != size || !chunks || chunks > (size - 32) / 4) return false;
    bool shader = false;
    for (std::uint32_t i = 0; i < chunks; ++i) {
        const auto pos = word(32 + i * 4);
        if (pos < 32 + chunks * 4 || pos > size - 8 || word(pos + 4) > size - pos - 8) return false;
        if (!std::memcmp(bytes + pos, "SHEX", 4) || !std::memcmp(bytes + pos, "SHDR", 4)) {
            if (shader || word(pos + 4) < 8 || word(pos + 8) != 0x00050050u) return false;
            shader = true;
        }
    }
    return shader;
}

constexpr unsigned ScenePriority = 27;
void SceneChanged(const N::ScenarioNotice& n) noexcept
{
    // Preflight rejection leaves the previous world intact.
    if (n.event == N::ScenarioEvent::Clearing || n.event == N::ScenarioEvent::RestoreFailed)
        renderScenario.store(0, std::memory_order_release);
}

void StopWatching() noexcept
{
    N::StopObservingScenario(ScenePriority, SceneChanged);
    renderScenario.store(0, std::memory_order_release);
}

void Prepare(RenderSubmission& out) noexcept
{
    auto& r = registry;
    if (!N::OnSimulationThread() || r.connecting || r.busy || !r.count || out.count ||
        ReadOnlyScope::Active() || !(out.frame.device.capabilities & YR_RENDER_VISIBLE_WORLD)) return;
    const auto scenario = N::Scenario();
    if (scenario.phase != N::Phase::Running || !scenario.generation) return;
    out.frame.scenario = scenario.generation;
    if (renderScenario.load(std::memory_order_relaxed) != scenario.generation)
        renderScenario.store(scenario.generation, std::memory_order_release);
    r.busy = true;
    ReadOnlyScope readOnly;
    N::Detail::PresentationScope presentation;
    for (unsigned i = 0; i < r.count; ++i) {
        const auto& s = r.slots[i];
        YR_RenderParametersV1 parameters{};
        if (s.prepare) {
            int result = -1;
            // Never give an extension the writable copy used for clipping.
            const auto frame = out.frame;
            try { result = s.prepare(s.user, &frame, &parameters); } catch (...) {}
            if (result != 1) {
                s.program->status = result == 0 ? YR_RENDER_SKIPPED : YR_RENDER_CALLBACK_FAILURE;
                continue;
            }
        }
        out.passes[out.count++] = {s.program, parameters};
    }
    r.busy = false;
}

std::uint64_t __cdecl Install(const YR_RenderPassDescV1* desc) noexcept
{
    auto& r = registry;
    if (!N::OnSimulationThread() || !r.connecting || r.installed || r.busy || r.count == r.slots.size() ||
        !desc || desc->struct_size < sizeof(*desc) || !desc->key || desc->reserved ||
        (desc->inputs & ~RenderInputMask) ||
        ((desc->inputs & YR_RENDER_SHADOWED_LIGHT) && (!(desc->inputs & YR_RENDER_SURFACES) ||
            !(desc->inputs & YR_RENDER_LOCAL_LIGHT))) ||
        !ComputeContainer(static_cast<const unsigned char*>(desc->bytecode), desc->byte_count)) return 0;
    unsigned pos = 0;
    while (pos < r.count && r.slots[pos].key < desc->key) ++pos;
    if (pos < r.count && r.slots[pos].key == desc->key) return 0;
    try {
        auto p = std::make_shared<RenderProgram>();
        const auto* data = static_cast<const unsigned char*>(desc->bytecode);
        p->dxbc.assign(data, data + desc->byte_count);
        if (!r.count && !N::ObserveScenario(ScenePriority, SceneChanged)) return 0;
        if (!++nextHandle) ++nextHandle;
        p->handle = nextHandle;
        p->inputs = desc->inputs;
        static_assert(YR_RENDER_MAX_PASSES < 32);
        p->cacheSlot = std::countr_zero(~r.occupied);
        r.occupied |= 1u << p->cacheSlot;
        requestedRenderInputs |= p->inputs;
        for (unsigned i = r.count; i > pos; --i) r.slots[i] = std::move(r.slots[i - 1]);
        r.slots[pos] = {desc->key, std::move(p), desc->prepare, desc->user};
        ++r.count;
        r.installed = true;
        prepareWorldPasses = Prepare;
        return nextHandle;
    } catch (...) { return 0; }
}

std::int32_t __cdecl Remove(std::uint64_t handle) noexcept
{
    auto& r = registry;
    if (!N::OnSimulationThread() || r.busy || !handle || ReadOnlyScope::Active() ||
        !N::DirectWritesAllowed()) return 0;
    for (unsigned i = 0; i < r.count; ++i) {
        if (r.slots[i].program->handle != handle) continue;
        r.slots[i].program->active.store(false, std::memory_order_release);
        r.occupied &= ~(1u << r.slots[i].program->cacheSlot);
        for (unsigned j = i + 1; j < r.count; ++j) r.slots[j - 1] = std::move(r.slots[j]);
        r.slots[--r.count] = {};
        requestedRenderInputs = 0;
        for (unsigned j = 0; j < r.count; ++j) requestedRenderInputs |= r.slots[j].program->inputs;
        if (!r.count) {
            prepareWorldPasses = nullptr;
            StopWatching();
        }
        return 1;
    }
    return 0;
}

std::uint32_t __cdecl Status(std::uint64_t handle) noexcept
{
    if (N::OnSimulationThread() && handle) {
        for (unsigned i = 0; i < registry.count; ++i) {
            const auto& p = *registry.slots[i].program;
            if (p.handle == handle) return p.status.load(std::memory_order_relaxed);
        }
    }
    return YR_RENDER_UNKNOWN;
}

std::int32_t __cdecl Read(YR_RenderDeviceInfoV1* out) noexcept
{
    if (!N::OnSimulationThread() || !out || out->struct_size < sizeof(*out)) return 0;
    *out = RenderDevicePublication::Read();
    return 1;
}
} // namespace

const YR_RenderDeviceV1* Device() noexcept
{
    static constexpr YR_RenderDeviceV1 api{sizeof(api), Read};
    return &api;
}

const YR_RenderPassV1* Passes() noexcept
{
    static constexpr YR_RenderPassV1 api{sizeof(api), Install, Remove, Status};
    return &api;
}

bool Lifecycle(Module::Stage stage) noexcept
{
    auto& r = registry;
    switch (stage) {
    case Module::Stage::Connecting:
        r.connecting = true;
        r.installed = false;
        break;
    case Module::Stage::Connected:
        r.connecting = false;
        break;
    case Module::Stage::CanStop:
        return N::OnSimulationThread() && !r.busy && (!r.count || N::DirectWritesAllowed());
    case Module::Stage::Stopping:
        prepareWorldPasses = nullptr;
        requestedRenderInputs = 0;
        r.occupied = 0;
        if (r.count) StopWatching();
        while (r.count) {
            auto& s = r.slots[--r.count];
            s.program->active.store(false, std::memory_order_release);
            s = {};
        }
        r.connecting = false;
        break;
    case Module::Stage::Disconnected:
        break;
    }
    return true;
}
} // namespace GameExtensions::Rendering
