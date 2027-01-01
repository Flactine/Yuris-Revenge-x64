// SPDX-License-Identifier: GPL-3.0-or-later
#include "render_host.h"
#include "atmosphere.h"
#include "yrpp_a_guard.h"
#include "game/engine_scenario.h"
#include "game/seasonal_clock.h"
#include "display/render_pass.h"
#include "display/weather_controls.h"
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
    desc.inputs = 0x80000000u | YR_RENDER_PIXEL_LOCAL;
    CHECK(!pass->install(&desc) && !requestedRenderInputs);
    desc.inputs = RenderInputMask | YR_RENDER_REGIONAL;
    CHECK(!pass->install(&desc) && !requestedRenderInputs);
    desc.reserved = YR_RenderMargins(16,226,16,32);
    desc.inputs |= YR_RENDER_PIXEL_LOCAL;
    CHECK(!pass->install(&desc) && !requestedRenderInputs);
    desc.reserved = 0;
    desc.inputs = RenderInputMask | YR_RENDER_PIXEL_LOCAL;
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
    CHECK(submission.passes[0].program->pixelLocal && submission.passes[0].Inputs() == RenderInputMask);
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
    CHECK(Rendering::Lifecycle(Stage::Connecting));
    desc.inputs = YR_RENDER_SEASONAL_ART | YR_RENDER_SURFACES;
    CHECK(!pass->install(&desc)); // Not enough space for the extended descriptor.
    std::uint8_t rates[]{255,255,0,0};
    YR_SeasonalRenderPassV1 season{desc,4,4,rates};
    season.pass.struct_size = sizeof(season);
    season.period = YR_RENDER_MAX_SEASON_TICKS+1;
    CHECK(!pass->install(&season.pass));
    season.period = 4;
    season.full_ticks = 0;
    CHECK(!pass->install(&season.pass));
    season.full_ticks = 4;
    season.rates = nullptr;
    CHECK(!pass->install(&season.pass));
    season.rates = rates;
    const auto owner = pass->install(&season.pass);
    CHECK(owner && seasonalClock.owner == owner && requestedRenderInputs == YR_RENDER_SURFACES);
    rates[0] = 0; // The host has an independent copy.
    CHECK(Rendering::Lifecycle(Stage::Connected));
    CHECK(Rendering::Lifecycle(Stage::Connecting));
    ++season.pass.key;
    CHECK(!pass->install(&season.pass));
    CHECK(Rendering::Lifecycle(Stage::Connected));
    CompletionStamp placed{}, built = CompletionStamp::Pending();
    CHECK(seasonalClock.Stage(placed,0) == 64 && seasonalClock.Stage(built,0,true) == 0);
    built.Open(0);
    CHECK(seasonalClock.Stage(built,0) == 0 && seasonalClock.Stage(built,1) == 16);
    CHECK(seasonalClock.Stage(built,2) == 32 && seasonalClock.Stage(built,4) == 32);
    auto newer = CompletionStamp::Pending();
    newer.Open(3);
    built.Open(4); // Recapture never resets completion.
    CompletionStamp restored{};
    std::memcpy(&restored,&built,sizeof(restored));
    CHECK(seasonalClock.Stage(restored,5) == 48 && seasonalClock.Stage(newer,5) == 16);
    CHECK(seasonalClock.Stage(built,6) == 64 && seasonalClock.Stage(built,UINT32_MAX) == 64);
    CHECK(seasonalClock.Stage(built,2) == 32 && seasonalClock.Stage(newer,1) == 64);
    CHECK(pass->remove(owner) && !seasonalClock.owner && seasonalClock.Stage(built,1) == 64);
    CHECK(Rendering::Lifecycle(Stage::Connecting));
    CHECK(pass->install(&season.pass) && Rendering::Lifecycle(Stage::Connected));
    CHECK(Rendering::Lifecycle(Stage::Stopping) && !requestedRenderInputs);
    CHECK(!seasonalClock.owner && seasonalClock.prefix.empty());
    CHECK(Rendering::Lifecycle(Stage::Disconnected));

    CHECK(Rendering::Lifecycle(Stage::Connecting));
    YR_WeatherRenderPassV1 weather{};
    weather.season.pass=desc;
    auto& request=weather.season.pass;
    request.inputs=YR_RENDER_WEATHER_PANEL|YR_RENDER_SURFACES;
    CHECK(!pass->install(&request));
    request.struct_size=sizeof(weather);
    weather.options={YR_WEATHER_CLEAR,YR_WEATHER_FLAGS,4,YR_WEATHER_FLAGS};
    weather.section="Aurora";
    CHECK(!pass->install(&request));
    weather.control=[](void*,uint32_t op,const YR_WeatherOptionsV1* value,YR_WeatherPlanV1* plan) -> int32_t {
        if (!ReadOnlyScope::Active() || !value) return 0;
        if (op==YR_WEATHER_APPLY) return !plan && value->mode!=YR_WEATHER_AFTER_RAIN;
        if (op!=YR_WEATHER_PREVIEW || !plan) return 0;
        static const uint8_t rain[]{255,255,0,0};
        if (value->mode==YR_WEATHER_AUTO) *plan={YR_RENDER_BUILDING_HEIGHT,4,rain};
        else if (value->mode==YR_WEATHER_DRIZZLE) *plan={YR_RENDER_SHADOWED_LIGHT,0,nullptr};
        else *plan={YR_RENDER_SURFACES,0,nullptr};
        return 1;
    };
    weather.section="Bad]Section";
    CHECK(!pass->install(&request));
    char section[]="Aurora";
    weather.section=section;
    weather.atmosphere=[](void*,uint32_t tick,uint32_t,YR_AtmosphereV1* sky)->int32_t {
        if (!ReadOnlyScope::Active()) return 0;
        if (tick==49) { *sky={2.f,1,49,343}; return 1; }
        *sky={0.08f,1,(tick==50 || tick==80 || tick==100) ? tick : 0u,343};
        return 1;
    };
    weather.impact_bytecode=request.bytecode;
    weather.impact_bytes=42;
    CHECK(!pass->install(&request));
    weather.impact_bytes=request.byte_count;
    weather.ricochet_weapons="SA,,X";
    CHECK(!pass->install(&request));
    char names[]="m60,Vulcan2";
    weather.ricochet_weapons=names;
    const auto handle=pass->install(&request);
    names[0]='X';
    section[0]='X';
    CHECK(handle && !std::strcmp(weatherPanel.section,"Aurora") && weatherPanel.owner==handle);
    CHECK(Rendering::Lifecycle(Stage::Connected));
    CHECK(Rendering::Lifecycle(Stage::Connecting) && !pass->install(&season.pass));
    CHECK(Rendering::Lifecycle(Stage::Connected));
    // Toggle auto after a dry start and keep the earlier GPU submission intact.
    submission.Clear();
    submission.frame.tick=8;
    prepareWorldPasses(submission);
    CHECK(submission.count==1 && submission.passes[0].Inputs()==YR_RENDER_SURFACES);
    CHECK(weatherPanel.Set(0,YR_WEATHER_AUTO) && seasonalClock.owner==handle);
    CHECK(requestedRenderInputs==YR_RENDER_BUILDING_HEIGHT && submission.passes[0].Inputs()==YR_RENDER_SURFACES);
    CHECK(seasonalClock.Stage(built,8)==0 && seasonalClock.Stage(built,10)==32);
    CHECK(!weatherPanel.Set(0,YR_WEATHER_DRIZZLE) && !weatherPanel.Set(0,YR_WEATHER_AFTER_RAIN));
    CHECK(weatherPanel.options.mode==YR_WEATHER_AUTO && weatherPanel.failed);
    submission.Clear();
    submission.frame.tick=10;
    prepareWorldPasses(submission);
    CHECK(submission.count==1 && submission.passes[0].Inputs()==YR_RENDER_BUILDING_HEIGHT);
    CHECK(weatherPanel.Set(0,YR_WEATHER_CLEAR) && !weatherPanel.failed && !seasonalClock.owner);
    CHECK(seasonalClock.Stage(built,10)==64);
    submission.Clear();
    submission.frame.tick=20;
    prepareWorldPasses(submission);
    CHECK(weatherPanel.Set(0,YR_WEATHER_AUTO));
    CHECK(seasonalClock.Stage(built,20)==32 && seasonalClock.Stage(built,22)==64);
    CHECK(seasonalClock.Stage(built,8)==0 && seasonalClock.Stage(built,9)==16);
    const auto events=seasonalClock.previous.size();
    for (int i=0;i<30;++i) {
        CHECK(weatherPanel.Set(0,YR_WEATHER_CLEAR) && weatherPanel.Set(0,YR_WEATHER_AUTO));
        CHECK(seasonalClock.Stage(built,20)==32 && seasonalClock.previous.size()==events);
    }
    CHECK(Rendering::KineticRound("M60") && Rendering::KineticRound("VULCAN2") &&
        !Rendering::KineticRound("Vulcan") && !Rendering::KineticRound("XM60") &&
        !Rendering::KineticRound("Virusgun") && !Rendering::KineticRound(nullptr));
    CHECK(!Rendering::UpdateSky(49,YR_RENDER_TEMPERATE,980).metres && weatherSun==1.f);
    CHECK(!Rendering::UpdateSky(50,YR_RENDER_TEMPERATE,1000).metres && weatherSun==0.08f);
    submission.Clear();
    submission.frame.tick=50;
    submission.frame.width=submission.frame.right=400;
    submission.frame.height=submission.frame.bottom=250;
    submission.frame.origin_x=-300;
    submission.frame.origin_y=400;
    Rendering::EmitImpact({-250,500,1.f,0.f,50,0,YR_IMPACT_RICOCHET,10});
    Rendering::EmitImpact({-250,500,1.f,0.f,50,0,YR_IMPACT_RICOCHET,10});
    Rendering::EmitImpact({-250,500,1.f,0.f,50,0,YR_IMPACT_BLOOD,15});
    Rendering::EmitImpact({2000,400,1.f,0.f,50,0,YR_IMPACT_BLOOD,15});
    prepareWorldPasses(submission);
    CHECK(submission.count==1 && submission.passes[0].flash && submission.passes[0].impactCount==2);
    auto previous=submission.passes[0].impacts;
    CHECK(previous && previous->events[0].tick==50 && previous->events[0].kind==YR_IMPACT_RICOCHET);
    CHECK(submission.passes[0].program->impactDxbc.size()==request.byte_count);
    // Time alone cannot issue sound before a real dispatch. Mark it now.
    CHECK(!Rendering::UpdateSky(51,YR_RENDER_TEMPERATE,2200).metres);
    submission.passes[0].program->submittedFlash=submission.passes[0].flash;
    CHECK(!Rendering::UpdateSky(52,YR_RENDER_TEMPERATE,2400).metres);
    CHECK(!Rendering::UpdateSky(56,YR_RENDER_TEMPERATE,3399).metres);
    const auto thunder=Rendering::UpdateSky(57,YR_RENDER_TEMPERATE,3400);
    CHECK(thunder.metres==343 && thunder.index==50);
    CHECK(!Rendering::UpdateSky(57,YR_RENDER_TEMPERATE,3401).metres);
    submission.Clear();
    submission.frame.tick=60;
    prepareWorldPasses(submission);
    CHECK(submission.passes[0].impactCount==1 && submission.passes[0].impacts->events[0].kind==YR_IMPACT_BLOOD);
    submission.Clear();
    // The impact at 50 outlives the old 15-tick cutoff. A newer spent
    // ricochet behind that stain must not be re-submitted with it.
    Rendering::EmitImpact({-230,505,1.f,0.f,55,0,YR_IMPACT_RICOCHET,10});
    for (unsigned tick : {65u, 199u}) {
        submission.frame.tick=tick;
        prepareWorldPasses(submission);
        CHECK(submission.passes[0].impactCount==1 && submission.passes[0].impacts->events[0].kind==YR_IMPACT_BLOOD);
        submission.Clear();
    }
    submission.frame.tick=200;
    prepareWorldPasses(submission);
    CHECK(!submission.passes[0].impacts && !submission.passes[0].impactCount);
    CHECK(!Rendering::UpdateSky(80,YR_RENDER_TEMPERATE,5000).metres);
    for (unsigned i=0;i<180;++i)
        Rendering::EmitImpact({int(i)-200,500,1.f,0.f,80,0,YR_IMPACT_RICOCHET,80});
    submission.Clear();
    submission.frame.tick=80;
    prepareWorldPasses(submission);
    CHECK(submission.passes[0].impactCount==YR_MAX_IMPACTS && previous->events[0].tick==50);
    submission.passes[0].program->submittedFlash=submission.passes[0].flash;
    CHECK(!Rendering::UpdateSky(81,YR_RENDER_TEMPERATE,5010).metres);
    CHECK(weatherPanel.Set(9,0) && !Rendering::UpdateSky(90,YR_RENDER_TEMPERATE,6040).metres);
    CHECK(weatherPanel.Set(10,0) && !Rendering::KineticRound("M60"));
    CHECK(weatherPanel.Set(9,1) && !Rendering::UpdateSky(100,YR_RENDER_TEMPERATE,7000).metres);
    CHECK(pass->remove(handle) && !weatherPanel.owner && !seasonalClock.owner && seasonalClock.previous.empty());
    CHECK(weatherSun==1.f && !Rendering::KineticRound("M60") && !Rendering::UpdateSky(103,1,8123).metres);
    CHECK(!weatherPanel.Set(0,YR_WEATHER_AUTO));
    CHECK(Rendering::Lifecycle(Stage::Stopping) && Rendering::Lifecycle(Stage::Disconnected));
    return 0;
}
