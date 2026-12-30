// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "blit_binding.h"
#include "extensions/battle_visuals.h"
#include "gpu_shroud.h"
#include "seasonal_art.h"
#include "view_cull.h"
#include "blit.h"
#include "bsurface.h"
#include "convert.h"
#include "msanim.h"
#include <optional>

namespace YR::Display {
// Only this binding borrows native resources. RLE_Blit / Bit_Blit must
// capture their input or finish CPU work before the next sample can reuse
// the thread's scratch buffer. Neither surface wrapper outlives the call.
struct ShapeSubmit {
    Surface& target;
    ConvertClass& palette;

    void Blit(const ECS::ShapeCommand& cmd, const ECS::ShapeRect& image,
              const void* pixels, BSurface* depth) const
    {
        const BSurface color(image.width, image.height, 1, const_cast<void*>(pixels));
        const auto flags = ShapeFlags_Type(cmd.flags);
        const auto gradient = ZGradientType(cmd.gradient);
        const auto src = ShapeBounds(cmd.source);
        const auto dest = ShapeBounds(cmd.destination);
        const auto clip = ShapeBounds(cmd.clip);
        if (cmd.rle) {
            if (const auto* blitter = palette.RLEBlitter_From_Flags(flags))
                RLE_Blit(target, clip, dest, color, src, src, *blitter, cmd.heightOffset, gradient,
                    cmd.intensity, 0, depth, Point2D(cmd.depthX, cmd.depthY), cmd.tint);
        } else if (const auto* blitter = palette.Blitter_From_Flags(flags)) {
            Bit_Blit(target, clip, dest, color, color.Get_Rect(), src, *blitter,
                cmd.heightOffset, gradient, cmd.intensity, cmd.tint, 0);
        }
    }

    void Draw(SHPStruct& shp, const ShapeSet* identity, int frame, Point2D point, const Rect& bounds,
              int flags, int heightOffset, ZGradientType gradient, int intensity, unsigned short tint,
              SHPStruct* depthFile, int depthFrame, Point2D depthOffset) const
    {
        using GameExtensions::Battle::ScaleScope;
        const auto scale = ScaleScope::capture(identity);
        ECS::ShapeFrame native{FrameBounds(shp.GetFrameBounds(frame)), shp.Get_Width(), shp.Get_Height()};
        std::shared_ptr<const SeasonalFrame> seasonal;
        if (const auto* scope = SeasonalScope::current; scope && !(flags & SHAPE_DARKEN) && !scale.factor) {
            seasonal = scope->Select(identity, shp, frame);
            if (seasonal) {
                if (seasonal->rle.empty()) return;
                native.image = {seasonal->left, seasonal->top, seasonal->width, seasonal->height};
            }
        }

        const ECS::ShapeView view{FrameBounds(bounds), point.X, point.Y, (flags & SHAPE_CENTER) != 0,
            ShroudCullScope::sprite && (flags & SHAPE_ALPHA) &&
            !(flags & (SHAPE_DARKEN | SHAPE_ZWRITE | SHAPE_PREDATOR)) && !tint && !depthFile};
        ECS::ShapeFrame scaled;
        const bool resize = scale.factor && !depthFile && native.Scaled(scale.factor, scaled);
        const bool accurate = resize && scale.accurate;
        const auto& preview = accurate ? scaled : native;
        auto area = view.Place(preview, preview);
        if (!FrameInView(area.x, area.y, area.width, area.height, bounds.Width, bounds.Height)) return;
        if (view.checkShroud && Fully_Shrouded(ShapeBounds(view.ShroudArea(area)))) return;

        // Delay pixel access until visibility is known. On failed sampling
        // the original dimensions and anchor must be restored together.
        const void* pixels = seasonal ? seasonal->rle.data() : shp.GetPixels(frame);
        if (!pixels) return;
        const bool rle = seasonal || shp.HasCompression(frame);
        if (resize) {
            const bool sampled = ScaleScope::sampleInto(rle, pixels, native.image.width, native.image.height,
                scaled.image.width, scaled.image.height);
            if (sampled != accurate) area = view.Place(sampled ? scaled : native, native);
        }
        if (area.width <= 0 || area.height <= 0) return;
        ECS::ShapeCommand cmd{view.clip, area, {0, 0, area.width, area.height}, frame,
            flags, heightOffset, gradient, intensity, tint, rle};
        std::optional<BSurface> depth;
        if (depthFile) {
            const auto plane = FrameBounds(depthFile->GetFrameBounds(depthFrame));
            if (cmd.BindDepth(native, plane, depthOffset.X, depthOffset.Y)) {
                if (cmd.source.width <= 0 || cmd.source.height <= 0) return;
                depth.emplace(plane.width, plane.height, 1, depthFile->GetPixels(depthFrame));
            }
        }
        Blit(cmd, area, pixels, depth ? &*depth : nullptr);
    }
};
} // namespace YR::Display
