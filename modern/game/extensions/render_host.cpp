// SPDX-License-Identifier: GPL-3.0-or-later
#include "render_host.h"
#include "atmosphere_state.h"
#include "yrpp_a_guard.h"
#include "game/common_scenario.h"
#include "game/seasonal_clock.h"
#include "display/render_pass.h"
#include "display/weather_controls.h"
#include "display/render_budget.h"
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
    unsigned inputs{};
    YR_WeatherControlV1 weather{};
};
struct Registry {
    std::array<Subscription, YR_RENDER_MAX_PASSES> slots;
    unsigned count{}, occupied{}, tick{};
    bool connecting{}, installed{}, busy{};
};
thread_local Registry registry;
thread_local WeatherEffects climate;
thread_local std::uint64_t nextFlash{};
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
    if (n.event == N::ScenarioEvent::Clearing || n.event == N::ScenarioEvent::RestoreFailed) {
        renderScenario.store(0, std::memory_order_release);
        registry.tick = 0;
        climate.ResetScene();
        seasonalClock.ResetHistory();
    }
}

void StopWatching() noexcept
{
    N::StopObservingScenario(ScenePriority, SceneChanged);
    renderScenario.store(0, std::memory_order_release);
}

void Prepare(RenderSubmission& out) noexcept
{
    auto& r = registry;
    if (!N::OnSimulationThread() || !renderBudget.Enhancements() || r.connecting || r.busy || !r.count || out.count ||
        ReadOnlyScope::Active() || !(out.frame.device.capabilities & YR_RENDER_VISIBLE_WORLD)) return;
    const auto scenario = N::Scenario();
    if (scenario.phase != N::Phase::Running || !scenario.generation) return;
    out.world = YR::ECS::WorldLifetime();
    out.frame.scenario = scenario.generation;
    r.tick = out.frame.tick;
    if (renderScenario.load(std::memory_order_relaxed) != scenario.generation)
        renderScenario.store(scenario.generation, std::memory_order_release);
    r.busy = true;
    ReadOnlyScope readOnly;
    N::Detail::PresentationScope presentation;
    for (unsigned i = 0; i < r.count; ++i) {
        const auto& s = r.slots[i];
        YR_RenderParametersV1 parameters{};
        unsigned events{};
        const bool provider=s.program->handle==weatherPanel.owner;
        const auto batch=provider && !s.program->impactDxbc.empty() ?
            climate.Snapshot(out.frame,events) : nullptr;
        if (s.prepare) {
            int result = -1;
            // Never give an extension the writable copy used for clipping.
            auto frame = out.frame;
            if (events) frame.native_effects|=YR_RENDER_IMPACTS;
            try { result = s.prepare(s.user, &frame, &parameters); } catch (...) {}
            if (result != 1) {
                s.program->status = result == 0 ? YR_RENDER_SKIPPED : YR_RENDER_CALLBACK_FAILURE;
                continue;
            }
        }
        const auto flash=provider && climate.tick==out.frame.tick && climate.sky.strike_tick &&
            climate.sky.strike_tick==climate.lastStrike ? climate.token : 0;
        out.passes[out.count++] = {s.program, parameters, s.inputs, flash, batch, events};
    }
    r.busy = false;
}

bool ValidInputs(unsigned inputs) noexcept
{
    return !(inputs & ~RenderInputMask) && (!(inputs & YR_RENDER_SHADOWED_LIGHT) ||
        ((inputs & YR_RENDER_SURFACES) && (inputs & YR_RENDER_LOCAL_LIGHT)));
}

void RefreshInputs() noexcept
{
    requestedRenderInputs = 0;
    for (unsigned j=0; j<registry.count; ++j) requestedRenderInputs |= registry.slots[j].inputs;
}

