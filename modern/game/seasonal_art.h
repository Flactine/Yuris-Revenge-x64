// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/seasonal_clock.h"
#include <memory>

class BuildingClass;
class BuildingTypeClass;
class AnimTypeClass;
class SHPStruct;

namespace YR::Display {
struct SeasonalFrame {
    int left{}, top{}, width{}, height{};
    std::vector<std::uint8_t> rle;
};

// Restrict art selection to a specific world draw. Keep SHP identity intact
// for the normal shadow, palette, facade, scaling and selection paths.
class SeasonalScope {
public:
    SeasonalScope(const BuildingClass* owner, const AnimTypeClass* anim = nullptr) noexcept;
    SeasonalScope(const BuildingTypeClass* type, const CompletionStamp& stamp,
                  const AnimTypeClass* anim, bool buildup = false) noexcept;
    ~SeasonalScope() { current = previous; }
    SeasonalScope(const SeasonalScope&) = delete;
    SeasonalScope& operator=(const SeasonalScope&) = delete;
    std::shared_ptr<const SeasonalFrame> Select(const void* image, const SHPStruct& native, int frame) const noexcept;
    static inline thread_local const SeasonalScope* current{};
private:
    const SeasonalScope* previous = current;
    const BuildingTypeClass* type{};
    const AnimTypeClass* anim{};
    unsigned stage = SeasonalClock::Native;
    bool frozenBuildup{};
};
void Clear_Seasonal_Art() noexcept;
}
