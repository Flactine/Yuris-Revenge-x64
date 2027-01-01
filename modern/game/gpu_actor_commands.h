// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "game/gpu_actor_rows.h"
#include <utility>

namespace YR::Display::SpriteDetail {
// Shared relative programs, independent of location and actor. The native
// first pip owns this run's pixels and supplies its actual row/table offsets.
// No previous object's absolute draw is ever eligible for publication.
class ActorCommands final {
    struct Format {
        int width{}, height{};
        SceneRasterMode mode{};
        bool operator==(const Format&) const = default;
    };
    struct Program {
        Format format{};
        int recorded{};
        SpriteRasterCommand commands[ECS::MarkerRun::Limit - 1];
    };
    struct Request {
        Format format{};
        int needed{};
    };
    static constexpr unsigned Chunk = 16;
    // Direction, empty/fill and encoding are independent. A progress
    // meter may have a different empty-frame crop in either direction.
    static constexpr unsigned Formats = 8;
    // A scene without visible strips should not initialize 504 commands.
    // Allocate only on the preparation side, never inside a live draw.
    std::unique_ptr<Program> programs[Formats];
    Request next[Formats]{};
    unsigned dirty{};
    ActorRows sprites;
    ProducerCapture owner{};
    bool armed{}, active{};

public:
    template<class More>
    void Prepare(ProducerCapture source, More&& more, bool paced = false) noexcept
    {
        if (active) return;
        armed = false;
        if (!source.device || !more()) return;
        if (owner != source) {
            // A former world/device cannot supply even a warm recipe.
            // Invalidate by length; no need to clear command payloads.
            for (auto& p : programs) if (p) p->recorded = 0;
            dirty = 0;
            sprites.Reset();
            owner = source;
        }
        armed = true;
        ++markerCommandTotals.prepared;
        markerCommandTotals.paced += paced;
        while (dirty && more()) {
            const auto slot = std::countr_zero(dirty);
            auto& storage = programs[slot];
            if (!storage) {
                storage.reset(new (std::nothrow) Program);
                if (!storage) break;
            }
            auto& p = *storage;
            const auto request = next[slot];
            if (p.format != request.format) {
                p.format = request.format;
                p.recorded = 0;
            }
            const ECS::MarkerRun step{request.needed + 1, slot >= 4};
            const int limit = (std::min)(p.recorded + int(Chunk), request.needed);
            markerCommandTotals.recorded += limit - p.recorded;
            while (p.recorded < limit) {
                const int i = p.recorded + 1;
                p.commands[p.recorded++] = {step.X(i), step.Y(i), p.format.width, p.format.height,
                    0, 0, 0, -1, 0, p.format.mode, 0};
            }
            if (p.recorded == request.needed) dirty &= ~(1u << slot);
        }
        sprites.Prepare(more);
    }
    bool Begin(ProducerCapture source) noexcept
    {
        if (active) return false;
        active = std::exchange(armed, false) && source == owner && source.world == ECS::WorldLifetime();
        return active;
    }
    void End() noexcept { active = false; }

    const ActorRows::Program* Shape(ProducerCapture source, const ECS::SpriteView& view,
        bool depthPlane = false) noexcept
    {
        return active && source == owner && source.world == ECS::WorldLifetime() ? sprites.Find(view, depthPlane) : nullptr;
    }

    std::span<const SpriteRasterCommand> Tail(ProducerCapture source, ECS::MarkerRun run,
        const ECS::SpriteView& view) noexcept
    {
        if (!active || source != owner || owner.world != ECS::WorldLifetime() ||
            run.count < 2 || run.count > ECS::MarkerRun::Limit ||
            (view.mode != SceneRasterMode::IndexedSprite && view.mode != SceneRasterMode::LitSprite)) return {};
        const unsigned slot = (run.diagonal ? 4u : 0u) + (run.empty ? 2u : 0u) +
            unsigned(view.mode == SceneRasterMode::IndexedSprite);
        const Format format{view.width, view.height, view.mode};
        const auto* p = programs[slot].get();
        const int ready = p && p->format == format ? p->recorded : 0;
        const int wanted = run.count - 1;
        if (ready < wanted) {
            auto& hint = next[slot];
            if (!(dirty & (1u << slot)) || hint.format != format || hint.needed < wanted)
                hint = {format, wanted};
            dirty |= 1u << slot;
        }
        if (!ready) return {};
        return {p->commands, std::size_t((std::min)(ready, wanted))};
    }
};
inline thread_local std::unique_ptr<ActorCommands> actorCommands;
} // namespace YR::Display::SpriteDetail
