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
    return Effect(int(Effect::Relief) + id - 24);
}

struct RenderProfile {
    float cpu{}, shadow{}, gpu{};
    std::array<float,EffectCount> cost{};
    bool ChooseGPU(RenderMode mode, bool capable, float budget) const
    {
        if (!capable || mode == RenderMode::CPU) return false;
        if (mode == RenderMode::GPU) return true;
        // Require a material advantage on the basic pass before moving
        // rendering to the simulation thread. Never drop effects to hit a target.
        return !(cpu > 0 && gpu > budget && cpu * 1.5f < gpu);
    }
};

struct RenderBudget {
    RenderProfile profile;
    RenderMode requested = RenderMode::Auto;
    bool useGPU = true, actualGPU = true, observing{};
    float budget = 1000.f/60, measured{};
    unsigned revision{}, samples{};
    int width{}, height{};
    void SetTarget(double fps) {
        budget = float(1000 / (fps > 0 && std::isfinite(fps) ? std::clamp(fps,1.,1000.) : 60.));
    }
    void Restart() { measured=0; samples=0; ++revision; }
    void Path(bool hardware) {
        if (actualGPU!=hardware) { actualGPU=hardware; Restart(); }
    }
    void Sample(float ms) {
        if (ms > 0 && ms < 1000) {
            measured = samples ? measured + (ms-measured)*0.2f : ms;
            if (samples<100) ++samples;
        }
    }
    float Cost(Effect e) const {
        return actualGPU ? profile.cost[int(e)] : e==Effect::Shadows ? profile.shadow : 0;
    }
    struct Estimate {
        int extra=-1, total=-1, limit{};
        bool warning{};
        bool operator==(const Estimate&) const = default;
    };
    // Tenths of a millisecond. Already enabled effects are in the live sample.
    Estimate Predict(Effect e, bool enabled, bool water, bool reflects, float configured) const {
        const float base=actualGPU ? profile.gpu : profile.cpu;
        const float live=samples>=3 ? measured : base+configured;
        float extra=Cost(e);
        if (e==Effect::Reflection && !water) extra+=Cost(Effect::Water);
        if (e==Effect::Water && !enabled && reflects) extra+=Cost(Effect::Reflection);
        if (base<=0) return {};
        const float projected=live+(enabled ? 0 : extra);
        return {int(extra*10+.5f),int(projected*10+.5f),int(budget*10+.5f),projected>budget};
    }
};
inline thread_local RenderBudget renderBudget;
} // namespace YR::Display
