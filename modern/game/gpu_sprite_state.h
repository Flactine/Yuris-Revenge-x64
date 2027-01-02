// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Private layout shared by the queue and its white-box checks. Storage lives
// in one translation unit. Game callers use gpu_sprite_batch.h instead.
#include "always.h"
#include "geometry.h"
#include "game/gpu_sprite_batch.h"
#include "display/local_lights.h"
#include "display/voxel_pose.h"
#include "game/frame_cost.h"
#include "game/gpu_scene_effects.h"
#include "game/gpu_chrono.h"
#include "polygon.h"
#include "game/gpu_shroud.h"

#include "display/dx11_sprite_raster.h"
#include "display/scene_color.h"
#include "display/render_pass.h"
#include "display/bloom_settings.h"
#include "game/gpu_depth_ring.h"
#include "game/gpu_sprite_coverage.h"
#include "game/gpu_midpoint_ellipse.h"
#include "game/gpu_terrain_history.h"
#include "game/terrain_plan.h"
#include "game/gpu_scene_layers.h"
#include "game/ecs/actor_layers.h"
#include "game/ecs/render_motion.h"
#include "game/gpu_sidebar_hud.h"
#include "game/sidebar_scale.h"
#include "display/game_display.h"
#include "display/gpu_path_trace.h"
#include "display/gpu_surface_trace.h"
#include "display/device_recovery.h"
#include "display/dx11_presenter.h"
#include "spotlight_brighten.h"
#include "blitblit.h"
#include "surface.h"
#include "xsurface.h"
#include "bsurface.h"
#include "dsurface.h"
#include "game/menu_blit.h"
#include "game/gpu_effect_line.h"
#include "game/gpu_gradient_line.h"
#include "_surface.h"
#include "_map.h"

#include <d3d11.h>
#include <dxgi.h>
#include <emmintrin.h>
#include <wrl/client.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <vector>
#include <bit>

extern HANDLE DAT_00B78168;
extern "C" float sin_tab[];

namespace YR::Display {
namespace SpriteDetail {

struct OwnedVoxelProjection {
    static std::size_t Raw_Bytes(const VoxelProjectionInput& input)
    {
        std::size_t size = input.bytes.size();
        for (const auto& part : input.parts) size += part.layer.bytes.size();
        return size;
    }

    explicit OwnedVoxelProjection(const VoxelProjectionInput& input, const Rect& source, std::size_t rawBytes)
        : projection(input), x(static_cast<unsigned>(source.X)), y(static_cast<unsigned>(source.Y)),
          rawSize(rawBytes), layerCount(input.parts.empty() ? 1 : static_cast<unsigned>(input.parts.size()))
    {
        if (input.shadow) return; // Already immutable, including the first contour.
        auto size = rawBytes + input.indexTranslation.size();
        const std::uint8_t* lastPalette = nullptr;
        // Reuse the existing bounded part passes. The submission window
        // still charges the full logical size, even when no bytes are copied.
        const auto countStorage = [&](const VoxelProjectionInput& layer) {
            if (layer.SourceModel()) size -= layer.bytes.size();
            if (!layer.lighting) return;
            size += layer.normalShades.size();
            if (layer.palette.data() == lastPalette) return;
            size += layer.palette.size();
            lastPalette = layer.palette.data();
        };
        if (input.parts.empty()) countStorage(input);
        else for (const auto& part : input.parts) countStorage(part.layer);
        if (size) storage = std::make_unique_for_overwrite<std::uint8_t[]>(size);
        YR_VXL_ADD(snapshot_bytes,size);

        auto* cursor = storage.get();
        lastPalette = nullptr;
        std::span<const std::uint8_t> ownedPalette;
        const auto copy = [&](std::span<const std::uint8_t>& source) {
            if (source.empty()) return;
            std::memcpy(cursor, source.data(), source.size());
            source = {cursor, source.size()};
            cursor += source.size();
        };
        const auto bind = [&](VoxelProjectionInput& layer, unsigned index) {
            if (const auto* source = layer.SourceModel()) {
                models[index] = *source;
                layer.model = &models[index];
                YR_VXL_ADD(shared_model_bytes, layer.bytes.size());
            } else {
                layer.model = nullptr;
                copy(layer.bytes);
            }
            if (layer.lighting) {
                copy(layer.normalShades);
                if (layer.palette.data() != lastPalette) {
                    lastPalette = layer.palette.data();
                    copy(layer.palette);
                    ownedPalette = layer.palette;
                } else {
                    layer.palette = ownedPalette;
                }
            } else {
                layer.normalShades = {};
                layer.palette = {};
            }
        };
        if (input.parts.empty()) {
            bind(projection, 0);
        } else {
            projection.model = nullptr;
            copy(projection.indexTranslation);
            for (unsigned i = 0; i < layerCount; ++i) {
                parts[i] = input.parts[i];
                bind(parts[i].layer, i);
            }
            projection.parts = {parts.data(), layerCount};
        }
    }

    OwnedVoxelProjection(const OwnedVoxelProjection&) = delete;
    OwnedVoxelProjection& operator=(const OwnedVoxelProjection&) = delete;

    std::unique_ptr<std::uint8_t[]> storage;
    std::array<VoxelModelHandle, Dx11VoxelRaster::MaxParts> models;
    std::array<VoxelProjectionPart, Dx11VoxelRaster::MaxParts> parts;
    VoxelProjectionInput projection;
    unsigned x;
    unsigned y;
    std::size_t rawSize;
    unsigned layerCount;
};

// Only the host may borrow these addresses. A null pixels field requests
// a fresh Lock at replay. Color pitch is in bytes, plane strides in samples.
struct ReplayTarget {
    Surface* surface{};
    unsigned short* pixels{};
    unsigned short* depth{};
    unsigned short* alpha{};
    int pitch{}, depthStride{}, alphaStride{};

