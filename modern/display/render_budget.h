// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace YR::Display {
enum class RenderMode { Auto, GPU, CPU };

inline RenderMode ParseRenderer(const char* value) noexcept
{
    if (!_stricmp(value,"CPU")) return RenderMode::CPU;
    if (!_stricmp(value,"GPU")) return RenderMode::GPU;
    return RenderMode::Auto;
}

template<class Ini> RenderMode Video_Renderer(const Ini& player)
{
    char renderer[32]{};
    player.Get_String("Video", "Renderer", "Auto", renderer, sizeof renderer);
    return ParseRenderer(renderer);
}

enum class Effect { Lights, Day, Shadows, Bloom, Water, Reflection, Relief, AO, Clouds, Gloss, SMAA, Count };
constexpr int EffectCount = int(Effect::Count);
constexpr int RequiredDetail(Effect e)
{
    switch (e) {
    case Effect::SMAA: case Effect::Gloss: return 0;
    case Effect::Bloom: case Effect::Relief: case Effect::AO: return 1;
    default: return 2;
    }
}
constexpr Effect ControlEffect(int id)
{
    if (id < 2) return Effect::Lights;
    if (id < 4) return Effect::Day;
    if (id < 6) return Effect::Shadows;
    if (id < 8) return Effect::Day;
    if (id < 16) return Effect::Bloom;
    if (id < 19) return Effect::Water;
    if (id == 19) return Effect::Reflection;
    if (id == 29 || id == 30) return Effect::Clouds;
    return Effect(int(Effect::Relief) + id - 24);
}

struct RenderProfile {
    float cpu{}, shadow{}, gpu{};
    std::array<float,EffectCount> cost{};
    struct Choice { bool hardware; const char* reason; };

    Choice Select(RenderMode mode, bool capable, float budget) const noexcept
    {
        if (mode == RenderMode::CPU) return {false,"manual-cpu"};
        if (!capable) return {false,"no-hardware"};
        if (mode == RenderMode::GPU) return {true,"manual-gpu"};

        // The small calibration scene is a lower-load comparison, not a
        // guarantee that the full battle and presentation fit the deadline.
        // Keep hardware for missing results, close calls and sub-ms wins.
        if (!(cpu > 0 && cpu < 1000 && gpu > 0 && gpu < 1000))
            return {true,"no-comparison"};
        if (cpu * 1.5f >= gpu) return {true,"gpu-preferred"};
        if (gpu > budget) return {false,"gpu-over-budget"};
        constexpr float minimumSavingMs = 1.0f;
        if (gpu - cpu >= minimumSavingMs) return {false,"cpu-advantage"};
        return {true,"small-difference"};
    }

    bool ChooseGPU(RenderMode mode, bool capable, float budget) const noexcept
    {
        return Select(mode,capable,budget).hardware;
    }
};

struct RenderBudget {
    RenderProfile profile;
    RenderMode requested = RenderMode::Auto;
    const char* decision = "unmeasured";
    bool useGPU = true, actualGPU = true, observing{};
    bool uncapped{};
    float budget = 1000.f/60, measured{};
    unsigned revision{}, samples{};
    int width{}, height{};
    void SetTarget(double fps, bool unlimited=false) {
        uncapped=unlimited;
        budget = float(1000 / (fps > 0 && std::isfinite(fps) ? std::clamp(fps,1.,1000.) : 60.));
    }
    void Restart() { measured=0; samples=0; ++revision; }
    bool Enhancements() const noexcept {
        return requested != RenderMode::CPU && useGPU && actualGPU;
    }
    void Path(bool hardware) {
        if (actualGPU!=hardware) { actualGPU=hardware; Restart(); }
    }
    void SelectPath(bool capable) noexcept {
        const auto choice = profile.Select(requested,capable,budget);
        decision = choice.reason;
        useGPU = choice.hardware;
        Path(useGPU);
    }
    void Sample(float ms) {
        if (ms > 0 && ms < 1000) {
            measured = samples ? measured + (ms-measured)*0.2f : ms;
            if (samples<100) ++samples;
        }
    }
    float Cost(Effect e) const {
        return actualGPU ? profile.cost[int(e)] : 0;
    }
    // Only the HUD converts the prediction to a fraction of the frame budget.
    // Keep the cached raster stable across sub-percentage changes in live timings.
    struct Estimate {
        int current=-1, projected=-1, changeTenths{}, target{};
        bool disabling{}, warning{}, unlimited{};
        bool operator==(const Estimate&) const = default;
    };
    Estimate Predict(Effect e, bool enabled, bool water, bool reflects, float configured) const {
        float cost=Cost(e);
        // Water includes its retained reflection setting in both directions.
        // Turning off reflection alone leaves the water pass in place.
        if (e==Effect::Reflection && !water) cost+=Cost(Effect::Water);
        if (e==Effect::Water && reflects) cost+=Cost(Effect::Reflection);
        return Preview(enabled,cost,configured);
    }
    Estimate Preview(bool enabled, float cost, float configured) const {
        const float base=actualGPU ? profile.gpu : profile.cpu;
        if (base<=0) return {};
        const float live=samples>=3 ? measured : base+configured;
        const float change=enabled ? -(std::min)(live,cost) : cost;
        const float after=live+change;
        const auto percent=[&](float ms) {
            const int rounded=int(ms*100/budget+.5f);
            return ms>budget ? (std::max)(101,rounded) : rounded;
        };
        return {percent(live),percent(after),int(std::round(change*1000/budget)),
            int(1000/budget+.5f),enabled,after>budget,uncapped};
    }
};
inline thread_local RenderBudget renderBudget;
} // namespace YR::Display
