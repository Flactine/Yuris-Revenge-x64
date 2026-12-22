// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "_alpha.h"
#include "_zbuffer.h"
#include "blit.h"
#include "display/dx11_sprite_raster.h"
#include "game/gpu_shroud.h"
#include "game/gpu_sprite_batch.h"

namespace YR::Display {

// RLE_Blit anchors a cached pose to its original bottom, even if the clip
// removes rows there. The ordinary Bit_Blit path uses the visible bottom.
inline bool Queue_Voxel_Area(Surface& target, const Rect& area, int bottom, const Rect& source,
    const VoxelProjectionInput& projection, const RLEBlitter* blitter, int adjust,
    ZGradientType gradient, int brightness, unsigned short tint, int topMargin = -1,
    std::span<const unsigned char> receiver = {})
{
    // ConvertClass constructs the direct and RLE formats from identical
    // mask, intensity and lighting tables. The RLE format exposes those tables.
    SpriteDraw draw{};
    if (!blitter || !DepthBuffer || !AlphaBuffer || target.Bytes_Per_Pixel() != 2
        || !Configure_Sprite(draw, *blitter, brightness, tint) || draw.depthWrite) return false;
    const auto& z = DepthBuffer->Get_Bounds();
    const auto& a = AlphaBuffer->Get_Bounds();
    if (Intersect(area, Rect(0, z.Y, z.Width, z.Height)) != area
        || Intersect(area, Rect(0, a.Y, a.Width, a.Height)) != area) return false;

    SpriteCaptureGuard capture(target, true);
    if (!capture) return false;
    draw.dest = &target;
    draw.destPixels = static_cast<unsigned short*>(target.Lock(area.Top_Left()));
    if (!draw.destPixels) return false;
    draw.pitch = target.Stride();
    draw.x = area.X;
    draw.y = area.Y;
    draw.width = area.Width;
    draw.height = area.Height;
    draw.depth = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({area.X, area.Y - z.Y}));
    draw.depthStride = DepthBuffer->Get_Buffer_Width();
    draw.alpha = reinterpret_cast<unsigned short*>(Shroud_Offset(*AlphaBuffer, {area.X, area.Y - a.Y},
        area.Width, area.Height, true));
    draw.alphaStride = AlphaBuffer->Get_Buffer_Width();
    if (Is_Warp(draw.mode)) {
        // Bit_Blit discards the offset in its tinted overload. RLE_Blit
        // advances the phase through each clipped row before its first write.
        if (topMargin < 0 && tint) {
            draw.mode = static_cast<SceneRasterMode>(unsigned(SceneRasterMode::Blend25)
                + unsigned(draw.mode) - unsigned(SceneRasterMode::Warp25));
        } else {
            const int y = area.Y - a.Y;
            draw.warpOffset = (((y ^ area.X) & 1) | ((y & 1) << 1)) ^ (topMargin > 0 ? 3 * (topMargin & 1) : 0);
        }
    }
    const auto& grad = ZGradients[gradient];
    draw.zStepDenominator = grad.StepDenominator;
    draw.zStepNumerator = grad.StepNumerator;
    draw.zWrapIncrement = grad.WrapIncrement;
    const int anchor = grad.IsTopDown ? area.Y : bottom - 1;
    draw.baseZ = static_cast<unsigned short>(DepthBuffer->Get_Scroll_Delta(anchor - z.Y)) + adjust;
    if (grad.IsTopDown) {
        draw.baseZ = draw.baseZ / grad.LineIncrement * grad.LineIncrement;
    } else {
        const int rows = bottom - area.Y;
        const int ratio = grad.StepNumerator / grad.StepDenominator;
        draw.baseZ = draw.baseZ / ratio * ratio - rows / ratio;
        draw.zFraction = grad.StepNumerator - rows % ratio;
        if (draw.zFraction == grad.StepNumerator) {
            draw.zFraction = 0;
            draw.baseZ += grad.WrapIncrement;
        }
    }
    const bool queued = Try_Queue_Voxel(draw, projection, source, receiver);
    target.Unlock();
    return queued;
}

} // namespace YR::Display
