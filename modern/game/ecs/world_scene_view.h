// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "../../display/scene_plane_damage.h"
#include "../../display/water_settings.h"
#include "../extensions/render_api.h"
#include <cstddef>
#include <type_traits>

namespace YR::ECS {

// The native compositor and extension frame share one projected camera.
// All coordinates below refer to the published color plane, before zoom
// and shake. No native surface, active device or callback belongs here.
struct WorldSceneView {
    unsigned width{}, height{};
    Display::ScenePlaneRect bounds{};
    Display::WaterView camera{};
    unsigned worldEnd{};
    std::size_t hudStart{};

    static Display::WaterView ForCopy(Display::WaterView view, int dx, int dy) noexcept
    {
        // A pixel that moved right by dx must still sample the same world point.
        view.x -= dx;
        view.y -= dy;
        return view;
    }

    bool HasWorld() const noexcept
    {
        return worldEnd && worldEnd <= hudStart &&
            bounds.left < bounds.right && bounds.right <= width &&
            bounds.top < bounds.bottom && bounds.bottom <= height;
    }

    YR_RenderFrameV1 ExtensionFrame(YR_RenderDeviceInfoV1 device) const noexcept
    {
        const auto& v = camera;
        const unsigned effects = (v.enabled ? YR_RENDER_WATER : 0) |
            (v.surface.Ground() ? YR_RENDER_GROUND : 0) |
            (v.surface.Clouds() > 0 ? YR_RENDER_CLOUDS : 0) |
            (v.daylight ? YR_RENDER_DAYLIGHT : 0) | (v.theater << YR_RENDER_THEATER_SHIFT);
        // The host fills in the running scenario on the simulation thread.
        return {sizeof(YR_RenderFrameV1), v.tick, 0, device, width, height,
            bounds.left, bounds.top, bounds.right, bounds.bottom, v.x, v.y,
            v.screenWidth ? v.screenWidth : bounds.right - bounds.left,
            v.screenHeight ? v.screenHeight : bounds.bottom - bounds.top,
            effects, v.daylight ? v.daylight : 0xffffffu, v.rayX, v.rayY, v.sunStrength, v.cloudTime};
    }

    // A retained pass can outlive a device or scenario. Validate before
    // transferring any streams, including on the synchronous fallback.
    bool Matches(const YR_RenderFrameV1& frame, std::uint64_t scenario, std::uint64_t generation) const noexcept
    {
        if (!HasWorld() || !scenario || !generation || frame.scenario != scenario ||
            frame.device.generation != generation || frame.struct_size != sizeof(frame)) return false;
        const auto expected = ExtensionFrame(frame.device);
        return frame.tick == expected.tick && frame.width == width && frame.height == height &&
            frame.left == bounds.left && frame.top == bounds.top &&
            frame.right == bounds.right && frame.bottom == bounds.bottom &&
            frame.origin_x == camera.x && frame.origin_y == camera.y &&
            frame.screen_width == expected.screen_width && frame.screen_height == expected.screen_height &&
            frame.native_effects == expected.native_effects && frame.daylight_rgb == expected.daylight_rgb &&
            frame.sun_ray_x == camera.rayX && frame.sun_ray_y == camera.rayY &&
            frame.sunlight == camera.sunStrength && frame.cloud_seconds == camera.cloudTime;
    }
};
static_assert(std::is_trivially_copyable_v<WorldSceneView>);
} // namespace YR::ECS
