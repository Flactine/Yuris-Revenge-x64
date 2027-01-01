// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once

#include <type_traits>

namespace YR::ECS {

// One packet per accepted link, consumed in place. No actor, control node,
// surface, style pointer, live clock or simulation RNG belongs in a packet.
struct LinkPixel { int x, y; };
struct LinkPosition { int x, y, z; };
struct LinkColor { int r, g, b; };

// Both action lines and psychic intent lines have solid contact points.
// Only their stroke animates. Negative ink/offset disables shadow/dashing.
struct OrderLink {
    LinkPixel start, end;
    int pins, ink;
    int shadow = -1, offset = -1;

    static int Glow(unsigned now) noexcept
    {
        if (now & 0x200) return -1;
        return int((now ^ (now & 0x100 ? 0xffu : 0u)) & 0xffu);
    }
    static int Dash(unsigned now) noexcept { return int(((0u - now) >> 5) & 15); }
};

struct MindLink {
    LinkPosition start, end;
    LinkColor color;
    int cameraX, cameraY;
    unsigned phase;

    template<class Project, class Pins, class Stroke>
    void Draw(Project&& project, Pins&& pins, Stroke&& stroke) const
    {
        // Both pins precede the arc. The camera can reject both endpoints
        // yet a middle segment can cross the viewport. Never early-out here.
        LinkPixel previous = project(start);
        const LinkPixel last = project(end);
        pins(previous, last);
        for (int i = 1; i <= 32; ++i) {
            LinkPixel next = last;
            if (i != 32) {
                const int n = 32 - i;
                // 512 * (1 - ((i - 16) / 16)^2) is exactly integral.
                const int height = 512 - 2 * (i - 16) * (i - 16);
                next = project(LinkPosition{
                    (start.x * n + end.x * i) / 32,
                    (start.y * n + end.y * i) / 32,
                    (start.z * n + end.z * i) / 32 + height});
            }
            // Clip copies only. A clipped endpoint is never the origin of
            // the next segment. Each of the 33 world positions projects once.
            stroke(previous, next, ((unsigned(i) - phase) * 8) & 0x1f8);
            previous = next;
        }
    }
};

struct HubLink {
    LinkPixel start, end;
    int height, peak, thickness;
    bool baseline, pulse;
    unsigned frame;

    template<class Stroke>
    void Draw(Stroke&& stroke) const
    {
        if ((!baseline && !pulse) || thickness <= 0) return;
        const int dx = end.x - start.x, dy = end.y - start.y;
        const int distance = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
        const int rise = height < 0 ? (distance / 4 < 128 ? distance / 4 : 128) : height;
        const double top = peak / 100.;
        const int head = (frame / 2) % 32;
        auto previous = start;
        for (int i = 1; i <= 32; ++i) {
            const double t = i / 32.;
            const double u = t <= top ? (top - t) / top : (t - top) / (1. - top);
            const LinkPixel next{start.x + dx * i / 32, start.y + dy * i / 32 - int(rise * (1. - u * u))};
            const bool bright = pulse && ((i - 1 - head + 32) % 32) < 5;
            if (baseline || bright) {
                for (int n = 0; n < thickness; ++n) {
                    const int y = n - thickness / 2;
                    stroke(LinkPixel{previous.x, previous.y + y}, LinkPixel{next.x, next.y + y}, bright);
                }
            }
            previous = next;
        }
    }
};

struct AirstrikeLink {
    LinkPixel start, end;
    LinkColor color;
    int depth;
    bool tinted;

    template<class Cross, class Trail>
    void Draw(Cross&& cross, Trail&& trail) const
    {
        if (end.y < start.y) {
            cross(LinkPixel{end.x - 2, end.y + 1}, LinkPixel{end.x + 1, end.y + 1});
            cross(LinkPixel{end.x - 2, end.y}, LinkPixel{end.x + 1, end.y});
            cross(LinkPixel{end.x - 1, end.y - 1}, LinkPixel{end.x - 1, end.y + 2});
            cross(LinkPixel{end.x, end.y - 1}, LinkPixel{end.x, end.y + 2});
        }
        const int dx = end.x - start.x, dy = end.y - start.y;
        const bool wide = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy);
        const int x = wide ? 0 : 1, y = wide ? 1 : 0;
        auto previous = start;
        for (int step = 1; step <= 4; ++step) {
            const LinkPixel next{start.x + dx * step / 4, start.y + dy * step / 4};
            const int weight = 100 - (step - 1) * 25;
            trail(previous, next, 255 - (step - 1) * 255 / 4);
            trail(LinkPixel{previous.x + x, previous.y + y}, LinkPixel{next.x + x, next.y + y}, weight);
            trail(LinkPixel{previous.x - x, previous.y - y}, LinkPixel{next.x - x, next.y - y}, weight);
            previous = next;
        }
    }
};

static_assert(std::is_trivially_copyable_v<OrderLink>);
static_assert(std::is_trivially_copyable_v<MindLink> && std::is_trivially_copyable_v<HubLink> &&
    std::is_trivially_copyable_v<AirstrikeLink>);
} // namespace YR::ECS
