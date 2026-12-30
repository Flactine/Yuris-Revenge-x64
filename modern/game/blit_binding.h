// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ecs/blit_view.h"
#include "surface.h"
#if defined(YR_X64_DX11)
#include "gpu_sprite_batch.h"
#include "_zbuffer.h"
#endif

namespace YR::Display {
#if defined(YR_X64_DX11)
inline ECS::BlitGradient CaptureGradient(ZGradientType type)
{
    // Extension stamps may explicitly request ZGRAD_NONE (-1).
    if (unsigned(type) >= ZGRAD_COUNT) return {1, 1, 1, 0, true};
    const auto& entry = ZGradients[type];
    return {entry.LineIncrement, entry.StepDenominator, entry.StepNumerator, entry.WrapIncrement, entry.IsTopDown};
}

#endif
inline Rect ShapeBounds(ECS::ShapeRect r) noexcept { return Rect(r.x, r.y, r.width, r.height); }
inline ECS::ShapeRect FrameBounds(const Rect& r) noexcept { return {r.X, r.Y, r.Width, r.Height}; }

// Consume the exact pair offered to the GPU. No second clip or surface
// bounds query on fallback. Preserve alias direction and lock order.
inline bool LockClippedCopy(Surface& dest, const Rect& destClip, const Rect& to,
    const Surface& source, const Rect& sourceClip, const Rect& from,
    bool& backwards, void*& output, void*& input)
{
    const Rect target = to + destClip.Top_Left();
    const Rect pixels = from + sourceClip.Top_Left();
    backwards = &source == &dest && pixels.Is_Overlapping(target) &&
        (pixels.Y < target.Y || (pixels.Y == target.Y && pixels.X < target.X));
#if defined(YR_X64_DX11)
    SpriteAccessScope access(&dest, target, &source, &pixels);
#endif
    output = dest.Lock(target.Top_Left());
    if (!output) return false;
    input = source.Lock(pixels.Top_Left());
    if (input) return true;
    dest.Unlock();
    return false;
}
} // namespace YR::Display
