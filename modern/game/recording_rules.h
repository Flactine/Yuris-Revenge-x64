// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/extensions/techno_policy.h"

namespace YR::Recording {
using Summary = GameExtensions::TechnoRuleSummary;

// Header words contain no padding, object references or plugin addresses.
// Version the rule description separately from the native event layout.
inline constexpr uint32_t Version = 17;
struct Stamp {
    uint32_t version, semantics, types, features, digestLow, digestHigh;
};
static_assert(sizeof(Stamp) == 24);
inline constexpr Stamp Encode(Summary value) noexcept
{
    return {Version, value.semantics, value.types, value.features,
        uint32_t(value.digest), uint32_t(value.digest >> 32)};
}

namespace Detail {
enum class Mode { Idle, Capturing, Preparing, Playing };
inline Mode mode{};
inline Summary expected{};
}

inline void Reset() noexcept
{
    Detail::mode = Detail::Mode::Idle;
    Detail::expected = {};
}
inline void BeginCapture() noexcept
{
    Reset();
    Detail::mode = Detail::Mode::Capturing;
}
inline bool Capturing() noexcept { return Detail::mode == Detail::Mode::Capturing; }
inline bool Preparing() noexcept { return Detail::mode == Detail::Mode::Preparing; }
inline bool Playing() noexcept { return Detail::mode == Detail::Mode::Playing; }

// A peer without simulation extensions must not silently acquire local rules,
// and a missing or incompatible extension must fail before settings are read.
inline bool PreparePlayback(Stamp stamp, uint32_t capabilities) noexcept
{
    Reset();
    constexpr uint32_t known = PH_NO_MANUAL_MOVE | PH_NO_MANUAL_EJECT | PH_NO_AUTO_FIRE_AI |
        PH_DEPLOY_SKIP_PASSENGER_UNLOAD | PH_DEPLOY_NO_PASSENGER | PH_HAS_DROP_CRATE |
        PH_ALLOW_DEPLOY_CONTROLLED_MCV | PH_NO_KILL | PH_ATTACK_MOVE_IGNORE_WEAPON_CHECK |
        PH_APPROACH_STOP_IN_RANGE | PH_APPROACH_STOP_IN_RANGE_SET |
        PH_BERZERK_TARGETING | PH_BERZERK_TARGETING_MASK | PH_CRATE_ONLY_ON_LAND |
        PH_HEAL_BASE_NO_SCATTER | PH_CRATE_OPTIONS | PH_FREE_MCV | PH_BURST_NO_DELAY |
        PH_NO_REARM_UNDER_EMP | PH_NO_REARM_TEMPORAL | PH_NO_RELOAD_UNDER_EMP |
        PH_NO_RELOAD_TEMPORAL | PH_BUILDING_WAYPOINTS | PH_CRATE_REROLL |
        PH_ADJACENT_WALL_DAMAGE | PH_ENGINEER_REPAIR | PH_NO_KICK_OUT_PASSENGERS |
        PH_ALLOW_DAMAGE_ON_SELF | PH_HAS_IGNORE_FOR_BASE_CENTER;
    const uint32_t semantics = capabilities & 1u;
    const bool berzerk = (stamp.features & PH_BERZERK_TARGETING) != 0;
    const bool crateOptions = (stamp.features & PH_CRATE_OPTIONS) != 0;
    if (stamp.version != Version || stamp.semantics != semantics ||
        (stamp.features & ~known) ||
        ((stamp.features & PH_FREE_MCV) && !crateOptions) ||
        (crateOptions && !(capabilities & 4u)) ||
        (berzerk ? (stamp.features & PH_BERZERK_TARGETING_MASK) == PH_BERZERK_TARGETING_MASK :
            (stamp.features & PH_BERZERK_TARGETING_MASK) != 0) ||
        ((stamp.features & PH_NO_KILL) && !(capabilities & 2u)) ||
        ((stamp.features & PH_BURST_NO_DELAY) && !(capabilities & 8u)) ||
        ((stamp.features & PH_CRATE_REROLL) && !(capabilities & 32u)) ||
        ((stamp.features & PH_ADJACENT_WALL_DAMAGE) && !(capabilities & 64u)) ||
        ((stamp.features & PH_ENGINEER_REPAIR) && !(capabilities & 128u)) ||
        ((stamp.features & PH_NO_KICK_OUT_PASSENGERS) && !(capabilities & 256u)) ||
        ((stamp.features & PH_ALLOW_DAMAGE_ON_SELF) && !(capabilities & 512u)) ||
        ((stamp.features & PH_HAS_IGNORE_FOR_BASE_CENTER) && !(capabilities & 1024u)) ||
        ((stamp.features & (PH_NO_REARM_UNDER_EMP | PH_NO_REARM_TEMPORAL |
            PH_NO_RELOAD_UNDER_EMP | PH_NO_RELOAD_TEMPORAL)) && !(capabilities & 16u)) ||
        (!stamp.types && stamp.features)) return false;
    Summary expected{stamp.semantics,stamp.types,stamp.features,
        uint64_t(stamp.digestLow) | (uint64_t(stamp.digestHigh) << 32)};
    if (!semantics && expected != Summary{}) return false;
    Detail::expected = expected;
    Detail::mode = Detail::Mode::Preparing;
    return true;
}

// The map overlay is known only after all types have been configured.
// No rule becomes active during the pending phase.
inline bool FinishPlayback(const Summary& actual) noexcept
{
    if (!Preparing() || Detail::expected != actual) {
        Reset();
        return false;
    }
    Detail::mode = Detail::Mode::Playing;
    return true;
}
inline bool Accept(const Summary& actual) noexcept
{
    return Playing() && Detail::expected == actual;
}
} // namespace YR::Recording
