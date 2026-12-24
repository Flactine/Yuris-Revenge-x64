// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "techno.h"
#include "techtype.h"
#include "overtype.h"
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
#include "game/extensions/yrpp_a.h"
#endif

// Keep the original ability, movement-zone and overlay checks on unbound
// types. A configured level of zero explicitly disables crushing.
namespace CrushPolicy {
inline bool Enabled(const TechnoClass& actor,const TechnoTypeClass& type,bool ability=true)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    using namespace GameExtensions::Modules;
    if (const auto* row=crushActive ? CrushLevels(type) : nullptr)
        return CrushPower(actor,type,*row)>0;
#endif
    return type.IsCrusher || (ability && actor.Has_Ability(ABILITY_CRUSHER));
}

inline bool Aggressive(const TechnoClass& actor,const TechnoTypeClass& type)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    using namespace GameExtensions::Modules;
    if (const auto* row=crushActive ? CrushLevels(type) : nullptr) {
        const int power=CrushPower(actor,type,*row);
        return power>0 && power>=row->omni;
    }
#endif
    return type.OmniCrusher;
}

inline bool Through(const TechnoClass& actor,const TechnoTypeClass& type,bool vehicle=false)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    using namespace GameExtensions::Modules;
    if (const auto* row=crushActive ? CrushLevels(type) : nullptr) {
        const int power=CrushPower(actor,type,*row);
        return power>0 && (type.MZone==MZONE_CRUSHER_ALL || power>(vehicle ? row->omni : row->wall));
    }
#endif
    return type.MZone==MZONE_CRUSHER_ALL;
}

inline bool Overlay(const TechnoClass& actor,const TechnoTypeClass& type,
                    const OverlayTypeClass& overlay,bool entering)
{
#if defined(YR_MODERN_BUILD) && defined(_WIN64)
    using namespace GameExtensions::Modules;
    if (const auto* row=crushActive ? CrushLevels(type) : nullptr) {
        const int power=CrushPower(actor,type,*row);
        return power>0 && (overlay.IsCrushable || overlay.HeapID==OVERLAY_SANDBAG_WALL ||
            (overlay.IsWall && (type.MZone==MZONE_CRUSHER_ALL || power>row->wall)));
    }
#endif
    const bool wall=overlay.IsWall && type.MZone==MZONE_CRUSHER_ALL;
    if (entering && wall) return true;
    return (overlay.IsCrushable || wall) && (type.IsCrusher || actor.Has_Ability(ABILITY_CRUSHER));
}
}