    static ReplayTarget Planes(Surface* surface, unsigned short* z, int zStride,
        unsigned short* a = nullptr, int aStride = 0) noexcept
    {
        return {surface, nullptr, z, a, 0, zStride, aStride};
    }

    // The Z and alpha rings pan separately. Their physical samples stay put.
    void RebindColor(Surface* dest, unsigned short* base, int bytes, int x, int y) noexcept
    {
        surface = dest;
        pitch = bytes;
        pixels = base + std::size_t(y) * (bytes / 2) + x;
    }
};

// A forwarded draw shares the primary depth test. Only its color is mirrored.
struct ReplayMirror {
    Surface* surface{};
    int x{}, y{};

    Rect Bounds(const SpriteRasterCommand& command) const noexcept
    {
        return {x, y, command.width, command.height};
    }
};

struct ReplaySelection {
    unsigned next{}; // Scratch link valid only while building a dependency page.
    bool selected{};
    // Fits the alignment gap. The token moves with a retained command,
    // including compaction for a partial CPU read.
    std::uint8_t phase{}; // Pre-rounding depth, 255 for a terrain-specific footprint.
    std::uint16_t motion{};
};
static_assert(sizeof(ReplaySelection) == 8);

struct PendingDraw {
    SpriteRasterCommand command;
    ReplayTarget target;
    ReplayMirror mirror; // Storage only. Resolve through ProducerCommands::Mirror before use.
    ReplaySelection selection;
    bool afterWorld = false; // Stays with the command through partial batch flushes.
    bool retainTerrainMaterial = false; // This paint also stands in for an earlier resolved TMP.
    ECS::ActorPass actorPass = ECS::ActorPass::None;
    bool terrainCopy{}; // Coordinates follow the command in a one-to-one copy.
    std::uint32_t mirrorEpoch{}; // Both fields fit the gap before the voxel owner.
    std::shared_ptr<const OwnedVoxelProjection> voxel;
};
static_assert(std::is_trivially_copyable_v<ReplayTarget> && std::is_trivially_copyable_v<ReplayMirror>);

struct SpriteTables {
    std::uintptr_t key;
    unsigned offset;
    int size;
    std::vector<unsigned short> values;
    std::uint64_t revision{};
    SceneColors888::Role role{};
};

// DSurface calls Flush_Before_Surface_Access even before a memory surface is
// assigned its role. An unscoped Lock can escape across Unlock, a new stream,
// a pan swapping the surfaces or a device reset. Remember that exposure until
// destruction, independently of the game thread's terrain history. Never evict
// an alias on a hash collision: that slot then always requires verification.
struct PixelBorrows {
    static constexpr std::uintptr_t collision = 1;
    // Two simultaneous owners can retire independently. Only a third
    // distinct live address saturates a bucket. Never clear a saturated tag.
    struct Bucket { std::atomic<std::uintptr_t> first{}, second{}; };
    Bucket slots[512]{};

    auto& Slot(std::uintptr_t address)
    {
        return slots[(address * 0x9e3779b97f4a7c15ull) >> 55];
    }

    void Expose(const Surface* surface)
    {
        const auto address = reinterpret_cast<std::uintptr_t>(surface);
        auto& slot = Slot(address);
        const auto tag = slot.first.load(std::memory_order_relaxed);
        if (tag == address) return;
        const auto other = slot.second.load(std::memory_order_relaxed);
        if (other == address || other == collision) return;
        std::uintptr_t empty = 0;
        if (!tag && (slot.first.compare_exchange_strong(empty, address, std::memory_order_relaxed)
            || empty == address)) return;
        empty = 0;
        if (!slot.second.compare_exchange_strong(empty, address, std::memory_order_relaxed) && empty != address)
            slot.second.store(collision, std::memory_order_relaxed);
    }

    bool Exposed(const Surface* surface)
    {
        const auto address = reinterpret_cast<std::uintptr_t>(surface);
        auto& slot = Slot(address);
        if (slot.first.load(std::memory_order_relaxed) == address) return true;
        const auto tag = slot.second.load(std::memory_order_relaxed);
        return tag == address || tag == collision;
    }

    void Forget(const Surface* surface)
    {
        auto address = reinterpret_cast<std::uintptr_t>(surface);
        auto& slot = Slot(address);
        if (!address) return;
        const auto retire = [address](auto& entry) {
            auto expected = address;
            if (entry.load(std::memory_order_relaxed) == address)
                entry.compare_exchange_strong(expected, 0, std::memory_order_relaxed);
        };
        retire(slot.first);
        retire(slot.second);
    }
};

extern PixelBorrows pixelBorrows;

// A successful Composite -> Visible copy proves equality for one mapping.
// This damage follows CPU copies, independently of both the next background
// restore and the GPU upload (which may skip several publications).
struct VisibleBase {
    const Surface* source{};
    Rect area{0, 0, 0, 0};
    Point2D pan{0, 0};
    Rect moved{0, 0, 0, 0};
    ScenePlaneDamage damage;
    ScenePlanePatches patches;

    void Damage(const Surface* surface, const Rect& rect)
    {
        if (!source || surface != source) return;
        const auto r = Intersect(rect, area);
        if (r.Is_Valid()) patches.Add(damage, {unsigned(r.X), unsigned(r.Y),
            unsigned(r.X + r.Width), unsigned(r.Y + r.Height)});
    }
};

inline Rect Color_Rect(ScenePlaneRect r)
{
    return {int(r.left), int(r.top), int(r.right - r.left), int(r.bottom - r.top)};
}

inline ScenePlaneRect Color_Box(const Rect& r)
{
    if (!r.Is_Valid()) return {};
    return {unsigned(r.X), unsigned(r.Y), unsigned(r.X + r.Width), unsigned(r.Y + r.Height)};
}

// Allocate_Surfaces clears the two game-thread surfaces separately before
// the first terrain stream exists. Keep only the latest physical clear per
// role until the first copy. GPU commands leave both backing stores alone.
struct TerrainClear {
    const Surface* surface{};
    unsigned short color{};
    ScenePlaneRect edits{};

