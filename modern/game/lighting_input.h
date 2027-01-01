// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "hud_input.h"
#include "display/lighting_controls.h"

namespace YR::Display {
// The same row index can name a different setting on each page. Ordinary
// value changes and highlighting do not invalidate the current slider.
struct LightingInput {
    int x{},y{},width{},height{},step{},page{},tabs{},detail{};
    bool hardware{};
    std::uint64_t weather{};
    bool operator==(const LightingInput&) const = default;
    static LightingInput Layout() noexcept
    {
        const auto& p=lightingPanel;
        return {p.x,p.y,p.width,p.height,p.step,p.page,p.Tabs(),p.detail,p.hardware,
            p.Weather() ? weatherPanel.owner : 0};
    }
    bool Current() const noexcept { return lightingPanel.open && *this==Layout(); }
    bool Contains(int px,int py) const noexcept
    {
        return px>=x && py>=y && px<x+width && py<y+height;
    }
};
inline thread_local HudInputs<LightingInput> lightingInputs;
inline const LightingInput* Lighting_At(int x,int y) noexcept
{
    const auto* shown=lightingInputs.Shown();
    return shown && shown->Contains(x,y) ? shown : nullptr;
}
} // namespace YR::Display
