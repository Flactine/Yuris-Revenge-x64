// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "shape_view.h"
#include "../../display/scene_raster_mode.h"

namespace YR::ECS {

// Destination of a 1:1 surface copy. The caller resolves which surface
// supplied the source coordinates, including an offset mirror.
struct PublicationView {
    ShapeRect source;
    int destX, destY;

    static bool Contains(ShapeRect window, ShapeRect area) noexcept
    {
        // Unsigned differences reject either negative edge without signed
        // overflow, even for two origins at opposite ends of the int range.
        return area.width > 0 && area.height > 0 &&
            area.width <= window.width && area.height <= window.height &&
            unsigned(area.x) - unsigned(window.x) <= unsigned(window.width - area.width) &&
            unsigned(area.y) - unsigned(window.y) <= unsigned(window.height - area.height);
    }

    // Partial commands must already have replayed against the original
    // surface. Cropping their bounds here would lose the row and Z phases.
    bool Place(ShapeRect area, ShapeRect& out) const noexcept
    {
        if (!Contains(source, area)) return false;
        const int dx = area.x - source.x, dy = area.y - source.y;
        if (destX > INT_MAX - dx || destY > INT_MAX - dy) return false;
        out = {destX + dx, destY + dy, area.width, area.height};
        return true;
    }
};

// Called only after placement. The output count includes any reused tiles,
// wakes and lights, so a pending queue index is not a valid world boundary.
struct PublicationOrder {
    bool lightsPending;
    unsigned worldEnd = UINT_MAX;

    bool StartsForeground(bool afterWorld, Display::SceneRasterMode mode) const noexcept
    {
        return afterWorld && worldEnd == UINT_MAX && !Is_Terrain(mode);
    }
    void CloseWorld(unsigned count) noexcept
    {
        lightsPending = false;
        if (worldEnd == UINT_MAX) worldEnd = count;
    }
};

// Once a draw supplies a different ring span, later draws must overwrite
// that plane in submission order, even if they match the original mapping.
struct PublicationPlanes {
    bool directDepth, directAlpha, mask;

    void Observe(bool depthMatches, bool alphaMatches) noexcept
    {
        directDepth &= depthMatches;
        directAlpha &= alphaMatches;
    }
    bool CopyDepth() const noexcept { return !directDepth; }
    bool CopyAlpha() const noexcept { return !mask && !directAlpha; }
};

static_assert(std::is_trivially_copyable_v<PublicationView> &&
    std::is_trivially_copyable_v<PublicationOrder> && std::is_trivially_copyable_v<PublicationPlanes>);
} // namespace YR::ECS
