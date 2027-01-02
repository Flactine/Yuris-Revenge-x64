// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "yrpp_b2_marker.inc"
#include "selected_display_api.h"

class Surface;
namespace GameExtensions::Battle::Marker {
static_assert(PH_VALUE_FACTORY==18 && YR_B_MARKER_SHIELD==19);
static_assert(offsetof(YR_BMarkerV1,measure)==24 && offsetof(YR_BMarkerV1,portrait)==32);
constexpr bool ContainsPortrait(int x,int y,int width,int height) noexcept {
    return width>=60 && height>=48 && x>=0 && y>=0 && x<=width-60 && y<=height-48;
}
constexpr bool ValidMetric(int kind,int index) noexcept {
    if (index<0 || kind<PH_VALUE_HP || kind>YR_B_MARKER_SHIELD) return false;
    switch (kind) {
    case PH_VALUE_HP: return index<=1; // index 1: apparent disguise health
    case YR_B_MARKER_SHIELD: return index<=1;
    case PH_VALUE_STORAGE: return index<=4;
    case PH_VALUE_SPAWNS: case PH_VALUE_SUPER: case PH_VALUE_FACTORY: return index<=2;
    case PH_VALUE_SPAWN_TIMER: return true;
    default: return index==0;
    }
}
// A single borrowed scope on the rendering thread. No caller retains the
// engine object or surface. Each provider has a fixed allowance per pass.
struct DetailScope {
    const TechnoClass& actor;
    Surface& surface;
    int width,height,left,top;
    uint64_t provider{};
    int reads{},pictures{};
    // Only this visible actor and this marker pass. The value and optional
    // bracket offset must reflect the same dynamic shield binding.
    int shieldHP{},shieldStrength{},shieldOffset{};
    bool measuredShield{};
    bool Current() const noexcept;
    bool Take(uint64_t key,bool image) noexcept {
        if (!key || !Current()) return false;
        if (key!=provider) { provider=key; reads=32; pictures=22; }
        auto& count=image ? pictures : reads;
        if (!count) return false;
        --count;
        return true;
    }
};
inline thread_local DetailScope* details=nullptr;
int32_t __cdecl ReadMetric(int32_t,int32_t,int32_t*,int32_t*) noexcept;
int32_t __cdecl Portrait(const YR_TechnoRefV1*,int32_t,int32_t,int32_t) noexcept;
}