bool ChangeWeather(const YR_WeatherOptionsV1& options) noexcept
{
    auto& r=registry;
    if (!N::OnSimulationThread() || r.connecting || r.busy || ReadOnlyScope::Active() ||
        !weatherPanel.owner || !WeatherPanel::Valid(options)) return false;
    for (unsigned i=0; i<r.count; ++i) {
        auto& s=r.slots[i];
        if (s.program->handle!=weatherPanel.owner || !s.weather) continue;
        r.busy=true;
        struct End { ~End() { registry.busy=false; } } end;
        ReadOnlyScope readOnly;
        N::Detail::PresentationScope presentation;
        try {
            YR_WeatherPlanV1 plan{};
            const auto requested=options;
            if (s.weather(s.user,YR_WEATHER_PREVIEW,&requested,&plan)!=1 || !ValidInputs(plan.inputs))
                return false;
            SeasonalClock next;
            if (plan.period) {
                if (!next.Configure({{},plan.period,options.full_ticks,plan.rates})) return false;
                next.owner=s.program->handle;
            }
            next.ContinueFrom(seasonalClock,r.tick);
            if (s.weather(s.user,YR_WEATHER_APPLY,&requested,nullptr)!=1) return false;
            // All allocations and validation precede the commit.
            seasonalClock=std::move(next);
            constexpr unsigned storm=YR_WEATHER_PRECIPITATION|YR_WEATHER_LIGHTNING|YR_WEATHER_THUNDER;
            if (options.mode!=weatherPanel.options.mode || ((options.flags^weatherPanel.options.flags)&storm))
                climate.StopStorm();
            if ((options.flags^weatherPanel.options.flags)&(YR_WEATHER_BLOOD|YR_WEATHER_RICOCHETS))
                climate.count=0;
            s.inputs=plan.inputs;
            RefreshInputs();
            return true;
        } catch (...) { return false; }
    }
    return false;
}