    void Damage(const Surface* target, const Rect& area)
    {
        if (surface && surface == target) edits.Include(Color_Box(Intersect(area, target->Get_Rect())));
    }
};


// The swapped surfaces agree only inside the tactical view. Visit at most
// four disjoint border strips, without combining them into a full-frame box.
template<class Visit>
void Outside_View(const Rect& area, const Rect& view, Visit visit)
{
    if (!area.Is_Valid() || area == view) return;
    const auto cut = Intersect(area, view);
    if (!cut.Is_Valid()) return visit(area);
    const int right = cut.X + cut.Width, bottom = cut.Y + cut.Height;
    if (cut.Y > area.Y) visit(Rect(area.X, area.Y, area.Width, cut.Y - area.Y));
    if (bottom < area.Y + area.Height) visit(Rect(area.X, bottom, area.Width, area.Y + area.Height - bottom));
    if (cut.X > area.X) visit(Rect(area.X, cut.Y, cut.X - area.X, cut.Height));
    if (right < area.X + area.Width) visit(Rect(right, cut.Y, area.X + area.Width - right, cut.Height));
}

#include "game/gpu_terrain_color.inc"

} // namespace

// The visible DSurface and the mouse keep their identity. Only an opaque
// pause page can displace the tactical allocation. No outstanding Lock
// address may refer to the allocation being parked.
struct PauseStorage {
    std::atomic<DSurface*> owner{};
    std::unique_ptr<unsigned short[]> spare;
    bool menu{};
    Rect remaining{0, 0, 0, 0};

    void Reset()
    {
        owner = nullptr;
        spare.reset();
        menu = false;
        remaining = {0, 0, 0, 0};
    }

    unsigned short* Open(DSurface& target)
    {
        const auto count = std::size_t(target.Get_Width()) * target.Get_Height();
        if (owner != &target) {
            if (owner || count > 4096u * 2160u) return nullptr;
            Reset();
            spare.reset(new (std::nothrow) unsigned short[count]);
            if (!spare) return nullptr;
            owner = &target;
        }
        if (!menu) target.MemoryPixels.swap(spare);
        menu = true;
        remaining = {0, 0, 0, 0};
        Trace_Gpu_Path("pause_base", "park", 1, count);
        return target.MemoryPixels.get();
    }

    // The first full-height sidebar blit is followed by the tactical
    // blit. Until then, the other side of the screen is still the menu.
    void Resume(DSurface& target, const Rect& panel)
    {
        target.MemoryPixels.swap(spare);
        menu = false;
        remaining = {panel.X ? 0 : panel.Width, 0, target.Get_Width() - panel.Width, panel.Height};
        Trace_Gpu_Path("pause_base", "resume", 1, std::size_t(remaining.Width) * remaining.Height);
    }

    // A real pixel reader or a nonrectangular replacement needs linear
    // storage. Ordinary presentations can consume the two planes directly.
    void Resolve()
    {
        if (!remaining.Is_Valid()) return;
        auto* target = owner.load(std::memory_order_relaxed);
        if (!target || target != VisibleSurface) return;
        const int width = target->Get_Width();
        SpriteDetail::ColorRows{target->MemoryPixels.get(), width}.Copy(remaining, {spare.get(), width}, remaining.Top_Left());
        Trace_Gpu_Path("pause_base", "resolve", 1, std::size_t(remaining.Width) * remaining.Height);
        remaining = {0, 0, 0, 0};
    }
};

namespace SpriteDetail {
// Shared under the mouse mutex. Only owner may be revoked without it.
// The spare CPU image survives device replacement until resume or reset.
extern PauseStorage pauseBase;

// The last successful tactical copy established identical CPU pixels. Keep
// only subsequent CPU damage to either surface. Deferred draws do not change
// either base until Replay. Unknown borrows abandon the equality guarantee.
struct TerrainBase {
    DeferredTerrainColor deferred;
    const Surface* tile{};
    const Surface* composite{};
    ScenePlaneDamage damage;
    ScenePlanePatches patches;
    std::uint64_t probed{};
    ScenePlaneRect content{};
    Rect restore{0, 0, 0, 0};
    Rect copiedView{0, 0, 0, 0};
    bool expired{};
    bool redrawing{};

    // One probe per unexposed stream. Bound exceptions to the first word
    // while checking for a flat base. Stop early on a dense first row.
    static ScenePlaneRect Content(const unsigned short* pixels, int stride, const Rect& view)
    {
        ScenePlaneRect box{};
        const auto* row = pixels + std::size_t(view.Y) * stride + view.X;
        const auto background = *row;
        const auto plain = _mm_set1_epi16(background);
        for (int y = 0; y < view.Height; ++y) {
            int x = 0, left = view.Width, right = 0;
            for (; x <= view.Width - 8; x += 8) {
                const auto words = _mm_loadu_si128(reinterpret_cast<const __m128i*>(row + x));
                const unsigned mask = _mm_movemask_epi8(_mm_cmpeq_epi16(words, plain)) ^ 0xffffu;
                if (!mask) continue;
                if (!right) left = x + std::countr_zero(mask) / 2;
                right = x + int(std::bit_width(mask)) / 2;
            }
            for (; x < view.Width; ++x) {
                if (row[x] == background) continue;
                if (!right) left = x;
                right = x + 1;
            }
            if (right) {
                if (!y && right - left >= view.Width / 2) {
                    if (surfaceWork) surfaceWork->visibleCopy.Add(view.Width, 1);
                    return Color_Box(view);
                }
                box.Include(Color_Box({view.X + left, view.Y + y, right - left, 1}));
            }
            if (y + 1 < view.Height) row += stride;
        }
        if (surfaceWork) surfaceWork->visibleCopy.Add(view.Width, view.Height);
        return box;
    }

