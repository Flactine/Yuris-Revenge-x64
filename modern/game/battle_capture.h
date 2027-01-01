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
    std::uint64_t viewport{}, pointerGeneration{};
    bool replacing{}, pendingFit{}, pendingView{};
public:
    struct Stamp {
        std::uint64_t world, revision;
        bool operator==(const Stamp&) const = default;
    };

private:
    // The actual window owner acknowledges a specific source, not whichever
    // frame happens to be current when a deferred Present finally returns.
    Stamp presented{};
public:
    Stamp PresentedPixels() const noexcept
    {
        return presented.world == ECS::WorldLifetime() ? presented : Stamp{};
    }

    // A physical resize or an animated crop changes where pixels land.
    // It does not retire the world, the source loan or its save thumbnail.
    struct OutputStamp {
        Stamp pixels;
        std::uint64_t viewport;
        bool operator==(const OutputStamp&) const = default;
    };

    // Pointer capture may end without repainting. Keep the cancellation
    // generation separate from page retirement and the output transform.
    struct InputStamp {
        std::uint64_t world{}, viewport{}, pointerGeneration{};
        bool operator==(const InputStamp&) const = default;
    };
    InputStamp Input() const noexcept { return {ECS::WorldLifetime(), viewport, pointerGeneration}; }
    void CancelPointer() noexcept { ++pointerGeneration; }

    Stamp Read() const noexcept { return {ECS::WorldLifetime(), revision}; }
    OutputStamp Output() const noexcept { return {Read(), viewport}; }

private:
    // Only a sealed raster may outlive Begin. Do not make its primary a
    // readable preview, or let a later copy inherit its presentation receipt.
    OutputStamp previous{};
    const Surface* previousPrimary{};

public:
    bool CanRecord() const noexcept
    {
        return primary && !replacing && !previousPrimary && world == ECS::WorldLifetime() && FitReady();
    }

    Stamp InFlightPixels() const noexcept
    {
        return previousPrimary && replacing && previous.viewport == viewport &&
            previous.pixels.world == ECS::WorldLifetime() && previous.pixels.revision + 1 == revision
            ? previous.pixels : Stamp{};
    }

    bool CanPresent(OutputStamp image) const noexcept
    {
        return image == Output() ||
            (previousPrimary && image == previous && InFlightPixels().world);
    }

    bool RecordingTarget(const Surface* page) const noexcept
    {
        return page && page == previousPrimary && InFlightPixels().world;
    }

    void EndRecording() noexcept { previousPrimary = nullptr; }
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
            presented = {};
            replacing = true;
            ++revision;
        }
    }

    void Presented(OutputStamp expected, bool tactical) noexcept
    {
        if (expected != Output()) {
            // The producer has advanced, but the exact old swap succeeded.
            // Never acknowledge the replacement, or a changed viewport.
            if (tactical && CanPresent(expected)) presented = expected.pixels;
            return;
        }
        pendingFit = false;
        // Cover() can retire the old primary and a menu can successfully
        // paint at the new size before the first new battle image exists.
        if (tactical && primary && !Waiting()) {
            pendingView = false;
            presented = expected.pixels;
        }
    }
    // Immediate, same-source acknowledgements (no queued ticket).
    void Presented(std::uint64_t target, bool tactical) noexcept
    {
        Presented({Read(), target}, tactical);
    }

    Stamp Begin(bool recordAhead = false) noexcept
    {
        if (recordAhead && CanRecord()) {
            previous = Output();
            previousPrimary = primary;
        } else EndRecording();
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
            EndRecording();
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
    // Native HUD users without a tactical capture have no window receipt.
    // Cover() is different: it must not reactivate their immediate mode.
    bool TracksHud() const noexcept { return world != 0; }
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
        if (page && page == previousPrimary) {
            EndRecording();
            presented = {};
            ++revision;
        }
        if (page && (page == composite || page == primary)) {
            if (page == composite) composite = nullptr;
            if (page == primary) {
                primary = nullptr;
                presented = {};
            }
            ++revision;
        }
    }

    std::uint64_t CoverRevision() const noexcept { return cover; }

    void Cover() noexcept
    {
        // Even an open/close pair inside a callback revokes the old read.
        EndRecording();
        primary = nullptr;
        presented = {};
        replacing = false;
        CancelPointer();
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
