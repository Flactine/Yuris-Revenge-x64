// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>

namespace YR::Display {

inline constexpr int WaterImpactMaxRadius = 96;

// Published with the scene so a retained frame cannot pick up a newer camera.
struct WaterView {
    int x{}, y{};
    float time{}, waves{}, reflection{};
    bool enabled{};
    unsigned tick{}; // Simulation clock, independent of ambient wave speed.
};

struct WaterSettings {
    std::atomic<bool> enabled{false};
    std::atomic<float> waves{1}, speed{1}, reflection{0.55f};

    bool Reflecting() const noexcept
    {
        return enabled.load(std::memory_order_relaxed) && reflection.load(std::memory_order_relaxed) > 0;
    }

    void Configure(bool active, float amplitude, float rate, float strength) noexcept
    {
        waves = std::isfinite(amplitude) ? std::clamp(amplitude, 0.f, 2.f) : 1.f;
        speed = std::isfinite(rate) ? std::clamp(rate, 0.f, 4.f) : 1.f;
        reflection = std::isfinite(strength) ? std::clamp(strength, 0.f, 1.f) : 0.55f;
        enabled = active;
    }

    WaterView Camera(int x, int y, unsigned tick) const noexcept
    {
        if (!enabled.load(std::memory_order_relaxed)) return {};
        return {x, y, float(tick) * speed / 60.f, waves, reflection, true, tick};
    }
};

inline WaterSettings waterSettings;
inline thread_local WaterView waterCamera;
inline thread_local int waterLine = -1;
inline thread_local int waterWake = -1;

inline int Water_Wake_Phase(int stage, int count) noexcept
{
    if (count <= 1) return 0;
    return int(255.f * std::clamp(stage, 0, count - 1) / (count - 1));
}

struct WaterWakeScope {
    const int previous = waterWake;
    explicit WaterWakeScope(int phase) noexcept { waterWake = phase; }
    ~WaterWakeScope() { waterWake = previous; }
    WaterWakeScope(const WaterWakeScope&) = delete;
    WaterWakeScope& operator=(const WaterWakeScope&) = delete;
};

struct WaterReflectionScope {
    const int previous = waterLine;
    explicit WaterReflectionScope(int line) noexcept { waterLine = line; }
    ~WaterReflectionScope() { waterLine = previous; }
    WaterReflectionScope(const WaterReflectionScope&) = delete;
    WaterReflectionScope& operator=(const WaterReflectionScope&) = delete;
};

} // namespace YR::Display
