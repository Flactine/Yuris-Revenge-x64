// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <climits>
#include <cstdint>
#include <type_traits>

namespace YR::ECS {
struct ParticleSprite {
    int x, y, frame, depth, blend;

    static ParticleSprite Capture(int x, int y, int frame, int elevation, int detail, int translucency) noexcept
    {
        const int blend = detail != 2 ? 0 : translucency >= 75 ? 75 :
            (translucency == 50 || translucency == 25) ? translucency : 0;
        return {x, y, frame, -15 - elevation, blend};
    }
};

// Resolve the palette on the owner. Only the interpolated color crosses
// the queue. The Z compare must wait for all earlier draws at this pixel.
struct ParticleSpark {
    int x, y, depth, red, green, blue;

    static bool Valid(int index, int count, double mix) noexcept
    { return index >= 0 && count > 1 && index < count - 1 && mix >= 0.0 && mix <= 1.0; }

    template<class Color> static ParticleSpark Capture(int x, int y, int origin, int delta,
        int elevation, const Color& from, const Color& to, double mix) noexcept
    {
        // The native scrolling Z plane wraps at 16 bits BEFORE subtracting height.
        const int row = std::uint16_t(unsigned(origin) + unsigned(delta));
        const auto channel = [mix](int a, int b) { return int(a * (1.0 - mix) + b * mix); };
        return {x, y, row - elevation - 50, channel(from.Get_Red(), to.Get_Red()),
            channel(from.Get_Green(), to.Get_Green()), channel(from.Get_Blue(), to.Get_Blue())};
    }
};

struct ParticleLight {
    int x, y, z, size, radius;

    static int Size(int count, int capacity, int maximum) noexcept
    {
        if (count <= 0 || maximum <= 0) return 0;
        // A non-empty, uncapped emitter used to divide by zero and clamp
        // positive infinity to full strength. Retain that result explicitly.
        const float ratio = capacity == 0 ? 1.f : float(count) / float(capacity);
        const float amount = ratio < .4f ? .4f : ratio > 1.f ? 1.f : ratio;
        const float value = amount * maximum;
        return value >= float(INT_MAX) ? INT_MAX : int(value);
    }
};
static_assert(std::is_trivially_copyable_v<ParticleSprite> &&
    std::is_trivially_copyable_v<ParticleSpark> && std::is_trivially_copyable_v<ParticleLight>);
} // namespace YR::ECS
