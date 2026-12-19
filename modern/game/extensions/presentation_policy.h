// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "health_bar.h"
#include "companion_ui.h"

namespace GameExtensions::Presentation {
inline const KaleidoscopeHudV1* Companion(const PhobosHudV1* bridge)
{
    if (!bridge || bridge->struct_size < sizeof(*bridge)) return nullptr;
    const auto* hud = bridge->companion;
    return hud && hud->struct_size >= sizeof(*hud) ? hud : nullptr;
}

inline const YR_HealthBarStyleV1* Health(const YR_HealthBarV1* api, const char* type)
{
    if (!api || api->struct_size < sizeof(*api) || !api->style || !type) return nullptr;
    const auto* bar = api->style(api->state, type);
    return bar && bar->length >= 2 && bar->length <= 62 && bar->rows >= 0 && bar->rows <= 5 &&
        bar->board[0] && !bar->board[sizeof(bar->board)-1] ? bar : nullptr;
}

// Only switch consumers after the complete native set has been accepted.
constexpr int PanelSide(int prior, int home, int target, int count, bool ready)
{
    return unsigned(target) < unsigned(count) && (target == home || ready) ? target : prior;
}
}
