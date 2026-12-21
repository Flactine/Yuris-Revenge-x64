// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 ra2-decomp contributors
// Based on CellClass::Draw_Shroud_Or_Fog_Shape in src/ra2asm/cell.asm.

#include <algorithm>
#include <cstddef>

#include "always.h"
#include "abuffer.h"
#include "msanim.h"
#include "shroud_blit.h"
#include "simd/raster.h"

namespace {

thread_local const Raster::ShroudMaskScope* activeMask = nullptr;

template<Raster::ShroudOp op>
void WriteAlphaSpan(unsigned short* dest, const unsigned char* source, std::size_t count)
{
    // SHP pixels are separate from the alpha ring. Respect the ring seam.
    if (count >= 32) {
        const auto stamp = op == Raster::ShroudOp::Replace ? YR::Simd::raster.replace : YR::Simd::raster.darken;
        if (stamp) return stamp(dest, source, count);
    }
    for (std::size_t i = 0; i < count; ++i) {
        if constexpr (op == Raster::ShroudOp::Replace) {
            if (source[i] != 0xFE) {
                dest[i] = source[i];
            }
        } else if (source[i] <= 127) {
            dest[i] = static_cast<unsigned short>((std::max)(dest[i] + source[i] - 127, 0));
        }
    }
}

}

namespace Raster {

ShroudMaskScope::ShroudMaskScope(ABuffer& alpha, ShroudMaskTarget& target) noexcept
    : alpha(alpha), target(target), previous(activeMask)
{
    activeMask = this;
}

ShroudMaskScope::~ShroudMaskScope()
{
    activeMask = previous;
}

ShroudMaskTarget* Active_Shroud_Mask(const ABuffer& alpha) noexcept
{
    return activeMask && &activeMask->alpha == &alpha ? &activeMask->target : nullptr;
}

namespace {

template<ShroudOp op>
void DrawFrame(ABuffer& alpha, const SHPStruct& shape, int frameIndex,
    const Point2D& origin, const Rect& clip, int tacticalTop, ShroudAsset asset)
{
    const auto& bounds = alpha.Get_Bounds();
    const Rect alphaClip = Intersect(clip, Rect(0, tacticalTop, bounds.Width, bounds.Height));
    // The original also rejects a cell origin beyond the right or bottom of the clip.
    if (!alphaClip.Is_Valid() || origin.X >= alphaClip.X + alphaClip.Width
        || origin.Y >= alphaClip.Y + alphaClip.Height) {
        return;
    }

    const Rect frame = shape.GetFrameBounds(frameIndex) + origin;
    const Rect visible = Intersect(alphaClip, frame);
    if (!visible.Is_Valid()) {
        return;
    }

    const auto* pixels = shape.GetPixels(frameIndex);
    if (!pixels) {
        return;
    }

    const auto sourceX = visible.X - frame.X;
    const auto sourceY = visible.Y - frame.Y;
    const auto sourceStride = static_cast<std::size_t>(frame.Width);
    const Rect area = visible - Point2D(0, tacticalTop);
    if (auto* target = Active_Shroud_Mask(alpha)) {
        target->Stamp({area, {sourceX, sourceY}, frame.Width,
            {pixels, sourceStride * frame.Height}, asset, frameIndex, op});
        return;
    }

    const auto width = static_cast<std::size_t>(visible.Width);
    const auto alphaStride = static_cast<RasterBufferAddress>(alpha.Get_Buffer_Width()) * sizeof(unsigned short);
    const auto alphaEnd = alpha.Get_Buffer_End();
    auto alphaRow = alpha.Get_Buffer_Offset(area.Top_Left());
    for (int y = 0; y < visible.Height; ++y) {
        const auto* source = pixels + (sourceY + y) * sourceStride + sourceX;
        const auto contiguous = std::min(width, (alphaEnd - alphaRow) / sizeof(unsigned short));
        WriteAlphaSpan<op>(reinterpret_cast<unsigned short*>(alphaRow), source, contiguous);
        if (contiguous < width) {
            // The remainder of this scanline starts at the beginning of the ring.
            WriteAlphaSpan<op>(reinterpret_cast<unsigned short*>(alpha.Wrap_Overflow(alphaEnd)),
                source + contiguous, width - contiguous);
        }
        alphaRow = alpha.Wrap_Overflow(alphaRow + alphaStride);
    }
}

}

void DrawShroudFrame(ABuffer& alpha, const SHPStruct& shape, int frameIndex,
    const Point2D& origin, const Rect& clip, int tacticalTop, ShroudAsset asset)
{
    DrawFrame<ShroudOp::Replace>(alpha, shape, frameIndex, origin, clip, tacticalTop, asset);
}

void DrawFogFrame(ABuffer& alpha, const SHPStruct& shape, int frameIndex,
    const Point2D& origin, const Rect& clip, int tacticalTop)
{
    DrawFrame<ShroudOp::Darken>(alpha, shape, frameIndex, origin, clip, tacticalTop, ShroudAsset::Fog);
}

void ClearShroudRect(ABuffer& alpha, const Rect& area)
{
    if (auto* target = Active_Shroud_Mask(alpha)) {
        const auto& bounds = alpha.Get_Bounds();
        const auto visible = Intersect(area, Rect(0, 0, bounds.Width, bounds.Height));
        // Legacy Update may carry the right edge of an offset viewport into
        // the next physical row. A clipped logical clear would lose that write.
        if (bounds.X && area.Is_Valid() && area.X >= 0 && area.Y >= 0 &&
            area.Y <= bounds.Height - area.Height && area.X > bounds.Width - area.Width) {
            alpha.Update(area);
            return;
        }
        if (visible.Is_Valid()) target->Clear_Rect(visible);
    } else {
        alpha.Update(area);
    }
}

} // namespace Raster
