// SPDX-License-Identifier: GPL-3.0-or-later
// Derived from Electronic Arts source code; EA's GPL Section 7 terms apply (COPYING.md).
#pragma once
#include "shape_view.h"
#include <algorithm>
#include <cstddef>

namespace YR::ECS {
// Both positions are relative to their own windows. A software copy must
// additionally fit the two physical surfaces. An RLE stream is not a linear
// pixel surface and uses the window limits alone.
struct BlitRegion {
    ShapeRect dest, source;

    bool ClipCopy(ShapeRect dstClip, ShapeRect dstBounds, ShapeRect srcClip, ShapeRect srcBounds) noexcept
    {
        return Axis(dest.x, dest.width, source.x, source.width,
                   Limits(dstClip.x, dstClip.width, dstBounds.x, dstBounds.width),
                   Limits(srcClip.x, srcClip.width, srcBounds.x, srcBounds.width)) &&
               Axis(dest.y, dest.height, source.y, source.height,
                   Limits(dstClip.y, dstClip.height, dstBounds.y, dstBounds.height),
                   Limits(srcClip.y, srcClip.height, srcBounds.y, srcBounds.height));
    }

    // The unequal-size legacy path intersects each original rect separately.
    bool ClipEqual(ShapeRect dstClip, ShapeRect srcClip) noexcept
    {
        return Axis(dest.x, dest.width, source.x, source.width, {0, dstClip.width}, {0, srcClip.width}) &&
               Axis(dest.y, dest.height, source.y, source.height, {0, dstClip.height}, {0, srcClip.height});
    }

private:
    using Wide = std::int64_t;
    struct Range { Wide first, end; };
    static Range Limits(int origin, int extent, int bound, int size) noexcept
    {
        const Wide shift = Wide(bound) - origin;
        return {(std::max)(Wide(0), shift), (std::min)(Wide(extent), shift + size)};
    }
    static bool Axis(int& dst, int& dw, int& src, int& sw, Range d, Range s) noexcept
    {
        const auto start = (std::max)(Wide(0), (std::max)(d.first - dst, s.first - src));
        const auto end = (std::min)(Wide((std::min)(dw, sw)), (std::min)(d.end - dst, s.end - src));
        if (start >= end) return false;
        dst = int(dst + start);
        src = int(src + start);
        dw = sw = int(end - start);
        return true;
    }
};

struct SharedRleInput {
    ShapeRect area{};
    std::size_t prefix{}, capacity{};
};

struct RleView {
    ShapeRect output;
    int left, top, sourceWidth;

    // Z uses signed offsets. The encoded stream skips positive margins only.
    int LeadSkip() const noexcept { return left > 0 ? left : 0; }

    bool NeedsFullAccess(bool shared, bool warp, int surfaceWidth) const noexcept
    {
        return shared || (warp && std::int64_t(output.x) + output.width + 3 > surfaceWidth);
    }
    ShapeRect LocalAccess(bool warp) const noexcept
    {
        return {output.x, output.y, output.width + (warp ? 3 : 0), output.height};
    }

    bool DepthFits(int x, int y, int width, int height, bool packed) const noexcept
    {
        if (y < 0 || output.height > height - y) return false;
        if (x >= 0) return output.width <= width - x;
        // A packed BSurface can start in the preceding row.
        return packed && y > 0 && x >= -width && output.width <= width;
    }

    // A packed RGB565 destination may also supply encoded rows or signed
    // depth bytes. Resolve one bounded prefix, including skipped rows.
    bool SharedInput(int width, int height, int pitch, bool color, bool depth,
                     int dx, int dy, SharedRleInput& result) const noexcept
    {
        if (width <= 0 || height <= 0 || pitch != 2LL * width || output.x < 0 || output.y < 0 ||
            output.width <= 0 || output.height <= 0 || output.width > width - output.x ||
            output.height > height - output.y) return false;
        const auto capacity = std::int64_t(height) * pitch;
        if (color) {
            if (sourceWidth <= 0) return false;
            const auto rows = std::size_t((std::max)(0, top)) + output.height;
            const auto extent = rows * (2ull + 2ull * unsigned(sourceWidth));
            const auto lines = (std::min)(std::size_t(height), std::size_t((extent + pitch - 1) / pitch));
            result = {{0, 0, width, int(lines)}, lines * pitch, std::size_t(capacity)};
        }
        if (!depth) return true;
        // Lock uses RGB565 coordinates, then advances one byte per sample
        // and width (not pitch) bytes per row.
        const auto x = std::int64_t(dx) + left;
        const auto y = std::int64_t(dy) + top;
        if (x < 0 || x >= width || y < 0 || y >= height) return false;
        const auto begin = y * pitch + 2 * x;
        const auto end = begin + std::int64_t(output.height - 1) * width + output.width;
        if (end > capacity) return false;
        const int last = int((end - 1) / pitch);
        if (color) {
            result.area.height = (std::max)(result.area.height, last + 1);
            result.prefix = std::size_t(result.area.height) * pitch;
        } else {
            result.area = last == y ? ShapeRect{int(x), int(y), int((end - begin + 1) / 2), 1}
                                    : ShapeRect{0, int(y), width, last - int(y) + 1};
        }
        return true;
    }
};

inline int WarpPhase(int x, int y) noexcept { return ((y ^ x) & 1) | ((y & 1) << 1); }

struct BlitDepth {
    int z{}, fraction{}, denominator{}, numerator{}, wrap{};
    // 0 disallows translation, 1 is linear, 2..4 encode the residue
    // before the native three-line snap. This is per draw, never per row.
    std::uint8_t motionPhase{};

    static void Step(int& value, int& part, int denominator, int numerator, int wrap) noexcept
    {
        part += denominator;
        if (part >= numerator) {
            value += wrap;
            part -= numerator;
        }
    }
    void Advance() noexcept { Step(z, fraction, denominator, numerator, wrap); }
};

struct BlitGradient {
    int line, denominator, numerator, wrap;
    bool topDown;

    // top is the clipped start in the depth ring. The exclusive lower edge
    // is clipped for linear copies and original for RLE, even with Z art.
    BlitDepth Begin(int scroll, int top, int bottom, int offset, bool depthPlane) const noexcept
    {
        const int row = topDown ? top : bottom - 1;
        const auto origin = std::uint16_t(scroll - row);
        BlitDepth state{origin + offset, 0, denominator, numerator, wrap};
        const int quantum = topDown ? line : depthPlane ? 1 : numerator / denominator;
        // A move across a depth ring wrap or a change of sign would also
        // change truncation. Keep such placements at the original Y.
        if (origin >= 32 && origin < 65536 - 32 && state.z >= 32)
            state.motionPhase = quantum == 1 ? 1 : quantum == 3 ? std::uint8_t(2 + state.z % 3) : 0;
        if (topDown) {
            state.z = (state.z / line) * line;
        } else if (!depthPlane) {
            const int count = bottom - top;
            const int ratio = quantum;
            state.z = (state.z / ratio) * ratio - count / ratio;
            state.fraction = numerator - count % ratio;
            if (state.fraction == numerator) {
                state.fraction = 0;
                state.z += wrap;
            }
        }
        return state;
    }
};
static_assert(std::is_trivially_copyable_v<BlitRegion> && std::is_trivially_copyable_v<RleView>);
static_assert(std::is_trivially_copyable_v<BlitDepth>);
} // namespace YR::ECS
