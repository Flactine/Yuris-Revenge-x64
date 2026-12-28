// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "game/gpu_sprite_state.h"
#include "game/world_geometry.h"
#include "display/battle_hud_frame.h"
#include "display/dx11_radar.h"

#include <type_traits>
#include <utility>

namespace YR::Display::SpriteDetail {

// A world frame is valid for one target, including the requested color mode.
// Device and scenario tokens come from the existing host publication. No DLL
// or simulation object participates in validation on the consumer side.
struct WorldFrameTarget {
    unsigned width{}, height{};
    std::uint64_t scenario{}, device{};
    bool rgb888{};
    // Reject an intervening output change before submitting a captured scene.
    BloomSettings bloom{};
    std::uint64_t world{};

    static WorldFrameTarget Current(unsigned width, unsigned height) noexcept
    {
        return {width, height, renderScenario.load(std::memory_order_acquire),
            RenderDevicePublication::Read().generation, requestRgb888.load(std::memory_order_relaxed),
            Get_Bloom_Settings(), ECS::WorldLifetime()};
    }

    bool operator==(const WorldFrameTarget&) const = default;
};

// Seal under the presentation mutex. The window may then exclusively own
// this slot until ReturnTo. No surface, live command list, patch pointer or
// game object is borrowed across Seal(). Native spans are built only during
// consumption. Sparse damage pointers refer to this slot's own storage.
class WorldFrameSlot final {
public:
    WorldFrameSlot() = default;
    WorldFrameSlot(const WorldFrameSlot&) = delete;
    WorldFrameSlot& operator=(const WorldFrameSlot&) = delete;

    static constexpr std::size_t MaxColorBytes = 16u * 1024 * 1024;

    void Reset() noexcept
    {
        previous = previousOwner = 0;
        if (flight.Free()) {
            geometry.Discard();
            color.reset();
            capacity = copied = 0;
            changes = {};
        } else flight.Revoke();
    }

    std::size_t CopiedBytes() const noexcept { return copied; }
    const ScenePresentation& Presentation() const noexcept { return presentation; }
    bool Captured(std::uint64_t revision) const noexcept { return revision && revision == changes.revision; }
    WorldTicket Ticket() const noexcept { return flight.Ticket(); }
    bool Owns(WorldTicket ticket) const noexcept { return flight.Owns(ticket); }
    WorldFrameTarget CurrentTarget() const noexcept { return WorldFrameTarget::Current(target.width, target.height); }
    bool MatchesCurrent() const noexcept { return target == CurrentTarget(); }