std::uint64_t __cdecl Install(const YR_RenderPassDescV1* desc) noexcept
{
    auto& r = registry;
    if (!N::OnSimulationThread() || !r.connecting || r.installed || r.busy || r.count == r.slots.size() ||
        !desc || desc->struct_size < sizeof(*desc) || !desc->key ||
        ((desc->reserved != 0) != ((desc->inputs & YR_RENDER_REGIONAL) != 0)) ||
        (desc->reserved && (desc->inputs & YR_RENDER_PIXEL_LOCAL)) ||
        !ValidInputs(desc->inputs & ~(YR_RENDER_SEASONAL_ART | YR_RENDER_WEATHER_PANEL |
            YR_RENDER_PIXEL_LOCAL | YR_RENDER_REGIONAL)) ||
        ((desc->inputs & (YR_RENDER_SEASONAL_ART | YR_RENDER_WEATHER_PANEL)) &&
            (seasonalClock.owner || weatherPanel.owner)) ||
        !ComputeContainer(static_cast<const unsigned char*>(desc->bytecode), desc->byte_count)) return 0;
    unsigned pos = 0;
    while (pos < r.count && r.slots[pos].key < desc->key) ++pos;
    if (pos < r.count && r.slots[pos].key == desc->key) return 0;
    try {
        SeasonalClock candidate;
        WeatherPanel panel;
        YR_WeatherControlV1 control{};
        if (desc->inputs & YR_RENDER_WEATHER_PANEL) {
            if (desc->struct_size < sizeof(YR_WeatherRenderPassV1)) return 0;
            const auto& w=*reinterpret_cast<const YR_WeatherRenderPassV1*>(desc);
            control=w.control;
            if (!control || !panel.Bind(desc->key,w.section,w.options,ChangeWeather) ||
                ((desc->inputs & YR_RENDER_SEASONAL_ART) && w.options.full_ticks!=w.season.full_ticks))
                return 0;
        }
        if (desc->inputs & YR_RENDER_SEASONAL_ART) {
            if (desc->struct_size < sizeof(YR_SeasonalRenderPassV1) ||
                !candidate.Configure(*reinterpret_cast<const YR_SeasonalRenderPassV1*>(desc))) return 0;
        }
        auto p = std::make_shared<RenderProgram>();
        WeatherEffects effects;
        if (control) {
            const auto& w=*reinterpret_cast<const YR_WeatherRenderPassV1*>(desc);
            effects.query=w.atmosphere;
            if (w.reserved || !effects.Guns(w.ricochet_weapons)) return 0;
            if (w.impact_bytes || w.impact_bytecode) {
                const auto* bytes=static_cast<const unsigned char*>(w.impact_bytecode);
                if (!ComputeContainer(bytes,w.impact_bytes)) return 0;
                p->impactDxbc.assign(bytes,bytes+w.impact_bytes);
            }
        }
        const auto* data = static_cast<const unsigned char*>(desc->bytecode);
        p->dxbc.assign(data, data + desc->byte_count);
        if (!r.count && !N::ObserveScenario(ScenePriority, SceneChanged)) return 0;
        if (!++nextHandle) ++nextHandle;
        p->handle = nextHandle;
        p->inputs = desc->inputs & RenderInputMask;
        p->margins = desc->reserved;
        p->pixelLocal = (desc->inputs & YR_RENDER_PIXEL_LOCAL) != 0;
        if (desc->inputs & YR_RENDER_SEASONAL_ART) {
            candidate.owner = p->handle;
            seasonalClock = std::move(candidate);
        }
        static_assert(YR_RENDER_MAX_PASSES < 32);
        p->cacheSlot = std::countr_zero(~r.occupied);
        r.occupied |= 1u << p->cacheSlot;
        if (control) {
            panel.owner=p->handle;
            climate=std::move(effects);
            weatherPanel=panel;
        }
        requestedRenderInputs |= p->inputs;
        for (unsigned i = r.count; i > pos; --i) r.slots[i] = std::move(r.slots[i - 1]);
        r.slots[pos] = {desc->key, std::move(p), desc->prepare, desc->user, desc->inputs & RenderInputMask, control};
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
        if (seasonalClock.owner == handle || weatherPanel.owner == handle) seasonalClock = {};
        if (weatherPanel.owner == handle) {
            climate.ResetScene();
            climate={};
            weatherPanel={};
        }
        r.slots[i].program->active.store(false, std::memory_order_release);
        r.occupied &= ~(1u << r.slots[i].program->cacheSlot);
        for (unsigned j = i + 1; j < r.count; ++j) r.slots[j - 1] = std::move(r.slots[j]);
        r.slots[--r.count] = {};
        RefreshInputs();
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

bool KineticRound(const char* name) noexcept
{
    return weatherPanel.owner && renderBudget.Enhancements() && (weatherPanel.options.flags & YR_WEATHER_RICOCHETS) &&
        climate.Matches(name);
}

void EmitImpact(YR_ImpactV1 event) noexcept
{
    if (weatherPanel.owner && renderBudget.Enhancements() && !registry.busy && !registry.connecting) climate.Push(event);
}

ThunderCue UpdateSky(unsigned tick,unsigned theater,std::uint64_t now) noexcept
{
    if (!weatherPanel.owner || !climate.query) return {};
    auto& r=registry;
    if (r.busy || r.connecting || ReadOnlyScope::Active() || !N::OnSimulationThread()) return {};
    if (renderBudget.Enhancements() && N::Scenario().phase==N::Phase::Running &&
        (RenderDevicePublication::Read().capabilities&YR_RENDER_VISIBLE_WORLD)) {
        for (unsigned i=0;i<r.count;++i) {
            const auto& s=r.slots[i];
            if (s.program->handle!=weatherPanel.owner) continue;
            if (s.program->status.load(std::memory_order_relaxed)>=YR_RENDER_BAD_SHADER) break;
            r.busy=true;
            struct End { ~End() { registry.busy=false; } } end;
            ReadOnlyScope readOnly;
            N::Detail::PresentationScope presentation;
            YR_AtmosphereV1 sky{1.f};
            try {
                if (climate.query(s.user,tick,theater,&sky)==1)
                    return climate.Advance(sky,tick,now,s.program->submittedFlash.load(std::memory_order_acquire),nextFlash);
            } catch (...) {}
            break;
        }
    }
    climate.StopStorm();
    return {};
}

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
        climate.ResetScene();
        climate={};
        weatherPanel = {};
        seasonalClock = {};
        r.tick = 0;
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
