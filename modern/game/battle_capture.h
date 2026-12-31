// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "ecs/world_lifetime.h"

class Surface;

namespace YR::Display {
// Game/window thread only. CPU pages can outlive both the published DX11
// scene and the map which produced them. A menu may replace the primary
// while the completed composite remains a valid save thumbnail.
class BattleCapture {
    const Surface* composite{};
    const Surface* primary{};
    std::uint64_t world{}, revision{}, cover{}, inputWorld{};
    std::uint64_t viewport{};
    bool replacing{}, pendingFit{}, pendingView{};
public:
    struct Stamp {
        std::uint64_t world, revision;
        bool operator==(const Stamp&) const = default;
    };

    // A physical resize or an animated crop changes where pixels land.
    // It does not retire the world, the source loan or its save thumbnail.
    struct OutputStamp {
        Stamp pixels;
        std::uint64_t viewport;
        bool operator==(const OutputStamp&) const = default;
    };

    // An input gesture may span many primary copies. Only a different
    // world, coordinate transform or covering page ends its ownership.
    struct InputStamp {
        std::uint64_t world{}, viewport{}, cover{};
        bool operator==(const InputStamp&) const = default;
    };
    InputStamp Input() const noexcept { return {ECS::WorldLifetime(), viewport, cover}; }

    Stamp Read() const noexcept { return {ECS::WorldLifetime(), revision}; }
    OutputStamp Output() const noexcept { return {Read(), viewport}; }
    std::uint64_t Viewport() const noexcept { return viewport; }
    bool FitReady() const noexcept { return !pendingFit && !pendingView; }

    void ChangeViewport() noexcept
    {
        ++viewport;
        pendingFit = true;
    }

    // An animated crop can reuse a completed primary. A new set of
    // camera planes requires a fresh copy even at the same dimensions.
    void ChangeCamera(bool planes) noexcept
    {
        ++viewport;
        if (!world) return; // Before the first tactical capture.
        pendingView = true;
        if (planes) {
            composite = primary = nullptr;
            replacing = true;
            ++revision;
        }
    }

    void Presented(std::uint64_t target, bool tactical) noexcept
    {
        if (viewport != target) return;
        pendingFit = false;
        // Cover() can retire the old primary and a menu can successfully
        // paint at the new size before the first new battle image exists.
        if (tactical && primary && !Waiting()) pendingView = false;
    }

    Stamp Begin() noexcept
    {
        composite = primary = nullptr;
        replacing = true;
        world = ECS::WorldLifetime();
        return {world, ++revision};
    }

    bool Complete(Stamp started, const Surface* page) noexcept
    {
        if (!page || started != Read() || started.world != world) return false;
        composite = page;
        return true;
    }

    bool Preview(const Surface* page) const noexcept
    {
        return page && page == composite && world == ECS::WorldLifetime();
    }

    void Copied(const Surface* page, const Surface* target) noexcept
    {
        if (target && Preview(page)) {
            primary = target;
            inputWorld = world;
            replacing = false;
        }
    }

    bool Visible(const Surface* page) const noexcept
    {
        return page && page == primary && world == ECS::WorldLifetime();
    }

    // A request can outlive its raster/flip ticket. A raw RGB565 repaint
    // must still wait for an actual copy, even after that ticket is gone.
    bool OwnsPrimary() const noexcept { return replacing || primary; }
    bool Waiting() const noexcept { return replacing || (primary && world != ECS::WorldLifetime()); }
    // Same-view rendering may pump messages. Keep input live until a
    // perspective change, then wait for its first complete visible copy.
    bool InputReady() const noexcept
    {
        return FitReady() && (!inputWorld || inputWorld == ECS::WorldLifetime());
    }
    bool Accepts(InputStamp press) const noexcept
    {
        return FitReady() && (!inputWorld || inputWorld == press.world) && press == Input();
    }
    bool HudReady() const noexcept { return !world || (primary && world == ECS::WorldLifetime()); }

    void Forget(const Surface* page) noexcept
    {
        if (page && (page == composite || page == primary)) {
            if (page == composite) composite = nullptr;
            if (page == primary) primary = nullptr;
            ++revision;
        }
    }

    std::uint64_t CoverRevision() const noexcept { return cover; }

    void Cover() noexcept
    {
        // Even an open/close pair inside a callback revokes the old read.
        primary = nullptr;
        replacing = false;
        ++cover;
        ++revision;
    }

    void Reset() noexcept
    {
        Cover();
        composite = nullptr;
        world = inputWorld = 0;
        pendingFit = pendingView = false;
        ++viewport;
    }
};
inline thread_local BattleCapture battleCapture;

// The window owner calls this when a dialog, page or movie takes over.
void Cover_Battle_Presentation() noexcept;
} // namespace YR::Display
