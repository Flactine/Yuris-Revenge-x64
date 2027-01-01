// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright 2026 Yuri's Revenge x64 contributors
#pragma once
#include "tactical_links.h"

namespace YR::ECS {

struct RallyGuide {
    LinkPixel from, to;
    int color, shadow, phase;
    bool zeroAlpha;
};

struct WaypointPin {
    LinkPixel at;
    bool show;
};

struct WaypointStep {
    WaypointPin pin;
    LinkPixel next;
    int number;
    bool connected;

    // The final waypoint can loop back to the waypoint being edited.
    // Keep only one lookahead and the loop entry, in original list order.
    // Never clip the saved vertices: each incoming edge needs the original.
    template<class Project, class Submit>
    static void Walk(int count, int loop, Project&& project, Submit&& submit)
    {
        if (count <= 0) return;
        auto pin = project(0);
        LinkPixel entry{};
        for (int i = 0; i < count; ++i) {
            if (i == loop) entry = pin.at;
            if (i + 1 == count) {
                submit(WaypointStep{pin, entry, i, unsigned(loop) < unsigned(count)});
                break;
            }
            const auto next = project(i + 1);
            submit(WaypointStep{pin, next.at, i, true});
            pin = next;
        }
    }
};

static_assert(std::is_trivially_copyable_v<RallyGuide> && std::is_trivially_copyable_v<WaypointStep>);
} // namespace YR::ECS
