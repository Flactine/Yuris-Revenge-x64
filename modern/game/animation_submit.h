// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "ecs/animation_draw.h"
#include "ecs/animation_opacity.h"
#include "draw.h"

namespace YR::Display {
inline int AnimationBlendFlag(int percent) noexcept
{
    switch (percent) {
    case 25: return SHAPE_TRANSLUCENT25;
    case 50: return SHAPE_TRANSLUCENT50;
    case 75: return SHAPE_TRANSLUCENT75;
    default: return SHAPE_NORMAL;
    }
}

inline ECS::AnimationDraw CaptureAnimationDraw(const Rect& clip, const Point2D& p,
    int frame, int flags, int brightness = 1000, unsigned short tint = 0) noexcept
{
    return {{clip.X, clip.Y, clip.Width, clip.Height}, frame, flags, p.X, p.Y, brightness, tint};
}

// Material bindings live only for the synchronous submission. Draw_Shape
// retains its native handling of GPU batching, raster state and CPU fallback.
struct AnimationSubmit {
    Surface& target;
    ConvertClass& palette;
    const ShapeSet* shape;

    void operator()(const ECS::AnimationCommand& cmd) const
    {
        using Layer = ECS::AnimationLayer;
        const auto& clip = cmd.clip;
        int flags = cmd.flags | SHAPE_ZGRAD;
        if (cmd.layer == Layer::ExtraShadow)
            flags = SHAPE_ZGRAD | SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_DARKEN;
        else if (cmd.layer == Layer::CastShadow)
            flags = (cmd.flags & ~SHAPE_TRANSLUCENT75) | SHAPE_WIN_REL | SHAPE_CENTER | SHAPE_DARKEN;
        const auto gradient = cmd.layer == Layer::Upright || cmd.layer == Layer::Tile ? ZGRAD_90DEG : ZGRAD_GROUND;
        Draw_Shape(target, palette, shape, cmd.frame, Point2D(cmd.x, cmd.y),
            Rect(clip.x, clip.y, clip.width, clip.height), ShapeFlags_Type(flags), nullptr,
            cmd.depth, gradient, cmd.brightness, cmd.tint);
    }
};
} // namespace YR::Display