    // Move only destinations whose old or incoming value can differ from
    // the common background. Newly exposed strips retain the old composite,
    // including foreground pixels. Never assume that they have been cleared.
    void Pan(const TerrainHistory& history, const unsigned short* pixels, int stride,
        const Rect& dest, const Rect& source, Point2D delta)
    {
        if (probed != history.id) {
            content = Content(pixels, stride, history.view);
            content.Include(damage); // The probe read the composite, not the tile.
            probed = history.id;
        }
        auto prior = content;
        prior.Include(damage);
        auto next = Color_Box(Intersect(Color_Rect(content), source) + delta);
        auto changed = next;
        changed.Include(Color_Box(Intersect(Color_Rect(prior), dest)));
        restore = Color_Rect(changed);
        Outside_View(Color_Rect(prior), dest, [&](const Rect& r) { next.Include(Color_Box(r)); });
        content = next;
    }

    bool Borrowed() const
    {
        return pixelBorrows.Exposed(tile) || pixelBorrows.Exposed(composite);
    }

    // An old unbounded pointer can write without a new Lock notification.
    // Only in this fallback, verify the actual view before omitting a blit.
    // Padded rows cannot include the neighboring panel in this comparison.
    bool Matches_Pixels(const Rect& view, Point2D target) const
    {
        const auto* from = static_cast<const unsigned short*>(tile->Lock(view.Top_Left()));
        if (!from) return false;
        const auto* to = static_cast<const unsigned short*>(composite->Lock(target));
        bool same = to != nullptr;
        if (to) {
            if (surfaceWork) surfaceWork->visibleCopy.Add(view.Width, view.Height);
            const int src = tile->Stride() / 2, dst = composite->Stride() / 2;
            const bool packed = src == view.Width && dst == view.Width;
            const auto bytes = std::size_t(view.Width) * sizeof(*from) * (packed ? view.Height : 1);
            for (int y = 0; y < (packed ? 1 : view.Height); ++y) {
                if (std::memcmp(from + y * src, to + y * dst, bytes)) {
                    same = false;
                    break;
                }
            }
            composite->Unlock();
        }
        tile->Unlock();
        return same;
    }

    bool Tracks(const Surface* surface) const
    {
        return tile && (surface == tile || surface == composite);
    }

    // A successful opaque blit still establishes identical backing pixels
    // when the command stream has reached its retention limit.
    void Begin(const Surface* source, const Surface* dest, const Rect& area, bool streamExpired)
    {
        if (tile != source || composite != dest || copiedView != area) {
            deferred.Restore();
            probed = 0;
        }
        restore = {0, 0, 0, 0};
        tile = source;
        composite = dest;
        copiedView = area;
        expired = streamExpired;
        redrawing = false;
        if (!tile) return;
        if (tile->Is_Locked() || composite->Is_Locked()) {
            deferred.Restore();
            tile = nullptr;
            return;
        }
        damage = {};
        patches.SetSize(tile->Get_Width(), tile->Get_Height());
    }
};

// Mutable recording is a game-thread CPU stream. Raw planes/surfaces last
// only to replay or Forget; neither the presenter nor its worker borrows it.
struct ProducerCommands {
    std::vector<PendingDraw> pending;
    ECS::ActorSources actorSources;
    std::uint64_t motionTicket{};
    // Non-owning index hints. Revalidate against the current vector on each hit.
    std::array<unsigned, VoxelPose::Buckets> voxelHints{};
    std::vector<SpriteRasterRow> rows;
    std::vector<unsigned> bytes;
    std::vector<unsigned> tables;
    SceneColors888 indexed;
    std::vector<SpriteTables> lookups;

    // Most frames write only tile and composite. A lock on a different
    // surface (e.g. a scaled sidebar glyph) cannot see either draw stream.
    // Keep only identities. Removal may leave a false positive until the
    // next empty queue, never a dangling surface to follow or a missed draw.
    struct Targets {
        std::uintptr_t first{}, second{};
        bool mixed{};

        void Add(const Surface* surface)
        {
            const auto key = reinterpret_cast<std::uintptr_t>(surface);
            if (!first || first == key) first = key;
            else if (!second || second == key) second = key;
            else mixed = true;
        }

        bool Contains(const Surface* surface) const
        {
            const auto key = reinterpret_cast<std::uintptr_t>(surface);
            return mixed || first == key || second == key;
        }
    } targets;

    // A one-to-one background copy gives the whole retained prefix a
    // second destination. Keep it readable for late CPU access until the
    // next validated reuse, independently of publication or stream packing.
    Surface* terrainDestination{};
    std::uint32_t mirrorEpoch = 1;

    ReplayMirror Mirror(const PendingDraw& draw) const noexcept
    {
        if (draw.terrainCopy) return terrainDestination
            ? ReplayMirror{terrainDestination, draw.command.x, draw.command.y} : ReplayMirror{};
        // A standalone draw can carry a direct mirror before being queued.
        return !draw.mirrorEpoch || draw.mirrorEpoch == mirrorEpoch ? draw.mirror : ReplayMirror{};
    }

    void Forward(PendingDraw& draw, ReplayMirror dest) const noexcept
    {
        draw.terrainCopy = false;
        draw.mirror = dest;
        draw.mirrorEpoch = mirrorEpoch;
    }

