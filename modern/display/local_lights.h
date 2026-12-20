// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace YR::Display {

// Produced only by visible draws on the tactical thread. No pointers to
// objects, no simulation state, no retained light history on camera cuts.
struct LocalLights {
    struct Source {
        int x, y, z, endX, endY, endZ, radius;
        unsigned rgb;
        float strength;
    };
    static constexpr unsigned Capacity = 160;
    static constexpr int MaxRadius = 144;
    std::array<Source, Capacity> sources{};
    unsigned count = 0;
    float intensity = 0;
    unsigned tick = 0;
    bool foreground = false;

    void Configure(bool enabled, float scale) noexcept
    {
        intensity = enabled ? (std::isfinite(scale) ? std::clamp(scale, 0.f, 3.f) : 1.f) : 0.f;
        count = 0;
    }
    void Begin(unsigned frame) noexcept { count = 0; tick = frame; foreground = false; }

    void Add(Source s) noexcept
    {
        if (count == Capacity || !intensity || !s.rgb || !(s.strength > 0.f) ||
            !std::isfinite(s.strength) || s.radius <= 0 || s.radius > MaxRadius) return;
        s.strength = (std::min)(4.f, s.strength * intensity);
        sources[count++] = s;
    }

    void Animation(int x, int y, int z, int extent, bool fire, bool bright, int stage, int stages) noexcept
    {
        if (fire) {
            // Correlate the light with the displayed flame, including when paused.
            const float flicker = 0.74f + 0.04f * float((unsigned(stage)*13u + tick/5u) % 7u);
            Add({x,y,z,x,y,z,std::clamp(extent, 36, 78),0xff6c20u,flicker});
        } else {
            const float age = std::clamp(float(stage) / (std::max)(1, stages), 0.f, 1.f);
            const float fade = (std::max)(0.f, 1.f - age * 1.6f);
            const int radius = std::clamp(extent + (bright ? 36 : 12), 34, MaxRadius);
            Add({x,y,z,x,y,z,radius,bright ? 0xffd18au : 0xff912fu,(bright ? 1.65f : 1.1f)*fade*fade});
        }
    }
};

inline thread_local LocalLights localLights;

} // namespace YR::Display
