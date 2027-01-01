// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/battle_capture.h"
#include "selected_display_api.h"
#include <cstring>

namespace GameExtensions::Tips {
// Preserve a single exact hit. Adjacent transparent pixels and padding
// must not inherit ownership from the last frame's enclosing rectangle.
struct TipPixel {
    YR::Display::BattleCapture::InputStamp input{};
    int x{}, y{};
    bool owned{};

    void Record(int px, int py, bool hit) noexcept
    {
        owned = hit;
        if (hit) {
            x = px; y = py;
            input = YR::Display::battleCapture.Input();
        }
    }
    bool Covers(int px, int py) const noexcept
    {
        return owned && px == x && py == y && YR::Display::battleCapture.Accepts(input);
    }
};

// The provider defines the shape. Borrow only the answer and the numeric
// arguments for which it was obtained, never the provider or the objects.
struct SelectedTip {
    TipPixel pixel;
    PhobosSelectedView view{};
    PhobosSelectedLayout layout{};

    SelectedTip() = default;
    SelectedTip(int x, int y, const PhobosSelectedView& v, const PhobosSelectedLayout& l) noexcept
        : view(v), layout(l) { pixel.Record(x, y, true); }
    bool Covers(int x, int y, const PhobosSelectedView& v, const PhobosSelectedLayout& l) const noexcept
    {
        static_assert(sizeof(v) == 12 * sizeof(int32_t) && sizeof(l) == 14 * sizeof(int32_t));
        return pixel.Covers(x, y) && !std::memcmp(&v, &view, sizeof(v)) && !std::memcmp(&l, &layout, sizeof(l));
    }
};
}