    void Detach_Mirrors(const Surface* primary) noexcept
    {
        // Every retained primary was checked by the successful copy. No
        // surviving command may contribute the old composite to Targets.
        terrainDestination = nullptr;
        targets = {};
        if (pending.empty()) return;
        targets.Add(primary);
        if (++mirrorEpoch == 0) {
            // Don't allow an ancient binding to become valid on wrap.
            mirrorEpoch = 1;
            for (auto& draw : pending)
                if (!draw.terrainCopy) Forward(draw, {});
        }
    }

    void Queue(PendingDraw&& draw)
    {
        draw.afterWorld = localLights.foreground;
        if (pending.empty()) motionTicket = 0;
        draw.selection.motion = 0;
        if (const auto* actor = ECS::activeActorDraw) {
            // Preserve the attribution through partial CPU materialization.
            // Foreground passes stay after world lighting even when a nested
            // callback temporarily changes the ambient foreground flag.
            draw.actorPass = actor->pass;
            draw.afterWorld |= ECS::AfterWorld(actor->pass);
            if (pending.empty()) actorSources = {};
            actorSources.Include(*actor->source);
            if (actor->motion && ECS::RenderMotion::active) {
                draw.selection.motion = actor->motion;
                ECS::RenderMotion::active->Queue(actor->motion, motionTicket);
            }
        }
        const auto mode = draw.command.mode;
        if (waterProfile.y >= 0 && draw.command.Can_Reflect() && !Is_Hud_Art(draw.command))
            draw.command.Set_Water_Profile(waterProfile);
        else if (waterWake >= 0 && waterWake < 255 && draw.command.Can_Reflect() &&
                !Is_Hud_Art(draw.command))
            draw.command.Set_Wake(unsigned(waterWake));
        if (mode == SceneRasterMode::LitSprite || mode == SceneRasterMode::IndexedSprite || Is_Blend(mode) ||
            mode == SceneRasterMode::Spark || mode == SceneRasterMode::DepthShadedLine ||
            mode == SceneRasterMode::DepthAntialiasLine || mode == SceneRasterMode::RgbMultiplyingLine ||
            mode == SceneRasterMode::Laser)
            draw.command.emission = draw.command.Has_Emission_RGB() ? 1.f : bloomEmission;
        pending.push_back(std::move(draw));
        FrameCost::Add(FrameCost::QueuedCommands);
        if (pending.size() == 1) targets = {};
        targets.Add(pending.back().target.surface);
        if (const auto mirror = Mirror(pending.back()); mirror.surface) {
            Forward(pending.back(), mirror);
            targets.Add(mirror.surface);
        }
    }

    bool MayTouch(const Surface* surface) const
    {
        return !pending.empty() && targets.Contains(surface);
    }

    void Clear_Commands() noexcept
    {
        pending.clear();
        terrainDestination = nullptr;
        targets = {};
        actorSources = {};
        motionTicket = 0;
        rows.clear();
        bytes.clear();
        tables.clear();
        indexed.Reset();
        lookups.clear();
    }
};

// A CPU producer only needs to know which world/device it is recording
// for. An input capture can coexist with a detached WorldTicket, but cannot
// authorize touching that ticket's buffers, surfaces or immediate context.
struct ProducerCapture {
    std::uint64_t world{}, device{};

    static ProducerCapture Read(bool independent) noexcept
    {
        return {ECS::WorldLifetime(), Game_Sprite_Capture_Device(independent)};
    }
    bool Current(bool independent = false) const noexcept
    {
        return device && world == ECS::WorldLifetime() && device == Game_Sprite_Capture_Device(independent);
    }
    bool operator==(const ProducerCapture&) const = default;
};

// Only clipped row descriptors cross this boundary. No vector references,
// material samples, raw surfaces or ring addresses survive preparation.
struct TerrainPanRows {
    static constexpr unsigned Capacity = 1024, MaxCuts = 64, Chunk = 64;
    struct Cut {
        unsigned slot, firstRow, offset, length;
        Rect original;
        SceneRasterMode mode;
    };
    std::uint64_t stream{};
    unsigned count{}, used{}, next{};
    Cut cuts[MaxCuts];
    SpriteRasterRow spans[Capacity];

    void Stage(unsigned slot, const SpriteRasterCommand& draw, const Rect& area, const Rect& kept,
        std::span<const SpriteRasterRow> source) noexcept;
    std::span<const SpriteRasterRow> Take(unsigned slot, const SpriteRasterCommand& draw) noexcept
    {
        if (next == count || cuts[next].slot != slot) return {};
        const auto& cut = cuts[next++];
        if (cut.firstRow != draw.firstRow || cut.mode != draw.mode ||
            cut.original != Rect(draw.x, draw.y, draw.width, draw.height)) return {};
        return {spans + cut.offset, cut.length};
    }
};

// The producer owns this vector even while the previous scene is borrowed.
// A crossing reserves a dense slot, but its row index and water/light origin
// must come from the live clip. No surface, actor or worker references here.
struct TerrainPanCommands {
    using Edges = TerrainPanEdges<Rect>;
    static constexpr std::size_t MaxCapacity = 2 * Edges::Limit;
    static_assert(Edges::Limit <= 65536 && std::is_trivially_copyable_v<SpriteRasterCommand>);
    std::vector<SpriteRasterCommand> commands;
    std::uint16_t edges[Edges::Capacity]{};
    unsigned crossings{};
    std::size_t classified{};
    std::uint64_t world{}, stream{};
    ProducerCapture owner;
    Rect view{0, 0, 0, 0}, destination{0, 0, 0, 0};
    Point2D shift{0, 0};
    std::size_t rows{}, words{}, tables{};

    void Reset() noexcept
    {
        commands.clear();
        classified = crossings = 0;
    }

