// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "sprite_view.h"
#include <climits>

namespace YR::ECS {
// Geometry only. Even the frame index and the sprite type are unnecessary:
// a match can never select pixels, grant visibility or replace a callback.
struct ActorSprite {
    int width{}, height{}, skip{};
    int fraction{}, denominator{}, numerator{}, wrap{};
    SpriteView::Mode mode{};
    bool write{}, depthPlane{};
    bool Raw() const noexcept { return mode == SpriteView::Mode::IndexedSprite; }
    bool operator==(const ActorSprite&) const noexcept = default;
    static constexpr int MaxHeight = 256;

    static bool Read(const SpriteView& draw, ActorSprite& key, bool depthPlane = false) noexcept
    {
        const bool raw = draw.mode == SpriteView::Mode::IndexedSprite;
        // Dynamic shadow coverage can also be indexed, with a separate
        // lift plane. Only ordinary compressed shadow rows have zero stride.
        if (draw.height < 4 || draw.height > MaxHeight || draw.width < 1 || draw.width > 16384) return false;
        if (raw) {
            if (draw.indexStride < draw.width || depthPlane || draw.leadSkip) return false;
        } else if (draw.indexStride ||
            (draw.mode != SpriteView::Mode::LitSprite && !draw.Shadow() && !Is_Blend(draw.mode))) {
            return false;
        }
        // The owner packs just the visible width. Source stride and the
        // signed samples are local to this draw. A separate Z plane holds
        // the base Z constant, independent of the configured gradient.
        if (depthPlane && draw.zStride < draw.width) return false;
        const auto phase = depthPlane ? BlitDepth{} : draw.depth;
        // Includes the negative 135-degree gradient. Leave exotic custom
        // steps to the native emitter. Relative and relocated Z must fit int.
        const auto bounded = [](int n) { return -65535 <= n && n <= 65535; };
        if (!bounded(phase.fraction) || !bounded(phase.denominator) || !bounded(phase.numerator) ||
            !bounded(phase.wrap) || phase.z < INT_MIN + MaxHeight * 65535 ||
            phase.z > INT_MAX - MaxHeight * 65535) return false;
        key = {draw.width, draw.height, draw.leadSkip, phase.fraction, phase.denominator,
            phase.numerator, phase.wrap, draw.mode, draw.depthWrite, depthPlane};
        return true;
    }
    BlitDepth Phase() const noexcept { return {0, fraction, denominator, numerator, wrap}; }
};
static_assert(std::is_trivially_copyable_v<ActorSprite>);
} // namespace YR::ECS