    bool Seal(PublishedScene& scene, Rgb565FrameView frame, bool paused, WorldFrameTarget current,
        WorldGeometry* prepared = nullptr) noexcept
    {
        const auto* sidebar = scene.Sidebar_Radar();
        if (!flight.Free() || scene.publication.Detached() || !scene.publication.Current() ||
            current.world != ECS::WorldLifetime() || paused || scene.chrono || scene.outsideMapping ||
            scene.incomplete.Is_Valid() || scene.commands.empty() || scene.hudStart > scene.commands.size() ||
            !scene.changes.revision || (sidebar && scene.commands.size() == scene.hudStart) ||
            !frame.pixels || !frame.width || !frame.height || frame.width != scene.width ||
            frame.height != scene.height || current.width != frame.width || current.height != frame.height ||
            frame.width > MaxColorBytes / sizeof(unsigned short) / frame.height ||
            frame.pitch < std::size_t(frame.width) * sizeof(unsigned short) ||
            frame.pitch > (std::numeric_limits<std::size_t>::max)() / frame.height)
            return false;

        // The linear, locked view from ColorWindow::Input already contains
        // this frame's sidebar edits. Never retain the circular storage.
        const auto cut = scene.layers.Capture(scene, scene.hudStart);
        if (!cut.foreground.Covers(scene.prefix)) return false;
        const auto& window = scene.window;
        if (window.active && (!window.storage || window.origin >= window.period || window.pitch <= 0 ||
                frame.pitch != std::size_t(window.pitch) * sizeof(unsigned short) ||
                std::size_t(window.pitch) * frame.height > window.period ||
                frame.pixels != window.Rows().pixels)) return false;
        const auto& scroll = scene.changes.scroll;
        if (scroll.planes && ((scroll.planes & ~ScenePlaneScroll::All) ||
                !Inside(scroll.source, frame) || scroll.x > frame.width - (scroll.source.right - scroll.source.left) ||
                scroll.y > frame.height - (scroll.source.bottom - scroll.source.top))) return false;
        const auto keep = scene.Kept_Color();
        if (scene.bar && !scene.bar->attached && (!scene.bar->resident || !scene.changes.previousRevision ||
                !Inside(keep, frame))) return false;
        const auto& passes = scene.render;
        if (passes.count && (passes.count > passes.passes.size() || !passes.worldEnd ||
                passes.worldEnd > scene.hudStart || !current.scenario || !current.device ||
                passes.frame.scenario != current.scenario || passes.frame.device.generation != current.device ||
                passes.frame.width != frame.width || passes.frame.height != frame.height)) return false;

        const auto area = std::size_t(frame.width) * frame.height;
        // Scroll damage describes the exposed strips, not the moved interior.
        // A complete linear seed is required for an independent CPU fallback.
        const bool incremental = previous && previousOwner == scene.publication.Owner() &&
            previous == scene.changes.previousRevision && current == target &&
            !(scroll.planes & ScenePlaneScroll::Color);
        if (capacity < area) {
            std::unique_ptr<unsigned short[]> pixels(new (std::nothrow) unsigned short[area]);
            if (!pixels) return false;
            color = std::move(pixels);
            capacity = area;
        }
        // Invalidate the base before writing. A failed copy or rejected
        // submission must never be usable as the predecessor of another frame.
        previous = previousOwner = 0;
        copied = 0;
        if (incremental) {
            const auto& damage = scene.changes.color;
            if (damage.right) {
                bool valid = true;
                const auto copy = [&](ScenePlaneRect box) { valid = valid && Copy(frame, box); };
                if (!damage.patches || !damage.patches->SubmitSparse(damage, copy)) copy(damage);
                if (!valid) return false;
            }
        } else {
            if (!Copy(frame, {0, 0, frame.width, frame.height})) return false;
        }

        const bool shareTerrain = terrainFlight.Prepare(scene, scene.prefix, scene.hudStart);
        if (!flight.Acquire(scene.publication, scene.changes.revision)) return false;
        requiredSurface = scene.surface.load(std::memory_order_acquire) != nullptr;
        target = current;
        presentation = {Frame_Layout(), target.bloom, target.rgb888};
        changes = scene.changes;
        Hold(changes.color, colorPatches);
        Hold(changes.depth, depthPatches);
        Hold(changes.alpha, alphaPatches);
        depthContent = scene.depthContent;
        world = scene.World_Rect();
        terrain = scene.prefix;
        overlay = cut;
        water = scene.water;
        keepColor = keep;
        // HUD draws are part of the same command/row/table stream. Its map
        // holds immutable COW layers, independent of the next SidebarHudCopy.
        if (sidebar) radar = *sidebar;
        // Copy only submitted passes (at most YR_RENDER_MAX_PASSES). Keep the
        // host programs alive, including their live revocation flags. No DLL
        // callback, user pointer or registry lookup crosses this boundary.
        if (passes.count) {
            render.frame = passes.frame;
            render.worldEnd = passes.worldEnd;
            render.count = passes.count;
            std::copy_n(passes.passes.begin(), passes.count, render.passes.begin());
        }
        // No allocations or fallible operations after detaching the stream.
        static_assert(std::is_nothrow_swappable_v<SceneFrameBuffers> && std::is_nothrow_swappable_v<SceneStreams>);
        if (prepared) prepared->Transfer(geometry, scene.publication, current.device,
            changes.previousRevision, current.width, current.height, scene.commands.size());
        scene.shroud.Lend_To(buffers.shroud);
        std::swap(static_cast<SceneFrameBuffers&>(buffers), static_cast<SceneFrameBuffers&>(scene));
        terrainFlight.Seal(scene.terrainVersions, scene, scene.Terrain_Map(), terrain, flight.Ticket(), shareTerrain);
        return true;
    }