    bool Start(const TerrainHistory& history, std::uint64_t generation, ProducerCapture capture,
        const Rect& from, const Rect& to, std::size_t expected) noexcept
    {
        if (!history.id || from.Width != to.Width || from.Height != to.Height ||
            (capture.world && (capture.world != generation || !capture.device))) return false;
        const auto limit = (std::min)(std::size_t(Edges::Limit), history.forwarded);
        // Leave bounded headroom for world actors and HUD. Do not retain an
        // oversized global scene allocation as producer scratch on exchange.
        const auto capacity = std::bit_ceil((std::min)(MaxCapacity, (std::max)(limit, expected) + 256));
        try {
            commands.reserve(capacity);
        } catch (const std::bad_alloc&) {
            return false;
        }
        world = generation;
        stream = history.id;
        owner = capture;
        view = history.view;
        destination = to;
        shift = to.Top_Left() - from.Top_Left();
        return true;
    }

    bool Append(const PendingDraw& draw, bool cut) noexcept
    {
        const auto& command = draw.command;
        if (!Is_Terrain(command.mode) || command.Light_Only() || command.Has_Wake() ||
            command.Ordered_RLE() || draw.actorPass != ECS::ActorPass::None || draw.afterWorld || draw.voxel)
            return false;
        if (cut) edges[crossings++] = static_cast<std::uint16_t>(commands.size());
        commands.push_back(command);
        commands.back().x += shift.X;
        commands.back().y += shift.Y;
        return true;
    }

    void Resolve(unsigned edge, const SpriteRasterCommand& command, bool kept) noexcept
    {
        if (edge >= crossings) return;
        const auto slot = edges[edge];
        if (!kept) {
            // A transparent cut has no output slot. Do not slide or inspect
            // the remainder here: the normal publisher handles that suffix.
            commands.resize(slot);
            crossings = 0;
            return;
        }
        auto& output = commands[slot];
        output = command;
        output.x += shift.X;
        output.y += shift.Y;
    }

    bool Matches(const TerrainHistory& history, std::uint64_t generation, ProducerCapture capture) const noexcept
    {
        return !commands.empty() && world == generation && owner == capture &&
            stream == history.id && view == history.view;
    }
};

struct FrozenScene;
struct Batch : ProducerCommands {
    // Distinct from the window's publication. The game thread may retain
    // terrain and deferred commands without ever submitting a visible copy.
    std::uint64_t world = ECS::WorldLifetime();
    TerrainBase base;
    VisibleBase visible;
    VisibleBase sidebar;
    TerrainHistory terrain;
    TerrainPanEdges<Rect> panEdges;
    std::unique_ptr<TerrainPanRows> panRows;
    TerrainPanCommands panCommands;

    template<class More>
    void Prepare_Pan(const Rect& source, More more, const Rect* destination = nullptr,
        ProducerCapture producer = {}) noexcept
    {
        terrain.plannedTiles = terrain.recordedTiles = 0;
        panCommands.Reset();
        if (panRows) panRows->count = panRows->used = panRows->next = 0;
        auto& totals = terrainPanTotals;
        ++totals.requested;
        if (!terrain.tile || !terrain.forwarded || terrain.forwarded > pending.size() ||
            bloomBackgroundLost || world != ECS::WorldLifetime() || !source.Is_Valid()) {
            ++totals.unavailable;
            return;
        }
        bool recording = false;
        terrain.plannedTiles = panEdges.Prepare(source, terrain.forwarded, more, [&](unsigned i) {
            // No allocation unless the first budget check actually succeeded.
            if (!i && destination)
                recording = panCommands.Start(terrain, world, producer, source, *destination, pending.size());
            const auto& draw = pending[i].command;
            return Rect(draw.x, draw.y, draw.width, draw.height);
        }, [&](unsigned i, bool cut) {
            if (recording) recording = panCommands.Append(pending[i], cut);
        });
        panCommands.classified = terrain.plannedTiles;
        totals.recorded += panCommands.commands.size();

        // Geometry has priority. A shortened or invalid batch must never
        // expose rows of the old foreground. Vertical cuts need no new rows.
        if (!terrain.plannedTiles) {
            ++totals.noTime;
            return;
        }
        ++totals.prepared;
        totals.tiles += terrain.plannedTiles;
        if (!terrain.id || terrain.rows > rows.size()) return;
        unsigned budget = 0;
        for (unsigned edge = 0; edge < panEdges.count; ++edge) {
            const unsigned slot = panEdges.slot[edge];
            const auto& draw = pending[slot].command;
            if (!Is_Terrain(draw.mode) || draw.Ordered_RLE() ||
                std::size_t(draw.firstRow) + draw.height > terrain.rows) continue;
            const Rect area(draw.x, draw.y, draw.width, draw.height);
            const auto kept = Intersect(area, source);
            if (!kept.Is_Valid() || kept.Width == area.Width || unsigned(kept.Height) > TerrainPanRows::Chunk)
                continue;
            const auto height = unsigned(kept.Height);
            if (height > budget) {
                if (!more()) break;
                budget = TerrainPanRows::Chunk;
            }
            if (!panRows) {
                panRows.reset(new (std::nothrow) TerrainPanRows);
                if (!panRows) break;
            }
            if (panRows->count == TerrainPanRows::MaxCuts || height > TerrainPanRows::Capacity - panRows->used)
                break;
            panRows->stream = terrain.id;
            panRows->Stage(slot, draw, area, kept, rows);
            budget -= height;
        }
        if (panRows) totals.rows += panRows->used;
    }
    bool reusingTerrain = false;
    bool bloomBackgroundLost = false;
    Point2D pan{0, 0};
    std::shared_ptr<FrozenScene> chrono;
    const Surface* surface = nullptr;
    const Surface* terrainSurface = nullptr;
    bool frameActive = false;
    bool independent = false;
    bool capturing = false;
    bool capturingTerrain = false;
    ProducerCapture capture;
    // An offscreen CPU pass has no device. A revoked device-backed frame
    // retains its world until scope exit so it cannot become an offline pass.
    bool CanPublish() const noexcept { return !independent && (!capture.world || capture.Current()); }
};

extern thread_local Batch batch;

// Capture both ends while marking commands. Only the dependency pass can
// extend the range, and only toward earlier submissions.
struct ReplayRange {
    std::size_t count{}, first{}, last{};
    void Include(PendingDraw& draw) {
        draw.selection.selected = true;
        last = static_cast<std::size_t>(&draw - batch.pending.data());
        if (!count++) first = last;
    }
};

struct BatchAppend {
    const unsigned firstRow = static_cast<unsigned>(batch.rows.size());
    const std::size_t bytesBefore = batch.bytes.size();
    const std::size_t tablesBefore = batch.tables.size();
    const std::size_t lookupsBefore = batch.lookups.size();
    bool committed = false;

