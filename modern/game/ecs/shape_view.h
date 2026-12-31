// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <climits>
#include <cstdint>
#include <type_traits>

namespace YR::ECS {
struct ShapeRect {
    int x, y, width, height;
};

struct ShapeFrame {
    ShapeRect image;
    int canvasWidth, canvasHeight;

    // One rounding rule for the dirty region, preflight and actual sampling.
    // Do not publish a partial result if the scratch budget would be exceeded.
    bool Scaled(int factor, ShapeFrame& result) const noexcept
    {
        if (factor < 1 || factor > 8000 || image.width <= 0 || image.height <= 0 ||
            image.width > 8192 || image.height > 8192 ||
            canvasWidth <= 0 || canvasHeight <= 0 || canvasWidth > 65535 || canvasHeight > 65535 ||
            image.x < -65535 || image.x > 65535 || image.y < -65535 || image.y > 65535) return false;
        auto adjust = [factor](int n) { return (n * factor + (n < 0 ? -500 : 500)) / 1000; };
        auto size = [&](int n) { const int value = adjust(n); return value > 0 ? value : 1; };
        const int w = size(image.width), h = size(image.height);
        if (w > 8192 || h > 8192 || w * h > 4194304) return false;
        result = {{adjust(image.x), adjust(image.y), w, h}, size(canvasWidth), size(canvasHeight)};
        return true;
    }
};

// Snapshot the selected frame of an already resident color file. The byte
// offset only applies to this binding, never to a later load of the same
// reference. Do not retain a frame-table entry or read pixels before culling.
struct ShapeSample {
    ShapeFrame geometry;
    int offset;
    bool compressed;

    template<class File>
    static constexpr bool Read(const File& file, int index, ShapeSample& result) noexcept
    {
        if (file.Flags == -1 || index < 0 || index >= file.Count) return false;
        const auto& frame = file.Frames[index];
        result = {{{frame.Left, frame.Top, frame.Width, frame.Height}, file.Width, file.Height},
            frame.Offset, (frame.Flags & 2) != 0};
        return true;
    }
};

struct ShapeView {
    ShapeRect clip;
    int x, y;
    bool centered, checkShroud;

    // Coordinates are relative to the intersected window. Legacy scales
    // retain the native anchor even after sampling a larger frame.
    ShapeRect Place(const ShapeFrame& frame, const ShapeFrame& anchor) const noexcept
    {
        const auto left = std::int64_t(x) + frame.image.x - (centered ? anchor.canvasWidth / 2 : 0);
        const auto top = std::int64_t(y) + frame.image.y - (centered ? anchor.canvasHeight / 2 : 0);
        if (left < INT_MIN || top < INT_MIN || left > INT_MAX || top > INT_MAX) return {};
        return {int(left), int(top), frame.image.width, frame.image.height};
    }

    // Only the shroud query uses a clipped, absolute screen rectangle.
    // The blitters must still clip both planes together to advance RLE rows.
    ShapeRect ShroudArea(ShapeRect area) const noexcept
    {
        const int left = area.x > 0 ? area.x : 0;
        const int top = area.y > 0 ? area.y : 0;
        const auto right = std::int64_t(area.x) + area.width;
        const auto bottom = std::int64_t(area.y) + area.height;
        return {clip.x + left, clip.y + top,
            int(right < clip.width ? right : clip.width) - left,
            int(bottom < clip.height ? bottom : clip.height) - top};
    }
};

struct ShapeCommand {
    ShapeRect clip, destination, source;
    int frame, flags, heightOffset, gradient, intensity;
    std::uint16_t tint;
    bool rle;
    int depthX{}, depthY{};

    // Invalid depth origins disable the plane, not the visible sprite.
    // A negative X may name a legal byte in the preceding row. Preserve
    // the original lock origin even when cropping the source rectangle.
    bool BindDepth(const ShapeFrame& native, ShapeRect plane, int dx, int dy) noexcept
    {
        const auto x = std::int64_t(dx) - native.canvasWidth / 2 + native.image.x + plane.x;
        const auto y = std::int64_t(dy) - native.canvasHeight / 2 + native.image.y + plane.y;
        if (plane.width <= 0 || plane.height <= 0 || x < -INT_MAX || y < 0 ||
            x >= plane.width || y >= plane.height || y * plane.width + x < 0) return false;
        depthX = int(x);
        depthY = int(y);
        const int left = depthX < 0 ? -depthX : 0;
        const auto right = plane.width - x;
        source.x = left;
        source.width = destination.width = int(right < source.width ? right : source.width) - left;
        if (plane.height - depthY < source.height)
            source.height = destination.height = plane.height - depthY;
        return true;
    }
};

static_assert(std::is_trivially_copyable_v<ShapeSample>);
static_assert(std::is_trivially_copyable_v<ShapeCommand>);
static_assert(std::is_trivially_copyable_v<ShapeView>);
} // namespace YR::ECS
