// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/ares_slot_colors.h"
#include <cstdint>

namespace YR::Spawn {
// The map seed and numeric roster cannot distinguish two UIMD remappings.
// Bind the ordered scheme names once at connection, excluding translations
// and the menu-only RGB swatches. Separate names with a zero byte.
inline std::uint64_t ColorSignature()
{
    std::uint64_t hash=14695981039346656037ULL;
    auto add=[&](const char* name) {
        do {
            unsigned char c=*name;
            if (c>='A' && c<='Z') c+='a'-'A';
            hash=(hash^c)*1099511628211ULL;
        } while (*name++);
    };
    const auto& palette=AresUI::PlayerColors;
    for (int i=0; i<palette.Count; ++i) add(palette.Slots[i].Scheme);
    add(palette.Observer.Scheme);
    return hash;
}
}