    ~BatchAppend()
    {
        if (committed) return;
        batch.rows.resize(firstRow);
        batch.bytes.resize(bytesBefore);
        batch.tables.resize(tablesBefore);
        batch.indexed.Trim(batch.tables);
        batch.lookups.resize(lookupsBefore);
    }
};

struct CommandBar {
    SidebarHudShapes art;
    Rect owner{0, 0, 0, 0};
    bool attached = true;
    bool resident = false;
};

// Projection spans refer to the immutable voxel owners. Transfer those
// together, independently of the terrain stream and its lookup tables.
struct SceneFrameBuffers {
    ECS::ActorLayers actors;
    std::vector<unsigned short> depth;
    std::vector<unsigned short> alpha;
    std::vector<std::shared_ptr<const OwnedVoxelProjection>> voxels;
    std::vector<VoxelProjectionInput> projections;
};

// The immutable CPU fog image may remain in use by the publisher. Only
// its device cache travels exclusively with a raster submission.
struct SceneDrawBuffers : SceneFrameBuffers {
    PublishedShroud shroud;
};

struct PublishedScene : SceneDrawBuffers, SceneStreams {
    WorldPublication publication;
    TerrainVersions terrainVersions;
    SceneLayers layers;
    std::shared_ptr<FrozenScene> chrono;
    // Destruction can time out waiting for the mouse mutex. Revoke this
    // identity even then, without touching the protected commands or pixels.
    std::atomic<Surface*> surface{};
    unsigned width = 0;
    unsigned height = 0;
    bool uploaded = false;
    NativeSceneChanges changes{};
    ScenePlaneRect visibleDamage{};
    ColorWindow window;
    TerrainStreamPrefix prefix{};
    ScenePlanePatches colorPatches;
    ScenePlanePatches depthPatches;
    ScenePlanePatches alphaPatches;
    ScenePlaneRect depthContent{};
    std::uint64_t depthBands{}; // Logical rows of the last sparse snapshot. Zero also marks a dense copy.
    std::uint64_t alphaBands{}; // Same convention. Never holds pointers to borrowed Alpha storage.
    Rect mapped{0, 0, 0, 0};
    bool outsideMapping = false;
    std::size_t foreground = 0;
    std::size_t foregroundLit = 0;
    std::size_t terrain = 0;
    std::size_t hudStart = 0;
    std::optional<CommandBar> bar;
    Rect worldCopy{0, 0, 0, 0};
    WaterView water{};
    RenderSubmission render;
    // The base was copied but neither publication nor software repair completed.
    // Access resumes after a covering replacement. Never retain the live source.
    Rect incomplete{0, 0, 0, 0};
    std::vector<unsigned short> fallback;

    // Empty means no scene. An identity fade dispatches the base even
    // when no world command survives a cut or a retained command bar.
    void Dispatch_Base(int x, int y)
    {
        assert(commands.empty());
        const auto first = unsigned(rows.size());
        rows.push_back({});
        commands.push_back(SpriteRasterCommand::Base_Update(x, y, first));
    }

    // Discard the GPU predecessor as one unit. Keep all CPU samples, dirty
    // rectangles and the pending revision for software replay or a full seed.
    void Invalidate_Resident_Planes() noexcept
    {
        uploaded = false;
        changes.previousRevision = 0;
        changes.scroll = {};
        if (bar) bar->resident = false;
    }

    TerrainMapping Terrain_Map() const noexcept
    {
        return {publication.Owner(), ECS::WorldLifetime(), width, height, worldCopy};
    }

    // A parked or borrowed terrain stream can seed the next command list,
    // but cannot prove anything about the current visible, Z or alpha planes.
    bool Begin_Streams(bool sameTarget, const Rect& copy, const TerrainStreamPrefix& next, std::size_t surviving)
    {
        actors = {};
        layers.Reset();
        const bool same = sameTarget && publication.Current();
        const bool retained = same && !commands.empty();
        if (!retained && same && worldCopy == copy && terrainVersions.CanResume()) {
            const bool borrowed = terrainVersions.Borrowed();
            prefix = terrainVersions.Resume(*this, Terrain_Map(), next, publication, surviving);
            Trace_Gpu_Path("terrain_version", !prefix.id ? "rejected" : borrowed ? "loan" : "replay", commands.size());
            return false;
        }
        publication.Replace();
        if (!retained || !next.id || next.id != prefix.id || prefix.rows > next.rows ||
            prefix.words > next.words || prefix.tables > next.tables) {
            terrainVersions.Reset();
            prefix = {};
        }
        const auto keep = worldCopy == copy && prefix.commandId ?
            (std::min)({surviving, std::size_t(prefix.commands), commands.size()}) : 0;
        commands.resize(keep);
        return retained;
    }

