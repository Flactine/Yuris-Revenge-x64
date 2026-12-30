// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <climits>
#include <cstdint>
#include <type_traits>

namespace YR::ECS {
// The host binds the image and palette for a synchronous draw. A command
// carries final screen geometry, not an animation, owner, map or SHP pointer.
struct AnimationClip {
    int x, y, width, height;
};
enum class AnimationLayer : unsigned char { Upright, Flat, Tile, ExtraShadow, CastShadow };

struct AnimationCommand {
    AnimationClip clip;
    int frame, flags, x, y, depth, brightness;
    std::uint16_t tint;
    AnimationLayer layer;
};

// The drawing owner resolves callbacks and visibility before capturing each
// pass. Body, pre-tint shadow and post-body shadow have distinct origins.
struct AnimationDraw {
    AnimationClip clip;
    int frame, flags, x, y;
    int brightness;
    std::uint16_t tint;

    template<class Paint>
    void Body(bool flat, int drawY, int zAdjust, int heightPixels, Paint&& paint) const
    {
        Emit(flat ? AnimationLayer::Flat : AnimationLayer::Upright, frame,
            std::int64_t(y) + drawY, std::int64_t(zAdjust) + drawY - heightPixels - (flat ? 3 : 2),
            brightness, tint, paint);
    }

    // Fog snapshots store the animation Z adjustment separately. Both
    // gradients use the same -2 bias here, unlike a live flat animation.
    template<class Paint>
    void FrozenBody(bool flat, int drawY, int savedZ, int heightPixels, Paint&& paint) const
    {
        Emit(flat ? AnimationLayer::Flat : AnimationLayer::Upright, frame,
            std::int64_t(y) + drawY, std::int64_t(savedZ) + drawY - heightPixels - 2,
            brightness, tint, paint);
    }

    template<class Paint>
    void Tiles(int pitch, bool atOrigin, int drawY, int zAdjust, int heightPixels, Paint&& paint) const
    {
        if (pitch <= 0) return;
        std::int64_t row = std::int64_t(y) - (atOrigin ? 0 : pitch / 2);
        std::int64_t depth = std::int64_t(zAdjust) + drawY - heightPixels - 50;
        // Preserve the last row whose unshifted origin is above the screen.
        // Stream each required stamp once, without building a per-tile list.
        for (;;) {
            Emit(AnimationLayer::Tile, frame, row + drawY, depth, brightness, tint, paint);
            if (row < 0) break;
            row -= pitch;
            depth -= std::int64_t(pitch) + pitch / 2;
        }
    }

    template<class Paint>
    void ExtraShadow(int drawY, int aboveGroundPixels, int heightPixels, Paint&& paint) const
    {
        Emit(AnimationLayer::ExtraShadow, frame, std::int64_t(y) + drawY + aboveGroundPixels,
            std::int64_t(drawY) - heightPixels, 1000, 0, paint);
    }

    template<class Paint>
    void CastShadow(int frameCount, int shadowHeightPixels, Paint&& paint) const
    {
        Emit(AnimationLayer::CastShadow, std::int64_t(frame) + frameCount / 2, y,
            -2LL - shadowHeightPixels, 1000, 0, paint);
    }

private:
    template<class Paint>
    void Emit(AnimationLayer layer, std::int64_t index, std::int64_t py, std::int64_t z,
        int light, std::uint16_t color, Paint& paint) const
    {
        if (index < INT_MIN || index > INT_MAX || py < INT_MIN || py > INT_MAX || z < INT_MIN || z > INT_MAX)
            return;
        paint(AnimationCommand{clip, int(index), flags, x, int(py), int(z), light, color, layer});
    }
};
static_assert(std::is_trivially_copyable_v<AnimationCommand>);
static_assert(std::is_trivially_copyable_v<AnimationDraw>);
} // namespace YR::ECS
