// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "cloud_shadow.h"
#include <algorithm>
#include <atomic>
#include <cmath>

namespace YR::Display {

inline constexpr int WaterImpactMaxRadius = 96;

// World-space shading travels with the retained scene, including frames without water.
struct SurfaceSettings {
    float relief{}, ao{}, clouds{}, metal{};
    bool smaa{};
    bool cloudEnabled = true;
    float cloudSpeed = 1;
    float Clouds() const noexcept { return cloudEnabled ? Strength(clouds) : 0.f; }
    bool Ground() const noexcept { return relief > 0 || ao > 0; }
    static float Strength(float value) noexcept {
        return std::isfinite(value) ? std::clamp(value, 0.f, 1.f) : 0.f;
    }
};
inline thread_local SurfaceSettings surfaceSettings;

// Published with the scene so a retained frame cannot pick up a newer camera.
struct WaterView {
    int x{}, y{};
    float time{}, waves{}, reflection{};
    bool enabled{};
    unsigned tick{}; // Simulation clock, independent of ambient wave speed.
    unsigned daylight{}; // RGB multiplier shared by this retained world view.
    SurfaceSettings surface{};
    float rayX{}, rayY{}, sunStrength{1};
    float cloudTime{};
    unsigned screenWidth{}, screenHeight{}; // Logical pre-zoom extent of this publication.
    unsigned theater{}; // Current theatre + 1. Zero is unspecified.
    bool NeedsPlane() const noexcept { return enabled || surface.Ground(); }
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
        if (!enabled.load(std::memory_order_relaxed)) return {x, y, 0, 0, 0, false, tick};
        return {x, y, float(tick) * speed / 60.f, waves, reflection, true, tick};
    }
};

inline WaterSettings waterSettings;
inline thread_local WaterView waterCamera;
// Buildings use a projected foundation. Hulls and swimmers find their
// waterline from the winning pixels of this draw, including attachments.
struct WaterProfile {
    enum class Contact { Line, Hull, Swimmer };
    int x{}, y{-1}, wall{}, left{}, right{}, upperInset{};
    Contact contact{};
    int swimFacing{-1}; // HumanShape 0..7, only for a swimming stroke

    static constexpr WaterProfile Mobile(Contact kind, int ordinal, int facing = -1) noexcept
    {
        return {ordinal, 0, 0, 0, 0, 0, kind, facing};
    }

    constexpr WaterProfile At(int dx, int dy) const noexcept
    {
        if (contact != Contact::Line) return *this;
        return {x + dx, y + dy, wall, left, right, upperInset, contact};
    }
};
inline thread_local WaterProfile waterProfile;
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
    const WaterProfile previous = waterProfile;
    explicit WaterReflectionScope(WaterProfile profile) noexcept { waterProfile = profile; }
    explicit WaterReflectionScope(int line) noexcept : WaterReflectionScope(WaterProfile{0, line}) {}
    ~WaterReflectionScope() { waterProfile = previous; }
    WaterReflectionScope(const WaterReflectionScope&) = delete;
    WaterReflectionScope& operator=(const WaterReflectionScope&) = delete;
};

} // namespace YR::Display