    void Clear_Commands(bool afterReplay = false) noexcept
    {
        const bool park = afterReplay && publication.Current() && !publication.Detached() && !chrono;
        publication.Replace();
        actors = {};
        layers.Reset();
        if (park) terrainVersions.Park(*this, Terrain_Map(), prefix, hudStart, publication.Version());
        else terrainVersions.Reset();
        hudStart = 0;
        chrono.reset();
        render.Clear();
        commands.clear();
        prefix = {};
        voxels.clear();
        projections.clear();
    }

    const RadarMap* Sidebar_Radar() const noexcept { return layers.Radar(); }

    void Close_Foreground() noexcept
    {
        hudStart = commands.size();
        layers.CloseForeground(*this, hudStart);
    }

    void Drop_Sidebar() noexcept
    {
        // While a consumer owns the arrays only revoke the placement. Its
        // return will trim its own bound suffix, never the next publication.
        if (!publication.Detached() && commands.size() > hudStart)
            layers.Capture(*this, hudStart).foreground.Trim(*this);
        layers.Invalidate();
        uploaded = false;
    }

    bool Restore_Color()
    {
        if (!window.active) return true;
        const auto* live = surface.load(std::memory_order_relaxed);
        if (!live || live != VisibleSurface) {
            window.active = false;
            return true;
        }
        const SpriteLockScope suppress(live);
        if (auto* pixels = static_cast<unsigned short*>(live->Lock())) {
            window.Restore({pixels, live->Stride() / 2});
            live->Unlock();
            return true;
        }
        return false;
    }

    // Only a read of the old picture or loss of its GPU output needs the
    // saved commands in the ordinary stream. Keep the separate HUD last.
    void Attach_Bar()
    {
        if (!bar || bar->attached) return;
        const auto& art = bar->art;
        const auto end = commands.size();
        commands.reserve(end + art.commands.size());
        rows.reserve(rows.size() + art.rows.size());
        bytes.reserve(bytes.size() + art.bytes.size());
        tables.reserve(tables.size() + art.tables.size());
        // A retained bar already owns its colors. Presentation may run without
        // the converter bank used by the thread that recorded the frame.
        auto* high = (indexed.Revision() || requestRgb888 || PaletteBank888::Active()) ? &indexed : nullptr;
        if (high && tables.empty()) high->BindBase(tables);
        art.Publish({0, 0}, commands, rows, bytes, tables, high);
        std::rotate(commands.begin() + hudStart, commands.begin() + end, commands.end());
        hudStart += art.commands.size();
        // The commands moved in front of the HUD, their absolute material
        // offsets did not. Keep this one combined input range until the next
        // world publication. Later sidebar replacements can still shrink.
        layers.CloseForeground(*this, hudStart);
        bar->attached = true;
    }

    void Prepare_Bar(bool retained)
    {
        if (bar && (!bar->resident || !retained || !changes.previousRevision)) Attach_Bar();
    }

    ScenePlaneRect Kept_Color() const
    {
        if (!bar || bar->attached) return {};
        const auto& r = bar->art.bounds;
        return {unsigned(r.X), unsigned(r.Y), unsigned(r.X + r.Width), unsigned(r.Y + r.Height)};
    }

    HRESULT Submit_Locked(Dx11Presenter& presenter, Rgb565FrameView frame,
        const PauseStorage& pause, PendingWorldRaster* pending);

    ECS::MotionPublication MotionSource() const noexcept
    {
        if (hudStart > UINT32_MAX || !publication.Current() || outsideMapping) return {};
        const auto bounds = World_Rect();
        return {publication.Owner(), publication.Version(), render.worldEnd, unsigned(hudStart),
            bounds.left, bounds.top, bounds.right, bounds.bottom};
    }

    MotionPublication MovingScene() const noexcept
    {
        if (auto* motion = ECS::RenderMotion::active) {
            const auto source = MotionSource();
            if (motion->Captures(source)) return source;
        }
        return {};
    }

    ScenePlaneRect World_Rect() const
    {
        const auto& r = mapped.Is_Valid() ? mapped : worldCopy;
        return {unsigned(r.X), unsigned(r.Y), unsigned(r.X + r.Width), unsigned(r.Y + r.Height)};
    }
};

struct FrozenScene {
    PublishedScene scene;
    ID3D11Device* owner = nullptr;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> view, view888;
    bool replayed = false;

    void Release_Device() noexcept;

    ChronoView Resolve(Dx11Presenter& presenter);

    ChronoView Resolve(ID3D11Device& device, ID3D11DeviceContext& context);

    const unsigned short* Software();
};

struct ChronoCue {
    std::shared_ptr<FrozenScene> frozen;
    int height = 0;
    float factor = 0;
    unsigned alpha = 0;
    bool white = false;
    bool chop = false;
};

template<class Row>
struct Coverage {
    TerrainRect bounds;
    const Row* rows = nullptr;
};

template<class FirstRow, class SecondRow>
bool Overlaps(const Coverage<FirstRow>& first, const Coverage<SecondRow>& second)
{
    return Scene_Coverage_Overlaps(first.bounds, first.rows, second.bounds, second.rows);
}

struct RleHeaders {
    unsigned local[2]{};
    unsigned count = 0;
    std::vector<unsigned> extra;
    std::vector<std::uint64_t> bits;

    void Add(unsigned offset)
    {
        if (count && local[0] == offset) return;
        if (count < 2) {
            local[count++] = offset;
            return;
        }
        if (local[1] == offset) return;
        const unsigned word = offset / 64;
        const auto bit = 1ull << (offset % 64);
        if (word >= bits.size()) bits.resize(word + 1);
        if (bits[word] & bit) return;
        bits[word] |= bit;
        extra.push_back(offset);
        ++count;
    }
};

} // namespace SpriteDetail
} // namespace YR::Display
