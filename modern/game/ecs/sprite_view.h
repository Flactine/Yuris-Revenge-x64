// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "blit_view.h"
#include "../../display/scene_raster_mode.h"

namespace YR::ECS {
// Snapshot a linear plane once, or copy the visible width from each row.
// Aliased RLE depth stays interleaved with the encoded stream.
struct SpritePlane {
    enum class Kind { None, Indices, Depth };
    Kind kind;
    int stride;
    std::size_t bytes;

    bool Reserve(std::size_t words, unsigned& offset, std::size_t& endWords) const noexcept
    {
        if (words > UINT_MAX / 4 || bytes > UINT_MAX - words * 4) return false;
        offset = unsigned(words * 4);
        endWords = (offset + bytes + 3) / 4;
        return true;
    }
};

// No SHP, VXL, surface or palette references. Positions and strides already
// reflect clipping. The origin and depth phase belong to the first visible row.
struct SpriteView {
    using Mode = Display::SceneRasterMode;
    int x{}, y{}, width{}, height{};
    int pitch{}, depthStride{}, alphaStride{};
    int leadSkip{}, indexStride{}, zStride{};
    BlitDepth depth{};
    int paletteSize{};
    Mode mode{};
    unsigned warpOffset{};
    unsigned short tint{};
    bool depthWrite{}, unlitBlend{};

    bool Shadow() const noexcept { return mode == Mode::ShadowSprite; }
    bool Unlit() const noexcept { return Is_Unlit_Warp(mode) || unlitBlend; }
    bool NeedsShade() const noexcept { return !Shadow() && !Unlit(); }

    static unsigned MaxWarpOffset(unsigned phase, int rows) noexcept
    {
        return rows == 1 ? phase : (std::max)(phase, phase ^ 3u);
    }
    unsigned WarpPhase(int row) const noexcept
    {
        return Is_Warp(mode) ? warpOffset ^ (3u * (row & 1)) : 0u;
    }

    bool Fits(int targetWidth, int targetHeight, bool hasDepthPlane) const noexcept
    {
        if (width <= 0 || height <= 0 || x < 0 || y < 0 || leadSkip < 0 ||
            targetWidth < width || targetHeight < height || x > targetWidth - width ||
            y > targetHeight - height || pitch < 2LL * targetWidth ||
            (hasDepthPlane && width > zStride) || (!Shadow() && paletteSize < 256) ||
            (unlitBlend && !Is_Blend(mode))) return false;

        if (mode == Mode::IndexedSprite || indexStride) {
            if (mode != Mode::IndexedSprite && !Shadow() && !Is_Blend(mode)) return false;
            return indexStride >= width && !hasDepthPlane && !leadSkip &&
                (!depthWrite || Shadow() || mode == Mode::IndexedSprite);
        }
        if (!Is_Warp(mode)) return Shadow() || mode == Mode::LitSprite || Is_Blend(mode);
        if (depthWrite || warpOffset > 3) return false;
        const int right = x + width;
        if (MaxWarpOffset(warpOffset, height) <= unsigned(targetWidth - right)) return true;
        // Cross-row samples require packed storage. Only the final occurrence
        // of each phase can cross the end of the last physical row.
        if (pitch != 2LL * targetWidth) return false;
        const auto last = std::int64_t(y + height - 1) * targetWidth + right;
        const auto limit = std::int64_t(targetHeight) * targetWidth;
        const auto phase = WarpPhase(height - 1);
        return last + phase <= limit && (height == 1 || last - targetWidth + (phase ^ 3u) <= limit);
    }

    SpritePlane Plane(bool shared, bool hasDepthPlane) const noexcept
    {
        const auto size = std::size_t(width) * height;
        if (indexStride) return {SpritePlane::Kind::Indices, indexStride, size};
        if (!shared && hasDepthPlane) return {SpritePlane::Kind::Depth, zStride, size};
        return {SpritePlane::Kind::None, 0, 0};
    }

    // A shared stream may consume bytes written by an earlier row, or by
    // an earlier pixel on this row. Account for padding between scanlines.
    bool HitsWrite(std::ptrdiff_t start, unsigned bytes, int row) const noexcept
    {
        const auto span = 2 * width;
        if (start >= std::ptrdiff_t(row) * pitch + span || start + bytes <= 0) return false;
        if (start <= 0) return true;
        const auto column = start % pitch;
        return column < span || column + bytes > pitch;
    }
};
static_assert(std::is_trivially_copyable_v<SpriteView> && std::is_trivially_copyable_v<SpritePlane>);
} // namespace YR::ECS
