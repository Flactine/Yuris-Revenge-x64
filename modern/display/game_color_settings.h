// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "scene_color.h"
#include "palette_bank.h"
#include <optional>

namespace YR::Display {

// Use the normal INI boolean parser. Missing, empty and unrecognized values
// echo the supplied default, so they do not override the selected mod.
template <class Ini> std::optional<bool> Video_Color_Override(const Ini& player)
{
    const bool off = player.Get_Bool("Video", "UseRGB888", false);
    const bool on = player.Get_Bool("Video", "UseRGB888", true);
    if (off != on) return std::nullopt;
    return off;
}

template <class Ini> bool Rules_Color_Default(const Ini& rules)
{
    return rules.Get_Bool("AudioVisual", "UseRGB888", false);
}

enum class ColorLimit { None, Software, FeatureLevel, Format, Display, UnknownDisplay, Palette };

inline ColorLimit Color_Capability(bool software, bool level11, bool bgraTarget, unsigned desktopBits)
{
    if (software) return ColorLimit::Software;
    if (!level11) return ColorLimit::FeatureLevel;
    if (!bgraTarget) return ColorLimit::Format;
    if (!desktopBits) return ColorLimit::UnknownDisplay;
    if (desktopBits < 24) return ColorLimit::Display;
    return ColorLimit::None;
}

// The boot converters precede the rules INI. Capture their source palettes
// until the mod default is known, unless the player explicitly opted out.
struct GameColorSettings {
    std::optional<PaletteBank888> palettes;
    std::optional<bool> player;
    bool requested = false;
    ColorLimit limit = ColorLimit::None;

    void Prepare(std::optional<bool> overrideValue)
    {
        player = overrideValue;
        if (player.value_or(true)) {
            try {
                palettes.emplace(64u * 1024 * 1024);
            } catch (const std::bad_alloc&) {
                // Resolve will report this only if the user requested RGB888.
            }
        }
    }

    bool Resolve(bool rulesDefault, ColorLimit device)
    {
        requested = player.value_or(rulesDefault);
        limit = requested ? device : ColorLimit::None;
        if (requested && limit == ColorLimit::None && (!palettes || palettes->Counters().failures))
            limit = ColorLimit::Palette;
        if (!requested || limit != ColorLimit::None) palettes.reset();
        return palettes.has_value();
    }

    // A replacement device may lose or regain the high-precision path.
    // Retain source palettes while on a temporary fallback device.
    bool Refresh(ColorLimit device)
    {
        if (!palettes || !requested) return false;
        limit = device;
        return device == ColorLimit::None;
    }

    void Reset()
    {
        palettes.reset();
        player.reset();
        requested = false;
        limit = ColorLimit::None;
    }
};

void Prepare_Game_Colors(std::optional<bool> player);
void Configure_Game_Colors(bool rulesDefault);

} // namespace YR::Display
