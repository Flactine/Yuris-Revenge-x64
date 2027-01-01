// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "tactical_links.h"
#include <cstdint>
#include <initializer_list>
#include <span>

namespace YR::ECS {

// Numeric geometry only. The producer owns the art, palette, terrain and
// sight test. None of those are retained for the tail of a cancelled order.
struct PlacementSprite {
    LinkPixel at;
    int frame, depth = 0;

    static PlacementSprite Tile(LinkPixel center, int height, int slope, bool free, int frames) noexcept
    {
        const int frame = slope ? 2 + slope : free ? 0 : 2;
        return {{center.x, center.y - height - 1}, frame < frames ? frame : 0, -height - 2};
    }
    // The ordinary cursor uses a different ramp depth from the deploy ghost.
    static PlacementSprite Cursor(LinkPixel center, int lift, int ramp, bool copy, bool valid, int frame) noexcept
    {
        return {{center.x, center.y - lift - 1}, copy ? 1 : valid ? frame : ramp + 2,
            -lift - 2 - (ramp ? 10 : 0)};
    }
    static int Buildup(bool building, int frames) noexcept
    {
        return building && frames >= 2 ? frames / 2 - 1 : 0;
    }
};

// Whole-cell origins have no fractional leptons. Keep the height separate
// until raster submission so blocked wall directions never need projecting.
struct PlacementGridView {
    LinkPixel camera;
    int halfWidth, halfHeight;

    LinkPixel Ground(int x, int y) const noexcept
    {
        return {(x - y) * halfWidth - camera.x, (x + y) * halfHeight - camera.y};
    }

    template<class Submit>
    void Lane(int x, int y, int dx, int dy, std::span<const char> heights, Submit&& submit) const
    {
        auto point = Ground(x, y);
        const LinkPixel stride{(dx - dy) * halfWidth, (dx + dy) * halfHeight};
        for (const int level : heights) {
            point.x += stride.x;
            point.y += stride.y;
            submit(PlacementSprite::Cursor(point, level * halfHeight, 0, false, true, 0));
        }
    }
};

struct PlacementCorners {
    int x, y, width, height;
    // The two styles use different rounding on the half-tile Y offset.
    // Pass the native integer offsets, including the optional entry motion.
    template<class Project, class Strokes>
    void Draw(int halfX, int halfY, int length, Project&& project, Strokes&& strokes) const
    {
        LinkPixel centers[4];
        unsigned seen = 0, visible = 0;
        for (int u : {-1, 1}) for (int v : {-1, 1}) {
            const bool right = u > 0 && width > 1, bottom = v > 0 && height > 1;
            const unsigned slot = (unsigned(right) << 1) | unsigned(bottom);
            const unsigned bit = 1u << slot;
            if (!(seen & bit)) {
                seen |= bit;
                if (project(x + (right ? width - 1 : 0), y + (bottom ? height - 1 : 0), centers[slot]))
                    visible |= bit;
            }
            if (!(visible & bit)) continue;
            const auto [cx, cy] = centers[slot];
            const LinkPixel p{cx + (u - v) / 2 * halfX, cy + (u + v) / 2 * halfY};
            strokes(p, LinkPixel{p.x - u * length, p.y - u * (length / 2)},
                LinkPixel{p.x + v * length, p.y - v * (length / 2)});
        }
    }
};

struct DeploymentTail {
    PlacementCorners bounds;
    int owner;
    unsigned last, margin;
    std::uint64_t registration;

    static unsigned Margin(unsigned now, unsigned duration, unsigned deadline) noexcept
    {
        const unsigned age = now + duration - deadline;
        return age < 8 ? 8 - age : 0;
    }
    int Remaining(unsigned now) const noexcept
    {
        const unsigned elapsed = now - last;
        return elapsed < 10 ? 10 - int(elapsed) : 0;
    }
};

struct HubOutline {
    // A small foundation fits entirely on the stack. For a larger shape
    // only the suffix beyond this prefix needs reprojecting after validation.
    static constexpr int Prefix = 32;
    LinkPixel points[Prefix];
    int count = 0;

    template<class Stroke>
    static void Tile(LinkPixel p, Stroke&& stroke)
    {
        const LinkPixel n{p.x, p.y - 14}, e{p.x + 28, p.y}, s{p.x, p.y + 14}, w{p.x - 28, p.y};
        stroke(n, e); stroke(e, s); stroke(s, w); stroke(w, n);
    }
};

struct HubStatus {
    LinkPixel at;
    int width, seconds;
    bool blocked;
};

static_assert(std::is_trivially_copyable_v<PlacementGridView> && std::is_trivially_copyable_v<PlacementSprite> && std::is_trivially_copyable_v<DeploymentTail>
    && std::is_trivially_copyable_v<HubOutline> && std::is_trivially_copyable_v<HubStatus>);
} // namespace YR::ECS