    template<class Submit>
    HRESULT Consume(WorldTicket ticket, WorldFrameTarget current, Submit&& submit)
    {
        if (!flight.Begin(ticket, current == target && current.world == ECS::WorldLifetime())) return E_ABORT;
        struct Complete {
            WorldFlight& flight;
            bool accepted{};
            ~Complete() { flight.Finish(accepted); }
        } completion{flight};
        auto* mask = buffers.shroud.Source();
        const auto& streams = terrainFlight.Read();
        const SpriteRasterInput input{target.width, target.height, {}, {}, streams.commands, streams.rows,
            streams.bytes, streams.tables, buffers.projections,
            {color.get(), std::size_t(target.width) * sizeof(unsigned short), buffers.depth,
                mask ? std::span<const unsigned short>{} : std::span<const unsigned short>(buffers.alpha),
                changes, mask, depthContent, world, terrain, keepColor},
            radar ? &*radar : nullptr, {}, water, render.count ? &render : nullptr,
            geometry.Active() ? &geometry : nullptr};
        const HRESULT status = submit(input, streams.indexed.Matches(streams.tables) ? &streams.indexed : nullptr);
        completion.accepted = status == S_OK;
        return completion.accepted && flight.Revoked() ? E_ABORT : status;
    }

    // Same producer and intact destination: restore the vector allocations
    // even on failure, for software reads or a full retry. A replacement owns
    // its own storage, including an empty scene still under construction.
    WorldReturn ReturnTo(PublishedScene& scene, WorldTicket ticket, HRESULT result) noexcept
    {
        if (!Owns(ticket)) return WorldReturn::Ignored;
        const bool unchanged = scene.width == target.width && scene.height == target.height &&
            scene.changes.revision == ticket.revision && !scene.incomplete.Is_Valid() &&
            (!requiredSurface || scene.surface.load(std::memory_order_acquire)) &&
            scene.commands.empty() && scene.rows.empty() && scene.depth.empty() && scene.alpha.empty() &&
            scene.tables.empty() && scene.bytes.empty() && !scene.indexed.Revision() &&
            scene.voxels.empty() && scene.projections.empty();
        const bool revoked = flight.Revoked();
        const bool sameMask = scene.shroud.Same_Loan(buffers.shroud);
        const bool sameOverlay = overlay.revision == scene.layers.Revision() &&
            overlay.foreground.commands == scene.hudStart;
        const auto outcome = flight.Release(scene.publication, ticket, unchanged,
            result == S_OK && sameMask && sameOverlay);
        if (outcome == WorldReturn::Ignored) return outcome;
        geometry.Discard();
        terrainFlight.Finish(scene.terrainVersions, scene, outcome == WorldReturn::Superseded,
            scene.Terrain_Map(), !scene.commands.empty() && scene.publication.Current() ? scene.prefix : TerrainStreamPrefix{});
        if (outcome == WorldReturn::Superseded) {
            // Destruction, including device-bound shroud ownership, stays on
            // the window thread. The next swap must receive an empty stream.
            buffers = SceneDrawBuffers{};
        } else {
            scene.shroud.Restore_From(buffers.shroud);
            std::swap(static_cast<SceneFrameBuffers&>(buffers), static_cast<SceneFrameBuffers&>(scene));
            if (!sameOverlay) {
                // The world is still valid. A newer sidebar copy can replace
                // just this suffix on retry. Do not acknowledge old damage.
                overlay.foreground.Trim(scene);
                scene.hudStart = overlay.foreground.commands;
                scene.layers.Invalidate();
                scene.layers.CloseForeground(scene, scene.hudStart);
                scene.uploaded = false;
            }
        }
        radar.reset();
        render.Clear();
        previous = outcome == WorldReturn::Confirmed ? ticket.revision : 0;
        previousOwner = previous ? scene.publication.Owner() : 0;
        if (revoked || outcome == WorldReturn::Superseded) Reset();
        return outcome;
    }

