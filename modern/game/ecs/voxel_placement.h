// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "rect.h"

namespace YR::ECS {

// Capture on the simulation thread *after* the art and tint callbacks.
// Fresh Bit_Blit draws clip at the waterline. Reused RLE draws keep the
// original clip, original bottom and their top-row displacement.
struct VoxelPlacement {
    Rect clip;
    Point2D anchor;
    int width, cameraY, waterline;
    bool sinking, shrouded;

    Rect Clip(bool cached) const
    {
        return !cached && waterline > 0
            ? Intersect(clip, Rect(0, 0, width, waterline - cameraY)) : clip;
    }
};

struct VoxelArea {
    Rect source, destination;
    int bottom{}, topMargin{-1}, waterline{};
    bool visible{}, establishesWaterline{};

    // Capture the untrimmed silhouette before screen and shroud clipping.
    // The caller commits a new waterline only on a successful submission.
    void Place(const VoxelPlacement& view, bool cached, const Rect& bounds,
        const Point2D& offset, const Rect& window)
    {
        source = bounds;
        destination = Rect(offset + view.anchor, source.Width, source.Height);
        const int base = destination.Y + destination.Height;
        bottom = window.Y + base;
        establishesWaterline = !cached && view.sinking && view.waterline <= 0;
        waterline = view.cameraY + base;
    }

    void Clipped(bool cached, const Rect& window, int originalY)
    {
        destination = destination + window.Top_Left();
        if (cached) topMargin = source.Y - originalY;
        else bottom = destination.Y + destination.Height;
    }
};
} // namespace YR::ECS
