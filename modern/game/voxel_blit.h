// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "_alpha.h"
#include "_zbuffer.h"
#include "blit.h"
#include "display/dx11_sprite_raster.h"
#include "game/gpu_shroud.h"
#include "game/blit_binding.h"

namespace YR::Display {

// RLE_Blit anchors a cached pose to its original bottom, even if the clip
// removes rows there. The ordinary Bit_Blit path uses the visible bottom.
inline bool Queue_Voxel_Area(Surface& target, const Rect& area, int bottom, const Rect& source,
    const VoxelProjectionInput& projection, const RLEBlitter* blitter, int adjust,
    ZGradientType gradient, int brightness, unsigned short tint, int topMargin = -1,
    std::span<const unsigned char> receiver = {}, bool hullImage = false)
{
    // ConvertClass constructs the direct and RLE formats from identical
    // mask, intensity and lighting tables. The RLE format exposes those tables.
    // Only cached RLE poses use FixTransparencyBlitters. A direct Bit_Blit
    // borrows the same tables but truncates each RGB565 input before mixing.
    const auto path = topMargin < 0 ? SpriteBlit::Direct : SpriteBlit::Rle;
    SpriteDraw draw{};
    if (!blitter || !DepthBuffer || !AlphaBuffer || target.Bytes_Per_Pixel() != 2
        || !Configure_Sprite(draw, *blitter, brightness, tint, path) || draw.view.depthWrite) return false;
    const auto& z = DepthBuffer->Get_Bounds();
    const auto& a = AlphaBuffer->Get_Bounds();
    if (Intersect(area, Rect(0, z.Y, z.Width, z.Height)) != area
        || Intersect(area, Rect(0, a.Y, a.Width, a.Height)) != area) return false;

    SpriteCaptureGuard capture(target, true);
    if (!capture) return false;
    draw.target.dest = &target;
    draw.target.destPixels = static_cast<unsigned short*>(target.Lock(area.Top_Left()));
    if (!draw.target.destPixels) return false;
    draw.view.pitch = target.Stride();
    draw.view.x = area.X;
    draw.view.y = area.Y;
    draw.view.width = area.Width;
    draw.view.height = area.Height;
    draw.target.depth = reinterpret_cast<unsigned short*>(DepthBuffer->Get_Buffer_Offset({area.X, area.Y - z.Y}));
    draw.view.depthStride = DepthBuffer->Get_Buffer_Width();
    draw.target.alpha = reinterpret_cast<unsigned short*>(Shroud_Offset(*AlphaBuffer, {area.X, area.Y - a.Y},
        area.Width, area.Height, true));
    draw.view.alphaStride = AlphaBuffer->Get_Buffer_Width();
    if (Is_Warp(draw.view.mode)) {
        // Bit_Blit discards the offset in its tinted overload. RLE_Blit
        // advances the phase through each clipped row before its first write.
        if (path == SpriteBlit::Direct && tint) {
            draw.view.mode = static_cast<SceneRasterMode>(unsigned(SceneRasterMode::Blend25)
                + unsigned(draw.view.mode) - unsigned(SceneRasterMode::Warp25));
        } else {
            const int y = area.Y - a.Y;
            draw.view.warpOffset = ECS::WarpPhase(area.X, y) ^ (topMargin > 0 ? 3 * (topMargin & 1) : 0);
        }
    }
    draw.view.depth = CaptureGradient(gradient).Begin(DepthBuffer->Get_Scroll(),
        area.Y - z.Y, bottom - z.Y, adjust, false);
    const bool queued = Try_Queue_Voxel(draw, projection, source, receiver, hullImage);
    target.Unlock();
    return queued;
}

} // namespace YR::Display