    template<class Submit>
    bool TrySubmit(PublishedScene& scene, Rgb565FrameView frame, bool paused, HRESULT& result, Submit&& submit)
    {
        if (!Seal(scene, frame, paused, WorldFrameTarget::Current(frame.width, frame.height))) return false;
        struct ReturnOnExit {
            WorldFrameSlot& slot;
            PublishedScene& scene;
            WorldTicket ticket;
            ~ReturnOnExit() { if (ticket) slot.ReturnTo(scene, ticket, E_ABORT); }
        } guard{*this, scene, Ticket()};
        result = Consume(guard.ticket, CurrentTarget(), submit);
        if (result == S_OK && !MatchesCurrent()) result = E_ABORT;
        const auto outcome = ReturnTo(scene, guard.ticket, result);
        guard.ticket = {};
        if (outcome != WorldReturn::Confirmed && result == S_OK) result = E_ABORT;
        return true;
    }

private:
    static bool Inside(ScenePlaneRect box, Rgb565FrameView frame) noexcept
    {
        return box.left < box.right && box.right <= frame.width &&
            box.top < box.bottom && box.bottom <= frame.height;
    }

    static void Hold(ScenePlaneDamage& damage, ScenePlanePatches& storage) noexcept
    {
        if (damage.patches) {
            storage = *damage.patches;
            damage.patches = &storage;
        }
    }

    bool Copy(Rgb565FrameView frame, ScenePlaneRect box) noexcept
    {
        if (!Inside(box, frame)) return false;
        // Once per dirty box (at most 64), visit only its rows when padded.
        // A full, tightly packed seed is a single copy. Reading after Unlock
        // would race buffer reuse; copying every row on each edit costs more.
        const auto stride = std::size_t(frame.width) * sizeof(unsigned short);
        const auto row = (box.right - box.left) * sizeof(unsigned short);
        const auto bytes = row * (box.bottom - box.top);
        const auto* src = static_cast<const unsigned char*>(frame.pixels) + box.top * frame.pitch +
            box.left * sizeof(unsigned short);
        auto* dst = reinterpret_cast<unsigned char*>(color.get() + std::size_t(box.top) * frame.width + box.left);
        if (row == frame.pitch && row == stride) {
            std::memcpy(dst, src, bytes);
        } else {
            for (std::size_t i = 0; i < box.bottom - box.top; ++i)
                std::memcpy(dst + i * stride, src + i * frame.pitch, row);
        }
        copied += bytes;
        return true;
    }

    SceneDrawBuffers buffers;
    TerrainFlight terrainFlight;
    RasterBins::Preparation geometry;
    std::unique_ptr<unsigned short[]> color;
    std::size_t capacity{}, copied{};
    std::uint64_t previous{}, previousOwner{};
    WorldFrameTarget target{};
    ScenePresentation presentation{};
    NativeSceneChanges changes{};
    ScenePlanePatches colorPatches, depthPatches, alphaPatches;
    ScenePlaneRect depthContent{}, world{}, keepColor{};
    std::optional<RadarMap> radar;
    RenderSubmission render{};
    TerrainStreamPrefix terrain{};
    SidebarTicket overlay{};
    WaterView water{};
    WorldFlight flight;
    bool requiredSurface{};
};

} // namespace YR::Display::SpriteDetail
