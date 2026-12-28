// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>

namespace YR::Display {

struct BloomSettings {
    bool enabled = false;
    float intensity = 0.35f;
    float threshold = 0.25f;
    float knee = 0.125f;
    unsigned levels = 5;
    float laser = 2.0f;
    float electric = 2.0f;
    float bright = 6.0f;
    float animation = 1.0f;
    float maxBrightness = 100.0f;
    float exposure = 1.0f;
    unsigned debug = 0;
    float building = 1.0f;
    float combat = 4.0f;
    float buildingAnimation = 0.35f;
    bool operator==(const BloomSettings&) const = default;
};
struct BloomConfiguration {
    std::atomic<bool> enabled{false};
    std::atomic<float> intensity{0.35f}, threshold{0.25f}, knee{0.125f};
    std::atomic<unsigned> levels{5};
    std::atomic<float> laser{2.0f}, electric{2.0f};
    std::atomic<float> bright{6.0f};
    std::atomic<float> animation{1.0f}, maxBrightness{100.0f}, exposure{1.0f};
    std::atomic<unsigned> debug{0};
    std::atomic<float> building{1.0f};
    std::atomic<float> combat{4.0f};
    std::atomic<float> buildingAnimation{0.35f};
};
static_assert(std::atomic<float>::is_always_lock_free);
inline BloomConfiguration bloomSettings;
inline thread_local float bloomEmission = 0;
inline thread_local bool bloomBuilding = false;
inline thread_local const unsigned short* bloomPalette = nullptr;

inline BloomSettings Get_Bloom_Settings() noexcept
{
    return {bloomSettings.enabled.load(std::memory_order_relaxed),
        bloomSettings.intensity.load(std::memory_order_relaxed),
        bloomSettings.threshold.load(std::memory_order_relaxed),
        bloomSettings.knee.load(std::memory_order_relaxed),
        bloomSettings.levels.load(std::memory_order_relaxed),
        bloomSettings.laser.load(std::memory_order_relaxed),
        bloomSettings.electric.load(std::memory_order_relaxed),
        bloomSettings.bright.load(std::memory_order_relaxed),
        bloomSettings.animation.load(std::memory_order_relaxed),
        bloomSettings.maxBrightness.load(std::memory_order_relaxed),
        bloomSettings.exposure.load(std::memory_order_relaxed),
        bloomSettings.debug.load(std::memory_order_relaxed),
        bloomSettings.building.load(std::memory_order_relaxed),
        bloomSettings.combat.load(std::memory_order_relaxed),
        bloomSettings.buildingAnimation.load(std::memory_order_relaxed)};
}

inline void Set_Bloom_Settings(BloomSettings settings) noexcept
{
    const auto finite = [](float v, float fallback, float maximum) {
        return std::isfinite(v) ? std::clamp(v, 0.0f, maximum) : fallback;
    };
    settings.intensity = finite(settings.intensity, 0.35f, 4.0f);
    settings.threshold = finite(settings.threshold, 0.25f, 16.0f);
    settings.knee = finite(settings.knee, 0.125f, 8.0f);
    settings.levels = std::clamp(settings.levels, 1u, 6u);
    settings.laser = finite(settings.laser, 2.0f, 16.0f);
    settings.electric = finite(settings.electric, 2.0f, 16.0f);
    settings.bright = finite(settings.bright, 6.0f, 16.0f);
    settings.animation = finite(settings.animation, 1.0f, 16.0f);
    settings.maxBrightness = (std::max)(1.0f, finite(settings.maxBrightness, 100.0f, 1000.0f));
    settings.exposure = finite(settings.exposure, 1.0f, 8.0f);
    settings.debug = (std::min)(settings.debug, 2u);
    settings.building = finite(settings.building, 1.0f, 16.0f);
    settings.combat = finite(settings.combat, 4.0f, 16.0f);
    settings.buildingAnimation = finite(settings.buildingAnimation, 0.35f, 16.0f);
    bloomSettings.intensity.store(settings.intensity, std::memory_order_relaxed);
    bloomSettings.threshold.store(settings.threshold, std::memory_order_relaxed);
    bloomSettings.knee.store(settings.knee, std::memory_order_relaxed);
    bloomSettings.levels.store(settings.levels, std::memory_order_relaxed);
    bloomSettings.laser.store(settings.laser, std::memory_order_relaxed);
    bloomSettings.electric.store(settings.electric, std::memory_order_relaxed);
    bloomSettings.bright.store(settings.bright, std::memory_order_relaxed);
    bloomSettings.animation.store(settings.animation, std::memory_order_relaxed);
    bloomSettings.maxBrightness.store(settings.maxBrightness, std::memory_order_relaxed);
    bloomSettings.exposure.store(settings.exposure, std::memory_order_relaxed);
    bloomSettings.debug.store(settings.debug, std::memory_order_relaxed);
    bloomSettings.building.store(settings.building, std::memory_order_relaxed);
    bloomSettings.combat.store(settings.combat, std::memory_order_relaxed);
    bloomSettings.buildingAnimation.store(settings.buildingAnimation, std::memory_order_relaxed);
    bloomSettings.enabled.store(settings.enabled, std::memory_order_relaxed);
}

inline unsigned Bloom_Level_Limit(unsigned requested) noexcept
{
    const auto levels = std::clamp(requested, 1u, 6u);
    return levels > 2 ? levels - 2 : 1;
}

inline float Animation_Bloom_Emission(float authored, bool fromBright, bool visible = true,
    bool fromCombat = false, bool fromBuilding = false) noexcept
{
    if (!visible || !std::isfinite(authored)) return 0;
    return authored >= 0 ? std::clamp(authored, 0.0f, 16.0f) :
        fromBright ? bloomSettings.bright.load(std::memory_order_relaxed) :
        fromCombat ? bloomSettings.combat.load(std::memory_order_relaxed) :
        fromBuilding ? bloomSettings.buildingAnimation.load(std::memory_order_relaxed) :
            bloomSettings.animation.load(std::memory_order_relaxed);
}

inline float Building_Bloom_Emission(bool selected, bool visible) noexcept
{
    return selected && visible ? bloomSettings.building.load(std::memory_order_relaxed) : 0;
}

class BloomPaletteScope {
    const unsigned short* previous;
public:
    explicit BloomPaletteScope(const unsigned short* palette) noexcept : previous(bloomPalette) { bloomPalette = palette; }
    ~BloomPaletteScope() { bloomPalette = previous; }
    BloomPaletteScope(const BloomPaletteScope&) = delete;
    BloomPaletteScope& operator=(const BloomPaletteScope&) = delete;
};

class BloomEmissionScope {
    float previous;
    bool previousBuilding;
public:
    explicit BloomEmissionScope(float strength, bool building = false) noexcept :
        previous(bloomEmission), previousBuilding(bloomBuilding)
    {
        bloomBuilding = building;
        bloomEmission = bloomSettings.enabled.load(std::memory_order_relaxed) && std::isfinite(strength) ?
            std::clamp(strength, 0.0f, 16.0f) : 0;
    }
    ~BloomEmissionScope() { bloomEmission = previous; bloomBuilding = previousBuilding; }
    BloomEmissionScope(const BloomEmissionScope&) = delete;
    BloomEmissionScope& operator=(const BloomEmissionScope&) = delete;
};

} // namespace YR::Display
